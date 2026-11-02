// Copyright (c) Matthew Rodusek
// SPDX-License-Identifier: MIT
// See the LICENSE file at the root of this repository for the full text.

#include "sdl_window_target.hpp"
#include "shaders.hpp"

#include <alloy/core/containers/vector.hpp>
#include <alloy/core/geometry/frustum.hpp>
#include <alloy/core/geometry/point/point2.hpp>
#include <alloy/core/geometry/point/point3.hpp>
#include <alloy/core/geometry/rectangle.hpp>
#include <alloy/core/intrinsics.hpp>
#include <alloy/core/math/angle/radian.hpp>
#include <alloy/core/math/matrix/matrix4.hpp>
#include <alloy/core/math/vector/vector3.hpp>
#include <alloy/core/model/camera.hpp>
#include <alloy/core/model/color.hpp>
#include <alloy/core/model/frame_animation.hpp>
#include <alloy/core/model/projection.hpp>
#include <alloy/core/model/sprite_atlas.hpp>
#include <alloy/core/model/tile_grid.hpp>
#include <alloy/core/model/transform.hpp>
#include <alloy/core/utilities/optional.hpp>
#include <alloy/core/utilities/signal.hpp>

#include <alloy/extra/sdl2-bindings/sdl2_gl_window.hpp>
#include <alloy/extra/sdl2-bindings/sdl2_pump_source.hpp>

#include <alloy/platform/event.hpp>
#include <alloy/platform/events/window_events.hpp>
#include <alloy/platform/message_pump.hpp>
#include <alloy/platform/window.hpp>

#include <alloy/render/error.hpp>
#include <alloy/render/material/depth_compare.hpp>
#include <alloy/render/material/material_spec.hpp>
#include <alloy/render/mesh/3d/cube_builder.hpp>
#include <alloy/render/mesh/3d/polygon_3d_builder.hpp>
#include <alloy/render/mesh/3d/sphere_builder.hpp>
#include <alloy/render/mesh/attribute_locations.hpp>
#include <alloy/render/mesh/mesh.hpp>
#include <alloy/render/model/model_spec.hpp>
#include <alloy/render/pass/render_batch.hpp>
#include <alloy/render/pass/render_pass.hpp>
#include <alloy/render/shader/program_spec.hpp>
#include <alloy/render/shader/shader_data_type.hpp>
#include <alloy/render/shader/shader_parameter.hpp>
#include <alloy/render/shader/shader_stage.hpp>
#include <alloy/render/surface/surface_spec.hpp>
#include <alloy/render/texture/sampler_state.hpp>
#include <alloy/render/texture/texture_dimension.hpp>
#include <alloy/render/texture/texture_format.hpp>
#include <alloy/render/texture/texture_region.hpp>
#include <alloy/render/texture/texture_spec.hpp>

#include <alloy/render/gl/device.hpp>

#include <GL/glew.h>

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <array>       // std::array
#include <chrono>      // std::chrono::steady_clock, std::chrono::duration_cast
#include <cmath>       // std::cos, std::sin
#include <cstddef>     // std::byte, std::size_t
#include <cstdint>     // std::uint8_t, std::uint32_t
#include <cstdlib>     // EXIT_FAILURE, EXIT_SUCCESS
#include <iostream>    // std::cerr
#include <numbers>     // std::numbers::pi_v
#include <span>        // std::span, std::as_bytes
#include <string_view> // std::string_view
#include <utility>     // std::move

namespace {

  namespace core = alloy::core;
  namespace render = alloy::render;

  using data_type = render::shader_data_type;

  // Flag to keep the application running
  bool g_keep_running = true;

  //////////////////////////////////////////////////////////////////////////////
  /// \brief Stops the application when its window is closed
  //////////////////////////////////////////////////////////////////////////////
  class window_listener final
    : public alloy::platform::message_pump::listener
  {
  public:
    auto handle_message(const alloy::platform::event& e)
      noexcept -> void override;
  };

  auto window_listener::handle_message(const alloy::platform::event& e)
    noexcept -> void
  {
    if (e.is<alloy::platform::window_close_event>()) {
      ::g_keep_running = false;
    }
  }

  //////////////////////////////////////////////////////////////////////////////
  /// \brief The values of a single instance, laid out as the programs'
  ///        instance inputs describe
  //////////////////////////////////////////////////////////////////////////////
  struct instance
  {
    core::matrix4 model;
  };
  static_assert(sizeof(instance) == 16u * sizeof(float));

  //////////////////////////////////////////////////////////////////////////////
  /// \brief The values of a single sprite, laid out as the sprite programs'
  ///        instance inputs describe
  //////////////////////////////////////////////////////////////////////////////
  struct sprite_instance
  {
    core::matrix4 model;
    render::texture_region region;
  };

  constexpr auto pi = std::numbers::pi_v<float>;

