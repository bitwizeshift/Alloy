// Copyright (c) Matthew Rodusek
// SPDX-License-Identifier: MIT
// See the LICENSE file at the root of this repository for the full text.

////////////////////////////////////////////////////////////////////////////////
/// \file texture_region.hpp
///
/// \brief This header defines a texture region, which maps texture
///        coordinates onto a region of a texture
////////////////////////////////////////////////////////////////////////////////

#ifndef ALLOY_RENDER_TEXTURE_TEXTURE_REGION_HPP
#define ALLOY_RENDER_TEXTURE_TEXTURE_REGION_HPP

#ifdef _MSC_VER
# pragma once
#endif

#include "alloy/core/geometry/point/point2.hpp"
#include "alloy/core/geometry/rectangle.hpp"

namespace alloy::render {

  //////////////////////////////////////////////////////////////////////////////
  /// \brief The region of a texture that texture coordinates are mapped onto
  ///
  /// A region maps the coordinates `(u, v)` of the whole texture onto
  /// `(offset_u + u * scale_u, offset_v + v * scale_v)`, so that geometry
  /// whose coordinates cover the whole texture samples only the region
  /// instead, such as the cell of a spritesheet or the tile of a tileset.
  ///
  /// A region is laid out as a single `float4` value, in the order of its
  /// members, so that it can be given to a program as an instance input.
  //////////////////////////////////////////////////////////////////////////////
  struct texture_region
  {
    //--------------------------------------------------------------------------
    // Static Factories
    //--------------------------------------------------------------------------

    /// \brief Makes the region that maps the whole texture onto \p region
    ///
    /// \param region the region, in normalized texture coordinates
    /// \return the texture region
    static constexpr auto from_rectangle(const core::rectangle& region)
      noexcept -> texture_region;

    //--------------------------------------------------------------------------
    // Observers
    //--------------------------------------------------------------------------

    /// \brief Maps the texture coordinates \p uv onto this region
    ///
    /// Mapping the coordinates of geometry when it is built bakes the region
    /// into the geometry, which then needs no region as an input.
    ///
    /// \param uv the coordinates within the whole texture
    /// \return the coordinates within this region
    [[nodiscard]]
    constexpr auto map(const core::point2& uv) const noexcept -> core::point2;

    //--------------------------------------------------------------------------
    // Public Members
    //--------------------------------------------------------------------------

    /// The coordinate that the left edge of the texture maps onto
    float offset_u;

    /// The coordinate that the bottom edge of the texture maps onto
    float offset_v;

    /// The width of the region, relative to the width of the texture
    float scale_u;

    /// The height of the region, relative to the height of the texture
    float scale_v;
  };

} // namespace alloy::render

//==============================================================================
// definitions : struct : texture_region
//==============================================================================

//------------------------------------------------------------------------------
// Static Factories
//------------------------------------------------------------------------------

inline constexpr
auto alloy::render::texture_region::from_rectangle(
  const core::rectangle& region
) noexcept -> texture_region
{
  const auto& origin = region.bottom_left_point();
  const auto size = region.size();

  return texture_region{origin.x(), origin.y(), size.x(), size.y()};
}

//------------------------------------------------------------------------------
// Observers
//------------------------------------------------------------------------------

inline constexpr
auto alloy::render::texture_region::map(const core::point2& uv)
  const noexcept -> core::point2
{
  return core::point2{
    offset_u + (uv.x() * scale_u),
    offset_v + (uv.y() * scale_v)
  };
}

#endif /* ALLOY_RENDER_TEXTURE_TEXTURE_REGION_HPP */
