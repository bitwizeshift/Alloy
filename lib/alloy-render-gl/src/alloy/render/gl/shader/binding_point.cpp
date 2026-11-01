// Copyright (c) Matthew Rodusek
// SPDX-License-Identifier: MIT
// See the LICENSE file at the root of this repository for the full text.

#include "binding_point.hpp"

#include "alloy/render/shader/global_resources.hpp"
#include "alloy/render/shader/program_spec.hpp"

#include <algorithm> // std::max
#include <cstdint>   // std::uint32_t
#include <variant>   // std::visit

namespace alloy::render::gl {
namespace {

////////////////////////////////////////////////////////////////////////////////
/// \brief The number of binding points of each kind that the engine's global
///        resources occupy
////////////////////////////////////////////////////////////////////////////////
struct global_extent
{
  std::uint32_t uniform_buffers;
  std::uint32_t textures;
};

////////////////////////////////////////////////////////////////////////////////
/// \brief Grows an extent to cover the binding of a single global resource
////////////////////////////////////////////////////////////////////////////////
struct extent_visitor
{
  global_extent* extent;
  std::uint32_t end;

  constexpr auto operator()(const uniform_buffer_resource&)
    const noexcept -> void
  {
    extent->uniform_buffers = std::max(extent->uniform_buffers, end);
  }

  constexpr auto operator()(const sampled_texture_resource&)
    const noexcept -> void
  {
    extent->textures = std::max(extent->textures, end);
  }
};

consteval auto make_global_extent() -> global_extent
{
  auto extent = global_extent{0u, 0u};
  for (const auto& resource : global_resources) {
    std::visit(
      extent_visitor{&extent, resource.binding.index + 1u},
      resource.kind
    );
  }
  return extent;
}

constexpr auto occupied_by_globals = make_global_extent();

} // namespace <anonymous>
} // namespace alloy::render::gl

auto alloy::render::gl::uniform_buffer_point(const shader_binding& binding)
  noexcept -> std::uint32_t
{
  if (binding.group == global_group) {
    return binding.index;
  }
  return occupied_by_globals.uniform_buffers + binding.index;
}

auto alloy::render::gl::texture_unit(const shader_binding& binding)
  noexcept -> std::uint32_t
{
  if (binding.group == global_group) {
    return binding.index;
  }
  return occupied_by_globals.textures + binding.index;
}
