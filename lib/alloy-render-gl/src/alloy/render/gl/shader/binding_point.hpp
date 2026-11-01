// Copyright (c) Matthew Rodusek
// SPDX-License-Identifier: MIT
// See the LICENSE file at the root of this repository for the full text.

////////////////////////////////////////////////////////////////////////////////
/// \file binding_point.hpp
///
/// \brief This header defines where the bindings of each group are placed in
///        OpenGL's single namespace of binding points per kind of resource
////////////////////////////////////////////////////////////////////////////////

#ifndef ALLOY_RENDER_GL_SHADER_BINDING_POINT_HPP
#define ALLOY_RENDER_GL_SHADER_BINDING_POINT_HPP

#ifdef _MSC_VER
# pragma once
#endif

#include "alloy/render/shader/program_spec.hpp"

#include <cstdint> // std::uint32_t

namespace alloy::render::gl {

  /// \brief Gets the uniform buffer binding point that \p binding is bound to
  ///
  /// The engine's global resources occupy the first binding points, and the
  /// bindings of the material group follow them.
  ///
  /// \param binding the binding of a uniform buffer
  /// \return the binding point
  auto uniform_buffer_point(const shader_binding& binding)
    noexcept -> std::uint32_t;

  /// \brief Gets the texture unit that \p binding is bound to
  ///
  /// The engine's global resources occupy the first texture units, and the
  /// bindings of the material group follow them.
  ///
  /// \param binding the binding of a sampled texture
  /// \return the texture unit
  auto texture_unit(const shader_binding& binding) noexcept -> std::uint32_t;

} // namespace alloy::render::gl

#endif /* ALLOY_RENDER_GL_SHADER_BINDING_POINT_HPP */
