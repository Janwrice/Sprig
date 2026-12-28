// SPDX-License-Identifier: MIT
#include "app.hpp"
#include <fstream>
#ifdef _WIN32
#include "frame_checks.hpp"
#endif

// Run the same app and GPU path as the product. Exercise the callbacks actually
// attached to EUI nodes; this executable only uses the dedicated fixture profile.
namespace app {
int probe(sprig::Sprig& a,eui::Ui& ui){
    using namespace sprig;
    using Key=eui::InputKey;
    static const auto started=now();
    static int stage=0;
    static bool favorite=false;
    auto fail=[&](const char* error) {
        std::ofstream(fs::u8path(a.options.profile)/"window.log")<<"Stage "<<stage<<": "<<error<<"\n";
        return -stage-10;
    };
    auto click=[&](const char* id){
        auto p=ui.find(id);
        if(!p || !p->onClick) return false;
        p->onClick();return true;
    };
    auto press=[&](Key key,bool ctrl=false){
        eui::KeyEvent k; k.key=key;k.modifiers.control=ctrl;k.modifiers.super=ctrl;
        a.key(k);
    };
    if(now()-started>15) return fail("timeout");
    if(!a.library.ready || a.library.busy) return 0;
    if(stage==0){
        if(a.library.photos().empty() || a.images.busy()) return 0;
#ifdef _WIN32
        static frame_test::Probe frame;
        if(auto error=frame.check(a,ui)) return fail(error);
        if(!frame.complete()) return 0;
#endif
        if(!ui.find("thumb.0.image")) return fail("missing thumbnail");
        auto target=ui.find("thumb.0");
        if(!target || !target->onRelease) return fail("missing open action");
        eui::PointerEvent e;
        e.action=eui::PointerAction::Release;e.x=e.y=60;
        target->onRelease(e,{0,0,120,120});
    }else if(stage==1){
        if(a.active<0) return fail("no tab");
        if(!a.images.current.loaded) return 0;
#ifdef _WIN32
        frame_test::Window window(a.dpi);
        for(auto id:{"tab.0","tab.0.close","tab.new"})
            if(!window.clientControl(ui,id)) return fail(id);
#endif
        if(!ui.find("photo") || !a.images.current.texture || a.images.current.info.width!=320) return fail("oriented photo");
        if(!click("info")) return fail("properties");
    }else if(stage==2){
        if(!ui.find("meta.title") || !ui.find("data.7.0") || a.images.current.exif.fields.empty()) return fail("metadata missing");
        auto info=a.tab().info;
        press(Key::M);
        if(a.editing || info!=a.tab().info) return fail("unexpected M shortcut");
        favorite=a.isFavorite();
        if(!click("star")) return fail("favorite");
        press(Key::R);press(Key::Equal);
        if(a.tab().turns!=1 || a.tab().zoom<=1) return fail("view transforms");
        if(!click("edit")) return fail("editor");
    }else if(stage==3){
        if(!a.editing || a.tab().turns || !ui.find("preview")) return fail("edit preview");
        auto hit=ui.find("canvas.hit");
        if(!hit || !hit->onPress || !hit->onDrag) return fail("canvas");
        eui::PointerEvent p;
        p.button=eui::PointerButton::Left;
        p.x=(a.rail+(a.width-a.rail-std::min(270.f,(a.width-a.rail)*.39f))/2)*a.dpi;
        p.y=(146+(a.height-146-56)/2)*a.dpi;
        hit->onPress(p,{});
        core::dsl::DragEvent drag;
        drag.x=p.x+34*a.dpi;drag.y=p.y+35*a.dpi;drag.button=p.button;
        hit->onDrag(drag); hit->onRelease(p,{});
        if(!a.selection) return fail("crop handles");
        press(Key::Enter);
        if(!a.dirty() || a.editor.image().width>=320) return fail("crop");
        press(Key::Z,true);
        if(a.dirty() || a.editor.image().width!=320) return fail("undo");
        press(Key::Y,true);
        if(!a.dirty()) return fail("redo");
#ifdef _WIN32
        if(!frame_test::Window(a.dpi).clickClose() || a.modal!=Modal::Unsaved)
            return fail("custom close bypassed dirty guard");
#else
        if(a.closing()) return fail("dirty guard");
#endif
    }else if(stage==4){
        if(!ui.find("discard") || a.modal!=Modal::Unsaved) return fail("exit dialog");
        press(Key::Escape);press(Key::W,true);
    }else if(stage==5){
        if(!click("discard") || a.active!=-1 || a.editing) return fail("discard & close");
    }else if(stage==6){
        if(!click("all")) return fail("return");
    }else if(stage==7){
        if(a.library.photos().empty() || a.library.photos()[0].favorite==favorite) return 0;
        if(!click("settings")) return fail("settings");
    }else if(stage==8){
        if(!ui.find("about.license") || ui.find("about.license")->text.find("MIT License")==std::string::npos)
            return fail("settings license");
        if(!click("group") || !click("timeline")) return fail("preferences");
        press(Key::Escape);
        a.library.favorite(a.library.photos()[0].path);
        a.changeTile(32);
    }else if(stage==9){
        if(a.library.photos().empty() || a.library.photos()[0].favorite!=favorite) return 0;
        if(!ui.find("thumb.0")) return fail("no compact thumbnail");
        if(a.lastTile!=32) return fail("wrong tile size");
        eui::PointerEvent e;
        e.action=eui::PointerAction::Release;
        e.x=e.y=16*a.dpi;
        auto edge=32*a.dpi;
        ui.find("thumb.0")->onRelease(e,{0,0,edge,edge});
        if(a.active<0) return fail("center of a 32 px tile must open, not favorite");
        a.grouped=true; a.timeline=true; a.changeTile(198);
        std::ofstream(fs::u8path(a.options.profile)/"window.log")<<"PASS\n";
        return 1;
    }
    ++stage; requestUpdate(); return 0;
}
} // namespace app
