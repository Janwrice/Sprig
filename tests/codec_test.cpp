// SPDX-License-Identifier: GPL-3.0-or-later
#include "codec.hpp"
#include "editor.hpp"
#include "exif.hpp"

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
