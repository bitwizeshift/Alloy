// Copyright (c) Matthew Rodusek
// SPDX-License-Identifier: MIT
// See the LICENSE file at the root of this repository for the full text.

////////////////////////////////////////////////////////////////////////////////
/// \file tile_grid.hpp
///
/// \brief This header defines a tile grid, which lays tiles out in uniform
///        cells of an image
////////////////////////////////////////////////////////////////////////////////

#ifndef ALLOY_CORE_MODEL_TILE_GRID_HPP
#define ALLOY_CORE_MODEL_TILE_GRID_HPP

#ifdef _MSC_VER
# pragma once
#endif

#include "alloy/core/api.hpp"
#include "alloy/core/assert.hpp"
#include "alloy/core/geometry/rectangle.hpp"

#include <cstdint> // std::uint32_t

namespace alloy::core {

  //===========================================================================
  // class : tile_grid
  //===========================================================================

  /////////////////////////////////////////////////////////////////////////////
  /// \brief The layout of tiles in uniform cells of an image
  ///
  /// Tiles are numbered left to right, then top to bottom, as the image is
  /// viewed, so tile `0` is in the top-left cell. A margin of texels
  /// surrounds the grid, and a spacing of texels separates neighbouring
  /// cells. The image that the grid lays out is exactly as large as the
  /// grid, margins included.
  ///
  /// The regions of the tiles are in texture coordinates normalized to the
  /// image, with `v` increasing from the bottom of the image. They do not
  /// depend on the image's resolution, so the same grid lays out every image
  /// that shares its layout.
  /////////////////////////////////////////////////////////////////////////////
  class ALLOY_CORE_API tile_grid
  {
    //-------------------------------------------------------------------------
    // Public Member Types
    //-------------------------------------------------------------------------
  public:

    ///////////////////////////////////////////////////////////////////////////
    /// \brief The size of each cell, in texels
    ///////////////////////////////////////////////////////////////////////////
    struct cell_extent
    {
      std::uint32_t width;
      std::uint32_t height;
    };

    ///////////////////////////////////////////////////////////////////////////
    /// \brief The number of cells across and down the grid
    ///////////////////////////////////////////////////////////////////////////
    struct grid_extent
    {
      std::uint32_t columns;
      std::uint32_t rows;
    };

    //-------------------------------------------------------------------------
    // Static Factories
    //-------------------------------------------------------------------------
  public:

    /// \brief Makes the grid of \p grid cells of size \p cell
    ///
    /// \pre every extent of \p cell and \p grid is greater than zero
    ///
    /// \param cell the size of each cell, in texels
    /// \param grid the number of cells across and down
    /// \param margin the texels between the grid and each edge of the image
    /// \param spacing the texels between neighbouring cells
    /// \return the grid
    static auto make(
      const cell_extent& cell,
      const grid_extent& grid,
      std::uint32_t margin = 0u,
      std::uint32_t spacing = 0u
    ) noexcept -> tile_grid;

    //-------------------------------------------------------------------------
    // Constructors / Assignment
    //-------------------------------------------------------------------------
  public:

    // Deleted default constructor
    tile_grid() = delete;

    /// \brief Copies the grid from \p other
    ///
    /// \param other the other grid to copy
    tile_grid(const tile_grid& other) noexcept = default;

    /// \brief Copies the grid from \p other
    ///
    /// \param other the other grid to copy
    /// \return reference to `(*this)`
    auto operator=(const tile_grid& other) noexcept -> tile_grid& = default;

    //-------------------------------------------------------------------------
    // Observers
    //-------------------------------------------------------------------------
  public:

    /// \brief Gets the number of tiles in this grid
    ///
    /// \return the number of tiles
    [[nodiscard]]
    auto tile_count() const noexcept -> std::uint32_t;

    /// \brief Gets the region of the image that \p tile occupies
    ///
    /// \pre `tile < tile_count()`
    ///
    /// \param tile the number of the tile
    /// \return the region, in normalized texture coordinates
    [[nodiscard]]
    auto region(std::uint32_t tile) const noexcept -> rectangle;

    /// \brief Gets the region of the image that the tile in \p column of
    ///        \p row occupies
    ///
    /// \pre \p column and \p row are less than the extents of the grid
    ///
    /// \param column the column of the tile, from the left
    /// \param row the row of the tile, from the top
    /// \return the region, in normalized texture coordinates
    [[nodiscard]]
    auto region(std::uint32_t column, std::uint32_t row)
      const noexcept -> rectangle;

    //-------------------------------------------------------------------------
    // Private Constructors
    //-------------------------------------------------------------------------
  private:

    tile_grid(
      const cell_extent& cell,
      const grid_extent& grid,
      std::uint32_t margin,
      std::uint32_t spacing
    ) noexcept;

    //-------------------------------------------------------------------------
    // Private Members
    //-------------------------------------------------------------------------
  private:

    cell_extent m_cell;
    grid_extent m_grid;
    std::uint32_t m_margin;
    std::uint32_t m_spacing;
  };

} // namespace alloy::core


//------------------------------------------------------------------------------
// Observers
//------------------------------------------------------------------------------

inline
auto alloy::core::tile_grid::tile_count() const noexcept -> std::uint32_t
{
  return m_grid.columns * m_grid.rows;
}

inline
auto alloy::core::tile_grid::region(std::uint32_t tile)
  const noexcept -> rectangle
{
  ALLOY_ASSERT(tile < tile_count());

  return region(tile % m_grid.columns, tile / m_grid.columns);
}

//------------------------------------------------------------------------------
// Private Constructors
//------------------------------------------------------------------------------

inline
alloy::core::tile_grid::tile_grid(
  const cell_extent& cell,
  const grid_extent& grid,
  std::uint32_t margin,
  std::uint32_t spacing
) noexcept
  : m_cell{cell},
    m_grid{grid},
    m_margin{margin},
    m_spacing{spacing}
{

}

#endif /* ALLOY_CORE_MODEL_TILE_GRID_HPP */
