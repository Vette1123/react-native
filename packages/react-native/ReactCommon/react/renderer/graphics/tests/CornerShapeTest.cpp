/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <react/renderer/graphics/CornerShape.h>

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

} // namespace facebook::react::cornerShape
