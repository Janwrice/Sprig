// SPDX-License-Identifier: GPL-3.0-or-later
#include "app.hpp"
#include "platform.hpp"
#include "components/input.h"
#include <cmath>
#include <ctime>

namespace sprig {
namespace {
string dateName(const string& d){
    if(d.size()!=10) return d;
    auto num=[&](int n){return d.substr(n+(d[n]=='0'),2-(d[n]=='0'));};
    return d.substr(0,4)+"年"+num(5)+"月"+num(8)+"日";
}
string weekday(const string& d){
    int y,m,n;
    if(std::sscanf(d.c_str(),"%d-%d-%d",&y,&m,&n)!=3) return {};
    if(m<=2){m+=12; --y;}
    static const char* names[]={"星期日","星期一","星期二","星期三","星期四","星期五","星期六"};
    return names[(n+13*(m+1)/5+y+y/4-y/100+y/400+6)%7];
}
}
void Sprig::album(Ui& u){
    const auto& photos=library.photos();
    const auto total=int(photos.size());
    const float space=width-rail, pad=space<660?16.f:28.f;
    float sw=std::min(space-frame.inset()-42,376.f);
    float sx=std::min(rail+(space-sw)/2,width-frame.inset()-21-sw);
    frame.controls={sx,14,sw,36};
    components::InputStyle style;
    style.background=paper; style.focused=white; style.border=line;
    style.focusBorder=style.cursor=green; style.text=ink; style.placeholder=gray;
    style.shadow={}; style.radius=9;
    components::input(u,"search").position(sx,frame.controls.y).size(sw,frame.controls.h).style(style)
        .value(query).placeholder("搜索照片或日期").inset(36).fontSize(17.5f)
        .onChange([this](const string& s){query=s;scroll=0;library.filter(root,favorites,s);}).build();
    icon(u,"search.icon","search",sx+11,24,16,gray);
    if(query.empty()) label(u,"search.key","Ctrl F",sx+sw-55,14,44,36,12,gray,400,Align::Right);
    else button(u,"clear","close","",sx+sw-33,17,29,29,[this]{query.clear();scroll=0;library.filter(root,favorites,{});});
    if(focusSearch){u.requestFocus("search.hit");focusSearch=false;}
    if(library.folders().empty() && !total && !favorites && query.empty()){
        if(library.ready) welcome(u,false);
        return;
    }
    auto margin=rail+pad;
    auto timeW=timeline && total>0? (space<630?24.f:65.f):0.f;
    float room=space-pad*2-timeW;
    auto cols=std::max(1,int((room+8)/(tile+8)));
    const float top=grouped?115:123;
    viewH=std::max(36.f,height-top);
    float track=std::max(12.f,viewH-50);
    if(lastRevision!=library.revision || cols!=columns || lastTile!=tile || prevH!=viewH){
        int anchor=grid.firstAt(scroll);
        bool changed=lastRevision!=library.revision;
        columns=cols; lastTile=tile; prevH=viewH; lastRevision=library.revision;
        grid.build(photos,columns,tile,grouped,track);
        if(!changed && anchor>=0) scroll=grid.yFor(anchor);
        hovered.clear();
    }
    if(jump>=0){
        if(jump<total){
            scroll=grid.yFor(jump); flash=photos[jump].path; highlightEnd=now()+1.2;
        }
        jump=-1;
    }
    float maxScroll=std::max(0.f,grid.height-viewH+15);
    scroll=std::clamp(scroll,0.f,maxScroll);
    int first=grid.firstAt(scroll);
    string title=favorites?"我的收藏":"所有照片";
    for(auto& f:library.folders()) if(root==f.id) title=f.name;
    float right=width-pad;
    float bar=space>690?116:72;
    float controls=bar+116;
    float startX=right-controls;
    auto showDates=[this]{datePrefix.clear();dateScroll=0;modal=Modal::Date;};
    if(!grouped && total && space>510){
        button(u,"jump","date",photos[first].day,startX-136,74,130,32,showDates,Soft);
    }
    float titleSpace=startX-margin-((!grouped&&total&&space>510)?146:12);
    float titleWidth=std::min(std::max(16.f,titleSpace-66),measure(title,24,700)+5);
    label(u,"album",title,margin,64,titleWidth,48,24,ink,700);
    label(u,"total",to_string(total)+" 张",margin+titleWidth+4,68,titleSpace-titleWidth,45,14,gray);
    button(u,"refresh","refresh","",startX,73,32,34,[this]{images.retryFailed();library.refresh(root);});
    button(u,"less","minus","",startX+36,73,30,34,[this]{changeTile(tile-16);saveSettings();});
    slider(u,"zoom",startX+75,90,bar,(tile-32)/352.f,[this](float v){changeTile(32+int(std::round(v*352)));});
    button(u,"more","plus","",right-31,73,31,34,[this]{changeTile(tile+16);saveSettings();});
    if(!total){
        label(u,"empty",library.busy?"正在查找照片…":!query.empty()?"没有找到匹配的照片":favorites?"点击照片上的爱心，添加到收藏":"这个文件夹里还没有可显示的照片",
              rail,top+viewH*.42f,space,40,16,gray,400,Align::Center);
        return;
    }
    auto onWheel=[this](const core::ScrollEvent& e){
        auto delta=wheel(e,1);
        if(ctrlDown()) changeTile(tile+(delta>0?12:-12));
        else {scroll-=wheel(e,88);hovered.clear();}
    };
    const float left=std::max(0.f,std::floor((room-columns*(tile+8)+8)/2));
    u.stack("grid").position(margin-4,top).size(room+8,viewH).clip()
        .onFileDrop([this](auto& e,auto&){drop(e);}).onScroll(onWheel).content([&]{
        for(int i=grid.rowAt(scroll); i<int(grid.rows.size());++i){
            auto& row=grid.rows[i];
            float y=row.y-scroll;
            if(y>=viewH) break;
            if(row.header){
                auto& d=photos[row.first].day;
                string id="date."+to_string(i);
                float x=left+4;
                label(u,id+".text",dateName(d),x,y,150,44,17,ink,650);
                label(u,id+".day",weekday(d),x+138,y+1,51,44,13,gray);
                icon(u,id+".down","down",x+187,y+16,14,gray);
                u.rect(id).position(x,y+4).size(207,36).color(clear).onScroll(onWheel).onClick(showDates).build();
                continue;
            }
            for(int c=0;c<row.count;c++){
                int index=row.first+c;
                const auto& p=photos[index];
                string id="thumb."+to_string(index);
                float x=left+4+c*(tile+8);
                auto img=images.thumbnail(p,int(tile*dpi));
                if(img && *img){
                    u.image(id+".image").position(x,y).size(tile,tile).texture(*img).fit(eui::ImageFit::Cover).radius(std::min(9.f,tile*.11f)).build();
                }else {
                    box(u,id+".loading",x,y,tile,tile,line,8);
                    if(img) label(u,id+".name",p.name,x+4,y,tile-8,tile,13,gray,400,Align::Center);
                }
                if(flash==p.path && now()<highlightEnd){
                    u.rect(id+".flash").position(x-3,y-3).size(tile+6,tile+6).radius(10).border(3,green).color(clear)
                        .onTimer(.2f,[]{app::requestUpdate();}).build();
                }
                float hit=std::min(38.f,tile*.42f);
                if(hovered==id || p.favorite){
                    float size=std::min(29.f,hit-2);
                    box(u,id+".shade",x+tile-hit*.58f-size/2,y+hit*.58f-size/2,size,size,rgb(0x13261b,.53f),size/2);
                    icon(u,id+".heart",p.favorite?"love":"heart",x+tile-hit*.58f-size*.3f,y+hit*.58f-size*.3f,size*.6f,p.favorite?rgb(0xff7482):white);
                }
                u.rect(id).position(x,y).size(tile,tile).color(clear).onScroll(onWheel)
                    .onFileDrop([this](auto& e,auto&){drop(e);})
                    .onHover([this,id](bool over){if(over) hovered=id;else if(hovered==id) hovered.clear();})
                    .onRelease([this,hit,index](auto& e,auto& b){
                        float px=float(e.x-b.x),py=float(e.y-b.y);
                        if(index>=int(library.photos().size()) || px<0||py<0||px>=b.width||py>=b.height||e.action!=eui::PointerAction::Release) return;
                        auto& photo=library.photos()[index];
                        if(px>b.width-hit*dpi && py<hit*dpi){
                            starEdits[photo.path]=!photo.favorite; library.favorite(photo.path);
                        } else open({photo.path,library.snapshot(),index});
                    }).build();
            }
        }
    }).build();
    if(timeW>0){
        float x=right-3, y=top+22;
        box(u,"axis",x,y,2,track,line,1);
        int n=0;
        for(auto& tick:grid.ticks){
            auto id="tick"+to_string(n++);
            box(u,id,x-6,y+tick.y,8,1,rgb(0x92a99d));
            if(timeW>40) label(u,id+".t",tick.label,x-59,y+tick.y-12,47,24,12,gray,400,Align::Right);
        }
        float thumb=std::min(32.f,track);
        float pos=scroll>=maxScroll && maxScroll>0?1:float(first)/total;
        box(u,"position",x-2,y+pos*(track-thumb),6,thumb,green,3);
        auto seek=[this,y,track,total,maxScroll](double py){
            float f=std::clamp((float(py)/dpi-y)/track,0.f,1.f);
            scroll=f>=.995f?maxScroll:grid.yFor(std::min(total-1,int(f*total)));
        };
        u.rect("seek").position(right-timeW,top).size(timeW+14,viewH).color(clear)
            .onPress([seek](auto& e,auto&){seek(e.y);}).onDrag([seek](auto& e){seek(e.y);}).onScroll(onWheel).build();
    }
}
void Sprig::calendar(Ui& u){
    float w=std::min(390.f,width-24),h=std::min(440.f,height-36),x=(width-w)/2,y=(height-h)/2;
    u.rect("date.bg").position(x,y).size(w,h).color(white).radius(16).blockPointer().build();
    auto page=[this](string prefix){datePrefix=prefix;dateScroll=0;};
    if(!datePrefix.empty()) button(u,"date.back","left","",x+14,y+15,34,34,[this,page]{page(datePrefix.substr(0,datePrefix.size()==7?4:0));});
    label(u,"date.title",datePrefix.empty()?"跳转到日期":datePrefix,x+(datePrefix.empty()?22:60),y+12,230,40,18,ink,650);
    button(u,"date.close","close","",x+w-52,y+16,34,34,[this]{modal=Modal::None;});
    vector<Day> list;
    for(auto& d:grid.days){
        if(d.day.rfind(datePrefix,0)!=0) continue;
        auto key=d.day.substr(0,datePrefix.empty()?4:datePrefix.size()==4?7:10);
        if(!list.empty() && list.back().day==key) list.back().count+=d.count;
        else list.push_back({key,d.first,d.count});
    }
    dateScroll=std::clamp(dateScroll,0.f,std::max(0.f,float(list.size())*45-h+79));
    auto wheelDate=[this](const core::ScrollEvent& e){dateScroll-=wheel(e,80);};
    u.stack("date.list").position(x+14,y+61).size(w-28,h-77).clip().onScroll(wheelDate).content([&]{
        for(int i=int(dateScroll/45);i<int(list.size());++i){
            auto item=list[i]; float top=i*45-dateScroll;
            if(top>h-77) break;
            auto id="period"+to_string(i);
            u.rect(id).position(0,top).size(w-70,41).states(paper,line,mint).radius(8).onScroll(wheelDate)
                .onClick([this,item]{reveal(item.first);modal=Modal::None;}).build();
            label(u,id+"d",dateName(item.day),13,top,165,41,15);
            label(u,id+"n",to_string(item.count)+" 张",w-193,top,108,41,13,gray,400,Align::Right);
            if(item.day.size()<10) button(u,id+"next","right","",w-66,top,36,41,[page,item]{page(item.day);},Soft);
        }
    }).build();
}
} // namespace sprig
