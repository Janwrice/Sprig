// SPDX-License-Identifier: GPL-3.0-or-later
#include "images.hpp"
#include "platform.hpp"
#include "eui/app.h"
#include <glad/glad.h>
#include <algorithm>
#include <atomic>
#include <filesystem>
#include <cstdio>

namespace sprig {
namespace fs = std::filesystem;
namespace {
struct Owner {
    GLuint id = 0;
    ~Owner() { if (id) glDeleteTextures(1, &id); }
};
std::string keyFor(const Photo& p,int edge) {
    // Stable across runs, keyed by both file identity and thumbnail resolution.
    std::uint64_t n = 14695981039346656037ull;
    for (unsigned char c:p.path) n=(n^c)*1099511628211ull;
    for (auto v : {std::uint64_t(p.modified), p.bytes, std::uint64_t(edge)})
        n=(n^v)*1099511628211ull;
    char s[24];
    std::snprintf(s,sizeof s,"%016llx",static_cast<unsigned long long>(n));
    return s;
}
Bitmap readThumbnail(const fs::path& dir,const std::string& key,const std::string& path,int edge) {
    std::error_code ec;
    auto shard=dir/key.substr(0,2);
    auto file=shard/(key+".png");
    if(fs::is_regular_file(file,ec)){
        Bitmap cached=decode(file.u8string(),edge);
        if(cached) return cached;
    }
    Bitmap result=decode(path,edge);
    if(result && !dir.empty()){
        fs::create_directories(shard,ec);
        if(!ec && savePngCopy(result,file.u8string())){
            // Amortize pruning, and only touch cache files with our own naming pattern.
            static std::atomic<unsigned> writes{0};
            if(++writes%8==0) {
                std::vector<std::pair<fs::file_time_type,fs::path>> old;
                std::uintmax_t bytes=0;
                for(fs::directory_iterator i(shard,ec),end; !ec && i!=end;i.increment(ec)){
                    auto name=i->path().filename().u8string();
                    if(name.size()!=20 || name.substr(16)!=".png" ||
                       name.find_first_not_of("0123456789abcdef")!=16 || !i->is_regular_file(ec)) continue;
                    auto size=i->file_size(ec);
                    auto time=i->last_write_time(ec);
                    if(!ec) { old.emplace_back(time,i->path()); bytes+=size; }
                }
                std::sort(old.begin(),old.end());
                for(auto& item:old){
                    if(bytes<3*1024*1024 || item.second==file) break;
                    auto size=fs::file_size(item.second,ec);
                    if(!ec && fs::remove(item.second,ec)) bytes-=std::min(size,bytes);
                }
            }
        }
    }
    return result;
}
}
Texture upload(const Bitmap& b,Texture reuse) {
    if(!b) return {};
    auto device=eui::image::gpuDevice();
    if(device.api!=eui::GpuApi::OpenGL) return {};
    bool update = reuse && reuse->descriptor().width==b.width && reuse->descriptor().height==b.height;
    std::shared_ptr<Owner> owner;
    if(!update) {
        owner=std::make_shared<Owner>();
        glGenTextures(1,&owner->id);
    }
    GLint old=0, row=0, pbo=0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D,&old);
    glGetIntegerv(GL_UNPACK_ROW_LENGTH,&row);
    glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING,&pbo);
    if(pbo) glBindBuffer(GL_PIXEL_UNPACK_BUFFER,0);
    if(row) glPixelStorei(GL_UNPACK_ROW_LENGTH,0);
    glBindTexture(GL_TEXTURE_2D,update?reuse->descriptor().texture:owner->id);
    if(update){
        glTexSubImage2D(GL_TEXTURE_2D,0,0,0,b.width,b.height,GL_RGBA,GL_UNSIGNED_BYTE,b.rgba.data());
    } else {
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,b.width,b.height,0,GL_RGBA,GL_UNSIGNED_BYTE,b.rgba.data());
    }
    glBindTexture(GL_TEXTURE_2D,old);
    if(pbo) glBindBuffer(GL_PIXEL_UNPACK_BUFFER,pbo);
    if(row) glPixelStorei(GL_UNPACK_ROW_LENGTH,row);
    if(update) return reuse;
    eui::GpuImageDescriptor d;
    d.device=device; d.width=b.width; d.height=b.height; d.texture=owner->id;
    return eui::image::importGpuImage(d,owner);
}
Images::Images(const std::string& profile):dir((fs::u8path(profile)/"thumbs-v1").u8string()){
    for(int n=0;n<2;n++) workers.emplace_back([this]{run();});
}
Images::~Images(){
    { std::lock_guard guard(mutex); stop=true; }
    signal.notify_all();
    for(auto& w:workers) w.join();
}
void Images::show(std::string path,bool reload){
    if(path==current.path && !reload) return;
    current={}; current.path=path;
    std::lock_guard guard(mutex);
    ++serial;
    pending.clear();
    if(!path.empty()) {
        pending.push_front({path,"!"+std::to_string(serial),0,serial});
        signal.notify_one();
    }
}
void Images::run(){
    for(;;){
        Job j;
        {
            std::unique_lock guard(mutex);
            signal.wait(guard,[&]{return stop||(!pending.empty() && ready.size()<12);});
            if(stop) return;
            j=std::move(pending.front()); pending.pop_front();
            active.insert(j.key);
        }
        Picture p;
        p.path=j.path;
        try {
            if(j.edge) p.bitmap=readThumbnail(fs::u8path(dir),j.key,j.path,j.edge);
            else {
                p.exif=readExif(j.path);
                fileInfo(p.path,p.bytes,p.modified,p.created);
                p.bitmap=decode(j.path,8192,&p.info,true);
                if(!p.bitmap) p.bitmap=decode(j.path,4096,&p.info,true);
            }
        } catch(...) { p.bitmap={}; }
        p.loaded=true;
        { std::lock_guard guard(mutex); ready.push_back({std::move(j),std::move(p)}); }
        app::requestUpdate();
    }
}
void Images::retryFailed(){
    for(auto it=cache.begin();it!=cache.end();){
        if(!it->second.texture) {memory-=it->second.bytes;it=cache.erase(it);}
        else ++it;
    }
}
void Images::poll(){
    ++frame;
    std::deque<Result> done;
    {
        std::lock_guard guard(mutex);
        done.swap(ready);
        for(auto& r:done) active.erase(r.job.key);
    }
    if(!done.empty()) signal.notify_all();
    for(auto& r:done){
        auto& pic=r.image;
        if(!r.job.edge){
            if(r.job.serial!=serial) continue;
            pic.texture=upload(pic.bitmap);
            current=std::move(pic);
        } else {
            auto& entry=cache[r.job.key];
            memory-=entry.bytes;
            entry={upload(pic.bitmap),frame,pic.bitmap.rgba.size()};
            memory+=entry.bytes;
        }
    }
}
const Texture* Images::thumbnail(const Photo& p,int edge){
    edge=edge<=112?112:edge<=288?288:512;
    std::string key=keyFor(p,edge);
    auto i=cache.find(key);
    if(i!=cache.end()){
        i->second.used=frame;
        return &i->second.texture;
    }
    next.push_back({p.path,key,edge,0});
    return nullptr;
}
void Images::finishFrame(){
    if(memory>96*1024*1024 || cache.size()>2600){
        for(auto it=cache.begin();it!=cache.end();){
            if(it->second.used+1<frame){
                memory-=it->second.bytes; it=cache.erase(it);
            } else ++it;
        }
    }
    std::lock_guard guard(mutex);
    while(!pending.empty() && pending.back().edge) pending.pop_back();
    for(auto& j:next)
        if(!active.count(j.key)) pending.push_back(std::move(j));
    next.clear();
    if(!pending.empty()) signal.notify_all();
}
bool Images::busy(){
    std::lock_guard guard(mutex);
    return !pending.empty() || !active.empty();
}
} // namespace sprig
