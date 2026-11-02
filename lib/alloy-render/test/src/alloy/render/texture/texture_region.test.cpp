// SPDX-License-Identifier: CC0-1.0
// Any copyright for this file is dedicated to the Public Domain.
// See https://creativecommons.org/publicdomain/zero/1.0/ for the full text.

#include <alloy/render/texture/texture_region.hpp>

#include <alloy/core/geometry/point/point2.hpp>
#include <alloy/core/geometry/rectangle.hpp>

#include <catch2/catch_test_macros.hpp>

namespace alloy::render::test {

//------------------------------------------------------------------------------
// Static Factories
//------------------------------------------------------------------------------

TEST_CASE("texture_region::from_rectangle( const core::rectangle& )",
          "[factory]")
{
  // Arrange
  const auto region = core::rectangle{
    core::point2{0.25f, 0.5f},
    core::point2{0.75f, 0.625f}
  };

  // Act
  const auto sut = texture_region::from_rectangle(region);

  // Assert
  SECTION("The offset is the region's bottom-left corner")
  {
    REQUIRE( sut.offset_u == 0.25f );
    REQUIRE( sut.offset_v == 0.5f );
  }
  SECTION("The scale is the region's size")
  {
    REQUIRE( sut.scale_u == 0.5f );
    REQUIRE( sut.scale_v == 0.125f );
  }
}

//------------------------------------------------------------------------------
// Observers
//------------------------------------------------------------------------------

TEST_CASE("texture_region::map( const core::point2& )", "[observer]")
{
  // Arrange
  const auto region = core::rectangle{
    core::point2{0.25f, 0.5f},
    core::point2{0.75f, 0.625f}
  };
  const auto sut = texture_region::from_rectangle(region);

  SECTION("The texture's bottom-left maps onto the region's bottom-left")
  {
    // Act
    const auto result = sut.map(core::point2{0.0f, 0.0f});

    // Assert
    REQUIRE( result == region.bottom_left_point() );
  }
  SECTION("The texture's top-right maps onto the region's top-right")
  {
    // Act
    const auto result = sut.map(core::point2{1.0f, 1.0f});

    // Assert
    REQUIRE( result == region.top_right_point() );
  }
}

} // namespace alloy::render::test
