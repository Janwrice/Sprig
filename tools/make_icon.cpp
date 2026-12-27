// SPDX-License-Identifier: MIT
// Optional developer tool. Re-render each Windows shell size from the same
// vector paths and coverage filter used by the application, in one ICO file.
#include "codec.hpp"
#include "branding.hpp"
#include <png.h>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <vector>

int main(int argc,char** argv){
    if(argc!=2) return 1;
    const int sizes[]={16,20,24,28,32,36,40,44,48,56,60,64,72,80,96,128,192,256};
    std::vector<unsigned char> directory,frames;
    auto put=[&](std::uint32_t value,int bytes){
        while(bytes--){directory.push_back(static_cast<unsigned char>(value));value>>=8;}
    };
    put(0,2); put(1,2); put(std::size(sizes),2);
    for(const int edge:sizes){
        auto image=sprig::renderIcon(sprig::logo,edge);
        if(!image) return 2;
        png_image png{};
        png.version=PNG_IMAGE_VERSION;
        png.width=png.height=edge;
        png.format=PNG_FORMAT_RGBA;
        png_alloc_size_t length=0;
        if(!png_image_write_to_memory(&png,nullptr,&length,0,image.rgba.data(),0,nullptr)) return 3;
        auto offset=frames.size();
        frames.resize(offset+length);
        if(!png_image_write_to_memory(&png,frames.data()+offset,&length,0,image.rgba.data(),0,nullptr)) return 3;
        png_image_free(&png);
        frames.resize(offset+length);
        put(edge,1); put(edge,1); put(0,2); put(1,2); put(32,2);
        put(std::uint32_t(length),4);
        put(std::uint32_t(6+16*std::size(sizes)+offset),4);
    }
    std::ofstream out(argv[1],std::ios::binary);
    for(auto* bytes:{&directory,&frames})
        out.write(reinterpret_cast<const char*>(bytes->data()),std::streamsize(bytes->size()));
    out.close();
    return out?0:4;
}
