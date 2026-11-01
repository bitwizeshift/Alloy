// Copyright (c) Matthew Rodusek
// SPDX-License-Identifier: MIT
// See the LICENSE file at the root of this repository for the full text.

////////////////////////////////////////////////////////////////////////////////
/// \file device.hpp
///
/// \brief This header defines the OpenGL implementation of a render device
////////////////////////////////////////////////////////////////////////////////

#ifndef ALLOY_RENDER_GL_DEVICE_HPP
#define ALLOY_RENDER_GL_DEVICE_HPP

#ifdef _MSC_VER
# pragma once
#endif

#include "alloy/render/gl/capabilities.hpp"
#include "alloy/render/gl/mesh/mesh.hpp"
#include "alloy/render/gl/shader/program.hpp"
#include "alloy/render/gl/surface/framebuffer.hpp"
#include "alloy/render/gl/surface/presentation_target.hpp"
#include "alloy/render/gl/texture/sampler_cache.hpp"
#include "alloy/render/gl/texture/texture.hpp"

#include "alloy/core/containers/vector.hpp"
#include "alloy/core/utilities/not_null.hpp"
#include "alloy/core/utilities/optional.hpp"
#include "alloy/core/utilities/result.hpp"

#include "alloy/render/device.hpp"
#include "alloy/render/error.hpp"
#include "alloy/render/material/material_spec.hpp"
#include "alloy/render/mesh/mesh.hpp"
#include "alloy/render/model/model_spec.hpp"
#include "alloy/render/pass/render_batch.hpp"
#include "alloy/render/pass/render_pass.hpp"
#include "alloy/render/resource/handle_pool.hpp"
#include "alloy/render/shader/program_layout.hpp"
#include "alloy/render/shader/program_spec.hpp"
#include "alloy/render/shader/resolved_parameters.hpp"
#include "alloy/render/shader/shader_data_type.hpp"
#include "alloy/render/shader/shader_parameter.hpp"
#include "alloy/render/surface/surface_spec.hpp"
#include "alloy/render/texture/texture_spec.hpp"

#include <GL/glew.h>

#include <cstddef> // std::byte
#include <cstdint> // std::uint32_t
#include <span>    // std::span
#include <variant> // std::variant

namespace alloy::render::gl {

  //////////////////////////////////////////////////////////////////////////////
  /// \brief A render device that creates its resources in an OpenGL context
  ///
  /// The context that was current when the device was made must be current
  /// whenever the device, or any resource it created, is used or destroyed.
  ///
  /// OpenGL has a single namespace of binding points per kind of resource, so
  /// the engine's global resources occupy the first binding points of each
  /// kind, and the bindings of the material group follow them. SPIR-V
  /// bytecode must be compiled against those binding points.
  //////////////////////////////////////////////////////////////////////////////
  class device final : public render::device
  {
    //--------------------------------------------------------------------------
    // Static Factories
    //--------------------------------------------------------------------------
  public:

    /// \brief Makes a device that creates resources in the current context
    ///
    /// \pre an OpenGL 4.1 context is current, and GLEW has been initialized
    /// \return the device
    static auto from_current_context() -> device;

    //--------------------------------------------------------------------------
    // Constructors / Destructor
    //--------------------------------------------------------------------------
  public:

    ~device() override = default;

    //--------------------------------------------------------------------------
    // Resource Creation
    //--------------------------------------------------------------------------
  public:

    using render::device::create_surface;

    /// \brief Creates a surface that draws into the default framebuffer of
    ///        this device's context, which \p target presents
    ///
    /// \param target the target that presents the default framebuffer, which
    ///        must outlive the surface
    /// \return the surface
    auto create_surface(presentation_target& target) -> unique_surface;

    //--------------------------------------------------------------------------
    // Drawing
    //--------------------------------------------------------------------------
  public:

    auto render(surface_handle surface, const render_pass& pass)
      -> core::result<void, render_error> override;
    auto present(surface_handle surface) -> void override;

    //--------------------------------------------------------------------------
    // Private Member Types
    //--------------------------------------------------------------------------
  private:

    ///////////////////////////////////////////////////////////////////////////
    /// \brief The unique owner of a uniform buffer object, along with the
    ///        binding point that it is bound to
    ///////////////////////////////////////////////////////////////////////////
    class uniform_buffer
    {
    public:

      uniform_buffer(std::uint32_t binding, ::GLuint id) noexcept;
      uniform_buffer(uniform_buffer&& other) noexcept;
      uniform_buffer(const uniform_buffer&) = delete;

      ~uniform_buffer();

      auto operator=(uniform_buffer&&) -> uniform_buffer& = delete;
      auto operator=(const uniform_buffer&) -> uniform_buffer& = delete;

      auto binding() const noexcept -> std::uint32_t;
      auto id() const noexcept -> ::GLuint;

    private:

      std::uint32_t m_binding;
      ::GLuint m_id;
    };

    ///////////////////////////////////////////////////////////////////////////
    /// \brief A linked program, along with the layout that parameters are
    ///        resolved against
    ///////////////////////////////////////////////////////////////////////////
    struct program_entry
    {
      gl::program program;
      program_layout layout;
    };

