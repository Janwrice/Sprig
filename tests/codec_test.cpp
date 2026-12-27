// SPDX-License-Identifier: MIT
#include "codec.hpp"
#include "editor.hpp"
#include "exif.hpp"

#include <algorithm>
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <thread>

namespace fs = std::filesystem;
using namespace sprig;

static void testEditor() {
    const Bitmap original{3, 2, {
        0,0,0,255, 30,0,0,255, 60,0,0,255,
        90,0,0,255, 120,0,0,255, 150,0,0,255,
    }};
    Editor edit;
    assert(!edit.rotate(1) && !edit.undo() && !edit.redo());
    edit.reset(original);
    assert(!edit.dirty());
    assert(edit.rotate(1));
    assert(edit.image().width == 2 && edit.image().height == 3);
    assert(edit.image().rgba[0] == 90 && edit.image().rgba[4] == 0);
    assert(edit.rotate(-1));
    assert(edit.image().rgba == original.rgba);
    assert(!edit.crop(-1,0,2,2) && !edit.crop(0,0,4,1));
    assert(edit.crop(1,0,2,2));
    assert(edit.image().rgba[0] == 30 && edit.image().rgba[12] == 150);
    assert(edit.undo() && edit.image().rgba == original.rgba && edit.canRedo());
    assert(edit.redo() && edit.image().width == 2 && edit.undo());

    assert(edit.beginStroke(.5f,.5f,1,0x82e32c,false));
    assert(edit.strokeTo(2.5f,.5f));
    edit.endStroke();
    assert(!edit.strokeTo(0,0) && !edit.canRedo());
    for (int i = 0; i < 3; ++i) {
        assert(edit.image().rgba[i*4] == 0x82 && edit.image().rgba[i*4+1] == 0xe3 &&
               edit.image().rgba[i*4+2] == 0x2c && edit.image().rgba[i*4+3] == 255);
    }
    assert(edit.undo() && edit.image().rgba == original.rgba);
    assert(edit.beginStroke(1,1,9,0,true));
    edit.endStroke();
    for (int i = 0; i < 6; ++i) assert(edit.image().rgba[i*4] == 75);
    assert(edit.undo() && edit.undo() && edit.undo() && !edit.dirty());
    for (int i = 0; i < 40; ++i) assert(edit.rotate(1));
    for (int i = 0; i < 32; ++i) assert(edit.undo());
    assert(!edit.canUndo() && edit.dirty());
    edit.reset();
    assert(!edit.dirty() && !edit.canRedo() && !edit.image());
}

static void testAnimation(const fs::path& file) {
    // 1 x 1 red, then blue, with 80 ms and 120 ms delays.
    unsigned char gif[] = {
        'G','I','F','8','9','a', 1,0,1,0, 0x80,0,0, 255,0,0, 0,0,255,
        0x21,0xf9,4,0x0c,8,0,0,0, 0x2c,0,0,0,0,1,0,1,0,0, 2,2,0x44,1,0,
        0x21,0xf9,4,0,12,0,0,0, 0x2c,0,0,0,0,1,0,1,0,0, 2,2,0x4c,1,0,0x3b
    };
    std::ofstream(file, std::ios::binary).write(reinterpret_cast<char*>(gif), sizeof(gif));
    DecodeInfo info;
    auto first = decode(file.u8string(), 0, &info, true);
    assert(first && first.rgba[0] == 255 && first.rgba[2] == 0);
    assert(info.extraFrames.size() == 1 && info.extraFrames[0].rgba[2] == 255);
    assert(info.delays.size() == 2 && info.delays[0] == 80 && info.delays[1] == 120);
    assert(decode(file.u8string(), 128, &info) && info.extraFrames.empty());
    gif[6] = gif[7] = gif[8] = gif[9] = 0xff;
    std::ofstream(file, std::ios::binary).write(reinterpret_cast<char*>(gif), sizeof(gif));
    assert(!decode(file.u8string(), 128, &info, true));
    assert(info.width == 0 && info.delays.empty());
    fs::remove(file);
}

