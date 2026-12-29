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

#pragma once

#include <algorithm>
#include <utility>
#include <vector>

namespace barrier {

struct PortalZoneRect {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
};

struct PortalBarrierSegment {
    enum class Edge { Top, Bottom, Left, Right };

    Edge edge = Edge::Top;
    int x1 = 0;
    int y1 = 0;
    int x2 = 0;
    int y2 = 0;

    bool operator==(const PortalBarrierSegment& other) const
    {
        return edge == other.edge
            && x1 == other.x1
            && y1 == other.y1
            && x2 == other.x2
            && y2 == other.y2;
    }
};

namespace detail {

inline std::vector<std::pair<int, int>> subtractIntervals(
    int start, int end, std::vector<std::pair<int, int>> covered)
{
    if (end <= start) {
        return {};
    }

    // Clamp covered intervals to [start, end) and discard empty ones
    std::vector<std::pair<int, int>> clamped;
    clamped.reserve(covered.size());
    for (const auto& iv : covered) {
        const int a = std::max(start, iv.first);
        const int b = std::min(end, iv.second);
        if (b > a) {
            clamped.emplace_back(a, b);
        }
    }

    if (clamped.empty()) {
        return {{start, end}};
    }

    std::sort(clamped.begin(), clamped.end());

    std::vector<std::pair<int, int>> result;
    int cursor = start;
    for (const auto& iv : clamped) {
        if (iv.first > cursor) {
            result.emplace_back(cursor, iv.first);
        }
        if (iv.second > cursor) {
            cursor = iv.second;
        }
    }
    if (cursor < end) {
        result.emplace_back(cursor, end);
    }
    return result;
}

} // namespace detail

//! Compute pointer barrier segments strictly along the outer edges of the
//! desktop union formed by \p zones. Any edge segment shared with an adjacent
//! monitor is subtracted so crossing between local monitors never triggers
//! input capture.
inline std::vector<PortalBarrierSegment> computeOuterEdgeBarriers(
    const std::vector<PortalZoneRect>& zones)
{
    std::vector<PortalBarrierSegment> segments;

    for (std::size_t i = 0; i < zones.size(); ++i) {
        const auto& z = zones[i];
        if (z.width <= 0 || z.height <= 0) {
            continue;
        }

        const int left = z.x;
        const int right = z.x + z.width;
        const int top = z.y;
        const int bottom = z.y + z.height;

        std::vector<std::pair<int, int>> coveredTop;
        std::vector<std::pair<int, int>> coveredBottom;
        std::vector<std::pair<int, int>> coveredLeft;
        std::vector<std::pair<int, int>> coveredRight;

        for (std::size_t j = 0; j < zones.size(); ++j) {
            if (i == j) {
                continue;
            }
            const auto& o = zones[j];
            if (o.width <= 0 || o.height <= 0) {
                continue;
            }
            const int oLeft = o.x;
            const int oRight = o.x + o.width;
            const int oTop = o.y;
            const int oBottom = o.y + o.height;

            // Adjacent zone directly above z (or overlapping across top edge)
            if (oTop < top && oBottom >= top) {
                coveredTop.emplace_back(oLeft, oRight);
            }
            // Adjacent zone directly below z (or overlapping across bottom edge)
            if (oTop <= bottom && oBottom > bottom) {
                coveredBottom.emplace_back(oLeft, oRight);
            }
            // Adjacent zone directly to the left of z (or overlapping across left edge)
            if (oLeft < left && oRight >= left) {
                coveredLeft.emplace_back(oTop, oBottom);
            }
            // Adjacent zone directly to the right of z (or overlapping across right edge)
            if (oLeft <= right && oRight > right) {
                coveredRight.emplace_back(oTop, oBottom);
            }
        }

        for (const auto& iv : detail::subtractIntervals(left, right, std::move(coveredTop))) {
            segments.push_back({PortalBarrierSegment::Edge::Top, iv.first, top, iv.second - 1, top});
        }
        for (const auto& iv : detail::subtractIntervals(top, bottom, std::move(coveredRight))) {
            segments.push_back({PortalBarrierSegment::Edge::Right, right, iv.first, right, iv.second - 1});
        }
        for (const auto& iv : detail::subtractIntervals(top, bottom, std::move(coveredLeft))) {
            segments.push_back({PortalBarrierSegment::Edge::Left, left, iv.first, left, iv.second - 1});
        }
        for (const auto& iv : detail::subtractIntervals(left, right, std::move(coveredBottom))) {
            segments.push_back({PortalBarrierSegment::Edge::Bottom, iv.first, bottom, iv.second - 1, bottom});
        }
    }

    return segments;
}

} // namespace barrier
