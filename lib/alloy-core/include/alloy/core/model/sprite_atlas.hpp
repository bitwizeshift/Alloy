// Copyright (c) Matthew Rodusek
// SPDX-License-Identifier: MIT
// See the LICENSE file at the root of this repository for the full text.

////////////////////////////////////////////////////////////////////////////////
/// \file sprite_atlas.hpp
///
/// \brief This header defines a sprite atlas, which lays out the cells of a
///        spritesheet
////////////////////////////////////////////////////////////////////////////////

#ifndef ALLOY_CORE_MODEL_SPRITE_ATLAS_HPP
#define ALLOY_CORE_MODEL_SPRITE_ATLAS_HPP

#ifdef _MSC_VER
# pragma once
#endif

#include "alloy/core/api.hpp"
#include "alloy/core/assert.hpp"
#include "alloy/core/containers/vector.hpp"
#include "alloy/core/geometry/rectangle.hpp"
#include "alloy/core/intrinsics.hpp"
#include "alloy/core/model/tile_grid.hpp"

#include <cstdint> // std::uint32_t
#include <span>    // std::span
#include <utility> // std::move

namespace alloy::core {

  //===========================================================================
  // class : sprite_atlas
  //===========================================================================

  /////////////////////////////////////////////////////////////////////////////
  /// \brief The layout of the cells of a spritesheet
  ///
  /// Each cell is a region of the image that a sprite can show, and cells may
  /// be of any size and at any position, as packed spritesheets lay them out.
  /// Cells are numbered in the order that they are given.
  ///
  /// The regions of the cells are in texture coordinates normalized to the
  /// image, with `v` increasing from the bottom of the image. They do not
  /// depend on the image's resolution, so the same atlas lays out every image
  /// that shares its layout.
  /////////////////////////////////////////////////////////////////////////////
  class ALLOY_CORE_API sprite_atlas
  {
    //-------------------------------------------------------------------------
    // Public Member Types
    //-------------------------------------------------------------------------
  public:

    ///////////////////////////////////////////////////////////////////////////
    /// \brief The texels of the image that a cell occupies, measured from
    ///        the top-left of the image as it is viewed
    ///////////////////////////////////////////////////////////////////////////
    struct cell_bounds
    {
      std::uint32_t x;
      std::uint32_t y;
      std::uint32_t width;
      std::uint32_t height;
    };

    ///////////////////////////////////////////////////////////////////////////
    /// \brief The size of the image that an atlas lays out, in texels
    ///////////////////////////////////////////////////////////////////////////
    struct image_extent
    {
      std::uint32_t width;
      std::uint32_t height;
    };

    //-------------------------------------------------------------------------
    // Static Factories
    //-------------------------------------------------------------------------
  public:

    /// \brief Makes the atlas of the \p cells of an image of size \p image
    ///
    /// \pre every extent of \p image is greater than zero
    /// \pre every cell of \p cells lies within \p image
    ///
    /// On precondition failure, this function asserts -- even in production
    ///
    /// \param image the size of the image
    /// \param cells the texels that each cell occupies
    /// \return the atlas
    static auto from_cells(
      const image_extent& image,
      std::span<const cell_bounds> cells
    ) -> sprite_atlas;

    /// \brief Makes the atlas whose cells are the tiles of \p grid, in the
    ///        order that the grid numbers them
    ///
    /// \param grid the grid
    /// \return the atlas
    static auto from_grid(const tile_grid& grid) -> sprite_atlas;

    //-------------------------------------------------------------------------
    // Constructors / Assignment
    //-------------------------------------------------------------------------
  public:

    // Deleted default constructor
    sprite_atlas() = delete;

    /// \brief Moves the atlas from \p other
    ///
    /// \param other the other atlas to move
    sprite_atlas(sprite_atlas&& other) noexcept = default;

    // Deleted copy constructor
    sprite_atlas(const sprite_atlas&) = delete;

    /// \brief Moves the atlas from \p other
    ///
    /// \param other the other atlas to move
    /// \return reference to `(*this)`
    auto operator=(sprite_atlas&& other) noexcept -> sprite_atlas& = default;

    // Deleted copy assignment
    auto operator=(const sprite_atlas&) -> sprite_atlas& = delete;

    //-------------------------------------------------------------------------
    // Observers
    //-------------------------------------------------------------------------
  public:

    /// \brief Gets the number of cells in this atlas
    ///
    /// \return the number of cells
    [[nodiscard]]
    auto cell_count() const noexcept -> std::uint32_t;

    /// \brief Gets the region of the image that \p cell occupies
    ///
    /// \pre `cell < cell_count()`
    ///
    /// \param cell the number of the cell
    /// \return the region, in normalized texture coordinates
    [[nodiscard]]
    auto region(std::uint32_t cell) const noexcept -> rectangle;

    //-------------------------------------------------------------------------
    // Private Constructors
    //-------------------------------------------------------------------------
  private:

    explicit sprite_atlas(vector<rectangle> regions) noexcept;

    //-------------------------------------------------------------------------
    // Private Members
    //-------------------------------------------------------------------------
  private:

    vector<rectangle> m_regions;
  };

} // namespace alloy::core


//------------------------------------------------------------------------------
// Observers
//------------------------------------------------------------------------------

ALLOY_FORCE_INLINE
auto alloy::core::sprite_atlas::cell_count() const noexcept -> std::uint32_t
{
  return static_cast<std::uint32_t>(m_regions.size());
}

inline
auto alloy::core::sprite_atlas::region(std::uint32_t cell)
  const noexcept -> rectangle
{
  ALLOY_ASSERT(cell < cell_count());

  return m_regions[cell];
}

//------------------------------------------------------------------------------
// Private Constructors
//------------------------------------------------------------------------------

ALLOY_FORCE_INLINE
alloy::core::sprite_atlas::sprite_atlas(vector<rectangle> regions) noexcept
  : m_regions{std::move(regions)}
{

}

#endif /* ALLOY_CORE_MODEL_SPRITE_ATLAS_HPP */
