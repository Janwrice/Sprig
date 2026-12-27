// SPDX-License-Identifier: MIT
#include "app.hpp"
#include "platform.hpp"
#include "components/tooltip.h"
#include <cmath>
#include <cctype>

namespace sprig {
namespace {
string dimensions(int width,int height){
    return width>0?to_string(width)+" × "+to_string(height):"—";
}
vector<string> wrap(const string& s,float width){
    vector<string> lines;
    if(measure(s,13)<=width+2 && s.find('\n')==string::npos) return {s};
    // Prefer directory, word and time-zone boundaries for long values.
    auto metrics=core::TextPrimitive::measureTextMetrics(s,{},13*1.25f*scaleFactor());
    const auto& bytes=metrics.byteIndices;
    const auto& pos=metrics.caretX;
    if(bytes.size()<2 || pos.size()!=bytes.size()) return {s};
    size_t begin=0;
    while(begin+1<bytes.size()){
        size_t next=begin+1,split=0;
        while(next+1<bytes.size() && pos[next+1]-pos[begin]<=width*scaleFactor()){
            char prev=s[bytes[next]-1];
            if(prev=='\\' || prev=='/' || prev==' ') split=next;
            if(prev=='\n') break;
            ++next;
        }
        if(next+1<bytes.size() && split>begin) next=split;
        lines.push_back(s.substr(bytes[begin],bytes[next]-bytes[begin]));
        begin=next;
    }
    return lines;
}
}
void Sprig::tabsBar(Ui& u){
    // Leave space to drag the window even with both navigation arrows visible.
    float available=width-rail-frame.inset()-(frame.native?190.f:150.f);
    int capacity=std::max(1,int(available/145));
    float tw=std::min(195.f,available/std::max(1,std::min(int(tabs.size()),capacity)));
    firstTab=std::max(0,std::min(firstTab,int(tabs.size())-capacity));
    if(active<firstTab) firstTab=std::max(0,active);
    if(active>=firstTab+capacity) firstTab=active-capacity+1;
    auto go=[this](int i){check([this,i]{activate(i);});};
    float x=rail+12;
    button(u,"back","back","",x,12,35,36,[this]{check([this]{backToAlbum();});});
    if(modal==Modal::None)
        components::tooltip(u,"back.tip").source("back").value("返回相册")
            .anchor(x+18,51).bounds(width,height).build();
    x+=40;
    if(firstTab>0){
        button(u,"tab.prev","left","",x,13,32,34,[=]{go(firstTab-1);});x+=34;
    }
    for(int i=firstTab;i<std::min(firstTab+capacity,int(tabs.size()));i++,x+=tw){
        string id="tab."+to_string(i);
        auto bg=i==active?theme.mint:theme.paper;
        auto name=fs::u8path(tabs[i].path).filename().u8string();
        u.rect(id).position(x,10).size(tw-5,40).radius(9).states(bg,theme.line,theme.mint)
            .acceptedButtons(eui::PointerButton::Left|eui::PointerButton::Middle)
            .onRelease([this,i,go](auto& e,auto& b){
                if(e.action!=eui::PointerAction::Release || e.x<b.x || e.x>b.x+b.width || e.y<b.y || e.y>b.y+b.height) return;
                if(e.button==eui::PointerButton::Middle) check([this,i]{closeTab(i);});
                else if(active!=i) go(i);
            }).build();
        icon(u,id+".file","image",x+10,22,16,i==active?theme.green:theme.gray);
        label(u,id+".name",(i==active&&dirty()?"●  ":"")+name,x+31,10,tw-72,40,13,theme.ink,i==active?550:400);
        button(u,id+".close","close","",x+tw-39,15,29,30,[this,i]{check([this,i]{closeTab(i);});});
    }
    if(firstTab+capacity<int(tabs.size())){
        button(u,"tab.next","right","",x,13,32,34,[=]{go(firstTab+capacity);}); x+=33;
    }
    button(u,"tab.new","plus","",x+1,12,35,36,[this]{check([this]{pick(false);});});
    frame.controls={rail+12,10,x+36-(rail+12),40};
}
void Sprig::viewer(Ui& u){
    tabsBar(u);
    if(active<0){welcome(u,true);return;}
    auto& p=images.current;
    if(editing && changed){
        edited=upload(editor.image(),edited);
        ++generation;changed=false;
    }
    if(editing) tools(u);
    float space=width-rail;
    float panel=(tab().info||editing)?std::min(editing?270.f:326.f,space*.39f):0;
    float top=editing?146:60;
    float canvasW=space-panel, canvasH=std::max(60.f,height-top-56);
    canvas(u,canvasW,canvasH,top);
    if(panel) properties(u,panel);
    float y=height-45;
    box(u,"footer.line",rail,y-11,space,1,theme.line);
    bool wide=space>815;
    float x=rail+13;
    if(wide){
        string text=editing?"输出  "+dimensions(editor.image().width,editor.image().height)
            :dimensions(p.info.width,p.info.height)+"   ·   "+humanSize(p.bytes);
        label(u,"size",text,x+3,y-1,205,36,13,theme.gray);x=rail+space*.37f;
    }
    if(!editing){
        button(u,"info","info",space>540?"属性":"",x,y,74,34,[this]{tab().info=!tab().info;infoScroll=0;},tab().info?Selected:Normal);
        button(u,"edit","pen",space>540?"编辑":"",x+78,y,74,34,[this]{edit();});
        if(tab().list) button(u,"star",isFavorite()?"love":"heart","",x+156,y,36,34,[this]{favorite();},isFavorite()?Selected:Normal);
    } else if(!wide){
        label(u,"size","输出  "+dimensions(editor.image().width,editor.image().height),x,y,155,34,13,theme.gray);
    }
    x=width-248;
    float percent=100*tab().zoom*(editing?1:fit*dpi);
    char percentLabel[32];
    std::snprintf(percentLabel,sizeof percentLabel,percent<10?"%.2f%%":"%.0f%%",percent);
    button(u,"less.zoom","minus","",x,y,34,34,[this]{zoom(1/1.18f);});
    button(u,"actual","",percentLabel,x+34,y,69,34,[this]{tab().reset(); if(!editing)tab().zoom=1/(fit*dpi);});
    button(u,"more.zoom","plus","",x+103,y,34,34,[this]{zoom(1.18f);});
    box(u,"v.rule",x+145,y+7,1,20,theme.line);
    button(u,"rotate","rotate","",x+157,y,34,34,[this]{rotate(1);});
    button(u,"fit","fit","",x+198,y,34,34,[this]{tab().reset();});
}
void Sprig::canvas(Ui& u,float w,float h,float top){
    auto& t=tab();
    auto& p=images.current;
    const auto& b=editing?editor.image():p.bitmap;
    bool turned=t.turns%2!=0;
    int bw=editing?b.width:p.info.width, bh=editing?b.height:p.info.height;
    int iw=std::max(1,turned?bh:bw),ih=std::max(1,turned?bw:bh);
    fit=std::max(.00001f,std::min((w-42)/iw,(h-42)/ih));
    if(!editing && !p.info.vectorImage) fit=std::min(fit,1.f/dpi);
    float scale=fit*t.zoom, dw=scale*iw,dh=scale*ih;
    float mx=std::max(0.f,(w+dw)/2-32),my=std::max(0.f,(h+dh)/2-32);
    t.dx=std::clamp(t.dx,-mx,mx); t.dy=std::clamp(t.dy,-my,my);
    float cx=w/2+t.dx,cy=h/2+t.dy,px=cx-dw/2,py=cy-dh/2;
    if(!editing){
        px=std::round((rail+px)*dpi)/dpi-rail;
        py=std::round((top+py)*dpi)/dpi-top;
        cx=px+dw/2; cy=py+dh/2;
    }
    float absX=rail+px,absY=top+py;
    auto point=[=](double x,double y){
        return std::pair<float,float>{(float(x)/dpi-absX)/scale,(float(y)/dpi-absY)/scale};
    };
    box(u,"canvas.bg",rail,top,w,h,theme.canvas);
    u.stack("viewport").position(rail,top).size(w,h).clip().content([&]{
        if(!p.info.extraFrames.empty()){
            if(gifFrame>int(p.info.extraFrames.size())){gifFrame=0;gifTime=0;}
            if(now()>=gifTime){
                int n=int(p.info.extraFrames.size())+1;
                gifFrame=gifTime==0?0:(gifFrame+1)%n;
                p.texture=upload(gifFrame?p.info.extraFrames[gifFrame-1]:p.bitmap,p.texture);
                gifTime=now()+std::max(20,p.info.delays[gifFrame])/1000.;
                ++generation;
            }
            u.rect("animate").size(1,1).color(clear).onFrame([](float){}).build();
        }
        Texture texture=editing?edited:images.samplePhoto(bw*scale*dpi,bh*scale*dpi);
        if(!texture){
            label(u,"loading",p.loaded?"无法读取这张图片":"正在载入…",0,h/2-19,w,38,15,theme.gray,400,Align::Center);
            return;
        }
        if(dw<5 || dh<5) u.rect("tiny").position(px-2,py-2).size(dw+4,dh+4).color(clear).border(1,theme.green).build();
        u.image("photo").position(cx-bw*scale/2,cy-bh*scale/2).size(bw*scale,bh*scale)
            .texture(texture,generation).fit(eui::ImageFit::Stretch).rotate(t.turns*1.570796327f).build();
        if(editing && selection){
            float l=px+selection.x*scale,r=l+selection.w*scale, a=py+selection.y*scale,d=a+selection.h*scale;
            Color veil=rgb(0x0b1610,.51f);
            box(u,"mask.t",px,py,dw,a-py,veil);box(u,"mask.b",px,d,dw,py+dh-d,veil);
            box(u,"mask.l",px,a,l-px,d-a,veil);box(u,"mask.r",r,a,px+dw-r,d-a,veil);
            u.rect("selection").position(l,a).size(r-l,d-a).color(clear).border(1.5f,white).build();
            for(int n=1;n<=2;++n){
                box(u,"crop.h"+to_string(n),l,a+n*(d-a)/3,r-l,1,rgb(0xffffff,.55f));
                box(u,"crop.v"+to_string(n),l+n*(r-l)/3,a,1,d-a,rgb(0xffffff,.55f));
            }
            int n=0;
            for(float x:{l,r}) for(float y:{a,d}) box(u,"handle"+to_string(n++),x-4,y-4,8,8,white,2);
        }
    }).build();
    u.rect("canvas.hit").position(rail,top).size(w,h).color(clear)
        .acceptedButtons(eui::PointerButton::Left|eui::PointerButton::Middle)
        .onScroll([this,w,h,top](auto& e){
            auto [x,y]=cursorPosition();
            zoom(std::pow(1.14f,std::clamp(wheel(e,60)/60,-4.f,4.f)),x-rail-w/2,y-top-h/2);
        })
        .onFileDrop([this](auto& e,auto&){drop(e);})
        .onGesture([this](auto& e){ if(e.scale>0) zoom(float(e.scale)); })
        .onPress([=](auto& e,auto&){
            if(!editing || e.button!=eui::PointerButton::Left || tool==Tool::Move) return;
            auto [x,y]=point(e.x,e.y);
            startX=x;startY=y;start=selection;handles=0;
            if(tool==Tool::Crop){
                float pad=8/scale;
                if(start && x>=start.x-pad && x<=start.x+start.w+pad && y>=start.y-pad && y<=start.y+start.h+pad){
                    if(std::abs(x-start.x)<pad) handles|=1;
                    else if(std::abs(x-start.x-start.w)<pad) handles|=2;
                    if(std::abs(y-start.y)<pad) handles|=4;
                    else if(std::abs(y-start.y-start.h)<pad) handles|=8;
                    if(!handles) handles=16;
                }else selection={};
            } else if(x>=0&&y>=0&&x<iw&&y<ih) {
                changed=editor.beginStroke(x,y,brush,paint,tool==Tool::Mosaic);
            }
        }).onDrag([=](auto& e){
            if(active<0) return;
            if(!editing || tool==Tool::Move || e.button==eui::PointerButton::Middle){
                tab().dx+=float(e.deltaX)/dpi;tab().dy+=float(e.deltaY)/dpi;
                return;
            }
            auto [x,y]=point(e.x,e.y);
            if(tool!=Tool::Crop){if(editor.strokeTo(x,y)) changed=true;return;}
            if(handles==16){
                selection.x=std::clamp(start.x+x-startX,0.f,std::max(0.f,iw-start.w));
                selection.y=std::clamp(start.y+y-startY,0.f,std::max(0.f,ih-start.h));
                return;
            }
            float l=handles?start.x:startX,r=handles?start.x+start.w:x;
            float a=handles?start.y:startY,d=handles?start.y+start.h:y;
            if(handles&1)l=x;
            if(handles&2)r=x;
            if(handles&4)a=y;
            if(handles&8)d=y;
            l=std::clamp(l,0.f,float(iw));r=std::clamp(r,0.f,float(iw));
            a=std::clamp(a,0.f,float(ih));d=std::clamp(d,0.f,float(ih));
            selection={std::min(l,r),std::min(a,d),std::abs(r-l),std::abs(d-a)};
        }).onRelease([this](auto&,auto&){editor.endStroke();})
        .onClick([this]{
            if(!editing && active>=0 && now()-lastClick<.32) tab().reset();
            lastClick=now();
        }).cursor(eui::CursorShape::Arrow).build();
    if(t.list && !editing){
        if(t.index>0) button(u,"prev","left","",rail+10,top+h/2-18,35,36,[this]{step(-1);},Soft);
        if(t.index+1<int(t.list->size())) button(u,"next","right","",rail+w-45,top+h/2-18,35,36,[this]{step(1);},Soft);
    }
}
void Sprig::properties(Ui& u,float panel){
    auto& p=images.current;
    float x=width-panel,top=editing?146:60;
    float h=std::max(20.f,height-top-56);
    box(u,"props.div",x,top,1,h,theme.line);
    label(u,"props",editing?"原图属性":"属性",x+18,top+4,150,41,18,theme.ink,650);
    if(!editing) button(u,"props.close","close","",width-46,top+8,31,31,[this]{tab().info=false;});
    float preview=editing && h>340?118.f:0.f;
    float area=std::max(20.f,h-50-preview);
    vector<std::pair<string,string>> fields;
    string ext=fs::u8path(p.path).extension().u8string();
    if(!ext.empty()) ext.erase(0,1);
    for(auto& c:ext) c=char(std::toupper((unsigned char)c));
    fields.emplace_back("尺寸",dimensions(p.info.width,p.info.height));
    if(!p.info.vectorImage && p.bitmap && (p.bitmap.width<p.info.width || p.bitmap.height<p.info.height))
        fields.emplace_back("预览尺寸",dimensions(p.bitmap.width,p.bitmap.height));
    fields.emplace_back("格式",ext=="JPG"?"JPEG":ext);
    fields.emplace_back("大小",humanSize(p.bytes));
    fields.emplace_back("修改时间",p.modified);
    if(!p.created.empty()) fields.emplace_back("创建时间",p.created);
    fields.emplace_back("路径",p.path);
    int basic=int(fields.size());
    fields.insert(fields.end(),p.exif.fields.begin(),p.exif.fields.end());
    float offset=38;
    float keyWidth=std::min(89.f,panel*.31f),avail=panel-keyWidth-38;
    u.stack("props.body").position(x,top+48).size(panel,area).clip().content([&]{
        label(u,"filename",fs::u8path(p.path).filename().u8string(),18,-infoScroll,panel-35,32,15,theme.ink,600);
        for(int i=0;i<=int(fields.size());i++){
            if(i==basic){
                box(u,"meta.line",18,offset+6-infoScroll,panel-36,1,theme.line);
                label(u,"meta.title","拍摄信息",18,offset+14-infoScroll,panel-36,34,15,theme.green,600);
                offset+=53;
                if(p.exif.fields.empty()){
                    label(u,"none",p.loaded?"未读取到 EXIF 信息":"读取中…",18,offset-infoScroll,panel-30,27,13,theme.gray);
                    offset+=34;
                }
            }
            if(i==int(fields.size())) break;
            auto& [k,v]=fields[i];
            bool stacked=panel<230 || measure(k,13)>keyWidth-5;
            auto parts=wrap(v,stacked?panel-38:avail);
            auto id="data."+to_string(i);
            float y=offset-infoScroll;
            float dy=stacked?21.f:0.f;
            if(y<area && y+dy+24+parts.size()*19>0){
                label(u,id+".name",k,18,y,stacked?panel-38:keyWidth-3,23,13,theme.gray);
                for(int n=0;n<int(parts.size());++n)
                    label(u,id+"."+to_string(n),parts[n],stacked?18:18+keyWidth,y+dy+19*n,stacked?panel-32:avail+6,23,13,theme.ink);
            }
            offset+=dy+std::max(28.f,10+19.f*parts.size());
        }
    }).build();
    float limit=std::max(0.f,offset-area+12);
    if(infoScroll>limit){infoScroll=limit; app::requestUpdate();}
    auto scrollInfo=[this,limit](const core::ScrollEvent& e){infoScroll=std::clamp(infoScroll-wheel(e,65),0.f,limit);};
    u.rect("props.scroll").position(x,top+48).size(panel,area).color(clear).onScroll(scrollInfo)
        .onDrag([this,limit](auto& e){infoScroll=std::clamp(infoScroll-float(e.deltaY)/dpi,0.f,limit);})
        .cursor(eui::CursorShape::Arrow).build();
    if(limit>0){
        float length=std::max(18.f,area*area/(limit+area));
        box(u,"props.bar",width-8,top+48+(area-length)*infoScroll/limit,4,length,theme.track,2);
        u.rect("props.drag").position(width-15,top+48).size(15,area).color(clear).onScroll(scrollInfo)
            .onDrag([=](auto& e){infoScroll=std::clamp(infoScroll+float(e.deltaY)/dpi*limit/(area-length),0.f,limit);}).build();
    }
    if(preview && edited){
        box(u,"preview.bg",x+13,height-56-preview,panel-26,preview-12,theme.paper,8);
        u.image("preview").position(x+20,height-50-preview).size(panel-40,preview-24)
            .texture(edited,generation).fit(eui::ImageFit::Contain).build();
    }
}
} // namespace sprig