  auto as_bytecode(std::string_view source) noexcept
    -> std::span<const std::byte>
  {
    return std::as_bytes(std::span{source.data(), source.size()});
  }

  //----------------------------------------------------------------------------
  // Program descriptions
  //----------------------------------------------------------------------------

  // Offsets follow the std140 rules, which the GLSL blocks are declared with

  constexpr auto textured_material_members = std::array{
    render::uniform_member{"shininess", data_type::float1, 0u},
    render::uniform_member{"specular", data_type::float1, 4u},
  };

  constexpr auto color_material_members = std::array{
    render::uniform_member{"base_color", data_type::float4, 0u},
    render::uniform_member{"shininess", data_type::float1, 16u},
    render::uniform_member{"specular", data_type::float1, 20u},
  };

  constexpr auto sprite_material_members = std::array{
    render::uniform_member{"tint", data_type::float4, 0u},
    render::uniform_member{"alpha_cutoff", data_type::float1, 16u},
  };

  constexpr auto sprite_depth_material_members = std::array{
    render::uniform_member{"alpha_cutoff", data_type::float1, 0u},
  };

  constexpr auto position_input = render::vertex_input{
    "position",
    render::attribute_locations::positions,
    render::shader_data_type::float3
  };

  constexpr auto uv_input = render::vertex_input{
    "uv",
    render::attribute_locations::uvs,
    render::shader_data_type::float2
  };

  constexpr auto normal_input = render::vertex_input{
    "normal",
    render::attribute_locations::normals,
    render::shader_data_type::float3
  };

  constexpr auto lit_vertex_inputs = std::array{
    position_input,
    uv_input,
    normal_input,
  };

  constexpr auto sprite_vertex_inputs = std::array{position_input, uv_input};

  constexpr auto mesh_depth_vertex_inputs = std::array{position_input};

  // Every mesh attribute is read from a location below 8
  constexpr auto instance_inputs = std::array{
    render::vertex_input{"model", 8u, render::shader_data_type::float4x4},
  };

  // A matrix occupies a location for each of its columns
  constexpr auto sprite_instance_inputs = std::array{
    render::vertex_input{"model", 8u, render::shader_data_type::float4x4},
    render::vertex_input{"region", 12u, render::shader_data_type::float4},
  };

  constexpr auto fragment_stage = render::shader_stages{
    render::shader_stage::fragment,
  };

  constexpr auto material_binding = render::shader_binding{
    render::material_group,
    0u,
    core::null
  };
  constexpr auto material_texture_binding = render::shader_binding{
    render::material_group,
    1u,
    core::null
  };

  constexpr auto textured_resources = std::array{
    render::program_resource{
      .name = "material",
      .stages = fragment_stage,
      .kind = render::uniform_buffer_resource{16u, textured_material_members},
      .binding = material_binding,
    },
    render::program_resource{
      .name = "albedo",
      .stages = fragment_stage,
      .kind = render::sampled_texture_resource{render::texture_dimension::d2},
      .binding = material_texture_binding,
    },
  };

  constexpr auto color_resources = std::array{
    render::program_resource{
      .name = "material",
      .stages = fragment_stage,
      .kind = render::uniform_buffer_resource{32u, color_material_members},
      .binding = material_binding,
    },
  };

  constexpr auto sprite_resources = std::array{
    render::program_resource{
      .name = "material",
      .stages = fragment_stage,
      .kind = render::uniform_buffer_resource{32u, sprite_material_members},
      .binding = material_binding,
    },
    render::program_resource{
      .name = "sprite",
      .stages = fragment_stage,
      .kind = render::sampled_texture_resource{render::texture_dimension::d2},
      .binding = material_texture_binding,
    },
  };

  constexpr auto sprite_depth_resources = std::array{
    render::program_resource{
      .name = "material",
      .stages = fragment_stage,
      .kind = render::uniform_buffer_resource{
        16u,
        sprite_depth_material_members
      },
      .binding = material_binding,
    },
    render::program_resource{
      .name = "sprite",
      .stages = fragment_stage,
      .kind = render::sampled_texture_resource{render::texture_dimension::d2},
      .binding = material_texture_binding,
    },
  };

  //----------------------------------------------------------------------------
  // Scene
  //----------------------------------------------------------------------------

  /// \brief One color per cell of the 2 by 3 grid that the cube's faces are
  ///        mapped onto
  constexpr auto face_colors = std::array<std::uint8_t, std::size_t{24u}>{
    230u,  57u,  70u, 255u,   244u, 162u,  97u, 255u,
     42u, 157u, 143u, 255u,    69u, 123u, 157u, 255u,
    233u, 196u, 106u, 255u,   157u,  78u, 221u, 255u,
  };

