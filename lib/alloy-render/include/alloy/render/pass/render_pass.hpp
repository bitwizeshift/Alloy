// Copyright (c) Matthew Rodusek
// SPDX-License-Identifier: MIT
// See the LICENSE file at the root of this repository for the full text.

////////////////////////////////////////////////////////////////////////////////
/// \file render_pass.hpp
///
/// \brief This header defines a single act of drawing a batch into a surface
////////////////////////////////////////////////////////////////////////////////

#ifndef ALLOY_RENDER_PASS_RENDER_PASS_HPP
#define ALLOY_RENDER_PASS_RENDER_PASS_HPP

#ifdef _MSC_VER
# pragma once
#endif

#include "alloy/render/pass/render_batch.hpp"
#include "alloy/render/shader/shader_parameter.hpp"

#include "alloy/core/model/color.hpp"
#include "alloy/core/utilities/not_null.hpp"
#include "alloy/core/utilities/optional.hpp"

#include <cstdint> // std::uint8_t
#include <span>    // std::span

namespace alloy::render {

  //////////////////////////////////////////////////////////////////////////////
  /// \brief What a pass draws, which decides the program each material is
  ///        drawn with
  //////////////////////////////////////////////////////////////////////////////
  enum class pass_kind : std::uint8_t {
    /// Colors and depths are drawn, with the program of each material
    shaded,

    /// Only depths are drawn, with the depth program of each material.
    /// Materials without a depth program are not drawn.
    depth,
  };

  //////////////////////////////////////////////////////////////////////////////
  /// \brief Everything a device needs to draw a batch into a surface
  ///
  /// The pass only refers to its batch and global parameters, which must
  /// outlive the call that draws it.
  //////////////////////////////////////////////////////////////////////////////
  struct render_pass
  {
    /// The models to draw
    core::not_null<const render_batch*> batch;

    /// The values of the engine's `global_resources`, shared by everything
    /// in the batch. Uniform buffer members without a parameter are zeroed.
    std::span<const shader_parameter> globals;

    /// The color to clear the surface to before drawing, or null to keep
    /// what the surface already holds
    core::optional<core::color> clear_color;

    /// The depth to clear the surface to before drawing, or null to keep
    /// what the surface already holds
    core::optional<float> clear_depth;

    /// What the pass draws
    pass_kind kind = pass_kind::shaded;
  };

} // namespace alloy::render

#endif /* ALLOY_RENDER_PASS_RENDER_PASS_HPP */
