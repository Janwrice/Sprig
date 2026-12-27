// SPDX-License-Identifier: MIT
#include "layout.hpp"
#include <cassert>

int main() {
    sprig::Layout layout;
    assert(layout.rowAt(0) == -1 && layout.firstAt(0) == -1 && layout.yFor(0) == 0);
    std::vector<sprig::Photo> photos(9);
    for (int i = 0; i < 9; ++i)
        photos[i].day = i < 2 ? "2026-02-03" : i < 7 ? "2026-02-02" : "2026-01-01";

    layout.build(photos, {4,92,8}, false, 450);
    assert(layout.height == 300 && layout.rows.size() == 3 && layout.days.size() == 3);
    assert(layout.rows.back().first == 8 && layout.rows.back().count == 1);
    assert(layout.days[1].first == 2 && layout.days[1].count == 5);
    assert(layout.yFor(2) == 0 && layout.yFor(7) == 100 && layout.yFor(99) == 200);
    assert(layout.firstAt(-1) == 0 && layout.firstAt(91.9f) == 0);
    assert(layout.firstAt(92) == 4 && layout.firstAt(192) == 8 && layout.firstAt(300) == 8);
    assert(layout.ticks.size() == 3 && layout.ticks[0].label == "2026");
    assert(layout.ticks[1].label == "2.2" && layout.ticks[1].y == 100);
    assert(layout.ticks[2].label == "1月" && layout.ticks[2].y == 350);

    layout.build(photos, {4,92,8}, true, 450);
    assert(layout.height == 514 && layout.rows.size() == 7);
    assert(layout.rows[2].header && layout.rows[2].count == 5);
    assert(layout.rowAt(37) == 0 && layout.rowAt(38) == 1);
    assert(layout.firstAt(129) == 0 && layout.firstAt(130) == 2);
    assert(layout.yFor(1) == 0 && layout.yFor(2) == 138);
    assert(layout.yFor(5) == 138 && layout.yFor(6) == 276 && layout.yFor(8) == 376);
    assert(layout.firstAt(267) == 2 && layout.firstAt(268) == 6);
    assert(layout.ticks[1].y == 100 && layout.ticks[2].y == 350);

    // A more important year boundary can suppress a nearby month or day.
    photos[8].day = "2025-12-31";
    layout.build(photos, {3,32,8}, false, 135);
    assert(layout.firstAt(32) == 3 && layout.firstAt(71) == 3 && layout.firstAt(72) == 6);
    assert(layout.ticks.size() == 2 && layout.ticks[1].label == "2025");
    layout.build(photos, {0,384,8}, false, 0);
    assert(layout.yFor(8) == 392*8 && layout.ticks.empty());
    layout.build({}, {1,384,8}, true, 450);
    assert(layout.rows.empty() && layout.days.empty() && layout.ticks.empty() && !layout.height);
    for(float dpi : {1.f, 1.25f, 1.5f, 2.f}) {
        for(int width=420; width<1800; width+=23){
            const auto small=sprig::GridSize::fit(float(width),32,dpi);
            assert(small.gap<=2.5f && small.side>=29 && small.side<=34);
            auto used=small.side*small.columns+small.gap*(small.columns-1);
            assert(used<=width+.01f && (width-used)*dpi<small.columns+.01f);
        }
    }
    layout.build(photos,{3,32,2},true,135,true,false);
    assert(layout.days.empty() && layout.ticks.empty() && layout.rows.size()==3);
    assert(layout.yFor(3)==54 && layout.firstAt(51)==0 && layout.firstAt(52)==3);
    layout.build(photos,{3,32,2},true,135,false,true);
    assert(layout.headerHeight==32 && layout.yFor(0,false)==32 && layout.yFor(2)==66);
}