  /// \brief How the textures of the cube and the sprites are sampled, so that
  ///        each texel stays a crisp square
  constexpr auto texel_sampler = render::sampler_state{
    .min_filter = render::texture_filter::nearest,
    .mag_filter = render::texture_filter::nearest,
    .mip_filter = render::mipmap_filter::none,
    .wrap_u = render::texture_wrap::clamp_to_edge,
    .wrap_v = render::texture_wrap::clamp_to_edge,
    .wrap_w = render::texture_wrap::clamp_to_edge,
  };

  /// \brief How the shadow map is sampled: each lookup compares a depth
  ///        against the map, and anything outside of the map is lit
  constexpr auto shadow_sampler = render::sampler_state{
    .min_filter = render::texture_filter::linear,
    .mag_filter = render::texture_filter::linear,
    .mip_filter = render::mipmap_filter::none,
    .wrap_u = render::texture_wrap::clamp_to_border,
    .wrap_v = render::texture_wrap::clamp_to_border,
    .wrap_w = render::texture_wrap::clamp_to_border,
    .border = render::border_color::opaque_white,
    .compare = render::depth_compare::less_equal,
  };

  /// \brief The width and height of the sun's shadow map, in texels
  constexpr auto shadow_map_size = std::uint32_t{2048u};

  /// \brief How far beyond what the camera sees, toward the sun, that
  ///        something may stand and still cast a shadow into view
  constexpr auto caster_reach = 10.0f;

  /// \brief Converts \p rows of characters, from the top row down, into the
  ///        texels of a texture, which begin with its bottom row
  template <std::size_t Width, std::size_t Height>
  constexpr auto texels_of(
    const std::array<std::string_view, Height>& rows,
    std::array<std::uint8_t, 4u> (*palette)(char) noexcept
  ) noexcept -> std::array<std::uint8_t, Width * Height * 4u>
  {
    auto texels = std::array<std::uint8_t, Width * Height * 4u>{};
    auto out = texels.begin();
    for (auto row = Height; row > 0u; --row) {
      for (const auto c : rows[row - 1u]) {
        for (const auto component : palette(c)) {
          *out++ = component;
        }
      }
    }
    return texels;
  }

  /// \brief The size of each cell of the sprite sheet, in texels
  constexpr auto sprite_frame = core::tile_grid::cell_extent{8u, 16u};

  constexpr auto sprite_frame_count = std::uint32_t{3u};

  /// \brief The number of cells across the sprite sheet
  ///
  /// The sheet is a power of two wide, so that the edges of its cells are
  /// exact in texture coordinates; otherwise each frame's coordinates round
  /// differently, and the figure's columns of texels change width between
  /// frames. The cell past the last frame is left empty.
  constexpr auto sprite_sheet_columns = std::uint32_t{4u};

  constexpr auto sprite_sheet_width = sprite_frame.width * sprite_sheet_columns;

  /// \brief The sheet of the figure that the sprites draw, one character per
  ///        texel, from the top row down: `H` for skin, `B` for the body, `L`
  ///        for the legs, and `.` for nothing
  ///
  /// Its frames stand side by side: striding with the left leg, standing,
  /// and striding with the right leg. The figure stands on the bottom of
  /// each cell, with nothing above its head.
  constexpr auto sprite_rows
    = std::array<std::string_view, sprite_frame.height>{
    "................................",
    "................................",
    "................................",
    "................................",
    "..HHHH....HHHH....HHHH..........",
    "..HHHH....HHHH....HHHH..........",
    "..HHHH....HHHH....HHHH..........",
    "...HH......HH......HH...........",
    ".BBBBBB..BBBBBB..BBBBBB.........",
    "B.BBBB.BB.BBBB.BB.BBBB.B........",
    "B.BBBB.BB.BBBB.BB.BBBB.B........",
    "H.BBBB.HH.BBBB.HH.BBBB.H........",
    "..LLLL....LLLL....LLLL..........",
    ".L...L....L..L....L...L.........",
    "L....L....L..L....L....L........",
    "L....LL..LL..LL..LL....L........",
  };

  constexpr auto sprite_palette(char c) noexcept -> std::array<std::uint8_t, 4u>
  {
    switch (c) {
      case 'H': {
        return {241u, 194u, 155u, 255u};
      }
      case 'B': {
        return {64u, 112u, 201u, 255u};
      }
      case 'L': {
        return {52u, 52u, 72u, 255u};
      }
      default: {
        return {0u, 0u, 0u, 0u};
      }
    }
  }

  constexpr auto sprite_texels = texels_of<
    sprite_sheet_width,
    sprite_frame.height
  >(sprite_rows, &sprite_palette);

  /// \brief How long the sprites show each frame as they walk
  constexpr auto sprite_frame_duration = std::chrono::milliseconds{150};

  /// \brief The size of each tile of the ground's tileset, in texels
  constexpr auto ground_tile = core::tile_grid::cell_extent{4u, 4u};

  constexpr auto ground_tileset_extent = core::tile_grid::grid_extent{2u, 2u};

