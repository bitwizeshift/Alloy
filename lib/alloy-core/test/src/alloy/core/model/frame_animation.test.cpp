// SPDX-License-Identifier: CC0-1.0
// Any copyright for this file is dedicated to the Public Domain.
// See https://creativecommons.org/publicdomain/zero/1.0/ for the full text.

#include <alloy/core/model/frame_animation.hpp>

#include <alloy/core/containers/vector.hpp>

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <utility>

namespace alloy::core::test {
namespace {

  // Three frames that show the cells 10, 11 and 12 for 100ms each
  auto three_frames() -> vector<animation_frame>
  {
    auto frames = vector<animation_frame>{};
    frames.push_back(animation_frame{10u, std::chrono::milliseconds{100}});
    frames.push_back(animation_frame{11u, std::chrono::milliseconds{100}});
    frames.push_back(animation_frame{12u, std::chrono::milliseconds{100}});
    return frames;
  }

} // namespace

//------------------------------------------------------------------------------
// frame_animation : Static Factories
//------------------------------------------------------------------------------

TEST_CASE("frame_animation::once( vector<animation_frame> )", "[factory]")
{
  // Act
  const auto sut = frame_animation::once(three_frames());

  // Assert
  REQUIRE( sut.mode() == loop_mode::once );
}

TEST_CASE("frame_animation::loop( vector<animation_frame> )", "[factory]")
{
  // Act
  const auto sut = frame_animation::loop(three_frames());

  // Assert
  REQUIRE( sut.mode() == loop_mode::loop );
}

TEST_CASE("frame_animation::ping_pong( vector<animation_frame> )",
          "[factory]")
{
  // Act
  const auto sut = frame_animation::ping_pong(three_frames());

  // Assert
  REQUIRE( sut.mode() == loop_mode::ping_pong );
}

//------------------------------------------------------------------------------
// frame_animator : Constructors
//------------------------------------------------------------------------------

TEST_CASE("frame_animator::frame_animator( not_null<const frame_animation*> )",
          "[ctor]")
{
  // Arrange
  const auto animation = frame_animation::loop(three_frames());

  // Act
  const auto sut = frame_animator{&animation};

  // Assert
  REQUIRE( sut.cell() == 10u );
}

//------------------------------------------------------------------------------
// frame_animator : Modifiers
//------------------------------------------------------------------------------

TEST_CASE("frame_animator::advance( std::chrono::microseconds )", "[modifier]")
{
  SECTION("Less than a frame's duration stays on the frame")
  {
    // Arrange
    const auto animation = frame_animation::loop(three_frames());
    auto sut = frame_animator{&animation};

    // Act
    sut.advance(std::chrono::milliseconds{99});

    // Assert
    REQUIRE( sut.frame_index() == 0u );
  }
  SECTION("Leftover time counts toward the next frame")
  {
    // Arrange
    const auto animation = frame_animation::loop(three_frames());
    auto sut = frame_animator{&animation};
    sut.advance(std::chrono::milliseconds{150});

    // Act
    sut.advance(std::chrono::milliseconds{50});

    // Assert
    REQUIRE( sut.frame_index() == 2u );
  }
  SECTION("A long advance passes over every frame it spans")
  {
    // Arrange
    const auto animation = frame_animation::loop(three_frames());
    auto sut = frame_animator{&animation};

    // Act
    sut.advance(std::chrono::milliseconds{200});

    // Assert
    REQUIRE( sut.cell() == 12u );
  }
  SECTION("Loop starts over after the last frame")
  {
    // Arrange
    const auto animation = frame_animation::loop(three_frames());
    auto sut = frame_animator{&animation};

    // Act
    sut.advance(std::chrono::milliseconds{300});

    // Assert
    REQUIRE( sut.frame_index() == 0u );
  }
  SECTION("Once stays on the last frame")
  {
    // Arrange
    const auto animation = frame_animation::once(three_frames());
    auto sut = frame_animator{&animation};

    // Act
    sut.advance(std::chrono::milliseconds{1000});

    // Assert
    REQUIRE( sut.frame_index() == 2u );
  }
  SECTION("Once finishes after the last frame's duration")
  {
    // Arrange
    const auto animation = frame_animation::once(three_frames());
    auto sut = frame_animator{&animation};

    // Act
    sut.advance(std::chrono::milliseconds{300});

    // Assert
    REQUIRE( sut.is_finished() );
  }
  SECTION("Once does not finish during the last frame")
  {
    // Arrange
    const auto animation = frame_animation::once(three_frames());
    auto sut = frame_animator{&animation};

    // Act
    sut.advance(std::chrono::milliseconds{299});

    // Assert
    REQUIRE_FALSE( sut.is_finished() );
  }
  SECTION("Loop never finishes")
  {
    // Arrange
    const auto animation = frame_animation::loop(three_frames());
    auto sut = frame_animator{&animation};

    // Act
    sut.advance(std::chrono::milliseconds{1000});

    // Assert
    REQUIRE_FALSE( sut.is_finished() );
  }
  SECTION("Ping-pong turns back after the last frame")
  {
    // Arrange
    const auto animation = frame_animation::ping_pong(three_frames());
    auto sut = frame_animator{&animation};

    // Act
    sut.advance(std::chrono::milliseconds{300});

    // Assert
    REQUIRE( sut.frame_index() == 1u );
  }
  SECTION("Ping-pong turns forward after the first frame")
  {
    // Arrange
    const auto animation = frame_animation::ping_pong(three_frames());
    auto sut = frame_animator{&animation};

    // Act
    // 0, 1, 2, 1, 0, then 1
    sut.advance(std::chrono::milliseconds{500});

    // Assert
    REQUIRE( sut.frame_index() == 1u );
  }
}

TEST_CASE("frame_animator::play( not_null<const frame_animation*> )",
          "[modifier]")
{
  // Arrange
  const auto first = frame_animation::loop(three_frames());
  auto frames = three_frames();
  frames.front().cell = 20u;
  const auto second = frame_animation::loop(std::move(frames));

  SECTION("Shows the first frame of the new animation")
  {
    // Arrange
    auto sut = frame_animator{&first};
    sut.advance(std::chrono::milliseconds{150});

    // Act
    sut.play(&second);

    // Assert
    REQUIRE( sut.cell() == 20u );
  }
  SECTION("Discards the time spent in the old animation")
  {
    // Arrange
    auto sut = frame_animator{&first};
    sut.advance(std::chrono::milliseconds{150});
    sut.play(&second);

    // Act
    sut.advance(std::chrono::milliseconds{99});

    // Assert
    REQUIRE( sut.frame_index() == 0u );
  }
}

} // namespace alloy::core::test
