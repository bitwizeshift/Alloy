// Copyright (c) Matthew Rodusek
// SPDX-License-Identifier: MIT
// See the LICENSE file at the root of this repository for the full text.

#include "alloy/render/gl/shader/program.hpp"

#include "binding_point.hpp"
#include "alloy/render/gl/shader/shader.hpp"

#include "alloy/core/string/string.hpp"
#include "alloy/core/string/string_view.hpp"
#include "alloy/core/utilities/optional.hpp"
#include "alloy/core/utilities/result.hpp"
#include "alloy/core/utilities/scope_guard.hpp"

#include "alloy/render/error.hpp"
#include "alloy/render/shader/global_resources.hpp"
#include "alloy/render/shader/program_layout.hpp"
#include "alloy/render/shader/program_spec.hpp"

#include <GL/glew.h>

#include <algorithm> // std::all_of
#include <array>     // std::array
#include <cstddef>   // std::size_t
#include <span>      // std::span
#include <utility>   // std::exchange, std::move
#include <variant>   // std::visit

namespace alloy::render::gl {
namespace {

auto link_failure(::GLuint program_id) -> render_error
{
  auto length = ::GLint{};
  ::glGetProgramiv(program_id, GL_INFO_LOG_LENGTH, &length);

  auto log = core::string{};
  log.resize(static_cast<std::size_t>(length), '\0');
  ::glGetProgramInfoLog(program_id, length, nullptr, log.data());

  return render_error::make(render_errc::program_link_failed, std::move(log));
}

/// \brief Assigns the binding of a single resource to a linked GLSL program
///
/// Resources that the linker optimized away have no location, and are
/// skipped.
struct binding_visitor
{
  ::GLuint program_id;
  const resource_layout* resource;

  auto operator()(const uniform_buffer_layout&) const noexcept -> void
  {
    const auto index = ::glGetUniformBlockIndex(
      program_id,
      resource->name.c_str()
    );
    if (index != GL_INVALID_INDEX) {
      ::glUniformBlockBinding(
        program_id,
        index,
        uniform_buffer_point(resource->binding)
      );
    }
  }

  auto operator()(const sampled_texture_resource&) const noexcept -> void
  {
    const auto location = ::glGetUniformLocation(
      program_id,
      resource->name.c_str()
    );
    if (location != -1) {
      ::glProgramUniform1i(
        program_id,
        location,
        static_cast<::GLint>(texture_unit(resource->binding))
      );
    }
  }
};

auto mismatched_global(core::string_view name) -> render_error
{
  auto details = core::string{"uniform buffer '"};
  details.append(name);
  details.append("' does not match the engine's global of the same name");
  return render_error::make(
    render_errc::invalid_uniform_layout,
    std::move(details)
  );
}

/// \brief Finds the active uniform that a member of the uniform block
///        \p block is linked as, whose name is qualified when the block
///        has an instance name
auto find_block_member(
  ::GLuint program_id,
  ::GLuint block,
  core::string_view block_name,
  core::string_view member_name
) -> core::optional<::GLuint>
{
  auto qualified = core::string{block_name};
  qualified.push_back('.');
  qualified.append(member_name);
  const auto bare = core::string{member_name};

  for (const auto* const name : std::array{qualified.c_str(), bare.c_str()}) {
    auto index = ::GLuint{GL_INVALID_INDEX};
    ::glGetUniformIndices(program_id, 1, &name, &index);
    if (index == GL_INVALID_INDEX) {
      continue;
    }
    auto owner = ::GLint{};
    ::glGetActiveUniformsiv(
      program_id,
      1,
      &index,
      GL_UNIFORM_BLOCK_INDEX,
      &owner
    );
    if (owner == static_cast<::GLint>(block)) {
      return index;
    }
  }
  return core::null;
}

/// \brief Assigns the binding of one of the engine's global resources to a
///        linked GLSL program that declares it, checking that its
///        declaration matches the engine's
///
/// Globals that the program does not declare, or that the linker optimized
/// away, are skipped.
struct global_binding_visitor
{
  ::GLuint program_id;
  const program_resource* resource;

