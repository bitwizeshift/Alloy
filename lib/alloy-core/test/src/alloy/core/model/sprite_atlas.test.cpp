// SPDX-License-Identifier: CC0-1.0
// Any copyright for this file is dedicated to the Public Domain.
// See https://creativecommons.org/publicdomain/zero/1.0/ for the full text.

#include <alloy/core/model/sprite_atlas.hpp>

#include <alloy/core/geometry/point/point2.hpp>
#include <alloy/core/geometry/rectangle.hpp>
#include <alloy/core/model/tile_grid.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>

namespace alloy::core::test {

//------------------------------------------------------------------------------
// Static Factories
//------------------------------------------------------------------------------

TEST_CASE("sprite_atlas::from_cells( const image_extent&, std::span<const cell_bounds> )",
          "[factory]")
{
  // Arrange
  const auto cells = std::array{
    sprite_atlas::cell_bounds{0u, 0u, 2u, 4u},
    sprite_atlas::cell_bounds{2u, 4u, 6u, 4u},
  };

  // Act
  const auto sut = sprite_atlas::from_cells({8u, 8u}, cells);

  // Assert
  SECTION("Every cell is in the atlas")
  {
    REQUIRE( sut.cell_count() == 2u );
  }
  SECTION("A cell at the top of the image is at the top of the texture")
  {
    REQUIRE( sut.region(0u) == rectangle{point2{0.0f, 0.5f}, point2{0.25f, 1.0f}} );
  }
  SECTION("A cell at the bottom of the image is at the bottom of the texture")
  {
    REQUIRE( sut.region(1u) == rectangle{point2{0.25f, 0.0f}, point2{1.0f, 0.5f}} );
  }
}

TEST_CASE("sprite_atlas::from_grid( const tile_grid& )", "[factory]")
{
  // Arrange
  const auto grid = tile_grid::make({4u, 4u}, {3u, 2u}, 1u, 2u);

  // Act
  const auto sut = sprite_atlas::from_grid(grid);

  // Assert
  SECTION("Every tile is a cell")
  {
    REQUIRE( sut.cell_count() == grid.tile_count() );
  }
  SECTION("Each cell is the tile of the same number")
  {
    REQUIRE( sut.region(4u) == grid.region(4u) );
  }
}

} // namespace alloy::core::test
