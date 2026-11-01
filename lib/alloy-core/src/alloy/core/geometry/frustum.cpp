// Copyright (c) Matthew Rodusek
// SPDX-License-Identifier: MIT
// See the LICENSE file at the root of this repository for the full text.

////////////////////////////////////////////////////////////////////////////////
/// \file frustum.cpp
///
/// \brief TODO(Bitwize): Add description
////////////////////////////////////////////////////////////////////////////////

#include "alloy/core/geometry/frustum.hpp"

#include "alloy/core/assert.hpp"
#include "alloy/core/geometry/plane.hpp"
#include "alloy/core/geometry/point/point3.hpp"
#include "alloy/core/math/matrix/matrix4.hpp"
#include "alloy/core/math/vector/vector3.hpp"
#include "alloy/core/math/vector/vector4.hpp"

#include <array> // std::array

//------------------------------------------------------------------------------
// Static Factories
//------------------------------------------------------------------------------

auto alloy::core::frustum::from_matrix(const matrix4& view_projection)
  noexcept -> frustum
{
  const auto x = view_projection.row(0);
  const auto y = view_projection.row(1);
  const auto z = view_projection.row(2);
  const auto w = view_projection.row(3);

  // A point is unclipped when '-w <= x <= w', and likewise for 'y' and 'z'.
  // Each of those inequalities is a plane whose normal faces the unclipped
  // side.
  const auto to_plane = [](const vector4& v) -> plane {
    return plane{v.x(), v.y(), v.z(), v.w()}.normalized();
  };

  return make_unchecked(
    to_plane(w + x),
    to_plane(w - x),
    to_plane(w - y),
    to_plane(w + y),
    to_plane(w + z),
    to_plane(w - z)
  );
}

auto alloy::core::frustum::make(
  const plane& left,
  const plane& right,
  const plane& top,
  const plane& bottom,
  const plane& near,
  const plane& far
) noexcept -> frustum
{
  ALLOY_ALWAYS_ASSERT(left.normal().dot(right.normal()) < 0);
  ALLOY_ALWAYS_ASSERT(top.normal().dot(bottom.normal()) < 0);
  ALLOY_ALWAYS_ASSERT(near.normal().dot(far.normal()) < 0);

  return make_unchecked(left, right, top, bottom, near, far);
}

//------------------------------------------------------------------------------
// Element Access
//------------------------------------------------------------------------------

auto alloy::core::frustum::corners() const noexcept -> std::array<point3, 8u>
{
  // A plane holds the points 'p' where 'n.p + d = 0', so the point on three
  // planes solves those equations together, which Cramer's rule gives in
  // terms of the cross products of the normals.
  const auto meet = [](const plane& p0, const plane& p1, const plane& p2) {
    const auto n0 = p0.normal();
    const auto n1 = p1.normal();
    const auto n2 = p2.normal();
    const auto n12 = n1.cross(n2);

    const auto v = (
      (n12 * -p0.d()) + (n2.cross(n0) * -p1.d()) + (n0.cross(n1) * -p2.d())
    ) / n0.dot(n12);
    return point3{v.x(), v.y(), v.z()};
  };

  const auto& l = left();
  const auto& r = right();
  const auto& t = top();
  const auto& b = bottom();
  const auto& n = near();
  const auto& f = far();
  return std::array{
    meet(l, b, n),
    meet(r, b, n),
    meet(r, t, n),
    meet(l, t, n),
    meet(l, b, f),
    meet(r, b, f),
    meet(r, t, f),
    meet(l, t, f),
  };
}

//------------------------------------------------------------------------------
// Contains
//------------------------------------------------------------------------------

auto alloy::core::frustum::contains(const point3& p) const noexcept -> bool
{
  for (const auto& plane : m_planes) {
    if (plane.distance_to(p) < 0) {
      return false;
    }
  }
  return true;
}
