/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace facebook::react::cornerShape {

using Radii = std::array<float, 8>;
using Parameters = std::array<float, 4>;

struct Point {
  double x;
  double y;

  Point operator+(Point b) const
  {
    return {x + b.x, y + b.y};
  }
  Point operator-(Point b) const
  {
    return {x - b.x, y - b.y};
  }
  Point operator*(double s) const
  {
    return {x * s, y * s};
  }
  double dot(Point b) const
  {
    return x * b.x + y * b.y;
  }
  Point unit() const
  {
    return *this * (1 / std::hypot(x, y));
  }
};

// https://drafts.csswg.org/css-borders-4/#normalized-superellipse-half-corner
inline double halfCorner(double k)
{
  double h = std::exp2(-std::exp2(-std::abs(k)));
  return k < 0 ? 1 - h : h;
}

// CSS Borders 4, constraining opposite radii. Each hull is an axis-aligned
// rectangle cut by the tangent at the half corner. Projecting onto the two
// tangent normals gives the exact scale at which the hulls meet. The other
// separating axes are horizontal and vertical.
// https://drafts.csswg.org/css-borders-4/#corner-shape-constrain-radii
inline double oppositeScale(Point size, Point a, Point b, double ka, double kb)
{
  if ((ka >= 0 && kb >= 0) || a.x + b.x <= size.x || a.y + b.y <= size.y) {
    return 1;
  }
  auto extent = [](Point normal, Point radius, double k) {
    double x = radius.x * normal.x, y = radius.y * normal.y;
    return std::max(x, y) + std::min(x, y) * std::max(0., 1 - 2 * halfCorner(k));
  };
  double scale = std::max(size.x / (a.x + b.x), size.y / (a.y + b.y));
  for (Point n : {Point{a.y, a.x}, Point{b.y, b.x}}) {
    double sum = extent(n, a, ka) + extent(n, b, kb);
    if (sum > 0)
      scale = std::max(scale, size.dot(n) / sum);
  }
  return std::min(1., scale);
}

inline double radiusScale(Point size, const Radii &r, const Parameters &k)
{
  double scale = 1;
  double width = std::max(r[0] + r[2], r[4] + r[6]);
  double height = std::max(r[1] + r[7], r[3] + r[5]);
  if (width > size.x)
    scale = size.x / width;
  if (height > size.y)
    scale = std::min(scale, size.y / height);
  return std::min(
      {scale,
       oppositeScale(size, {r[0], r[1]}, {r[4], r[5]}, k[0], k[2]),
       oppositeScale(size, {r[2], r[3]}, {r[6], r[7]}, k[1], k[3])});
}

// Subdivide until the midpoint is within a fraction of a pixel of the chord.
// The depth bound also handles near-square exponents and very large radii.
template <class Curve, class Emit>
inline void flatten(const Curve &curve, const Emit &emit, double t0, Point a, double t1, Point b, int depth)
{
  double t = (t0 + t1) / 2;
  Point m = curve(t);
  Point d = b - a;
  double cross = (m.x - a.x) * d.y - (m.y - a.y) * d.x;
  if (depth && cross * cross > 0.0025 * d.dot(d)) {
    flatten(curve, emit, t0, a, t, m, depth - 1);
    flatten(curve, emit, t, m, t1, b, depth - 1);
  } else {
    emit(b);
  }
}

// Local coordinates are distances inward from the target corner. The
// horizontal edge meets the curve at a, the vertical edge at b.
// https://drafts.csswg.org/css-borders-4/#border-aligned-corner-clip-out-path
template <class Emit>
inline void corner(Point radius, Point inset, double k, const Emit &emit)
{
  double w = radius.x, h = radius.y;
  double dx = std::min(inset.x, w), dy = std::min(inset.y, h);
  if (w <= 0 || h <= 0 || halfCorner(k) == 1 || (k <= 0 && (dx - dy >= w || dy - dx >= h))) {
    emit(Point{});
    return;
  }

  // CSS Borders 4, border-aligned corner clip-out path. Offset endpoints
  // along their normals, accounting for differing widths on adjoining edges.
  double c = std::clamp(halfCorner(k) / (std::sqrt(2.) - 1) - std::sqrt(.5), 0., 1.);
  double start = c;
  double diff = std::clamp(dx - dy, -h, w);
  if (diff != 0 && c > 0 && c < 1) {
    double length = std::sqrt(std::max(0., w * w + h * h - diff * diff));
    double x = w * diff + h * length;
    double y = -h * diff + w * length;
    double bevel = h * y / (h * y + w * x);
    start = k < 0 ? bevel * 2 * c : 1 - (1 - bevel) * 2 * (1 - c);
  }
  double end = 2 * c - start;
  Point na = Point{(1 - start) * h, start * w}.unit();
  Point nb = Point{end * h, (1 - end) * w}.unit();
  Point a = Point{w - dx, -dy} + na * dy;
  Point b = Point{-dx, h - dy} + nb * dx;
  if (a.x <= 0 || b.y <= 0) {
    emit(Point{});
    return;
  }
  // For bevels the displaced line meets the target edges between the
  // endpoints. Projecting the endpoints independently would thin the border.
  if (k == 0) {
    Point d = b - a;
    if (d.x < 0 && d.y > 0) {
      emit(a + d * (-a.y / d.y));
      emit(a + d * (-a.x / d.x));
    } else {
      emit(Point{});
    }
    return;
  }
  // Extend the endpoint tangents to the target edges for outward offsets.
  // Convex curves move to those intersections. Concave curves keep the
  // straight segments between the intersections and the original endpoints.
  Point miterA = a, miterB = b;
  if (dy < 0 && na.x != 0) {
    miterA = {a.x + a.y * na.y / na.x, 0};
    if (k >= 0)
      a = miterA;
  }
  if (dx < 0 && nb.y != 0) {
    miterB = {0, b.y + b.x * nb.x / nb.y};
    if (k >= 0)
      b = miterB;
  }
  if (k < 0 && dx < 0 && dy < 0 && (-dx >= h || -dy >= w)) {
    // A large spread can make the two straight segments cross. Stop at
    // their intersection instead of tracing a loop through the curve.
    const Point u = a - miterA, v = b - miterB, d = miterB - miterA;
    const double det = u.x * v.y - u.y * v.x;
    if (det != 0) {
      const double t = (d.x * v.y - d.y * v.x) / det;
      const double s = (d.x * u.y - d.y * u.x) / det;
      if ((-dx >= h && t >= 0 && t <= 1) || (-dy >= w && s >= 0 && s <= 1)) {
        emit(miterA);
        emit(miterA + u * t);
        emit(miterB);
        return;
      }
    }
  }
  if (miterA.y != a.y)
    emit(miterA);
  emit(a);
  if (halfCorner(k) == 0) {
    emit(Point{a.x, b.y});
    emit(b);
  } else {
    Point center = k < 0 ? Point{b.x, a.y} : Point{a.x, b.y};
    double power = std::exp2(-std::abs(k));
    bool shallow = k < 0 && k > -1;
    if (shallow) {
      double det = na.x * nb.y - na.y * nb.x;
      if (std::abs(det) < 1e-9) {
        emit(b);
        if (miterB.x != b.x)
          emit(miterB);
        return;
      }
      center = a + Point{-na.y, na.x} * (nb.dot(b - a) / det);
    }
    auto curve = [&](double t) {
      double x = shallow ? 1 - std::sqrt(1 - t) : std::pow(t, power);
      double y = shallow ? 1 - std::sqrt(t) : std::pow(1 - t, power);
      return center + (b - center) * x + (a - center) * y;
    };
    flatten(curve, emit, 0, a, 1, b, 12);
  }
  if (miterB.x != b.x)
    emit(miterB);
}

// https://drafts.csswg.org/css-borders-4/#outset-adjusted-border-radius
inline Point adjustedInsets(Point box, Point radius, Point inset)
{
  if ((-inset.x <= radius.x && -inset.y <= radius.y) || box.x <= 0 || box.y <= 0)
    return inset;
  const double coverage = 2 * std::min(radius.x / box.x, radius.y / box.y);
  auto adjust = [coverage](double r, double offset) {
    if (-offset <= r || coverage >= 1)
      return offset;
    const double ratio = 1 + r / offset;
    return offset * (1 - ratio * ratio * ratio * (1 - coverage * coverage * coverage));
  };
  return {adjust(radius.x, inset.x), adjust(radius.y, inset.y)};
}

// Radii are the used outer radii, in clockwise (x, y) pairs. Insets are
// left, top, right, bottom. Both renderers consume the same closed contour.
// https://drafts.csswg.org/css-borders-4/#corner-shape-rendering
inline std::vector<Point>
contour(Point size, const Radii &r, const Parameters &k, const std::array<float, 4> &insets = {})
{
  std::vector<Point> points;
  if (size.x <= 0 || size.y <= 0)
    return points;
  const Point box{size.x + insets[0] + insets[2], size.y + insets[1] + insets[3]};
  points.reserve(64);
  for (int i = 0; i < 4; ++i) {
    bool right = i == 1 || i == 2, bottom = i >= 2;
    size_t first = points.size();
    const Point radius{r[i * 2], r[i * 2 + 1]};
    const Point inset{insets[right ? 2 : 0], insets[bottom ? 3 : 1]};
    corner(radius, adjustedInsets(box, radius, inset), k[i], [&](Point p) {
      double x = std::clamp(p.x, 0., size.x);
      double y = std::clamp(p.y, 0., size.y);
      points.push_back({right ? size.x - x : x, bottom ? size.y - y : y});
    });
    if (i % 2 == 0)
      std::reverse(points.begin() + first, points.end());
  }
  return points;
}

} // namespace facebook::react::cornerShape