  auto operator()(const uniform_buffer_resource& buffer)
    const -> core::result<void, render_error>
  {
    const auto name = core::string{resource->name};
    const auto block = ::glGetUniformBlockIndex(program_id, name.c_str());
    if (block == GL_INVALID_INDEX) {
      return {};
    }

    auto size = ::GLint{};
    ::glGetActiveUniformBlockiv(
      program_id,
      block,
      GL_UNIFORM_BLOCK_DATA_SIZE,
      &size
    );
    if (size != static_cast<::GLint>(buffer.byte_size)) {
      return core::fail(mismatched_global(resource->name));
    }
    for (const auto& member : buffer.members) {
      const auto index = find_block_member(
        program_id,
        block,
        resource->name,
        member.name
      );
      if (!index.has_value()) {
        continue;
      }
      auto offset = ::GLint{};
      ::glGetActiveUniformsiv(
        program_id,
        1,
        &*index,
        GL_UNIFORM_OFFSET,
        &offset
      );
      if (offset != static_cast<::GLint>(member.offset)) {
        return core::fail(mismatched_global(resource->name));
      }
    }

    ::glUniformBlockBinding(
      program_id,
      block,
      uniform_buffer_point(resource->binding)
    );
    return {};
  }

  auto operator()(const sampled_texture_resource&)
    const -> core::result<void, render_error>
  {
    const auto name = core::string{resource->name};
    const auto location = ::glGetUniformLocation(program_id, name.c_str());
    if (location != -1) {
      ::glProgramUniform1i(
        program_id,
        location,
        static_cast<::GLint>(texture_unit(resource->binding))
      );
    }
    return {};
  }
};

} // namespace <anonymous>
} // namespace alloy::render::gl

//==============================================================================
// class : program
//==============================================================================

//------------------------------------------------------------------------------
// Static Factories
//------------------------------------------------------------------------------

auto alloy::render::gl::program::link(
  std::span<const shader> shaders,
  const program_layout& layout
) -> core::result<program, render_error>
{
  const auto is_glsl = [](const shader& s) {
    return s.format() == shader_format::glsl;
  };
  const auto all_glsl = std::all_of(shaders.begin(), shaders.end(), is_glsl);
  const auto any_glsl = std::any_of(shaders.begin(), shaders.end(), is_glsl);
  if (any_glsl && !all_glsl) {
    return core::fail(
      render_error::make(
        render_errc::program_link_failed,
        "GLSL and SPIR-V shaders cannot be linked together"
      )
    );
  }

  const auto program_id = ::glCreateProgram();
  auto delete_program = core::scope_exit{[&]{
    ::glDeleteProgram(program_id);
  }};

  if (all_glsl) {
    for (const auto& input : layout.vertex_inputs()) {
      ::glBindAttribLocation(program_id, input.location, input.name.c_str());
    }
    for (const auto& input : layout.instance_inputs()) {
      ::glBindAttribLocation(program_id, input.location, input.name.c_str());
    }
  }

  for (const auto& s : shaders) {
    ::glAttachShader(program_id, s.id());
  }
  ::glLinkProgram(program_id);
  for (const auto& s : shaders) {
    ::glDetachShader(program_id, s.id());
  }

  auto status = ::GLint{};
  ::glGetProgramiv(program_id, GL_LINK_STATUS, &status);
  if (status != GL_TRUE) {
    return core::fail(link_failure(program_id));
  }

  if (all_glsl) {
    for (const auto& resource : layout.resources()) {
      std::visit(binding_visitor{program_id, &resource}, resource.kind);
    }
    for (const auto& resource : global_resources) {
      auto bound = std::visit(
        global_binding_visitor{program_id, &resource},
        resource.kind
      );
      if (!bound) {
        return core::fail(std::move(bound).error());
      }
    }
  }

  delete_program.release();
  return program{program_id};
}

//------------------------------------------------------------------------------
// Constructors / Destructor / Assignment
//------------------------------------------------------------------------------

alloy::render::gl::program::program(program&& other) noexcept
  : m_id{std::exchange(other.m_id, 0u)}
{

}

alloy::render::gl::program::~program()
{
  if (m_id != 0u) {
    ::glDeleteProgram(m_id);
  }
}

auto alloy::render::gl::program::operator=(program&& other)
  noexcept -> program&
{
  if (this != &other) {
    if (m_id != 0u) {
      ::glDeleteProgram(m_id);
    }
    m_id = std::exchange(other.m_id, 0u);
  }
  return (*this);
}

//------------------------------------------------------------------------------
// Observers
//------------------------------------------------------------------------------

auto alloy::render::gl::program::id() const noexcept -> ::GLuint
{
  return m_id;
}

//------------------------------------------------------------------------------
// Private Constructors
//------------------------------------------------------------------------------

alloy::render::gl::program::program(::GLuint id) noexcept
  : m_id{id}
{

}