  constexpr auto ground_tileset_size = std::uint32_t{8u};

  /// \brief The ground's tileset, one character per texel, from the top row
  ///        down: plain grass, speckled grass, dark grass, and grass with
  ///        flowers
  constexpr auto ground_rows
    = std::array<std::string_view, ground_tileset_size>{
    "ggggGggg",
    "ggggggGg",
    "gggggGgg",
    "gggggggG",
    "dddggfgg",
    "dgddgggg",
    "ddddgggf",
    "gdddfggg",
  };

  constexpr auto ground_palette(char c) noexcept -> std::array<std::uint8_t, 4u>
  {
    switch (c) {
      case 'G': {
        return {132u, 160u, 104u, 255u};
      }
      case 'd': {
        return {86u, 108u, 72u, 255u};
      }
      case 'f': {
        return {236u, 214u, 128u, 255u};
      }
      default: {
        return {107u, 128u, 92u, 255u};
      }
    }
  }

  constexpr auto ground_texels = texels_of<
    ground_tileset_size,
    ground_tileset_size
  >(ground_rows, &ground_palette);

  /// \brief The number of tiles along each edge of the ground
  constexpr auto ground_tiles_across = std::uint32_t{16u};

  /// \brief The distance from the center of the ground to each of its edges
  constexpr auto ground_half_extent = 16.0f;

  constexpr auto sun_color = core::color{1.0f, 0.95f, 0.85f, 1.0f};
  constexpr auto sun_ambient_intensity = 0.3f;
  constexpr auto sun_diffuse_intensity = 0.9f;

  /// \brief The angle of the sun above the horizon
  constexpr auto sun_elevation = pi / 4.0f;

  /// \brief The rate that the sun circles the scene, in radians per second
  constexpr auto sun_turn_rate = pi / 12.0f;

  /// \brief Half of the height of the world that the camera shows
  constexpr auto view_half_height = 4.5f;

  /// \brief The rate that the cube turns, in radians per second
  constexpr auto cube_turn_rate = pi / 9.0f;

  /// \brief The rate that the sphere orbits the cube, in radians per second
  constexpr auto sphere_orbit_rate = pi / 4.0f;

  /// \brief The rate that the sphere spins, in radians per second
  constexpr auto sphere_spin_rate = pi / 2.0f;

  constexpr auto sphere_orbit_radius = 2.75f;

  /// \brief Where each sprite stands
  constexpr auto sprite_positions = std::array{
    core::vector3{3.0f, 0.0f, 3.25f},
    core::vector3{-3.75f, 0.0f, 1.5f},
  };

  auto report(const render::render_error& error) -> int
  {
    std::cerr << error.code().message();
    if (!error.details().empty()) {
      std::cerr << ": " << error.details().c_str();
    }
    std::cerr << '\n';
    return EXIT_FAILURE;
  }

  /// \brief Builds the ground, a square that faces up, from the tiles of
  ///        \p tileset
  ///
  /// The tiles are scattered over the ground in a fixed pattern, each with
  /// its region of the tileset baked into the coordinates of its corners.
  auto ground_mesh(const core::tile_grid& tileset) -> render::mesh
  {
    const auto h = ground_half_extent;
    const auto step = (2.0f * h) / static_cast<float>(ground_tiles_across);

    auto builder = render::polygon_3d_builder{};
    auto first = render::polygon_3d_builder::index_type{0u};
    for (auto z = std::uint32_t{0u}; z < ground_tiles_across; ++z) {
      for (auto x = std::uint32_t{0u}; x < ground_tiles_across; ++x) {
        const auto pattern = (x * 7u) + (z * 3u) + (x * z);
        const auto tile = pattern % tileset.tile_count();
        const auto region = render::texture_region::from_rectangle(
          tileset.region(tile)
        );

        const auto x0 = -h + (static_cast<float>(x) * step);
        const auto z0 = h - (static_cast<float>(z) * step);
        builder.add_position(core::point3{x0, 0.0f, z0});
        builder.add_position(core::point3{x0 + step, 0.0f, z0});
        builder.add_position(core::point3{x0 + step, 0.0f, z0 - step});
        builder.add_position(core::point3{x0, 0.0f, z0 - step});
        builder.add_uv(region.map(core::point2{0.0f, 0.0f}));
        builder.add_uv(region.map(core::point2{1.0f, 0.0f}));
        builder.add_uv(region.map(core::point2{1.0f, 1.0f}));
        builder.add_uv(region.map(core::point2{0.0f, 1.0f}));
        for (auto i = 0; i < 4; ++i) {
          builder.add_normal(core::vector3{0.0f, 1.0f, 0.0f});
        }
        builder.add_face(first, first + 1u, first + 2u, first + 3u);
        first += 4u;
      }
    }
    return builder.build();
  }

