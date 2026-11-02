// Copyright (c) Matthew Rodusek
// SPDX-License-Identifier: MIT
// See the LICENSE file at the root of this repository for the full text.

////////////////////////////////////////////////////////////////////////////////
/// \file frame_animation.hpp
///
/// \brief This header defines frame animations, which show a sequence of
///        cells over time, and the animator that plays them
////////////////////////////////////////////////////////////////////////////////

#ifndef ALLOY_CORE_MODEL_FRAME_ANIMATION_HPP
#define ALLOY_CORE_MODEL_FRAME_ANIMATION_HPP

#ifdef _MSC_VER
# pragma once
#endif

#include "alloy/core/api.hpp"
#include "alloy/core/containers/vector.hpp"
#include "alloy/core/intrinsics.hpp"
#include "alloy/core/utilities/not_null.hpp"

#include <chrono>  // std::chrono::microseconds
#include <cstddef> // std::size_t
#include <cstdint> // std::uint8_t, std::uint32_t
#include <span>    // std::span

namespace alloy::core {

  //===========================================================================
  // enum : loop_mode
  //===========================================================================

  /////////////////////////////////////////////////////////////////////////////
  /// \brief How an animation continues once it shows its last frame
  /////////////////////////////////////////////////////////////////////////////
  enum class loop_mode : std::uint8_t {
    /// The animation stops on its last frame
    once,

    /// The animation starts over from its first frame
    loop,

    /// The animation plays back to its first frame, then forward again,
    /// without showing either end frame twice in a row
    ping_pong,
  };

  //===========================================================================
  // struct : animation_frame
  //===========================================================================

  /////////////////////////////////////////////////////////////////////////////
  /// \brief A cell that an animation shows, and for how long
  /////////////////////////////////////////////////////////////////////////////
  struct animation_frame
  {
    /// The number of the cell that the frame shows, in whichever layout the
    /// animation's cells are drawn from
    std::uint32_t cell;

    /// How long the frame is shown
    std::chrono::microseconds duration;
  };

  //===========================================================================
  // class : frame_animation
  //===========================================================================

  /////////////////////////////////////////////////////////////////////////////
  /// \brief A sequence of frames, and how the sequence continues once it
  ///        ends
  ///
  /// An animation is shared by every animator that plays it, and holds no
  /// playback state of its own.
  /////////////////////////////////////////////////////////////////////////////
  class ALLOY_CORE_API frame_animation
  {
    //-------------------------------------------------------------------------
    // Static Factories
    //-------------------------------------------------------------------------
  public:

    /// \brief Makes the animation that plays \p frames once
    ///
    /// \pre \p frames is not empty
    /// \pre every frame of \p frames lasts longer than zero
    ///
    /// On precondition failure, this function asserts -- even in production
    ///
    /// \param frames the frames, in the order they are shown
    /// \return the animation
    static auto once(vector<animation_frame> frames) -> frame_animation;

    /// \brief Makes the animation that plays \p frames over and over
    ///
    /// \pre \p frames is not empty
    /// \pre every frame of \p frames lasts longer than zero
    ///
    /// On precondition failure, this function asserts -- even in production
    ///
    /// \param frames the frames, in the order they are shown
    /// \return the animation
    static auto loop(vector<animation_frame> frames) -> frame_animation;

    /// \brief Makes the animation that plays \p frames forward, then
    ///        backward, over and over
    ///
    /// \pre \p frames is not empty
    /// \pre every frame of \p frames lasts longer than zero
    ///
    /// On precondition failure, this function asserts -- even in production
    ///
    /// \param frames the frames, in the order they are first shown
    /// \return the animation
    static auto ping_pong(vector<animation_frame> frames) -> frame_animation;

    //-------------------------------------------------------------------------
    // Constructors / Assignment
    //-------------------------------------------------------------------------
  public:

    // Deleted default constructor
    frame_animation() = delete;

    /// \brief Moves the animation from \p other
    ///
    /// \param other the other animation to move
    frame_animation(frame_animation&& other) noexcept = default;

    // Deleted copy constructor
    frame_animation(const frame_animation&) = delete;

    /// \brief Moves the animation from \p other
    ///
    /// \param other the other animation to move
    /// \return reference to `(*this)`
    auto operator=(frame_animation&& other)
      noexcept -> frame_animation& = default;

    // Deleted copy assignment
    auto operator=(const frame_animation&) -> frame_animation& = delete;

    //-------------------------------------------------------------------------
    // Observers
    //-------------------------------------------------------------------------
  public:

    /// \brief Gets the frames of this animation, in the order they are first
    ///        shown
    ///
    /// \return the frames
    [[nodiscard]]
    auto frames() const noexcept -> std::span<const animation_frame>;

    /// \brief Gets how this animation continues once it ends
    ///
    /// \return the loop mode
    [[nodiscard]]
    auto mode() const noexcept -> loop_mode;