    ///////////////////////////////////////////////////////////////////////////
    /// \brief A texture that is bound for drawing, along with the texture
    ///        unit and sampler object it is bound with
    ///////////////////////////////////////////////////////////////////////////
    struct bound_texture
    {
      std::uint32_t unit;
      texture_handle texture;
      ::GLuint sampler;
    };

    ///////////////////////////////////////////////////////////////////////////
    /// \brief The buffer of one of the engine's global uniform buffers, along
    ///        with the index of its resource in the global layout and its
    ///        size
    ///////////////////////////////////////////////////////////////////////////
    struct global_buffer
    {
      std::uint32_t resource_index;
      std::uint32_t byte_size;
      uniform_buffer buffer;
    };

    ///////////////////////////////////////////////////////////////////////////
    /// \brief The texture unit of one of the engine's global textures, along
    ///        with the target that its textures are bound to
    ///////////////////////////////////////////////////////////////////////////
    struct global_texture_unit
    {
      std::uint32_t unit;
      ::GLenum target;
    };

    ///////////////////////////////////////////////////////////////////////////
    /// \brief The unique owner of the buffer object that the instances of
    ///        every batch are streamed through
    ///////////////////////////////////////////////////////////////////////////
    class instance_buffer
    {
    public:

      instance_buffer() noexcept;
      instance_buffer(instance_buffer&&) = delete;
      instance_buffer(const instance_buffer&) = delete;

      ~instance_buffer();

      auto operator=(instance_buffer&&) -> instance_buffer& = delete;
      auto operator=(const instance_buffer&) -> instance_buffer& = delete;

      auto upload(std::span<const std::byte> data) noexcept -> void;
      auto id() const noexcept -> ::GLuint;

    private:

      ::GLuint m_id;
    };

    ///////////////////////////////////////////////////////////////////////////
    /// \brief A program that a material draws with, along with the objects
    ///        the material binds when it is drawn with that program
    ///////////////////////////////////////////////////////////////////////////
    struct material_bindings
    {
      program_handle program;
      core::vector<uniform_buffer> uniform_buffers;
      core::vector<bound_texture> textures;
    };

    ///////////////////////////////////////////////////////////////////////////
    /// \brief What a material binds in each kind of pass that draws it
    ///////////////////////////////////////////////////////////////////////////
    struct material_entry
    {
      material_bindings shaded;
      /// What the material binds in depth passes, or null if it is not drawn
      /// in them
      core::optional<material_bindings> depth;

      /// \brief Gets what the material binds in a pass of kind \p kind
      ///
      /// \pre the material is drawn in passes of kind \p kind
      /// \param kind the kind of pass
      /// \return the bindings
      auto bindings(pass_kind kind) const noexcept -> const material_bindings&;
    };

    ///////////////////////////////////////////////////////////////////////////
    /// \brief A submesh of a model, along with what draws it
    ///////////////////////////////////////////////////////////////////////////
    struct model_part
    {
      program_handle program;
      /// The program that draws the part in depth passes, or null if the part
      /// is not drawn in them
      program_handle depth_program;
      material_handle material;
      std::uint32_t submesh;
    };

    ///////////////////////////////////////////////////////////////////////////
    /// \brief An instance input of a model, as it is read from the values of
    ///        each instance
    ///////////////////////////////////////////////////////////////////////////
    struct instance_attribute
    {
      std::uint32_t location;
      shader_data_type type;
      std::uint32_t offset;
    };

    ///////////////////////////////////////////////////////////////////////////
    /// \brief A mesh, along with everything needed to draw each of its
    ///        submeshes
    ///////////////////////////////////////////////////////////////////////////
    struct model_entry
    {
      mesh_handle mesh;
      core::vector<model_part> parts;
      core::vector<instance_attribute> instance_attributes;
      std::uint32_t instance_stride;
    };

    ///////////////////////////////////////////////////////////////////////////
    /// \brief A surface that draws into the default framebuffer
    ///////////////////////////////////////////////////////////////////////////
    struct window_surface
    {
      core::not_null<presentation_target*> target;
    };

    ///////////////////////////////////////////////////////////////////////////
    /// \brief A surface that draws into a color texture, a depth texture, or
    ///        both, the other of which is null
    ///////////////////////////////////////////////////////////////////////////
    struct texture_surface
    {
      gl::framebuffer framebuffer;
      surface_extent extent;
      texture_handle color;
      texture_handle depth;
    };

    /// \brief Either kind of surface
    using surface_entry = std::variant<window_surface, texture_surface>;

    ///////////////////////////////////////////////////////////////////////////
    /// \brief The properties of a surface that has been bound for drawing,
    ///        along with the textures it draws into, which are null for a
    ///        surface that does not draw into textures
    ///////////////////////////////////////////////////////////////////////////
    struct bound_surface
    {
      surface_extent extent;
      bool has_color;
      bool has_depth;
      texture_handle color_texture;
      texture_handle depth_texture;

