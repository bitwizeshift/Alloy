// SPDX-License-Identifier: CC0-1.0
// Any copyright for this file is dedicated to the Public Domain.
// See https://creativecommons.org/publicdomain/zero/1.0/ for the full text.

#include <alloy/core/model/tile_grid.hpp>

#include <alloy/core/geometry/point/point2.hpp>
#include <alloy/core/geometry/rectangle.hpp>

#include <catch2/catch_test_macros.hpp>

namespace alloy::core::test {

//------------------------------------------------------------------------------
// Observers
//------------------------------------------------------------------------------

TEST_CASE("tile_grid::tile_count()", "[observer]")
{
  // Arrange
  const auto sut = tile_grid::make({4u, 4u}, {3u, 2u});

  // Act
  const auto result = sut.tile_count();

  // Assert
  REQUIRE( result == 6u );
}

TEST_CASE("tile_grid::region( std::uint32_t, std::uint32_t )", "[observer]")
{
  SECTION("Grid without margin or spacing")
  {
    // Arrange
    const auto sut = tile_grid::make({4u, 4u}, {2u, 2u});

    SECTION("Row 0 is the top of the image")
    {
      // Act
      const auto result = sut.region(0u, 0u);

      // Assert
      REQUIRE( result == rectangle{point2{0.0f, 0.5f}, point2{0.5f, 1.0f}} );
    }
    SECTION("The last row is the bottom of the image")
    {
      // Act
      const auto result = sut.region(1u, 1u);

      // Assert
      REQUIRE( result == rectangle{point2{0.5f, 0.0f}, point2{1.0f, 0.5f}} );
    }
  }
  SECTION("Grid with margin")
  {
    // Arrange
    // 2 + 4 + 2 = 8 texels wide and tall
    const auto sut = tile_grid::make({4u, 4u}, {1u, 1u}, 2u);

    // Act
    const auto result = sut.region(0u, 0u);

    // Assert
    REQUIRE( result == rectangle{point2{0.25f, 0.25f}, point2{0.75f, 0.75f}} );
  }
  SECTION("Grid with spacing")
  {
    // Arrange
    // 3 + 2 + 3 = 8 texels wide; 4 texels tall
    const auto sut = tile_grid::make({3u, 4u}, {2u, 1u}, 0u, 2u);

    // Act
    const auto result = sut.region(1u, 0u);

    // Assert
    REQUIRE( result == rectangle{point2{0.625f, 0.0f}, point2{1.0f, 1.0f}} );
  }
}

TEST_CASE("tile_grid::region( std::uint32_t )", "[observer]")
{
  // Arrange
  const auto sut = tile_grid::make({4u, 4u}, {3u, 2u}, 1u, 2u);

  // Act
  const auto result = sut.region(4u);

  // Assert
  REQUIRE( result == sut.region(1u, 1u) );
}

} // namespace alloy::core::test