    //-------------------------------------------------------------------------
    // Private Static Factories
    //-------------------------------------------------------------------------
  private:

    static auto make(vector<animation_frame> frames, loop_mode mode)
      -> frame_animation;

    //-------------------------------------------------------------------------
    // Private Constructors
    //-------------------------------------------------------------------------
  private:

    frame_animation(vector<animation_frame> frames, loop_mode mode) noexcept;

    //-------------------------------------------------------------------------
    // Private Members
    //-------------------------------------------------------------------------
  private:

    vector<animation_frame> m_frames;
    loop_mode m_mode;
  };

  //===========================================================================
  // class : frame_animator
  //===========================================================================

  /////////////////////////////////////////////////////////////////////////////
  /// \brief Plays a frame animation, keeping track of which frame it shows
  ///
  /// Time that is left over once a frame ends counts toward the frames that
  /// follow it, so an animation plays at the same speed however often it is
  /// advanced, and a long advance passes over every frame that it spans.
  ///
  /// The animator views the animation that it plays, which must outlive it.
  /////////////////////////////////////////////////////////////////////////////
  class ALLOY_CORE_API frame_animator
  {
    //-------------------------------------------------------------------------
    // Constructors / Assignment
    //-------------------------------------------------------------------------
  public:

    /// \brief Constructs an animator that shows the first frame of
    ///        \p animation
    ///
    /// \param animation the animation to play
    explicit frame_animator(
      not_null<const frame_animation*> animation
    ) noexcept;

    /// \brief Copies the animator from \p other
    ///
    /// \param other the other animator to copy
    frame_animator(const frame_animator& other) noexcept = default;

    /// \brief Copies the animator from \p other
    ///
    /// \param other the other animator to copy
    /// \return reference to `(*this)`
    auto operator=(const frame_animator& other)
      noexcept -> frame_animator& = default;

    //-------------------------------------------------------------------------
    // Modifiers
    //-------------------------------------------------------------------------
  public:

    /// \brief Plays \p animation from its first frame
    ///
    /// \param animation the animation to play
    auto play(not_null<const frame_animation*> animation) noexcept -> void;

    /// \brief Advances the animation by \p elapsed
    ///
    /// \param elapsed the time that has passed
    auto advance(std::chrono::microseconds elapsed) noexcept -> void;

    //-------------------------------------------------------------------------
    // Observers
    //-------------------------------------------------------------------------
  public:

    /// \brief Gets the cell of the frame that is shown
    ///
    /// \return the number of the cell
    [[nodiscard]]
    auto cell() const noexcept -> std::uint32_t;

    /// \brief Gets the position of the frame that is shown, among the
    ///        animation's frames
    ///
    /// \return the index of the frame
    [[nodiscard]]
    auto frame_index() const noexcept -> std::size_t;

    /// \brief Checks whether the animation has ended
    ///
    /// Only an animation that plays once ends, once its last frame has been
    /// shown for its whole duration.
    ///
    /// \return `true` if the animation has ended
    [[nodiscard]]
    auto is_finished() const noexcept -> bool;

    //-------------------------------------------------------------------------
    // Private Modifiers
    //-------------------------------------------------------------------------
  private:

    /// \brief Moves to the frame that follows the one shown
    auto step() noexcept -> void;

    //-------------------------------------------------------------------------
    // Private Members
    //-------------------------------------------------------------------------
  private:

    not_null<const frame_animation*> m_animation;
    std::size_t m_frame;
    std::chrono::microseconds m_elapsed;
    bool m_is_reversed;
    bool m_is_finished;
  };

} // namespace alloy::core

//==============================================================================
// definition : class : frame_animation
//==============================================================================

//------------------------------------------------------------------------------
// Observers
//------------------------------------------------------------------------------

ALLOY_FORCE_INLINE
auto alloy::core::frame_animation::frames()
  const noexcept -> std::span<const animation_frame>
{
  return m_frames;
}

ALLOY_FORCE_INLINE
auto alloy::core::frame_animation::mode() const noexcept -> loop_mode
{
  return m_mode;
}

//==============================================================================
// definition : class : frame_animator
//==============================================================================

//------------------------------------------------------------------------------
// Observers
//------------------------------------------------------------------------------

inline
auto alloy::core::frame_animator::cell() const noexcept -> std::uint32_t
{
  return m_animation->frames()[m_frame].cell;
}

ALLOY_FORCE_INLINE
auto alloy::core::frame_animator::frame_index() const noexcept -> std::size_t
{
  return m_frame;
}

ALLOY_FORCE_INLINE
auto alloy::core::frame_animator::is_finished() const noexcept -> bool
{
  return m_is_finished;
}

#endif /* ALLOY_CORE_MODEL_FRAME_ANIMATION_HPP */
