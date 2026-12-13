/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <react/renderer/graphics/CornerShape.h>
#include <limits>

namespace facebook::react::cornerShape {

TEST(CornerShape, scalesAllRadiiTogether) {
  EXPECT_DOUBLE_EQ(
      radiusScale({100, 100}, {80, 80, 80, 80, 10, 10, 0, 0}, {1, 1, 1, 1}),
      0.625);
}

TEST(CornerShape, constrainsOppositeConcaveCorners) {
  Radii radii{80, 80, 0, 0, 80, 80, 0, 0};
  EXPECT_DOUBLE_EQ(radiusScale({100, 100}, radii, {1, 1, 1, 1}), 1);
  EXPECT_NEAR(
      radiusScale({100, 100}, radii, {-1, 1, -1, 1}),
      100 / (80 * std::sqrt(2.)),
      1e-6);
  EXPECT_DOUBLE_EQ(
      radiusScale({100, 100}, radii, {-INFINITY, 1, -INFINITY, 1}), 0.625);
}

TEST(CornerShape, handlesDegenerateBoundsAndZeroRadii) {
  EXPECT_TRUE(contour({0, 100}, {}, {}).empty());
  auto points = contour({100, 50}, {}, {2, 0, -1, -INFINITY});
  ASSERT_EQ(points.size(), 4);
  EXPECT_EQ(points[0].x, 0);
  EXPECT_EQ(points[0].y, 0);
  EXPECT_EQ(points[2].x, 100);
  EXPECT_EQ(points[2].y, 50);
}

TEST(CornerShape, offsetsBevelAlongItsNormal) {
  std::vector<Point> points;
  corner({20, 20}, {3, 3}, 0, [&](Point point) { points.push_back(point); });
  ASSERT_EQ(points.size(), 2);
  for (auto point : points) {
    EXPECT_NEAR(point.x + point.y + 6, 20 + 3 * std::sqrt(2.), 1e-6);
  }
}

// https://drafts.csswg.org/css-borders-4/#border-aligned-corner-clip-out-path
TEST(CornerShape, outsetScoopExtendsTangentsToTargetEdges) {
  std::vector<Point> points;
  corner({20, 20}, {-3, -5}, -1, [&](Point p) { points.push_back(p); });
  ASSERT_GE(points.size(), 5);
  EXPECT_DOUBLE_EQ(points.front().x, 18);
  EXPECT_DOUBLE_EQ(points.front().y, 0);
  EXPECT_DOUBLE_EQ(points[1].y, 5);
  EXPECT_DOUBLE_EQ(points[points.size() - 2].x, 3);
  EXPECT_DOUBLE_EQ(points.back().x, 0);
  EXPECT_DOUBLE_EQ(points.back().y, 22);
}

TEST(CornerShape, outsetBevelAndRoundMeetBothTargetEdges) {
  for (double k : {0., 1., 2.}) {
    std::vector<Point> points;
    corner({20, 20}, {-5, -5}, k, [&](Point p) { points.push_back(p); });
    ASSERT_GE(points.size(), 2);
    const double extent = k == 0 ? 30 - 5 * std::sqrt(2.) : 25;
    EXPECT_NEAR(points.front().x, extent, 1e-6);
    EXPECT_NEAR(points.front().y, 0, 1e-6);
    EXPECT_NEAR(points.back().x, 0, 1e-6);
    EXPECT_NEAR(points.back().y, extent, 1e-6);
  }
}

TEST(CornerShape, shallowConcaveOutsetHasFiniteTangents) {
  std::vector<Point> points;
  corner({20, 30}, {-4, -8}, -0.5, [&](Point p) { points.push_back(p); });
  ASSERT_GE(points.size(), 5);
  EXPECT_DOUBLE_EQ(points.front().y, 0);
  EXPECT_DOUBLE_EQ(points.back().x, 0);
  for (size_t i = 1; i < points.size(); ++i) {
    EXPECT_LE(points[i].x, points[i - 1].x);
    EXPECT_GE(points[i].y, points[i - 1].y);
  }
}

TEST(CornerShape, largeOutsetStopsAtIntersectingMiters) {
  for (double k : {-1., -2., -std::numeric_limits<double>::infinity()}) {
    std::vector<Point> points;
    corner({20, 20}, {-30, -30}, k, [&](Point p) { points.push_back(p); });
    ASSERT_EQ(points.size(), 3);
    EXPECT_DOUBLE_EQ(points[0].y, 0);
    EXPECT_DOUBLE_EQ(points[1].x, 20);
    EXPECT_DOUBLE_EQ(points[1].y, 20);
    EXPECT_DOUBLE_EQ(points[2].x, 0);
  }
}

// https://drafts.csswg.org/css-borders-4/#outset-adjusted-border-radius
TEST(CornerShape, largeSpreadUsesOriginalBoxCoverage) {
  // A 100 x 100 box with 10px radii and 20px spread has 20% coverage.
  const auto points = contour({140, 140}, {10, 10}, {1}, {-20, -20, -20, -20});
  ASSERT_FALSE(points.empty());
  EXPECT_NEAR(points.front().y, 10 + 20 * (1 - 0.125 * (1 - 0.008)), 1e-5);
}

TEST(CornerShape, halfCornerMatchesCssInterpolationSpace) {
  EXPECT_DOUBLE_EQ(halfCorner(-INFINITY), 0);
  EXPECT_NEAR(halfCorner(-1), 1 - std::sqrt(0.5), 1e-12);
  EXPECT_DOUBLE_EQ(halfCorner(0), 0.5);
  EXPECT_NEAR(halfCorner(1), std::sqrt(0.5), 1e-12);
  EXPECT_NEAR(halfCorner(2), std::pow(0.5, 0.25), 1e-12);
  EXPECT_DOUBLE_EQ(halfCorner(INFINITY), 1);
}

} // namespace facebook::react::cornerShape
