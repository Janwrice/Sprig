// SPDX-License-Identifier: MIT
#pragma once

#include "library.hpp"
#include <algorithm>
#include <cmath>
#include <string_view>

namespace sprig {

struct Row {
    int first, count; // Header rows cover the entire date group.
    float y;
    bool header;
};
struct Day {
    std::string day;
    int first, count;
};
struct Tick {
    float y;
    std::string label;
};

struct GridSize {
    int columns;
    float side, gap;

    static GridSize fit(float room, int requested, float dpi) {
        // Fill the row, aligning the edges to device pixels. Spread the last
        // few spare pixels across gaps when placing individual tiles.
        const float gap = std::round(std::clamp(requested * .032f, 2.f, 8.f) * dpi) / dpi;
        const int n = std::max(1, int(std::round((room+gap)/(requested+gap))));
        const float side = std::floor((room-(n-1)*gap)*dpi/n) / dpi;
        return {n, std::max(1.f,side), gap};
    }
};

// Store row boundaries, not per-image rectangles. A viewport needs one
// binary search, followed by a forward walk over only the visible rows.
struct Layout {
    float tileSize = 0, gap = 0, headerHeight = 0, captionHeight = 0;
    bool grouped = false, chronological = false;
    std::vector<Row> rows;
    std::vector<Day> days;
    std::vector<Tick> ticks;
    float height = 0;

    void build(const std::vector<Photo>& photos, GridSize size, bool groupDates,
               float viewportHeight, bool captions = false, bool byDate = true) {
        rows.clear();
        days.clear();
        ticks.clear();
        height = 0;
        const int columns = std::max(1, size.columns);
        tileSize = size.side;
        gap = size.gap;
        captionHeight = captions ? (tileSize < 80 ? 20.f : 26.f) : 0.f;
        headerHeight = tileSize < 80 ? 32.f : tileSize < 144 ? 38.f : 46.f;
        chronological = byDate;
        grouped = byDate && groupDates;
        const int total = int(photos.size());
        for (int i = 0; byDate && i < total; ++i) {
            if (days.empty() || days.back().day != photos[i].day)
                days.push_back({photos[i].day, i, 0});
            ++days.back().count;
        }
        auto appendRows = [&](int first, int count) {
            while (count > 0) {
                const int n = std::min(columns, count);
                rows.push_back({first, n, height, false});
                height += tileSize + captionHeight + gap;
                count -= n;
                first += n;
            }
        };
        if (grouped) {
            for (const auto& day : days) {
                rows.push_back({day.first, day.count, height, true});
                height += headerHeight;
                appendRows(day.first, day.count);
            }
        } else {
            appendRows(0, total);
        }
        if (byDate && viewportHeight > 0 && total) makeTicks(viewportHeight, total);
    }

    int rowAt(float scrollY) const {
        if (rows.empty()) return -1;
        const auto end = std::upper_bound(rows.begin(), rows.end(), scrollY,
            [](float y, const Row& row){ return y < row.y; });
        return std::max(0, int(end - rows.begin()) - 1);
    }
    int firstAt(float scrollY) const {
        int i = rowAt(scrollY);
        if (i < 0) return -1;
        // If the viewport starts in a gap, its first visible photo
        // belongs to the following row, even when a heading comes next.
        if (!rows[i].header && scrollY >= rows[i].y + tileSize + captionHeight && i + 1 < int(rows.size()))
            ++i;
        return rows[i].first;
    }
    float yFor(int index, bool includeHeading = true) const {
        const auto end = std::upper_bound(rows.begin(), rows.end(), index,
            [](int i, const Row& row){ return i < row.first; });
        if (end == rows.begin()) return 0;
        int i = int(end - rows.begin()) - 1;
        if (includeHeading && i > 0 && rows[i-1].header) --i;
        return rows[i].y;
    }

private:
    void makeTicks(float extent, int total) {
        // Years take precedence over months, then individual days. Positions
        // use image rank rather than calendar duration or group geometry.
        auto unpad = [](std::string_view s) {
            if (s.size() == 2 && s.front() == '0') s.remove_prefix(1);
            return std::string(s);
        };
        for (int tier = 0; tier < 3; ++tier) {
            std::string_view last;
            for (const auto& group : days) {
                const std::string_view date = group.day;
                if (date.size() != 10) continue;
                const bool year = date.substr(0, 4) != last.substr(0, 4);
                const bool month = date.substr(0, 7) != last.substr(0, 7);
                last = date;
                if (tier != (year ? 0 : month ? 1 : 2)) continue;
                const float y = float(double(extent) * group.first / total);
                const auto next = std::lower_bound(ticks.begin(), ticks.end(), y,
                    [](const Tick& tick, float value){ return tick.y < value; });
                if ((next != ticks.end() && next->y - y < 32) ||
                    (next != ticks.begin() && y - (next-1)->y < 32)) continue;
                const auto m = unpad(date.substr(5, 2));
                ticks.insert(next, Tick{y, year ? std::string(date.substr(0, 4))
                    : month ? m + "月" : m + "." + unpad(date.substr(8, 2))});
            }
        }
    }
};

} // namespace sprig
