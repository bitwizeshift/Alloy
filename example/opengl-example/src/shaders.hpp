// Copyright (c) Matthew Rodusek
// SPDX-License-Identifier: MIT
// See the LICENSE file at the root of this repository for the full text.

////////////////////////////////////////////////////////////////////////////////
/// \file shaders.hpp
///
/// \brief This header defines the GLSL source of the example's programs
////////////////////////////////////////////////////////////////////////////////

#ifndef SHADERS_HPP
#define SHADERS_HPP

#ifdef _MSC_VER
# pragma once
#endif

#include <algorithm>   // std::copy_n
#include <array>       // std::array
#include <cstddef>     // std::size_t
#include <string_view> // std::string_view

namespace alloy::example {

  /// \brief Joins string literals into one array of characters, without
  ///        their null terminators
  ///
  /// \param parts the string literals to join
  /// \return the joined characters
  template <std::size_t...Sizes>
  consteval auto concatenate(const char (&...parts)[Sizes])
    -> std::array<char, ((Sizes - 1u) + ...)>;

  /// \brief Views the characters of a stage
  ///
  /// \param source the characters
  /// \return the view of \p source
  template <std::size_t Size>
  constexpr auto as_source(const std::array<char, Size>& source)
    noexcept -> std::string_view;

} // namespace alloy::example

//==============================================================================
// definitions : non-member functions
//==============================================================================

template <std::size_t...Sizes>
consteval
auto alloy::example::concatenate(const char (&...parts)[Sizes])
  -> std::array<char, ((Sizes - 1u) + ...)>
{
  auto result = std::array<char, ((Sizes - 1u) + ...)>{};
  auto out = result.begin();
  const auto append = [&out](const char* part, std::size_t size) {
    out = std::copy_n(part, size - 1u, out);
  };
  (append(parts, Sizes), ...);
  return result;
}

template <std::size_t Size>
inline constexpr
auto alloy::example::as_source(const std::array<char, Size>& source)
  noexcept -> std::string_view
{
  return std::string_view{source.data(), source.size()};
}

namespace alloy::example {

  /// \brief The version directive that begins every stage
  inline constexpr char glsl_version[] = "#version 410 core\n";

  /// \brief The engine's camera, which every shaded program reads
  inline constexpr char view_block[] = R"glsl(
layout(std140) uniform view
{
  mat4 view_projection;
  mat4 view;
  vec3 position;
} u_view;
)glsl";

  /// \brief The engine's directional light, which is the sun
  inline constexpr char sun_block[] = R"glsl(
layout(std140) uniform directional_light
{
  vec3 direction;
  float ambient_intensity;
  vec4 color;
  float diffuse_intensity;
} u_sun;
)glsl";

  /// \brief The engine's transformation into the clip space of the sun's
  ///        shadow map
  inline constexpr char shadow_block[] = R"glsl(
layout(std140) uniform directional_shadow
{
  mat4 view_projection;
} u_shadow;
)glsl";

  /// \brief How much of the sun reaches a point, from the depths in the
  ///        sun's shadow map
  ///
  /// The point is pushed out along its normal before it is looked up, further
  /// on surfaces that face away from the sun, so that a surface does not
  /// shadow itself where the map's texels are coarser than its slope. The
  /// nine nearest comparisons are averaged to soften the shadow's edge.
  inline constexpr char shadowing[] = R"glsl(
uniform sampler2DShadow shadow_map;

float shadow_at(vec3 world_position, vec3 normal)
{
  float slope = 1.0 - clamp(dot(normal, -u_sun.direction), 0.0, 1.0);
  vec3 offset = normal * (0.02 + 0.06 * slope);
  vec4 clip = u_shadow.view_projection * vec4(world_position + offset, 1.0);
  vec3 coord = (clip.xyz / clip.w) * 0.5 + 0.5;
  if (coord.z > 1.0) {
    return 1.0;
  }

  vec2 texel = 1.0 / vec2(textureSize(shadow_map, 0));
  float lit = 0.0;
  for (int x = -1; x <= 1; ++x) {
    for (int y = -1; y <= 1; ++y) {
      vec2 at = coord.xy + vec2(x, y) * texel;
      lit += texture(shadow_map, vec3(at, coord.z - 0.001));
    }
  }
  return lit / 9.0;
}
)glsl";

  /// \brief The body of the vertex stage shared by the lit programs, which
  ///        places each instance with its model matrix
  inline constexpr char lit_vertex_body[] = R"glsl(
in vec3 position;
in vec2 uv;
in vec3 normal;
in mat4 model;

out vec3 v_world_position;
out vec3 v_normal;
out vec2 v_uv;