  /// \brief Builds the quad that sprites are drawn on, one unit wide and
  ///        tall, standing on the middle of its bottom edge
  auto sprite_mesh() -> render::mesh
  {
    auto builder = render::polygon_3d_builder{};
    builder.add_position(core::point3{-0.5f, 0.0f, 0.0f});
    builder.add_position(core::point3{0.5f, 0.0f, 0.0f});
    builder.add_position(core::point3{0.5f, 1.0f, 0.0f});
    builder.add_position(core::point3{-0.5f, 1.0f, 0.0f});
    builder.add_uv(core::point2{0.0f, 0.0f});
    builder.add_uv(core::point2{1.0f, 0.0f});
    builder.add_uv(core::point2{1.0f, 1.0f});
    builder.add_uv(core::point2{0.0f, 1.0f});
    builder.add_face(0u, 1u, 2u, 3u);
    return builder.build();
  }

  /// \brief Gets the direction that the sun's light travels in
  auto sun_direction(float seconds) -> core::vector3
  {
    const auto azimuth = seconds * sun_turn_rate;
    const auto horizontal = std::cos(sun_elevation);
    return core::vector3{
      -horizontal * std::cos(azimuth),
      -std::sin(sun_elevation),
      -horizontal * std::sin(azimuth),
    };
  }

  auto cube_instance(float seconds) -> instance
  {
    auto transform = core::transform{};
    transform.set_translation(0.0f, 0.75f, 0.0f);
    transform.set_orientation(
      core::radian{seconds * cube_turn_rate},
      core::vector3{0.0f, 1.0f, 0.0f}
    );
    transform.set_scale(0.75f);
    return instance{transform.to_matrix4()};
  }

  auto sphere_instance(float seconds) -> instance
  {
    const auto orbit = seconds * sphere_orbit_rate;

    auto transform = core::transform{};
    transform.set_translation(
      std::cos(orbit) * sphere_orbit_radius,
      0.45f,
      std::sin(orbit) * sphere_orbit_radius
    );
    transform.set_orientation(
      core::radian{seconds * sphere_spin_rate},
      core::vector3{0.0f, 1.0f, 0.0f}
    );
    transform.set_scale(0.45f);
    return instance{transform.to_matrix4()};
  }

  /// \brief Gets the transformation into the clip space of the shadow map of
  ///        a sun shining in \p direction, which covers everything seen
  ///        through \p view_projection
  auto sun_view_projection(
    const core::vector3& direction,
    const core::matrix4& view_projection
  ) -> core::matrix4
  {
    // The sun's view stays at the origin, rather than following the camera,
    // so that only the volume moves as the camera does and can be snapped
    auto sun = core::camera{};
    sun.look_at(direction);
    const auto sun_view = sun.to_matrix4();

    const auto corners = core::frustum::from_matrix(view_projection).corners();
    const auto fitted = core::view_volume::enclosing(sun_view, corners);
    const auto volume = core::view_volume::make(
      fitted.horizontal(),
      fitted.vertical(),
      core::view_volume::depth_bounds{
        fitted.depth().near - caster_reach,
        fitted.depth().far
      }
    ).snapped(shadow_map_size, shadow_map_size);

    return core::projection::orthographic(volume).to_matrix4() * sun_view;
  }

  /// \brief Places a sprite showing \p region of the sprite sheet, scaled to
  ///        the proportions of a frame
  auto sprite_at(
    const core::vector3& position,
    const core::rectangle& region
  ) -> sprite_instance
  {
    auto transform = core::transform{};
    transform.set_translation(position);
    transform.set_scale(core::vector3{1.0f, 2.0f, 1.0f});
    return sprite_instance{
      transform.to_matrix4(),
      render::texture_region::from_rectangle(region)
    };
  }

