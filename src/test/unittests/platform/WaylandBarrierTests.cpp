/*
 * barrier -- mouse and keyboard sharing utility
 * Copyright (C) 2026 Barrier contributors
 *
 * This package is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * found in the file LICENSE that should have accompanied this file.
 *
 * This package is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "platform/PortalBarrierGeometry.h"

#include "test/global/gtest.h"

#include <algorithm>

using barrier::PortalBarrierSegment;
using barrier::PortalZoneRect;
using barrier::computeOuterEdgeBarriers;

namespace {

bool hasSegment(const std::vector<PortalBarrierSegment>& segs,
                PortalBarrierSegment::Edge edge, int x1, int y1, int x2, int y2)
{
    PortalBarrierSegment target{edge, x1, y1, x2, y2};
    return std::find(segs.begin(), segs.end(), target) != segs.end();
}

} // namespace

TEST(WaylandBarrierTests, singleMonitorProducesFourOuterEdges)
{
    const auto segs = computeOuterEdgeBarriers({{0, 0, 1920, 1080}});
    ASSERT_EQ(4u, segs.size());
    EXPECT_TRUE(hasSegment(segs, PortalBarrierSegment::Edge::Top, 0, 0, 1919, 0));
    EXPECT_TRUE(hasSegment(segs, PortalBarrierSegment::Edge::Right, 1920, 0, 1920, 1079));
    EXPECT_TRUE(hasSegment(segs, PortalBarrierSegment::Edge::Left, 0, 0, 0, 1079));
    EXPECT_TRUE(hasSegment(segs, PortalBarrierSegment::Edge::Bottom, 0, 1080, 1919, 1080));
}

TEST(WaylandBarrierTests, dualHorizontalMonitorsExcludeSharedInteriorEdge)
{
    const auto segs = computeOuterEdgeBarriers({
        {0, 0, 1920, 1080},
        {1920, 0, 1920, 1080},
    });
    // 3 outer edges on left monitor + 3 outer edges on right monitor = 6
    ASSERT_EQ(6u, segs.size());
    EXPECT_FALSE(hasSegment(segs, PortalBarrierSegment::Edge::Right, 1920, 0, 1920, 1079));
    EXPECT_FALSE(hasSegment(segs, PortalBarrierSegment::Edge::Left, 1920, 0, 1920, 1079));
    EXPECT_TRUE(hasSegment(segs, PortalBarrierSegment::Edge::Left, 0, 0, 0, 1079));
    EXPECT_TRUE(hasSegment(segs, PortalBarrierSegment::Edge::Right, 3840, 0, 3840, 1079));
}

TEST(WaylandBarrierTests, dualVerticalMonitorsExcludeSharedHorizontalEdge)
{
    const auto segs = computeOuterEdgeBarriers({
        {0, 0, 1920, 1080},
        {0, 1080, 1920, 1080},
    });
    ASSERT_EQ(6u, segs.size());
    EXPECT_FALSE(hasSegment(segs, PortalBarrierSegment::Edge::Bottom, 0, 1080, 1919, 1080));
    EXPECT_FALSE(hasSegment(segs, PortalBarrierSegment::Edge::Top, 0, 1080, 1919, 1080));
    EXPECT_TRUE(hasSegment(segs, PortalBarrierSegment::Edge::Top, 0, 0, 1919, 0));
    EXPECT_TRUE(hasSegment(segs, PortalBarrierSegment::Edge::Bottom, 0, 2160, 1919, 2160));
}

TEST(WaylandBarrierTests, offsetMonitorsKeepUncoveredOverhangSegmentsOnly)
{
    const auto segs = computeOuterEdgeBarriers({
        {0, 0, 1920, 1080},
        {1920, 300, 1920, 1080},
    });
    // Left monitor right edge [0, 300) is uncovered; [300, 1080) is covered
    EXPECT_TRUE(hasSegment(segs, PortalBarrierSegment::Edge::Right, 1920, 0, 1920, 299));
    EXPECT_FALSE(hasSegment(segs, PortalBarrierSegment::Edge::Right, 1920, 0, 1920, 1079));
    // Right monitor left edge [1080, 1380) is uncovered; [300, 1080) is covered
    EXPECT_TRUE(hasSegment(segs, PortalBarrierSegment::Edge::Left, 1920, 1080, 1920, 1379));
    EXPECT_FALSE(hasSegment(segs, PortalBarrierSegment::Edge::Left, 1920, 300, 1920, 1379));
}

TEST(WaylandBarrierTests, tripleHorizontalMonitorsLeaveMiddleWithOnlyTopAndBottom)
{
    const auto segs = computeOuterEdgeBarriers({
        {0, 0, 1920, 1080},
        {1920, 0, 1920, 1080},
        {3840, 0, 1920, 1080},
    });
    // Left: 3, Middle: 2 (top+bottom), Right: 3 => 8 total
    ASSERT_EQ(8u, segs.size());
    EXPECT_TRUE(hasSegment(segs, PortalBarrierSegment::Edge::Top, 1920, 0, 3839, 0));
    EXPECT_TRUE(hasSegment(segs, PortalBarrierSegment::Edge::Bottom, 1920, 1080, 3839, 1080));
}
