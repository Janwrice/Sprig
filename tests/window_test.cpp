// SPDX-License-Identifier: MIT
#include "app.hpp"
#include "branding.hpp"
#include "platform.hpp"
#include <cmath>
#include <cstdlib>
#include <fstream>
#ifdef _WIN32
#include "frame_checks.hpp"
#else
#include <GLFW/glfw3.h>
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
    static fs::path large;
    static double stageStarted=started;
    static std::uint64_t revision=0;
    auto fail=[&](const char* error) {
        std::ofstream(fs::u8path(a.options.profile)/"window.log")<<"Stage "<<stage<<": "<<error<<"\n";
        return -stage-10;
    };
    auto click=[&](const char* id){
        auto p=ui.find(id);
        if(!p || !p->onClick) return false;
        p->onClick();return true;
    };
    auto clickHeart=[&]{
        auto thumb=ui.find("thumb.0");
        if(!thumb || !thumb->onRelease) return false;
        eui::PointerEvent e;
        e.action=eui::PointerAction::Release;
        e.x=106*a.dpi;e.y=14*a.dpi;
        thumb->onRelease(e,{0,0,120*a.dpi,120*a.dpi});
        return true;
    };
    auto press=[&](Key key,bool ctrl=false){
        eui::KeyEvent k; k.key=key;k.modifiers.control=ctrl;k.modifiers.super=ctrl;
        a.key(k);
    };
    auto captureStage=[&](const char* name){
        if(std::getenv("SPRIG_TEST_SHOTS")){
            const auto path=fs::u8path(a.options.profile)/(string(name)+"-"+to_string(std::uint64_t(started*1000))+".png");
            snapshot(path.u8string());
        }
    };
    auto disabled=[&](const char* id){
        auto node=ui.find(id);
        return node && node->disabled && !node->onClick;
    };
    auto separated=[&](const char* left,const char* right){
        auto l=ui.find(left),r=ui.find(right);
        return l && r && l->x+l->width.value<=r->x;
    };
    if(now()-started>25) return fail("timeout");
    if(!a.library.ready || a.library.busy) return 0;
    if(stage==0){
        if(a.library.photos().empty() || a.images.busy()) return 0;
        if(humanSize(1024)!="1.0 KiB" || humanSize(1048576)!="1.00 MiB" ||
           humanSize(1572864)!="1.50 MiB" || humanSize(1350000)!="1.29 MiB")
            return fail("file size precision");
        auto add=ui.find("add");
        if(!add || add->color.a!=0 || add->color.r!=add->hoverColor.r ||
           add->color.g!=add->hoverColor.g || add->color.b!=add->hoverColor.b ||
           add->hoverColor.a<=0 || add->hoverColor.a>.12f) return fail("hover should fade one light tint");
#ifdef _WIN32
        static frame_test::Probe frame;
        if(auto error=frame.check(a,ui)) return fail(error);
        if(!frame.complete()) return 0;
#endif
        if(!ui.find("thumb.0.image")) return fail("missing thumbnail");
        auto icon=ui.find("theme.i");
        if(!icon || !icon->gpuImage || icon->gpuImage->descriptor().width!=std::lround(18*a.dpi))
            return fail("icon was not rasterized at the display resolution");
        auto thumb=ui.find("thumb.0.image")->gpuImage;
        if(!thumb || thumb->descriptor().width!=thumb->descriptor().height ||
           thumb->descriptor().width<std::min(320L,std::lround(a.grid.tileSize*a.dpi)))
            return fail("insufficient thumbnail resolution");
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
        if(a.fit*a.dpi>1.0001f) return fail("small photos should not be enlarged");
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
        if(!a.editing || a.tab().turns || !a.tab().info || ui.find("props") || ui.find("preview") ||
           ui.find("rail") || ui.find("next") || ui.find("star")) return fail("editor distractions");
        auto hit=ui.find("canvas.hit");
        if(!hit || !hit->onPress || !hit->onDrag || hit->x!=0 || hit->width.value!=a.width ||
           hit->height.value<a.height-167) return fail("full width editor canvas");
        if(!a.selection){
            if(!disabled("undo") || !disabled("redo") || !disabled("crop.apply") || ui.find("rotate") ||
               !ui.find("turn.l")) return fail("initial edit actions");
            eui::PointerEvent p;
            p.button=eui::PointerButton::Left;
            p.x=(hit->x+hit->width.value/2)*a.dpi;
            p.y=(hit->y+hit->height.value/2)*a.dpi;
            hit->onPress(p,{});
            core::dsl::DragEvent drag;
            drag.x=p.x+34*a.dpi;drag.y=p.y+35*a.dpi;drag.button=p.button;
            hit->onDrag(drag); hit->onRelease(p,{});
            if(!a.selection) return fail("crop handles");
            return 0;
        }
        if(!ui.find("size")) return fail("missing crop dimensions");
        const auto output=ui.find("size")->text;
        press(Key::Y,true);
        if(!a.selection) return fail("disabled redo cleared pending selection");
        press(Key::Enter);
        if(!a.dirty() || a.editor.image().width>=320) return fail("crop");
        if(output!="输出  "+to_string(a.editor.image().width)+" × "+to_string(a.editor.image().height))
            return fail("crop did not match the previewed output dimensions");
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
        if(!click("group") || !click("timeline") || !click("names")) return fail("preferences");
        press(Key::Escape);
        if(!clickHeart()) return fail("thumbnail favorite action");
        a.changeTile(32);
    }else if(stage==9){
        if(a.library.photos().empty() || a.library.photos()[0].favorite!=favorite) return 0;
        if(!ui.find("thumb.0") || !ui.find("thumb.0.name")) return fail("no compact thumbnail/caption");
        if(a.lastTile!=32 || a.grid.gap>2.5f) return fail("wrong tile size or gap");
        eui::PointerEvent e;
        e.action=eui::PointerAction::Release;
        e.x=e.y=16*a.dpi;
        auto edge=32*a.dpi;
        ui.find("thumb.0")->onRelease(e,{0,0,edge,edge});
        if(a.active<0) return fail("center of a 32 px tile must open, not favorite");
        a.prefs.grouped=true; a.prefs.timeline=true; a.changeTile(198);
        press(Key::Escape);
    }else if(stage==10){
        if(!a.grid.grouped || !ui.find("axis") || !ui.find("date.0")) return fail("date view");
        revision=a.library.revision;
        if(!click("theme") || !click("sort") || !click("direction")) return fail("album controls");
        if(!a.prefs.dark || a.prefs.order.key!=SortKey::Name || !a.prefs.order.ascending) return fail("album order/theme");
        a.prefs.dark=a.prefs.showNames=a.prefs.order.ascending=false;
        a.prefs.order.key=SortKey::Modified;
        a.loadSettings();
        if(!a.prefs.dark || !a.prefs.showNames || a.prefs.order.key!=SortKey::Name || !a.prefs.order.ascending)
            return fail("saved preferences");
    }else if(stage==11){
        if(a.library.revision<=revision) return 0;
        if(a.grid.grouped || ui.find("axis") || ui.find("jump") || ui.find("date.0") ||
           !a.prefs.grouped || !a.prefs.timeline || !ui.find("thumb.0.name")) return fail("name sort and date settings");
        if(!ui.find("page") || ui.find("page")->color.r>.25f) return fail("dark surface");
        if(!click("settings")) return fail("reopen settings");
    }else if(stage==12){
        if(!ui.find("about.license") || ui.find("about.license")->text.find("MIT")==string::npos)
            return fail("license");
        if(!ui.find("about.name") || ui.find("about.name")->text!=string("枝头 Sprig  ")+sprig::version ||
           !ui.find("link.title") || ui.find("link.title")->text!="github.com/Ltabsyy/Sprig" ||
           !ui.find("link") || !ui.find("link")->onClick) return fail("settings version and repository");
        if(std::getenv("SPRIG_TEST_SHOTS") && now()-stageStarted<.15) return 0;
        captureStage("about");
        if(!click("names") || a.prefs.showNames) return fail("hide filenames");
        press(Key::Escape);
    }else if(stage==13){
        if(ui.find("thumb.0.name") || !click("sort")) return fail("restore time view");
        if(a.prefs.order.key!=SortKey::Modified || !a.prefs.order.ascending) return fail("independent sort direction");
        if(!click("direction") || !click("theme")) return fail("restore settings");
        revision=a.library.revision;
    }else if(stage==14){
        if(a.library.revision<=revision) return 0;
        if(!a.grid.grouped || !ui.find("axis") || !ui.find("date.0") || a.prefs.dark) return fail("time view restored");
        auto window=glfwGetCurrentContext();
        int w=0,h=0,fw=0,fh=0;
        glfwGetWindowSize(window,&w,&h);
        glfwGetFramebufferSize(window,&fw,&fh);
        glfwSetWindowSize(window,int(std::ceil(720*a.dpi*w/fw)),int(std::ceil(485*a.dpi*h/fh)));
    }else if(stage==15){
        if(now()-stageStarted<.2) return 0;
        auto title=ui.find("album"),sort=ui.find("sort"),direction=ui.find("direction"),refresh=ui.find("refresh");
        if(!title || !sort || !direction || !refresh || title->x+title->width.value>sort->x ||
           sort->x+sort->width.value>direction->x || direction->x+direction->width.value>refresh->x)
            return fail("overlapping compact toolbar");
        if(!click("collapse")) return fail("collapse sidebar");
    }else if(stage==16){
        auto sun=ui.find("theme"),settings=ui.find("settings"),view=ui.find("view");
        if(!sun || !settings || !view || sun->y+sun->height.value>settings->y ||
           view->y+view->height.value>sun->y) return fail("overlapping sidebar");
        if(!click("collapse")) return fail("expand sidebar");
        // Render a real high-resolution fixture, then check the front buffer.
        // A GPU resource may be present in the layout but rejected by EUI.
        large=fs::u8path(a.options.profile)/("large-"+to_string(std::uint64_t(now()*1e6))+".png");
        Bitmap solid{3840,2160,vector<unsigned char>(3840*2160*4,255)};
        for(std::size_t i=0;i<solid.rgba.size();i+=4){
            solid.rgba[i]=19; solid.rgba[i+1]=134; solid.rgba[i+2]=90;
        }
        if(!savePngCopy(solid,large.u8string())) return fail("large preview fixture");
        auto order=std::make_shared<vector<Photo>>();
        order->push_back({large.u8string()});
        order->push_back(a.library.photos().front());
        a.open({large.u8string(),order,0});
    }else if(stage==17){
        if(!a.images.current.loaded) return 0;
        if(!a.images.current.reduced || !ui.find("photo") ||
           ui.find("photo")->gpuImage!=a.images.current.reduced) return fail("filtered preview");
        auto canvas=ui.find("canvas.hit");
        if(!canvas || !disabled("prev") || !separated("prev","position") || !separated("position","next") ||
           !separated("next","info") || !separated("edit","star") || !separated("star","less.zoom"))
            return fail("compact navigation");
        for(auto id:{"prev","next","star"}) if(ui.find(id)->y<canvas->y+canvas->height.value)
            return fail("navigation covers the photo");
    }else if(stage==18){
        if(now()-stageStarted<.16) return 0;
        captureStage("compact-navigation");
        auto capture=large;
        capture.replace_extension(".screen.png");
        if(!snapshot(capture.u8string())) return fail("capture preview");
        auto screen=decode(capture.u8string());
        fs::remove(capture);
        if(!screen) return fail("decode preview");
        auto at=(std::size_t(screen.height/2)*screen.width+screen.width/2)*4;
        if(std::abs(screen.rgba[at]-19)>1 || std::abs(screen.rgba[at+1]-134)>1 ||
           std::abs(screen.rgba[at+2]-90)>1) return fail("blank or incorrect filtered preview");
        press(Key::Digit1);
    }else if(stage==19){
        static bool stepped=false;
        if(!a.images.current.loaded) return 0;
        if(!stepped){
            if(!ui.find("photo") || ui.find("photo")->gpuImage!=a.images.current.texture ||
               std::abs(a.fit*a.dpi*a.tab().zoom-1)>0.0001f) return fail("original pixels at 100%");
            if(!click("next") || a.tab().index!=1 || a.tab().path!=a.library.photos().front().path)
                return fail("next photo");
            stepped=true;
            return 0;
        }
        if(a.tab().index==1){
            if(!disabled("next") || !click("prev") || a.tab().index!=0 || a.tab().path!=large.u8string())
                return fail("previous photo");
            return 0;
        }
        fs::remove(large);
        if(!click("back") || a.viewing) return fail("return to album");
    }else if(stage==20){
        if(!ui.find("thumb.0") || !ui.find("sort")) return fail("album after return");
        if(ui.find("sort.tip") || !ui.find("refresh")->onHoverChanged) return fail("album hints");
        a.expires=0;
        ui.find("refresh")->onHoverChanged(true);
    }else if(stage==21){
        if(!ui.find("hint") || ui.find("hint")->y<ui.find("refresh")->y+ui.find("refresh")->height.value){
            if(now()-stageStarted<1.5) return 0;
            return fail("hint overlaps refresh");
        }
        if(now()-stageStarted<.65) return 0;
        captureStage("compact-hint");
        ui.find("refresh")->onHoverChanged(false);
        auto entry=ui.find("thumb.0");
        eui::PointerEvent e;
        e.action=eui::PointerAction::Release;e.x=e.y=50;
        entry->onRelease(e,{0,0,120,120});
    }else if(stage==22){
        if(!a.images.current.loaded || now()-stageStarted<.2) return 0;
        if(a.isFavorite()!=favorite) return fail("favorite state after reopening");
        if(!ui.find("info.t") || !ui.find("edit.t") || !ui.find("star.t") || !ui.find("rotate") ||
           !separated("star","less.zoom") || !separated("edit","star")) return fail("compact footer");
        captureStage("compact-view");
        if(!click("info") || !click("edit")) return fail("compact edit");
    }else if(stage==23){
        if(now()-stageStarted<.15) return 0;
        if(!disabled("undo") || !disabled("redo") || ui.find("rotate") ||
           !ui.find("tool.move.t") || !separated("turn.l","cancel.edit") || ui.find("props") ||
           !separated("crop.desc","less.zoom")) return fail("compact edit toolbar");
        captureStage("compact-editor");
        if(!click("tool.pen") || !click("turn.l")) return fail("pen and editor rotate");
    }else if(stage==24){
        if(now()-stageStarted<.12) return 0;
        if(!separated("brush","brush.size") || !separated("brush.size","less.zoom") ||
           ui.find("brush")->width.value<40) return fail("compact brush toolbar");
        captureStage("compact-pen");
        if(!disabled("redo") || !click("undo")) return fail("active undo");
    }else if(stage==25){
        if(!disabled("undo") || !click("redo")) return fail("active redo");
    }else if(stage==26){
        if(!click("undo") || !click("cancel.edit")) return fail("leave clean editor");
    }else if(stage==27){
        if(!ui.find("rail") || !ui.find("props")) return fail("restore viewer panels");
        if(!click("back")) return fail("leave compact viewer");
    }else if(stage==28){
        if(a.library.folders().empty()) return fail("missing folder");
        auto id="dir"+to_string(a.library.folders().front().id);
        if(!click(id.c_str())) return fail("select album");
    }else if(stage==29){
        auto id="dir"+to_string(a.library.folders().front().id);
        auto row=ui.find(id),more=ui.find(id+".more");
        if(!row || !more || !ui.find("all") || row->color.g!=theme.mint.g || row->width.value!=ui.find("all")->width.value ||
           more->x+more->width.value>row->x+row->width.value || ui.find(id+".remove"))
            return fail("selected album must include the management button");
        if(!click((id+".more").c_str()) || a.modal!=Modal::ManageAlbum) return fail("album management");
    }else if(stage==30){
        if(now()-stageStarted<.12) return 0;
        captureStage("manage-album");
        auto field=ui.find("album.name.hit");
        if(!field || !field->onTextInput || !field->onKeyEvent || !ui.isFocused("album.name.hit"))
            return fail("album input focus");
        core::TextInputEvent name;
        name.text="海边的夏天";
        field->onTextInput(name);
        if(a.albumName!=name.text || !field->onKeyEvent({Key::Enter}) || a.modal!=Modal::None)
            return fail("rename album with Enter");
    }else if(stage==31){
        if(a.library.folders().front().name!="海边的夏天" || now()-stageStarted<.15) return 0;
        auto row="dir"+to_string(a.library.folders().front().id);
        if(!ui.find("album") || !ui.find(row+".name") ||
           ui.find("album")->text!="海边的夏天" || ui.find(row+".name")->text!="海边的夏天")
            return fail("display album name");
        captureStage("renamed-album");
        while(!a.tabs.empty()) a.closeTab(a.active);
        a.activate(-1);
    }else if(stage==32){
        if(now()-stageStarted<.15) return 0;
        auto btn=ui.find("choose"),icon=ui.find("choose.i"),title=ui.find("choose.t");
        if(!btn || !icon || !title || title->x-icon->x-icon->width.value<6 ||
           std::abs((icon->x-btn->x)-(btn->x+btn->width.value-title->x-measure("选择文件",14,550)))>1.1f)
            return fail("unbalanced choose button");
        captureStage("compact-empty");
        if(!click("back")) return fail("leave empty viewer");
    }else if(stage==33){
        if(!click("date.0") || a.modal!=Modal::Date) return fail("open calendar");
    }else if(stage==34){
        if(!click("period0next") || a.datePrefix.size()!=4) return fail("calendar year");
    }else if(stage==35){
        if(!click("period0next") || a.datePrefix.size()!=7) return fail("calendar month");
    }else if(stage==36){
        if(ui.find("period0next") || !click("period0") || a.jump!=0 || a.modal!=Modal::None)
            return fail("jump to first date");
    }else if(stage==37){
        if(a.jump!=-1 || a.flash!=a.library.photos().front().path || !ui.find("thumb.0"))
            return fail("calendar jump target");
        auto dir=ui.find("dir"+to_string(a.library.folders().front().id));
        if(!dir || !dir->onContextMenu) return fail("album context action");
        dir->onContextMenu({},{});
    }else if(stage==38){
        if(a.modal!=Modal::ManageAlbum || !click("album.reset") || a.albumName!=a.managedFolder.folderName() ||
           !click("album.save")) return fail("restore folder name");
    }else if(stage==39){
        const auto& f=a.library.folders().front();
        if(f.name!=f.folderName()) return 0;
        if(!click(("dir"+to_string(f.id)+".more").c_str())) return fail("reopen album manager");
    }else if(stage==40){
        if(!click("folder.remove") || a.modal!=Modal::Remove) return fail("confirm removal");
    }else if(stage==41){
        if(!click("cancel") || a.library.folders().empty()) return fail("cancel album removal");
        ui.find("thumb.0")->onHoverChanged(true);
    }else if(stage==42){
        if(now()-stageStarted<.15) return 0;
        if(!ui.find("thumb.0.heart") || ui.find("thumb.0.shade")) return fail("thumbnail heart");
        captureStage("thumbnail-heart");
        if(!clickHeart()) return fail("toggle thumbnail heart");
    }else if(stage==43){
        if(a.library.photos().front().favorite==favorite) return 0;
        if(!ui.find("thumb.0.heart") || !clickHeart()) return fail("toggle favorite back");
    }else if(stage==44){
        if(a.library.photos().front().favorite!=favorite) return 0;
        if(!ui.find("thumb.0.heart")) return fail("lost hover when updating favorite");
        std::ofstream(fs::u8path(a.options.profile)/"window.log")<<"PASS\n";
        return 1;
    }
    stageStarted=now(); ++stage; requestUpdate(); return 0;
}
} // namespace app
