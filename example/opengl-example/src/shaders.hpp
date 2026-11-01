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
  return u_sun.ambient_intensity * base + lit;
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
  ///        its instance's scale
  inline constexpr char sprite_vertex_body[] = R"glsl(
in vec3 position;
in vec2 uv;
in mat4 model;

out vec2 v_uv;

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

  v_uv = uv;
  gl_Position = u_view.view_projection * vec4(world, 1.0);
}
)glsl";

  /// \brief The body of the sprite's fragment stage, which draws the opaque
  ///        texels of its texture lit evenly by the sun
  inline constexpr char sprite_fragment_body[] = R"glsl(
layout(std140) uniform material
{
  vec4 tint;
  float alpha_cutoff;
};

uniform sampler2D sprite;

in vec2 v_uv;

out vec4 frag_color;

void main()
{
  vec4 texel = texture(sprite, v_uv);
  if (texel.a < alpha_cutoff) {
    discard;
  }

  vec3 base = texel.rgb * tint.rgb;
  vec3 lit = u_sun.color.rgb * u_sun.diffuse_intensity * base;
  frag_color = vec4(u_sun.ambient_intensity * base + lit, 1.0);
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
    lighting,
    lit_textured_body
  );

  /// \brief The characters of the fragment stage of the sphere and the ground
  inline constexpr auto lit_color_source = concatenate(
    glsl_version,
    view_block,
    sun_block,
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
    sprite_fragment_body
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

} // namespace alloy::example

#endif /* SHADERS_HPP */