int main(int argc, char** argv) {
    assert(argc == 2);
    testEditor();
    const auto dir = fs::temp_directory_path() / fs::u8path("sprig-图像-" + std::to_string(std::random_device{}()));
    assert(fs::create_directory(dir));
    const auto path = dir / fs::u8path("枝头.png");
    const auto input = dir / fs::u8path("图 片.JPG");
    fs::copy_file(fs::u8path(argv[1]), input);
    DecodeInfo info;
    auto thumb = decode(input.u8string(), 120, &info);
    assert(thumb && thumb.width == 80 && thumb.height == 120);
    assert(info.width == 320 && info.height == 480);
    auto full = decode(input.u8string(), 0);
    assert(full && full.width == 320 && full.height == 480);
    auto square = decodeThumbnail(input.u8string(), 300);
    assert(square && square.width == 300 && square.height == 300);
    auto native = decodeThumbnail(input.u8string(), 512);
    assert(native && native.width == 320 && native.height == 320);
    assert(std::equal(native.rgba.begin(), native.rgba.end(), full.rgba.begin()+80*320*4));
    assert(!savePngCopy(full, input.u8string()));
    assert(readExif(input.u8string()).orientation == 6);
    full.rgba[3] = 127;
    assert(savePngCopy(full, path.u8string()));
    assert(!savePngCopy(thumb, path.u8string()));
    assert(decode(path.u8string()).rgba == full.rgba);
    assert(readExif(path.u8string()).fields.empty());
    fs::remove(input);
    fs::remove(path);
    assert(!decode(path.u8string()));
    // A 10:1 panorama with two colored stripes in the center square. Scaling
    // by longest edge would leave just 8 pixels for the tile's height.
    for (bool portrait : {false, true}) {
        const int w = portrait ? 120 : 1200, h = portrait ? 1200 : 120;
        Bitmap wide{w, h, std::vector<unsigned char>(w*h*4, 255)};
        for (int y=0; y<h; ++y) for (int x=0; x<w; ++x) {
            const int v=portrait?y:x;
            if(v>=540 && v<660) wide.rgba[4*(y*w+x)+(v<600?0:2)]=0;
        }
        assert(savePngCopy(wide, path.u8string()));
        auto sample = decodeThumbnail(path.u8string(), 80);
        assert(sample && sample.width == 80 && sample.height == 80);
        assert(sample.rgba[0] == 0 && sample.rgba[2] == 255);
        assert(sample.rgba[sample.rgba.size()-4] == 255 && sample.rgba[sample.rgba.size()-2] == 0);
        fs::remove(path);
    }
    // An existing file must never be replaced, even if two writes race.
    bool a = false, b = false;
    std::thread one([&]{ a = savePngCopy(full, path.u8string()); });
    std::thread two([&]{ b = savePngCopy(thumb, path.u8string()); });
    one.join();
    two.join();
    assert(a != b && decode(path.u8string()).rgba == (a ? full.rgba : thumb.rgba));
    fs::remove(path);
    const auto svg = dir / "vector.svg";
    std::ofstream(svg) << R"(<svg width="40" height="16"><rect width="40" height="16" fill="#00ff00"/></svg>)";
    auto icon = decode(svg.u8string(), 20);
    assert(icon && icon.width == 20 && icon.height == 8 && icon.rgba[1] == 255);
    auto vectorTile = decodeThumbnail(svg.u8string(), 112);
    assert(vectorTile && vectorTile.width == 112 && vectorTile.height == 112 && vectorTile.rgba[1] == 255);
    auto vectorView = decode(svg.u8string(), 8192, &info, true);
    assert(vectorView && info.vectorImage && info.width==40 && info.height==16);
    assert(vectorView.width==2048 && vectorView.height==819);
    auto symbol = renderIcon(R"(<svg width="24" height="24"><circle fill="#ffffff" cx="12" cy="12" r="8"/></svg>)", 23);
    assert(symbol && symbol.width == 23 && symbol.height == 23 && !symbol.rgba[3]);
    assert(symbol.rgba[4*(11*23+11)+3] == 255);
    bool antialiased = false;
    for (std::size_t i=3; i<symbol.rgba.size(); i+=4)
        if (symbol.rgba[i] > 0 && symbol.rgba[i] < 255) antialiased = true;
    assert(antialiased && !renderIcon("", 32) && !decodeThumbnail(svg.u8string(), 0));
    std::ofstream(svg) << R"(<svg width="25000" height="20000"><rect width="25000" height="20000"/></svg>)";
    assert(!decode(svg.u8string()));
    auto preview = decode(svg.u8string(), 200, &info);
    assert(preview && preview.width == 200 && preview.height == 160 &&
           info.width == 25000 && info.height == 20000);
    std::ofstream(svg) << "invalid";
    assert(!decode(svg.u8string(), 20));
    fs::remove(svg);
    testAnimation(dir / "animation.gif");
    assert(fs::remove(dir));
    std::cout << "Photo codecs, orientation, PNG copies, animation, and editor passed\n";
}
