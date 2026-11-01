// Copyright (c) Matthew Rodusek
// SPDX-License-Identifier: MIT
// See the LICENSE file at the root of this repository for the full text.

////////////////////////////////////////////////////////////////////////////////
/// \file global_resources.hpp
///
/// \brief This header defines the resources that the engine binds for every
///        program, whose values each render call supplies
////////////////////////////////////////////////////////////////////////////////

#ifndef ALLOY_RENDER_SHADER_GLOBAL_RESOURCES_HPP
#define ALLOY_RENDER_SHADER_GLOBAL_RESOURCES_HPP

#ifdef _MSC_VER
# pragma once
#endif

#include "alloy/render/shader/program_spec.hpp"
#include "alloy/render/shader/shader_data_type.hpp"
#include "alloy/render/shader/shader_stage.hpp"

#include "alloy/core/utilities/optional.hpp"

#include <array> // std::array

namespace alloy::render {

  // Offsets follow the std140 rules

  /// \brief The members of the `view` block
  inline constexpr auto view_global_members = std::array{
    uniform_member{"view_projection", shader_data_type::float4x4, 0u},
    uniform_member{"position", shader_data_type::float3, 64u},
  };

  /// \brief The members of the `point_light` block
  inline constexpr auto point_light_global_members = std::array{
    uniform_member{"position", shader_data_type::float3, 0u},
    uniform_member{"ambient_intensity", shader_data_type::float1, 12u},
    uniform_member{"color", shader_data_type::float4, 16u},
    uniform_member{"attenuation", shader_data_type::float3, 32u},
    uniform_member{"diffuse_intensity", shader_data_type::float1, 44u},
  };

  /// \brief The camera that a render call draws through
  inline constexpr auto view_global = program_resource{
    .name = "view",
    .stages = shader_stages{shader_stage::vertex, shader_stage::fragment},
    .kind = uniform_buffer_resource{80u, view_global_members},
    .binding = shader_binding{global_group, 0u, core::null},
  };

  /// \brief The point light that a render call lights its scene with
  inline constexpr auto point_light_global = program_resource{
    .name = "point_light",
    .stages = shader_stages{shader_stage::vertex, shader_stage::fragment},
    .kind = uniform_buffer_resource{48u, point_light_global_members},
    .binding = shader_binding{global_group, 1u, core::null},
  };

  /// \brief Every resource that the engine binds for every program
  ///
  /// A program reads whichever of these its stages declare, from where they
  /// are bound, without declaring them in its spec. Parameters name members
  /// by their qualified name, as in `"view.position"`, or by their name alone
  /// when no other global block has a member of the same name.
  inline constexpr auto global_resources = std::array{
    view_global,
    point_light_global,
  };

} // namespace alloy::render

#endif /* ALLOY_RENDER_SHADER_GLOBAL_RESOURCES_HPP */