void main()
{
  vec4 world = model * vec4(position, 1.0);

  v_world_position = world.xyz;
  // Valid for rotations and uniform scales, which is all the example uses
  v_normal = mat3(model) * normal;
  v_uv = uv;
  gl_Position = u_view.view_projection * world;
}
)glsl";

  /// \brief The lighting shared by the lit fragment stages: Lambert diffuse
  ///        and Blinn-Phong specular from the sun, over an ambient term. The
  ///        specular term is weighted, so that rough surfaces such as the
  ///        ground do not mirror the sun.
  inline constexpr char lighting[] = R"glsl(
in vec3 v_world_position;
in vec3 v_normal;
in vec2 v_uv;

out vec4 frag_color;

vec3 shade(vec3 base, float shininess, float specular_weight)
{
  vec3 n = normalize(v_normal);
  vec3 l = -u_sun.direction;
  vec3 v = normalize(u_view.position - v_world_position);
  vec3 h = normalize(l + v);

  float diffuse = max(dot(n, l), 0.0);
  float specular = diffuse > 0.0
    ? specular_weight * pow(max(dot(n, h), 0.0), shininess)
    : 0.0;

  vec3 lit = u_sun.color.rgb * u_sun.diffuse_intensity
    * (diffuse * base + vec3(specular));
  return u_sun.ambient_intensity * base
    + lit * shadow_at(v_world_position, n);
}
)glsl";

  /// \brief The body of the cube's fragment stage, whose color comes from a
  ///        texture
  inline constexpr char lit_textured_body[] = R"glsl(
layout(std140) uniform material
{
  float shininess;
  float specular;
};

uniform sampler2D albedo;

void main()
{
  vec3 base = texture(albedo, v_uv).rgb;
  frag_color = vec4(shade(base, shininess, specular), 1.0);
}
)glsl";

  /// \brief The body of the fragment stage of the sphere and the ground,
  ///        which each have a single color
  inline constexpr char lit_color_body[] = R"glsl(
layout(std140) uniform material
{
  vec4 base_color;
  float shininess;
  float specular;
};

void main()
{
  frag_color = vec4(shade(base_color.rgb, shininess, specular), 1.0);
}
)glsl";

  /// \brief The body of the sprite's vertex stage, which stands the sprite
  ///        on its instance's position, facing the camera, at the size of
  ///        its instance's scale, showing its instance's region of the sheet
  inline constexpr char sprite_vertex_body[] = R"glsl(
in vec3 position;
in vec2 uv;
in mat4 model;
in vec4 region;

out vec2 v_uv;
flat out vec3 v_foot;

void main()
{
  // The camera's axes are the rows of the view matrix's rotation
  vec3 right = vec3(u_view.view[0][0], u_view.view[1][0], u_view.view[2][0]);
  vec3 up = vec3(u_view.view[0][1], u_view.view[1][1], u_view.view[2][1]);

  vec3 anchor = model[3].xyz;
  vec2 size = vec2(length(model[0].xyz), length(model[1].xyz));
  vec3 world = anchor
    + right * (position.x * size.x)
    + up * (position.y * size.y);

  v_uv = region.xy + uv * region.zw;
  v_foot = anchor;
  gl_Position = u_view.view_projection * vec4(world, 1.0);
}
)glsl";

  /// \brief The body of the sprite's fragment stage, which draws the opaque
  ///        texels of its texture lit evenly by the sun
  ///
  /// The whole sprite is shadowed by what shadows its foot. The quad that
  /// casts its shadow faces the sun rather than the camera, so looking up
  /// each of its texels would have the sprite shadow itself.
  inline constexpr char sprite_fragment_body[] = R"glsl(
layout(std140) uniform material
{
  vec4 tint;
  float alpha_cutoff;
};

uniform sampler2D sprite;

in vec2 v_uv;
flat in vec3 v_foot;

out vec4 frag_color;

void main()
{
  vec4 texel = texture(sprite, v_uv);
  if (texel.a < alpha_cutoff) {
    discard;
  }

  vec3 base = texel.rgb * tint.rgb;
  vec3 lit = u_sun.color.rgb * u_sun.diffuse_intensity * base;
  float shadow = shadow_at(v_foot, vec3(0.0, 1.0, 0.0));
  frag_color = vec4(u_sun.ambient_intensity * base + lit * shadow, 1.0);
}
)glsl";

  /// \brief The body of the vertex stage that draws the depths of the lit
  ///        models into the sun's shadow map
  inline constexpr char mesh_depth_vertex_body[] = R"glsl(
in vec3 position;
in mat4 model;

void main()
{
  gl_Position = u_shadow.view_projection * model * vec4(position, 1.0);
}
)glsl";

  /// \brief The body of the fragment stage of the lit models' depths, which
  ///        has nothing to do beyond the depth that is written for it
  inline constexpr char mesh_depth_fragment_body[] = R"glsl(
