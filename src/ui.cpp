// SPDX-License-Identifier: GPL-3.0-or-later
#include "app.hpp"
#include "branding.hpp"
#include "platform.hpp"
#include <array>

namespace sprig {
void box(Ui& u,const string& id,float x,float y,float w,float h,Color c,float r){
    if(w>0&&h>0) u.rect(id).position(x,y).size(w,h).color(c).radius(r).build();
}
// FreeType in EUI sizes the full ascender/descender box. Use consistent
// visual sizes for the UI labels and for measuring truncation boundaries.
static const string& typeface(int weight){
    static const string bold=boldFont(),normal;
    return weight>=550?bold:normal;
}
float measure(const string& text,float size,int weight){
    float scale=scaleFactor();
    return core::TextPrimitive::measureTextWidth(text,typeface(weight),size*1.25f*scale,weight)/scale;
}
void label(Ui& u,const string& id,const string& text,float x,float y,float w,float h,float size,Color c,int weight,Align a){
    if(w<=0 || text.empty()) return;
    u.text(id).position(x,y).size(w,h).text(text).fontFamily(typeface(weight)).fontSize(size*1.25f).fontWeight(weight)
        .color(c).verticalAlign(eui::VerticalAlign::Center).horizontalAlign(a)
        .overflow(eui::overflow::Ellipsis).build();
}
void icon(Ui& u,const string& id,const string& name,float x,float y,float size,Color color){
    static const std::unordered_map<string,string> glyphs={
        {"grid","M3 3h7v7H3z M14 3h7v7h-7z M3 14h7v7H3z M14 14h7v7h-7z"},
        {"heart","M12 21L3.5 12.5C-2.2 6.4 6.5 -1.9 12 5C17.5 -1.9 26.2 6.4 20.5 12.5Z"},
        {"folder","M2 7V5Q2 3 4 3H10L13 6H20Q22 6 22 8V18Q22 20 20 20H4Q2 20 2 18Z M2 9H22"},
        {"image","M5 3H19Q21 3 21 5V19Q21 21 19 21H5Q3 21 3 19V5Q3 3 5 3Z M3 16L9 10L19.5 20.5 M17 7.5A1.5 1.5 0 1 0 14 7.5A1.5 1.5 0 1 0 17 7.5Z"},
        {"settings","M3 6h3m4 0h11M3 12h11m4 0h3M3 18h5m4 0h9M10 6a2 2 0 1 0-4 0a2 2 0 1 0 4 0M18 12a2 2 0 1 0-4 0a2 2 0 1 0 4 0M12 18a2 2 0 1 0-4 0a2 2 0 1 0 4 0"},
        {"side","M3 4h18v16H3z M9 4v16"},
        {"search","M17 10a7 7 0 1 0-14 0a7 7 0 1 0 14 0M15 15l6 6"},
        {"plus","M4 12h16M12 4v16"},{"minus","M4 12h16"},{"close","M5 5l14 14M5 19L19 5"},
        {"back","M20 12H4M11 5L4 12l7 7"},{"left","M15 5L8 12l7 7"},{"right","M9 5l7 7-7 7"},
        {"down","M5 9l7 7 7-7"},{"rotate","M20 3v6h-6M20 9a8.5 8.5 0 1 0 0 6"},
        {"refresh","M21 3v6h-6M3 21v-6h6M3.8 9A8.6 8.6 0 0 1 20 8M20.2 15A8.6 8.6 0 0 1 4 16"},
        {"fit","M3 9V4H8M16 4H21V9M3 15V20H8M16 20H21V15M8 9h8v6H8Z"},
        {"info","M21.5 12a9.5 9.5 0 1 0 -19 0a9.5 9.5 0 1 0 19 0M12 11v6M12 7v.5"},
        {"pen","M3 21l1-5L17 3q1-1 2 0l2 2q1 1 0 2L8 20Z M15 5l4 4"},
        {"move","M12 2v20M2 12h20M9 5l3-3 3 3M9 19l3 3 3-3M5 9l-3 3 3 3M19 9l3 3-3 3"},
        {"crop","M6 2v16h16M2 6h16v16"},
        {"undo","M9 5L3 11L9 17M3 11h12q6 0 6 7"},{"redo","M15 5l6 6-6 6M21 11H9q-6 0-6 7"},
        {"check","M4 12l5 5L20 6"},{"pause","M8 5v14M16 5v14"},{"play","M7 4l12 8-12 8z"},
        {"date","M3 5h18v16H3z M3 10h18 M8 3v4 M16 3v4 M8 15h3"}
    };
    auto i=glyphs.find(name=="love"?"heart":name);
    if(i==glyphs.end()) return;
    string svg=R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" width="48" height="48"><path stroke="white" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round" fill=")";
    svg+=(name=="love"?"white":"none");
    svg+="\" d=\""+i->second+"\"/></svg>";
    u.svg(id).source(svg).position(x,y).size(size,size).tint(color).build();
}
void button(Ui& u,const string& id,const string& glyph,const string& text,float x,float y,float w,float h,Action click,Style style){
    bool solid=style==Primary || style==Danger;
    Color fg=solid?white:style==Selected?green:ink;
    Color bg=solid?(style==Primary?green:red):style==Selected?mint:style==Soft?paper:clear;
    u.rect(id).position(x,y).size(w,h).radius(std::min(9.f,h*.3f))
        .states(bg,solid?eui::mixColor(bg,ink,.12f):rgb(0xe8f1ec),solid?eui::mixColor(bg,ink,.28f):mint)
        .onClick(std::move(click)).build();
    bool both=!glyph.empty()&&!text.empty();
    if(!glyph.empty()) icon(u,id+".i",glyph,x+(both?11:(w-18)/2),y+(h-18)/2,18,fg);
    if(!text.empty()) label(u,id+".t",text,x+(both?36:2),y,w-(both?39:4),h,14,fg,style==Normal?400:550,both?Align::Left:Align::Center);
}
void slider(Ui& u,const string& id,float x,float y,float w,float value,std::function<void(float)> change){
    box(u,id+".rail",x,y-1.5f,w,3,rgb(0xd6e4dc),1.5f);
    box(u,id+".fill",x,y-1.5f,value*w,3,green,1.5f);
    box(u,id+".thumb",x+value*w-6,y-6,12,12,green,6);
    auto set=[=](double px){change(std::clamp((float(px)/scaleFactor()-x)/w,0.f,1.f));};
    u.rect(id).position(x-6,y-13).size(w+12,26).color(clear)
        .onPress([set](auto& e,auto&){set(e.x);}).onDrag([set](auto& e){set(e.x);}).build();
}
float wheel(const core::ScrollEvent& e,float step){
    return float(e.pixelY!=0?e.pixelY/scaleFactor():e.y*step);
}
void Sprig::compose(Ui& u,const eui::Screen& s){
    windowLimits();
    width=s.width; height=s.height; dpi=scaleFactor();
    rail=collapsed?64:196;
    if(library.poll()){
        if(!library.message.empty()) notice(library.message);
        if(library.added && !viewing) browse(library.added,false);
    }
    images.poll();
    if(options.edit && images.current.loaded && active>=0){options.edit=false;edit();}
    box(u,"page",0,0,width,height,white);
    sidebar(u);
    if(viewing) viewer(u); else album(u);
    images.finishFrame();
    if(modal!=Modal::None)
        u.stack("modal.scope").size(width,height).focusScope()
            .onDismiss([this]{modal=Modal::None;after={};})
            .content([&]{dialog(u);}).build();
    frame.modal=modal!=Modal::None;
    frame.paint(u,width);
    if(expires>now()){
        float w=std::min(width-26,std::min(600.f,44.f+float(message.size())*6));
        u.rect("toast").position((width-w)*.5f,height-86).size(w,40).radius(10).color(rgb(0x18382b,.97f))
            .onTimer(.25f,[]{app::requestUpdate();}).build();
        label(u,"toast.msg",message,(width-w)*.5f+12,height-86,w-24,40,14,white,400,Align::Center);
    }
}
void Sprig::sidebar(Ui& u){
    bool slim=rail<100;
    box(u,"rail",0,0,rail,height,paper);
    box(u,"rule",rail-1,0,1,height,line);
    if(!slim){
        u.svg("brand").source(logo).position(18,15).size(32,32).build();
        label(u,"title","枝头",55,0,46,61,20,ink,700);
        label(u,"en","Sprig",103,2,48,60,15,green,550);
    }
    auto& side=frame.side;
    side={slim?14.f:150.f,13,35,35};
    button(u,"collapse","side","",side.x,side.y,side.w,side.h,[this]{toggleSide();});
    auto nav=[&](string id,string glyph,string text,float y,bool selected,Action action){
        button(u,id,glyph,slim?"":text,12,y,rail-24,41,[this,action]{check(action);},selected?Selected:Normal);
    };
    nav("all","grid","所有照片",73,!viewing&&!root&&!favorites,[this]{browse(0,false);});
    nav("favorites","heart","我的收藏",119,!viewing&&favorites,[this]{browse(0,true);});
    box(u,"sep",19,178,rail-38,1,line);
    if(!slim) label(u,"folders","文件夹",24,186,110,40,13,gray,500);
    button(u,"add","plus","",slim?14:148,189,36,34,[this]{check([this]{pick(true);});});
    float avail=std::max(1.f,height-230-108-(library.busy?64:0));
    float limit=std::max(0.f,44.f*library.folders().size()-avail);
    folderScroll=std::clamp(folderScroll,0.f,limit);
    u.stack("dirs").position(0,230).size(rail,avail).clip()
        .onFileDrop([this](auto& e,auto&){drop(e);})
        .onScroll([this](auto& e){folderScroll-=wheel(e,58);}).content([&]{
        float y=-folderScroll;
        for(auto& f:library.folders()){
            if(y+42>=0 && y<avail){
                auto id="dir"+to_string(f.id);
                bool selected=!viewing&&root==f.id;
                u.rect(id).position(12,y).size(rail-24,40).radius(8).states(selected?mint:clear,line,mint)
                    .onClick([this,n=f.id]{check([this,n]{browse(n,false);});})
                    .onFileDrop([this](auto& e,auto&){drop(e);})
                    .onContextMenu([this,f](auto&,auto&){check([this,f]{removing=f;modal=Modal::Remove;});})
                    .onScroll([this](auto& e){folderScroll-=wheel(e,58);}).build();
                Color c=f.offline?red:selected?green:ink;
                icon(u,id+".ico","folder",slim?23:24,y+11,18,c);
                if(!slim) label(u,id+".name",(f.offline?"离线 · ":"")+f.name,49,y,rail-67,40,14,c,selected?600:400);
            }
            y+=44;
        }
    }).build();
    if(library.busy){
        string title=library.paused?"继续扫描":"暂停扫描";
        button(u,"pause",library.paused?"play":"pause",slim?"":title,12,height-164,rail-24,34,[this]{library.pause(!library.paused);});
        if(!slim) label(u,"count","已检查 "+to_string(library.scanned)+" 张",23,height-133,rail-40,22,12,green);
    }
    nav("view","image","查看图片",height-100,viewing,[this]{if(!viewing) activate(active);});
    button(u,"settings","settings",slim?"":"设置",12,height-54,rail-24,41,[this]{modal=Modal::Settings;});
}
void Sprig::welcome(Ui& u,bool files){
    float center=rail+(width-rail)/2;
    float top=std::max(files?72.f:108.f,(height-206)*.5f);
    if(files){
        box(u,"empty.mark",center-33,top,66,66,mint,19);
        icon(u,"empty.pic","image",center-17,top+16,34,green);
    } else u.svg("empty.logo").source(logo).position(center-34,top).size(68,68).build();
    label(u,"empty.title",files?"还没有打开图片":"把照片带到枝头",rail,top+79,width-rail,40,23,ink,700,Align::Center);
    label(u,"empty.desc",files?"可以一次选择多张图片，在标签页之间切换。":"选择或拖入文件夹，照片会留在原来的位置。",rail,top+120,width-rail,30,14,gray,400,Align::Center);
    if(files){
        button(u,"choose","plus","选择文件",center-61,top+170,122,42,[this]{pick(false);},Primary);
        label(u,"shortcut","Ctrl + O",rail,top+219,width-rail,28,12,gray,400,Align::Center);
    } else {
        button(u,"add.first","folder","添加文件夹",center-139,top+170,134,42,[this]{pick(true);},Primary);
        button(u,"pics","","扫描系统图片目录",center+7,top+170,145,42,[this]{auto dir=picturesFolder();if(!dir.empty()) library.add(dir);else pick(true);},Soft);
    }
}
void Sprig::dialog(Ui& u){
    auto dismiss=[this]{modal=Modal::None;after={};};
    u.rect("modal.bg").size(width,height).color(rgb(0x142b20,.24f)).onClick(dismiss).focusable(false).onScroll([](auto&){}).build();
    if(modal==Modal::Date){calendar(u);return;}
    bool settings=modal==Modal::Settings, remove=modal==Modal::Remove;
    float w=std::min(400.f,width-20),h=settings?350:206,x=(width-w)/2,y=(height-h)/2;
    u.rect("modal").position(x,y).size(w,h).radius(15).color(white).blockPointer().onScroll([](auto&){}).build();
    label(u,"modal.title",settings?"相册设置":remove?"从枝头移除文件夹？":"保留未保存的修改？",x+24,y+12,w-75,42,18,ink,650);
    button(u,"dismiss","close","",x+w-49,y+16,32,32,dismiss);
    if(settings){
        auto toggle=[&](const string& id,const string& text,float top,bool& v){
            label(u,id+"l",text,x+24,y+top,210,35);
            u.rect(id).position(x+w-67,y+top+6).size(42,23).radius(12).color(v?green:rgb(0xb2beb8))
                .onClick([this,&v]{v=!v;lastTile=0;saveSettings();}).build();
            box(u,id+"k",x+w-64+(v?19:0),y+top+9,17,17,white,9);
        };
        toggle("group","按日期分组",62,grouped);
        toggle("timeline","显示时间轴",104,timeline);
        label(u,"size.pref","缩略图 "+to_string(tile)+" px  ·  每行 "+to_string(columns)+" 张",x+24,y+147,w-142,34);
        button(u,"default","","恢复默认",x+w-106,y+147,82,34,[this]{changeTile(198);saveSettings();},Soft);
        box(u,"modal.rule",x+24,y+200,w-48,1,line);
        u.svg("about.logo").source(logo).position(x+22,y+220).size(43,43).build();
        label(u,"about.name",string("枝头 Sprig  ")+version,x+78,y+213,w-98,27,16,green,600);
        label(u,"about.license","GPL-3.0-or-later    ·    EUI-NEO",x+78,y+239,w-98,24,12,gray);
        label(u,"authors","策划  Janwrice (Jws)      作者  ChatGPT",x+24,y+270,w-50,29,13);
        label(u,"link.title","github.com/Janwrice/Sprig",x+24,y+300,w-55,30,13,green);
        u.rect("link").position(x+24,y+300).size(206,30).color(clear)
            .onClick([]{eui::platform::openUrl("https://github.com/Janwrice/Sprig");}).build();
    } else {
        label(u,"modal.line1",remove?removing.path:"编辑结果会另存为 PNG 副本。",x+24,y+62,w-48,30);
        label(u,"modal.line2",remove?"只清除此目录的索引和收藏，原图保留。":"原图和原有的拍摄信息保持不变。",x+24,y+91,w-48,30,14,gray);
        button(u,"cancel","","取消",x+20,y+146,68,36,dismiss,Soft);
        if(!remove) button(u,"discard","","放弃修改",x+w-206,y+146,85,36,[this]{
            auto next=std::move(after); modal=Modal::None; finish(); if(next) next();
        });
        button(u,"ok","",remove?"确认移除":"保存副本",x+w-112,y+146,91,36,[this,remove]{
            if(remove){library.remove(removing.id); if(root==removing.id) browse(0,false);modal=Modal::None;}
            else if(save()){auto next=std::move(after);modal=Modal::None;if(next) next();}
        },remove?Danger:Primary);
    }
}
} // namespace sprig
