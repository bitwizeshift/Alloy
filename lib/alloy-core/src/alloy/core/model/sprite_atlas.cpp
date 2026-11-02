// Copyright (c) Matthew Rodusek
// SPDX-License-Identifier: MIT
// See the LICENSE file at the root of this repository for the full text.

#include "alloy/core/model/sprite_atlas.hpp"

#include "alloy/core/assert.hpp"
#include "alloy/core/containers/vector.hpp"
#include "alloy/core/geometry/point/point2.hpp"
#include "alloy/core/geometry/rectangle.hpp"
#include "alloy/core/model/tile_grid.hpp"

#include <cstdint> // std::uint32_t
#include <span>    // std::span
#include <utility> // std::move

//==============================================================================
// class : sprite_atlas
//==============================================================================

//------------------------------------------------------------------------------
// Static Factories
//------------------------------------------------------------------------------

auto alloy::core::sprite_atlas::from_cells(
  const image_extent& image,
  std::span<const cell_bounds> cells
) -> sprite_atlas
{
  ALLOY_ALWAYS_ASSERT(image.width > 0u);
  ALLOY_ALWAYS_ASSERT(image.height > 0u);

  const auto normalize = [](std::uint32_t texels, std::uint32_t size) {
    return static_cast<float>(texels) / static_cast<float>(size);
  };

  auto regions = vector<rectangle>{};
  regions.reserve(cells.size());
  for (const auto& cell : cells) {
    ALLOY_ALWAYS_ASSERT(cell.x + cell.width <= image.width);
    ALLOY_ALWAYS_ASSERT(cell.y + cell.height <= image.height);

    // Cells are measured down from the top of the image, but 'v' rises from
    // its bottom
    const auto bottom = image.height - cell.y - cell.height;
    regions.emplace_back(
      point2{normalize(cell.x, image.width), normalize(bottom, image.height)},
      point2{
        normalize(cell.x + cell.width, image.width),
        normalize(bottom + cell.height, image.height)
      }
    );
  }
  return sprite_atlas{std::move(regions)};
}

auto alloy::core::sprite_atlas::from_grid(const tile_grid& grid)
  -> sprite_atlas
{
  auto regions = vector<rectangle>{};
  regions.reserve(grid.tile_count());
  for (auto tile = std::uint32_t{0u}; tile < grid.tile_count(); ++tile) {
    regions.push_back(grid.region(tile));
  }
  return sprite_atlas{std::move(regions)};
}
