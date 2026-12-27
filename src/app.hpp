// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "images.hpp"
#include "editor.hpp"
#include "layout.hpp"
#include "eui/dsl_app.h"
#include "eui/platform.h"
#include <chrono>
#include <filesystem>

namespace sprig {
using std::string;
using std::vector;
using std::to_string;
using Ui = eui::Ui;
using Color = eui::Color;
using Action = std::function<void()>;
namespace fs = std::filesystem;
constexpr Color rgb(unsigned c,float a=1) {
    return {float((c>>16)&255)/255,float((c>>8)&255)/255,float(c&255)/255,a};
}
constexpr Color green=rgb(0x107851),mint=rgb(0xdff1e8),paper=rgb(0xf5f8f6),ink=rgb(0x1c3028),
    gray=rgb(0x697d73),line=rgb(0xe3ebe6),white=rgb(0xffffff),clear=rgb(0,0),red=rgb(0xc34548);
using Align = eui::HorizontalAlign;
void box(Ui&,const string&,float x,float y,float w,float h,Color c,float r=0);
float measure(const string& text,float size,int weight=400);
void label(Ui&,const string&,const string&,float x,float y,float w,float h,float size=14,Color c=ink,int weight=400,Align align=Align::Left);
void icon(Ui&,const string&,const string&,float x,float y,float size,Color color=ink);
enum Style { Normal, Selected, Primary, Danger, Soft };
void button(Ui&,const string& id,const string& glyph,const string& text,float x,float y,float w,float h,Action,Style style=Normal);
void slider(Ui&,const string& id,float x,float y,float w,float value,std::function<void(float)> change);
double now();
float wheel(const core::ScrollEvent&,float step);
struct Tab {
    string path;
    std::shared_ptr<const vector<Photo>> list;
    int index=-1, turns=0;
    float zoom=1, dx=0, dy=0;
    bool info=false;
    void reset(){ zoom=1; dx=dy=0; }
};
struct Options {
    string profile, snapshot;
    vector<string> files, folders;
    bool properties=false, continuous=false, edit=false;
};
enum class Modal { None, Settings, Remove, Unsaved, Date };
enum class Tool { Move, Crop, Pen, Mosaic };
struct Crop {
    float x=0,y=0,w=0,h=0;
    explicit operator bool() const {return w>=1 && h>=1;}
};

struct WindowFrame {
    struct Area {
        float x=0, y=0, w=0, h=0;
        bool contains(float px,float py) const {return px>=x && px<x+w && py>=y && py<y+h;}
    };
    static constexpr float buttonWidth=46, buttonHeight=38, barHeight=60;
    Area side, controls;
    bool modal=false;
    void* native=nullptr;
    int hot=0, pressed=0;
    WindowFrame();
    ~WindowFrame();
    WindowFrame(const WindowFrame&)=delete;
    WindowFrame& operator=(const WindowFrame&)=delete;
    float inset() const {return native?3*buttonWidth:0;}
    void paint(Ui&,float width);
};

struct Sprig {
    explicit Sprig(const Options&);
    ~Sprig();
    void compose(Ui&,const eui::Screen&);
    void sidebar(Ui&);
    void dialog(Ui&);
    void album(Ui&);
    void calendar(Ui&);
    void viewer(Ui&);
    void tabsBar(Ui&);
    void canvas(Ui&,float w,float h,float top);
    void properties(Ui&,float panel);
    void tools(Ui&);
    void welcome(Ui&,bool files);
    void notice(string);
    void key(const eui::KeyEvent&);
    void saveSettings();
    void loadSettings();
    void toggleSide();
    void changeTile(int size);
    void browse(int root,bool favorites);
    void reveal(int index);
    void pick(bool folder);
    void receive(vector<string> paths);
    void drop(const eui::FileDropEvent& event){
        if(modal==Modal::None) check([this,paths=event.paths]{receive(paths);});
    }
    void open(Tab tab);
    void activate(int n);
    void closeTab(int n);
    void step(int dir);
    void favorite();
    bool isFavorite() const;
    void check(Action next);
    bool closing();
    void edit();
    bool save();
    void finish();
    void rotate(int n);
    void zoom(float factor,float x=0,float y=0);
    void undo(bool redo);
    void applyCrop();
    void setTool(Tool);
    Tab& tab(){return tabs[active];}
    bool dirty()const {return editing && (editor.dirty() || bool(selection));}
    WindowFrame frame;
    Options options;
    Library library;
    Images images;
    float width=0,height=0,rail=0,dpi=1,folderScroll=0;
    bool collapsed=false, grouped=true, timeline=true, viewing=false;
    int root=0, tile=198;
    bool favorites=false, focusSearch=false;
    string query, message;
    double expires=0;
    Modal modal=Modal::None;
    Folder removing;
    Action after;
    Layout grid;
    int columns=1, lastTile=0, jump=-1;
    std::uint64_t lastRevision=~std::uint64_t{0};
    float scroll=0,prevH=0,viewH=0;
    string datePrefix, hovered, flash;
    float dateScroll=0;
    double highlightEnd=0;
    vector<Tab> tabs;
    std::unordered_map<string,bool> starEdits;
    int active=-1, firstTab=0, gifFrame=0;
    double gifTime=0, lastClick=0;
    float infoScroll=0, fit=1;
    bool editing=false;
    Tool tool=Tool::Move;
    Editor editor;
    Texture edited;
    bool changed=false;
    std::uint64_t generation=0;
    Crop selection, start;
    float startX=0,startY=0,brush=20;
    int handles=0;
    std::uint32_t paint=0xea5142;
};
} // namespace sprig