void main()
{
}
)glsl";

  /// \brief The body of the vertex stage that draws the depths of the
  ///        sprites into the sun's shadow map
  ///
  /// The sprite stays upright, but is turned about the vertical axis to face
  /// the sun rather than the camera, so that its shadow is its silhouette,
  /// and is longer the lower the sun is.
  inline constexpr char sprite_depth_vertex_body[] = R"glsl(
in vec3 position;
in vec2 uv;
in mat4 model;
in vec4 region;

out vec2 v_uv;

void main()
{
  vec3 anchor = model[3].xyz;
  vec2 size = vec2(length(model[0].xyz), length(model[1].xyz));

  vec3 up = vec3(0.0, 1.0, 0.0);
  vec3 forward = vec3(u_sun.direction.x, 0.0, u_sun.direction.z);
  // A sun that is directly overhead faces no way in particular
  vec3 right = (dot(forward, forward) > 1e-6)
    ? normalize(cross(forward, up))
    : vec3(1.0, 0.0, 0.0);
  vec3 world = anchor
    + right * (position.x * size.x)
    + up * (position.y * size.y);

  v_uv = region.xy + uv * region.zw;
  gl_Position = u_shadow.view_projection * vec4(world, 1.0);
}
)glsl";

  /// \brief The body of the fragment stage of the sprites' depths, which
  ///        discards the same transparent texels that drawing them does
  inline constexpr char sprite_depth_fragment_body[] = R"glsl(
layout(std140) uniform material
{
  float alpha_cutoff;
};

uniform sampler2D sprite;

in vec2 v_uv;

void main()
{
  if (texture(sprite, v_uv).a < alpha_cutoff) {
    discard;
  }
}
)glsl";

  /// \brief The characters of the lit programs' vertex stage
  inline constexpr auto lit_vertex_source = concatenate(
    glsl_version,
    view_block,
    lit_vertex_body
  );

  /// \brief The characters of the cube's fragment stage
  inline constexpr auto lit_textured_source = concatenate(
    glsl_version,
    view_block,
    sun_block,
    shadow_block,
    shadowing,
    lighting,
    lit_textured_body
  );

  /// \brief The characters of the fragment stage of the sphere and the ground
  inline constexpr auto lit_color_source = concatenate(
    glsl_version,
    view_block,
    sun_block,
    shadow_block,
    shadowing,
    lighting,
    lit_color_body
  );

  /// \brief The characters of the sprite's vertex stage
  inline constexpr auto sprite_vertex_source = concatenate(
    glsl_version,
    view_block,
    sprite_vertex_body
  );

  /// \brief The characters of the sprite's fragment stage
  inline constexpr auto sprite_fragment_source = concatenate(
    glsl_version,
    sun_block,
    shadow_block,
    shadowing,
    sprite_fragment_body
  );

  /// \brief The characters of the lit models' depth vertex stage
  inline constexpr auto mesh_depth_vertex_source = concatenate(
    glsl_version,
    shadow_block,
    mesh_depth_vertex_body
  );

  /// \brief The characters of the lit models' depth fragment stage
  inline constexpr auto mesh_depth_fragment_source = concatenate(
    glsl_version,
    mesh_depth_fragment_body
  );

  /// \brief The characters of the sprites' depth vertex stage
  inline constexpr auto sprite_depth_vertex_source = concatenate(
    glsl_version,
    sun_block,
    shadow_block,
    sprite_depth_vertex_body
  );

  /// \brief The characters of the sprites' depth fragment stage
  inline constexpr auto sprite_depth_fragment_source = concatenate(
    glsl_version,
    sprite_depth_fragment_body
  );

  /// \brief The vertex stage of the lit programs
  inline constexpr auto lit_vertex = as_source(lit_vertex_source);

  /// \brief The fragment stage of the cube
  inline constexpr auto lit_textured_fragment = as_source(lit_textured_source);

  /// \brief The fragment stage of the sphere and the ground
  inline constexpr auto lit_color_fragment = as_source(lit_color_source);

  /// \brief The vertex stage of the sprite
  inline constexpr auto sprite_vertex = as_source(sprite_vertex_source);

  /// \brief The fragment stage of the sprite
  inline constexpr auto sprite_fragment = as_source(sprite_fragment_source);

  /// \brief The vertex stage that draws the lit models' depths
  inline constexpr auto mesh_depth_vertex = as_source(
    mesh_depth_vertex_source
  );

  /// \brief The fragment stage that draws the lit models' depths
  inline constexpr auto mesh_depth_fragment = as_source(
    mesh_depth_fragment_source
  );

  /// \brief The vertex stage that draws the sprites' depths
  inline constexpr auto sprite_depth_vertex = as_source(
    sprite_depth_vertex_source
  );

  /// \brief The fragment stage that draws the sprites' depths
  inline constexpr auto sprite_depth_fragment = as_source(
    sprite_depth_fragment_source
  );

} // namespace alloy::example

#endif /* SHADERS_HPP */
