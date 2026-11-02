// Copyright (c) Matthew Rodusek
// SPDX-License-Identifier: MIT
// See the LICENSE file at the root of this repository for the full text.

#include "alloy/core/model/frame_animation.hpp"

#include "alloy/core/assert.hpp"
#include "alloy/core/containers/vector.hpp"
#include "alloy/core/utilities/not_null.hpp"

#include <chrono>  // std::chrono::microseconds
#include <cstddef> // std::size_t
#include <span>    // std::span
#include <utility> // std::move

//==============================================================================
// class : frame_animation
//==============================================================================

//------------------------------------------------------------------------------
// Static Factories
//------------------------------------------------------------------------------

auto alloy::core::frame_animation::once(vector<animation_frame> frames)
  -> frame_animation
{
  return make(std::move(frames), loop_mode::once);
}

auto alloy::core::frame_animation::loop(vector<animation_frame> frames)
  -> frame_animation
{
  return make(std::move(frames), loop_mode::loop);
}

auto alloy::core::frame_animation::ping_pong(vector<animation_frame> frames)
  -> frame_animation
{
  return make(std::move(frames), loop_mode::ping_pong);
}

//------------------------------------------------------------------------------
// Private Static Factories
//------------------------------------------------------------------------------

auto alloy::core::frame_animation::make(
  vector<animation_frame> frames,
  loop_mode mode
) -> frame_animation
{
  ALLOY_ALWAYS_ASSERT(!frames.empty());
  for (const auto& frame : frames) {
    ALLOY_ALWAYS_ASSERT(frame.duration > std::chrono::microseconds::zero());
  }
  return frame_animation{std::move(frames), mode};
}

//------------------------------------------------------------------------------
// Private Constructors
//------------------------------------------------------------------------------

alloy::core::frame_animation::frame_animation(
  vector<animation_frame> frames,
  loop_mode mode
) noexcept
  : m_frames{std::move(frames)},
    m_mode{mode}
{

}

//==============================================================================
// class : frame_animator
//==============================================================================

//------------------------------------------------------------------------------
// Constructors
//------------------------------------------------------------------------------

alloy::core::frame_animator::frame_animator(
  not_null<const frame_animation*> animation
) noexcept
  : m_animation{animation},
    m_frame{0u},
    m_elapsed{std::chrono::microseconds::zero()},
    m_is_reversed{false},
    m_is_finished{false}
{

}

//------------------------------------------------------------------------------
// Modifiers
//------------------------------------------------------------------------------

auto alloy::core::frame_animator::play(
  not_null<const frame_animation*> animation
) noexcept -> void
{
  (*this) = frame_animator{animation};
}

auto alloy::core::frame_animator::advance(std::chrono::microseconds elapsed)
  noexcept -> void
{
  const auto frames = m_animation->frames();

  m_elapsed += elapsed;
  while (!m_is_finished && m_elapsed >= frames[m_frame].duration) {
    m_elapsed -= frames[m_frame].duration;
    step();
  }
}

//------------------------------------------------------------------------------
// Private Modifiers
//------------------------------------------------------------------------------

auto alloy::core::frame_animator::step() noexcept -> void
{
  const auto last = m_animation->frames().size() - 1u;

  switch (m_animation->mode()) {
    case loop_mode::once: {
      if (m_frame == last) {
        m_is_finished = true;
        m_elapsed = std::chrono::microseconds::zero();
      } else {
        ++m_frame;
      }
      break;
    }
    case loop_mode::loop: {
      m_frame = (m_frame == last) ? 0u : m_frame + 1u;
      break;
    }
    case loop_mode::ping_pong: {
      if (last == 0u) {
        break;
      }
      // Each end turns the animation around, so that it is not shown twice
      if (m_is_reversed ? m_frame == 0u : m_frame == last) {
        m_is_reversed = !m_is_reversed;
      }
      m_frame = m_is_reversed ? m_frame - 1u : m_frame + 1u;
      break;
    }
  }
}
