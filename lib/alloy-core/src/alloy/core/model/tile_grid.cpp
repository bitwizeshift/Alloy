// Copyright (c) Matthew Rodusek
// SPDX-License-Identifier: MIT
// See the LICENSE file at the root of this repository for the full text.

#include "alloy/core/model/tile_grid.hpp"

#include "alloy/core/assert.hpp"
#include "alloy/core/geometry/point/point2.hpp"
#include "alloy/core/geometry/rectangle.hpp"

#include <cstdint> // std::uint32_t

//==============================================================================
// class : tile_grid
//==============================================================================

//------------------------------------------------------------------------------
// Static Factories
//------------------------------------------------------------------------------

auto alloy::core::tile_grid::make(
  const cell_extent& cell,
  const grid_extent& grid,
  std::uint32_t margin,
  std::uint32_t spacing
) noexcept -> tile_grid
{
  ALLOY_ALWAYS_ASSERT(cell.width > 0u);
  ALLOY_ALWAYS_ASSERT(cell.height > 0u);
  ALLOY_ALWAYS_ASSERT(grid.columns > 0u);
  ALLOY_ALWAYS_ASSERT(grid.rows > 0u);

  return tile_grid{cell, grid, margin, spacing};
}

//------------------------------------------------------------------------------
// Observers
//------------------------------------------------------------------------------

auto alloy::core::tile_grid::region(std::uint32_t column, std::uint32_t row)
  const noexcept -> rectangle
{
  ALLOY_ASSERT(column < m_grid.columns);
  ALLOY_ASSERT(row < m_grid.rows);

  const auto extent = [this](std::uint32_t cells, std::uint32_t size) {
    return (2u * m_margin) + (cells * size) + ((cells - 1u) * m_spacing);
  };
  const auto width = extent(m_grid.columns, m_cell.width);
  const auto height = extent(m_grid.rows, m_cell.height);

  const auto left = m_margin + (column * (m_cell.width + m_spacing));
  // Rows are counted from the top of the image, but 'v' rises from its
  // bottom, so the bottom of a row is measured up from the image's bottom
  const auto top = m_margin + (row * (m_cell.height + m_spacing));
  const auto bottom = height - top - m_cell.height;

  const auto normalize = [](std::uint32_t texels, std::uint32_t size) {
    return static_cast<float>(texels) / static_cast<float>(size);
  };
  return rectangle{
    point2{normalize(left, width), normalize(bottom, height)},
    point2{
      normalize(left + m_cell.width, width),
      normalize(bottom + m_cell.height, height)
    }
  };
}