      /// \brief Queries whether this surface draws into \p texture
      auto draws_into(texture_handle texture) const noexcept -> bool;
    };

    ///////////////////////////////////////////////////////////////////////////
    /// \brief Binds the framebuffer of a surface for drawing
    ///////////////////////////////////////////////////////////////////////////
    struct surface_binder;

    ///////////////////////////////////////////////////////////////////////////
    /// \brief Presents a surface
    ///////////////////////////////////////////////////////////////////////////
    struct surface_presenter;

    ///////////////////////////////////////////////////////////////////////////
    /// \brief A single draw of a submesh, as it is sorted before drawing
    ///////////////////////////////////////////////////////////////////////////
    struct draw_item
    {
      program_handle program;
      material_handle material;
      mesh_handle mesh;
      std::uint32_t submesh;
      core::not_null<const model_entry*> model;
      core::not_null<const batch_entry*> entry;
    };

    //--------------------------------------------------------------------------
    // Private Constructors
    //--------------------------------------------------------------------------
  private:

    device(const capabilities& caps, program_layout globals);

    //--------------------------------------------------------------------------
    // Private Drawing
    //--------------------------------------------------------------------------
  private:

    /// \brief Fills the draw list with every draw of \p batch in a pass of
    ///        kind \p kind, sorted so that draws sharing a program, then a
    ///        material, then a mesh, are adjacent
    auto sort_draws(const render_batch& batch, pass_kind kind) -> void;

    /// \brief Resolves \p globals against the engine's global resources,
    ///        uploading and binding them for every draw that follows into
    ///        \p surface
    auto bind_globals(
      const bound_surface& surface,
      std::span<const shader_parameter> globals
    ) -> core::result<void, render_error>;

    /// \brief Checks that no material in the draw list of a pass of kind
    ///        \p kind samples a texture that \p surface draws into
    auto check_unsampled(const bound_surface& surface, pass_kind kind)
      const -> core::result<void, render_error>;

    /// \brief Creates what a material binds when it draws with \p program,
    ///        given its \p parameters resolved against that program
    ///
    /// \param program the program that the material draws with
    /// \param parameters the material's parameters, resolved against
    ///        \p program
    /// \return the bindings on success
    auto make_material_bindings(
      program_handle program,
      const resolved_parameters& parameters
    ) -> core::result<material_bindings, render_error>;

    /// \brief Binds the uniform buffers and textures of \p bindings
    auto bind_material(const material_bindings& bindings)
      const noexcept -> void;

    /// \brief Checks that the texture of \p slot exists and has the
    ///        dimension it is sampled with, and gets how it is bound
    auto make_bound_texture(const texture_slot& slot)
      -> core::result<bound_texture, render_error>;

    /// \brief Binds each of \p textures to its texture unit
    auto bind_textures(std::span<const bound_texture> textures)
      const noexcept -> void;

    /// \brief Points the instance inputs of \p model at the instances of
    ///        \p entry in the instance buffer
    auto bind_instances(const model_entry& model, const batch_entry& entry)
      const noexcept -> void;

    //--------------------------------------------------------------------------
    // Virtual Hooks
    //--------------------------------------------------------------------------
  private:

    auto do_create_program(const program_spec& spec, program_layout layout)
      -> core::result<program_handle, render_error> override;
    auto do_create_texture(const texture_spec& spec)
      -> core::result<texture_handle, render_error> override;
    auto do_create_material(const material_spec& spec)
      -> core::result<material_handle, render_error> override;
    auto do_create_mesh(const render::mesh& mesh)
      -> core::result<mesh_handle, render_error> override;
    auto do_create_model(const model_spec& spec)
      -> core::result<model_handle, render_error> override;
    auto do_create_surface(const surface_spec& spec)
      -> core::result<surface_handle, render_error> override;

    auto do_dispose(program_handle handle) noexcept -> void override;
    auto do_dispose(texture_handle handle) noexcept -> void override;
    auto do_dispose(material_handle handle) noexcept -> void override;
    auto do_dispose(mesh_handle handle) noexcept -> void override;
    auto do_dispose(model_handle handle) noexcept -> void override;
    auto do_dispose(surface_handle handle) noexcept -> void override;

    //--------------------------------------------------------------------------
    // Private Members
    //--------------------------------------------------------------------------
  private:

    capabilities m_capabilities;
    sampler_cache m_samplers;
    program_layout m_globals;
    core::vector<global_buffer> m_global_buffers;
    core::vector<global_texture_unit> m_global_textures;
    handle_pool<program_tag, program_entry> m_programs;
    handle_pool<texture_tag, texture> m_textures;
    handle_pool<material_tag, material_entry> m_materials;
    handle_pool<mesh_tag, gl::mesh> m_meshes;
    handle_pool<model_tag, model_entry> m_models;
    handle_pool<surface_tag, surface_entry> m_surfaces;
    instance_buffer m_instances;
    core::vector<draw_item> m_draws;
  };

} // namespace alloy::render::gl

#endif /* ALLOY_RENDER_GL_DEVICE_HPP */