  /// \brief Draws the scene into \p window until it is closed
  ///
  /// The device lives only within this function, so that it and everything
  /// it created are destroyed while the window's context still exists.
  auto run(alloy::extra::sdl2_gl_window& window) -> int
  {
    auto device = render::gl::device::from_current_context();
    auto target = alloy::example::sdl_window_target{&window};
    const auto surface = device.create_surface(target);

    // Programs

    const auto lit_vertex_stage = render::shader_stage_spec{
      render::shader_stage::vertex,
      as_bytecode(alloy::example::lit_vertex),
      "main"
    };
    const auto textured_stages = std::array{
      lit_vertex_stage,
      render::shader_stage_spec{
        render::shader_stage::fragment,
        as_bytecode(alloy::example::lit_textured_fragment),
        "main"
      },
    };
    const auto color_stages = std::array{
      lit_vertex_stage,
      render::shader_stage_spec{
        render::shader_stage::fragment,
        as_bytecode(alloy::example::lit_color_fragment),
        "main"
      },
    };
    const auto sprite_stages = std::array{
      render::shader_stage_spec{
        render::shader_stage::vertex,
        as_bytecode(alloy::example::sprite_vertex),
        "main"
      },
      render::shader_stage_spec{
        render::shader_stage::fragment,
        as_bytecode(alloy::example::sprite_fragment),
        "main"
      },
    };

    const auto textured_program = device.create_program(
      render::program_spec{
        .name = "lit_textured",
        .stages = textured_stages,
        .vertex_inputs = lit_vertex_inputs,
        .resources = textured_resources,
        .instance_inputs = instance_inputs,
      }
    );
    if (!textured_program) {
      return report(textured_program.error());
    }
    const auto color_program = device.create_program(
      render::program_spec{
        .name = "lit_color",
        .stages = color_stages,
        .vertex_inputs = lit_vertex_inputs,
        .resources = color_resources,
        .instance_inputs = instance_inputs,
      }
    );
    if (!color_program) {
      return report(color_program.error());
    }
    const auto sprite_program = device.create_program(
      render::program_spec{
        .name = "sprite",
        .stages = sprite_stages,
        .vertex_inputs = sprite_vertex_inputs,
        .resources = sprite_resources,
        .instance_inputs = sprite_instance_inputs,
      }
    );
    if (!sprite_program) {
      return report(sprite_program.error());
    }

    const auto mesh_depth_stages = std::array{
      render::shader_stage_spec{
        render::shader_stage::vertex,
        as_bytecode(alloy::example::mesh_depth_vertex),
        "main"
      },
      render::shader_stage_spec{
        render::shader_stage::fragment,
        as_bytecode(alloy::example::mesh_depth_fragment),
        "main"
      },
    };
    const auto sprite_depth_stages = std::array{
      render::shader_stage_spec{
        render::shader_stage::vertex,
        as_bytecode(alloy::example::sprite_depth_vertex),
        "main"
      },
      render::shader_stage_spec{
        render::shader_stage::fragment,
        as_bytecode(alloy::example::sprite_depth_fragment),
        "main"
      },
    };

    const auto mesh_depth_program = device.create_program(
      render::program_spec{
        .name = "mesh_depth",
        .stages = mesh_depth_stages,
        .vertex_inputs = mesh_depth_vertex_inputs,
        .resources = {},
        .instance_inputs = instance_inputs,
      }
    );
    if (!mesh_depth_program) {
      return report(mesh_depth_program.error());
    }
    const auto sprite_depth_program = device.create_program(
      render::program_spec{
        .name = "sprite_depth",
        .stages = sprite_depth_stages,
        .vertex_inputs = sprite_vertex_inputs,
        .resources = sprite_depth_resources,
        .instance_inputs = sprite_instance_inputs,
      }
    );
    if (!sprite_depth_program) {
      return report(sprite_depth_program.error());
    }

    // Shadow map

    const auto shadow_spec = render::texture_spec::render_target(
      render::texture_format::depth32_float,
      shadow_map_size,
      shadow_map_size
    );
    if (!shadow_spec) {
      return report(shadow_spec.error());
    }
    const auto shadow_texture = device.create_texture(*shadow_spec);
    if (!shadow_texture) {
      return report(shadow_texture.error());
    }
    const auto shadow_surface = device.create_surface(
      render::surface_spec{
        .color = {},
        .depth = shadow_texture->get(),
      }
    );
    if (!shadow_surface) {
      return report(shadow_surface.error());
    }

    // Textures

    const auto face_spec = render::texture_spec::texture_2d(
      render::texture_format::rgba8_unorm,
      2u,
      3u,
      std::as_bytes(std::span{face_colors})
    );
    if (!face_spec) {
      return report(face_spec.error());
    }
    const auto face_texture = device.create_texture(*face_spec);
    if (!face_texture) {
      return report(face_texture.error());
    }

    const auto sprite_spec = render::texture_spec::texture_2d(
      render::texture_format::rgba8_unorm,
      sprite_sheet_width,
      sprite_frame.height,
      std::as_bytes(std::span{sprite_texels})
    );
    if (!sprite_spec) {
      return report(sprite_spec.error());
    }
    const auto sprite_texture = device.create_texture(*sprite_spec);
    if (!sprite_texture) {
      return report(sprite_texture.error());
    }

    const auto ground_spec = render::texture_spec::texture_2d(
      render::texture_format::rgba8_unorm,
      ground_tileset_size,
      ground_tileset_size,
      std::as_bytes(std::span{ground_texels})
    );
    if (!ground_spec) {
      return report(ground_spec.error());
    }
    const auto ground_texture = device.create_texture(*ground_spec);
    if (!ground_texture) {
      return report(ground_texture.error());
    }

    // Materials

    const auto cube_parameters = std::array{
      render::shader_parameter{
        "albedo",
        render::texture_binding{face_texture->get(), texel_sampler}
      },
      render::shader_parameter{"shininess", 32.0f},
      render::shader_parameter{"specular", 0.5f},
    };
    const auto cube_material = device.create_material(
      render::material_spec{
        textured_program->get(),
        cube_parameters,
        mesh_depth_program->get()
      }
    );
    if (!cube_material) {
      return report(cube_material.error());
    }

    const auto sphere_parameters = std::array{
      render::shader_parameter{
        "base_color",
        core::color{0.92f, 0.92f, 0.96f, 1.0f}
      },
      render::shader_parameter{"shininess", 64.0f},
      render::shader_parameter{"specular", 1.0f},
    };
    const auto sphere_material = device.create_material(
      render::material_spec{
        color_program->get(),
        sphere_parameters,
        mesh_depth_program->get()
      }
    );
    if (!sphere_material) {
      return report(sphere_material.error());
    }

    const auto ground_parameters = std::array{
      render::shader_parameter{
        "albedo",
        render::texture_binding{ground_texture->get(), texel_sampler}
      },
      render::shader_parameter{"shininess", 8.0f},
      render::shader_parameter{"specular", 0.0f},
    };
    // The ground has no depth program, since nothing is beneath it to shadow
    const auto ground_material = device.create_material(
      render::material_spec{textured_program->get(), ground_parameters}
    );
    if (!ground_material) {
      return report(ground_material.error());
    }

    const auto sprite_parameters = std::array{
      render::shader_parameter{
        "sprite",
        render::texture_binding{sprite_texture->get(), texel_sampler}
      },
      render::shader_parameter{"tint", core::color{1.0f, 1.0f, 1.0f, 1.0f}},
      render::shader_parameter{"alpha_cutoff", 0.5f},
    };
    const auto sprite_material = device.create_material(
      render::material_spec{
        sprite_program->get(),
        sprite_parameters,
        sprite_depth_program->get()
      }
    );
    if (!sprite_material) {
      return report(sprite_material.error());
    }

    // Models

    const auto cube_mesh = device.create_mesh(render::cube_builder{}.build());
    if (!cube_mesh) {
      return report(cube_mesh.error());
    }
    const auto sphere_mesh = device.create_mesh(
      render::sphere_builder{48u, 24u}.build()
    );
    if (!sphere_mesh) {
      return report(sphere_mesh.error());
    }
    const auto ground_tileset = core::tile_grid::make(
      ground_tile,
      ground_tileset_extent
    );
    const auto ground_quad = device.create_mesh(ground_mesh(ground_tileset));
    if (!ground_quad) {
      return report(ground_quad.error());
    }
    const auto sprite_quad = device.create_mesh(sprite_mesh());
    if (!sprite_quad) {
      return report(sprite_quad.error());
    }

    const auto cube_materials = std::array{cube_material->get()};
    const auto cube_model = device.create_model(
      render::model_spec{cube_mesh->get(), cube_materials}
    );
    if (!cube_model) {
      return report(cube_model.error());
    }
    const auto sphere_materials = std::array{sphere_material->get()};
    const auto sphere_model = device.create_model(
      render::model_spec{sphere_mesh->get(), sphere_materials}
    );
    if (!sphere_model) {
      return report(sphere_model.error());
    }
    const auto ground_materials = std::array{ground_material->get()};
    const auto ground_model = device.create_model(
      render::model_spec{ground_quad->get(), ground_materials}
    );
    if (!ground_model) {
      return report(ground_model.error());
    }
    const auto sprite_materials = std::array{sprite_material->get()};
    const auto sprite_model = device.create_model(
      render::model_spec{sprite_quad->get(), sprite_materials}
    );
    if (!sprite_model) {
      return report(sprite_model.error());
    }

    // Frame loop

    auto camera = core::camera{};
    camera.translate_world(0.0f, 7.0f, 9.0f);
    camera.look_at(0.0f, 0.5f, 0.0f);

    auto message_pump = alloy::platform::message_pump{};
    auto listener = window_listener{};
    auto& pump_source = alloy::extra::sdl2_pump_source::instance();
    pump_source.attach_window(&window);
    const auto source_connection = core::scoped_connection{
      message_pump.on_poll().connect(&pump_source)
    };
    const auto listener_connection = core::scoped_connection{
      message_pump.on_event().connect(&listener)
    };

    // Animation

    const auto sprite_sheet = core::sprite_atlas::from_grid(
      core::tile_grid::make(sprite_frame, {sprite_sheet_columns, 1u})
    );
    auto walk_frames = core::vector<core::animation_frame>{};
    for (auto cell = std::uint32_t{0u}; cell < sprite_frame_count; ++cell) {
      walk_frames.push_back(core::animation_frame{cell, sprite_frame_duration});
    }
    const auto walk = core::frame_animation::ping_pong(std::move(walk_frames));

    // The second sprite starts a stride behind the first, so that the two
    // do not walk in step
    auto walkers = std::array{
      core::frame_animator{&walk},
      core::frame_animator{&walk},
    };
    walkers[1].advance(sprite_frame_duration);
    const auto ground = std::array{instance{core::transform{}.to_matrix4()}};

    using clock = std::chrono::steady_clock;
    const auto start = clock::now();
    auto previous = start;
    auto batch = render::render_batch{};
    auto exit_code = EXIT_SUCCESS;

    while (::g_keep_running) {
      message_pump.pump();

      const auto now = clock::now();
      const auto seconds = std::chrono::duration<float>{now - start};
      const auto elapsed
        = std::chrono::duration_cast<std::chrono::microseconds>(now - previous);
      previous = now;
      for (auto& walker : walkers) {
        walker.advance(elapsed);
      }
      const auto extent = target.drawable_extent();
      if (extent.width == 0u || extent.height == 0u) {
        continue;
      }

      const auto aspect_ratio = static_cast<float>(extent.width)
        / static_cast<float>(extent.height);
      const auto view_half_width = view_half_height * aspect_ratio;
      const auto projection = core::projection::orthographic(
        core::view_volume::make(
          -view_half_width,
          view_half_width,
          -view_half_height,
          view_half_height,
          1.0f,
          24.0f
        )
      );
      const auto view = camera.to_matrix4();
      const auto view_projection = projection.to_matrix4() * view;

      const auto cube = std::array{cube_instance(seconds.count())};
      const auto sphere = std::array{sphere_instance(seconds.count())};
      batch.clear();
      batch.add(ground_model->get(), std::span{ground});
      batch.add(cube_model->get(), std::span{cube});
      batch.add(sphere_model->get(), std::span{sphere});
      const auto sprites = std::array{
        sprite_at(sprite_positions[0], sprite_sheet.region(walkers[0].cell())),
        sprite_at(sprite_positions[1], sprite_sheet.region(walkers[1].cell())),
      };
      batch.add(sprite_model->get(), std::span{sprites});

      const auto light_direction = sun_direction(seconds.count());
      const auto light_view_projection = sun_view_projection(
        light_direction,
        view_projection
      );

      // The same batch draws the shadow map, which leaves out the ground
      // since its material has no depth program
      const auto depth_globals = std::array{
        render::shader_parameter{
          "directional_shadow.view_projection",
          light_view_projection
        },
        render::shader_parameter{
          "directional_light.direction",
          light_direction
        },
      };
      const auto drew_shadows = device.render(
        shadow_surface->get(),
        render::render_pass{
          .batch = &batch,
          .globals = depth_globals,
          .clear_color = core::null,
          .clear_depth = 1.0f,
          .kind = render::pass_kind::depth,
        }
      );
      if (!drew_shadows) {
        exit_code = report(drew_shadows.error());
        break;
      }

      const auto globals = std::array{
        render::shader_parameter{"view.view_projection", view_projection},
        render::shader_parameter{"view.view", view},
        render::shader_parameter{"view.position", camera.translation()},
        render::shader_parameter{
          "directional_shadow.view_projection",
          light_view_projection
        },
        render::shader_parameter{
          "directional_light.direction",
          light_direction
        },
        render::shader_parameter{"directional_light.color", sun_color},
        render::shader_parameter{
          "directional_light.ambient_intensity",
          sun_ambient_intensity
        },
        render::shader_parameter{
          "directional_light.diffuse_intensity",
          sun_diffuse_intensity
        },
        render::shader_parameter{
          "shadow_map",
          render::texture_binding{shadow_texture->get(), shadow_sampler}
        },
      };

      const auto rendered = device.render(
        surface.get(),
        render::render_pass{
          .batch = &batch,
          .globals = globals,
          .clear_color = core::color{0.05f, 0.06f, 0.08f, 1.0f},
          .clear_depth = 1.0f,
        }
      );
      if (!rendered) {
        exit_code = report(rendered.error());
        break;
      }
      device.present(surface.get());
    }

    pump_source.detach_window(&window);
    return exit_code;
  }

} // namespace <anonymous>

// An exception escaping an example should simply terminate it.
// NOLINTNEXTLINE(bugprone-exception-escape)
auto main(int argc, char** argv) -> int
{
  alloy::core::compiler::unused(argc);
  alloy::core::compiler::unused(argv);

  ::SDL_Init(SDL_INIT_VIDEO);

  auto exit_code = EXIT_FAILURE;
  {
    auto window = alloy::extra::sdl2_gl_window::from_window_data(
      "Alloy OpenGL Example",
      alloy::platform::window::dimensions{1280, 720},
      alloy::extra::sdl_gl_version{4, 1}
    );
    window.set_swap_interval(
      alloy::extra::sdl2_gl_window::swap_interval::synchronized
    );

    ::glewExperimental = GL_TRUE;
    if (::glewInit() == GLEW_OK) {
      exit_code = run(window);
    } else {
      std::cerr << "failed to load OpenGL functions\n";
    }
  }

  ::SDL_Quit();
  return exit_code;
}
