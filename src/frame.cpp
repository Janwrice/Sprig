// SPDX-License-Identifier: GPL-3.0-or-later
#include "app.hpp"

#ifdef _WIN32
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <GLFW/glfw3.h>
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>

namespace sprig {
namespace {
constexpr UINT_PTR frameId=1;
constexpr int buttons[]={HTMINBUTTON,HTMAXBUTTON,HTCLOSE};

bool isButton(int part){
    return part==HTMINBUTTON || part==HTMAXBUTTON || part==HTCLOSE;
}

void fitMaximized(HWND window,RECT& client){
    const UINT dpi=GetDpiForWindow(window);
    client.top+=GetSystemMetricsForDpi(SM_CYSIZEFRAME,dpi)+GetSystemMetricsForDpi(SM_CXPADDEDBORDER,dpi);
    MONITORINFO monitor{sizeof monitor};
    if(!GetMonitorInfoW(MonitorFromRect(&client,MONITOR_DEFAULTTONEAREST),&monitor)) return;
    RECT visible{};
    if(IntersectRect(&visible,&client,&monitor.rcWork)) client=visible;

    // On the monitor with an auto-hidden taskbar keep its activation strip free.
    APPBARDATA bar{sizeof bar};
    if(!(SHAppBarMessage(ABM_GETSTATE,&bar)&ABS_AUTOHIDE)) return;
    for(UINT edge=ABE_LEFT;edge<=ABE_BOTTOM;++edge){
        bar.uEdge=edge;
        bar.rc=monitor.rcMonitor;
        if(!SHAppBarMessage(ABM_GETAUTOHIDEBAREX,&bar)) continue;
        switch(edge){
            case ABE_TOP: ++client.top; break;
            case ABE_LEFT: ++client.left; break;
            case ABE_RIGHT: --client.right; break;
            case ABE_BOTTOM: --client.bottom; break;
        }
    }
}

// Use the very same logical rectangles as EUI. Native cursor coordinates are
// signed physical pixels, including for monitors to the left of the primary.
int hitTest(HWND window,const WindowFrame& frame,POINT p){
    RECT client{};
    GetClientRect(window,&client);
    if(!PtInRect(&client,p)) return HTNOWHERE;
    const float scale=GetDpiForWindow(window)/96.f;
    float x=p.x/scale,y=p.y/scale,right=(client.right-p.x)/scale;
    if(y<5 && !IsZoomed(window)){
        if(x<12) return HTTOPLEFT;
        if(right<=12) return HTTOPRIGHT;
        return HTTOP;
    }
    if(y<WindowFrame::buttonHeight){
        for(int i=2;i>=0;--i)
            if(right<=(3-i)*WindowFrame::buttonWidth) return buttons[i];
    }
    if(y>=WindowFrame::barHeight || frame.modal ||
       frame.side.contains(x,y) || frame.controls.contains(x,y)) return HTCLIENT;
    return HTCAPTION;
}

void highlight(WindowFrame& frame,int part){
    int next=isButton(part)?part:0;
    if(next!=frame.hot){
        frame.hot=next;
        app::requestUpdate();
    }
}

LRESULT CALLBACK frameProc(HWND window,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR data){
    auto& frame=*reinterpret_cast<WindowFrame*>(data);
    POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
    switch(msg){
    case WM_NCCALCSIZE:{
        // Preserve the system sizing borders on both sides and the bottom.
        auto& client=wp?reinterpret_cast<NCCALCSIZE_PARAMS*>(lp)->rgrc[0]:*reinterpret_cast<RECT*>(lp);
        LONG top=client.top;
        DefSubclassProc(window,msg,wp,lp);
        client.top=top;
        if(IsZoomed(window)) fitMaximized(window,client);
        return 0;
    }
    case WM_SYSCOMMAND:
        // GLFW normally suppresses the Alt key menu. Preserve Alt+Space.
        if((wp&0xfff0)==SC_KEYMENU && lp==VK_SPACE)
            return DefWindowProcW(window,msg,wp,lp);
        break;
    case WM_NCHITTEST:{
        ScreenToClient(window,&p);
        int part=hitTest(window,frame,p);
        if(part!=HTNOWHERE) return part;
        break;
    }
    case WM_NCMOUSEMOVE:
        if(!frame.pressed){
            if(isButton(int(wp)) && !frame.hot){
                TRACKMOUSEEVENT track{sizeof track,TME_LEAVE|TME_NONCLIENT,window,0};
                TrackMouseEvent(&track);
            }
            highlight(frame,int(wp));
        }
        break; // Let the shell handle the HTMAXBUTTON hover for Snap Layouts.
    case WM_NCMOUSELEAVE:
        if(!frame.pressed) highlight(frame,0);
        break;
    case WM_NCLBUTTONDOWN:
    case WM_NCLBUTTONDBLCLK:
        if(isButton(int(wp))){
            SetCapture(window);
            frame.pressed=frame.hot=int(wp);
            app::requestUpdate();
            return 0;
        }
        break;
    case WM_MOUSEMOVE:
        if(frame.pressed){
            highlight(frame,hitTest(window,frame,p)==frame.pressed?frame.pressed:0);
            return 0;
        }
        highlight(frame,0);
        break;
    case WM_NCLBUTTONUP:
    case WM_LBUTTONUP:
        if(frame.pressed){
            if(msg==WM_NCLBUTTONUP) ScreenToClient(window,&p);
            int down=frame.pressed;
            bool activate=hitTest(window,frame,p)==down;
            frame.pressed=frame.hot=0;
            if(GetCapture()==window) ReleaseCapture();
            app::requestUpdate();
            if(activate){
                // SC_CLOSE still goes through Sprig's regular unsaved edits guard.
                WPARAM command=down==HTCLOSE?SC_CLOSE:down==HTMINBUTTON?SC_MINIMIZE:
                    IsZoomed(window)?SC_RESTORE:SC_MAXIMIZE;
                SendMessageW(window,WM_SYSCOMMAND,command,0);
            }
            return 0;
        }
        break;
    case WM_CANCELMODE:
    case WM_CAPTURECHANGED:
        if(frame.pressed){
            frame.pressed=frame.hot=0;
            app::requestUpdate();
        }
        break;
    case WM_NCDESTROY:
        RemoveWindowSubclass(window,frameProc,id);
        frame.native=nullptr;
        break;
    }
    return DefSubclassProc(window,msg,wp,lp);
}
} // namespace

WindowFrame::WindowFrame(){
    auto context=glfwGetCurrentContext();
    if(!context) return;
    HWND window=glfwGetWin32Window(context);
    if(!window || !SetWindowSubclass(window,frameProc,frameId,reinterpret_cast<DWORD_PTR>(this))) return;
    native=window;
    // DWMWA_BORDER_COLOR / DWMWA_COLOR_NONE. Unsupported on older Windows.
    constexpr COLORREF none=0xfffffffe;
    DwmSetWindowAttribute(window,34,&none,sizeof none);
    RECT outer{};
    POINT origin{};
    GetWindowRect(window,&outer);
    ClientToScreen(window,&origin);
    // Shed the original non-client top inset before the first visible frame.
    SetWindowPos(window,nullptr,0,0,outer.right-outer.left,outer.bottom-origin.y,
                 SWP_FRAMECHANGED|SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
}
WindowFrame::~WindowFrame(){
    if(native) RemoveWindowSubclass(static_cast<HWND>(native),frameProc,frameId);
}

void WindowFrame::paint(Ui& u,float width){
    if(!native) return;
    const bool zoomed=IsZoomed(static_cast<HWND>(native));
    const char* glyphs[]={
        "M3 8.5h10",
        zoomed?"M3.5 5.5h7v7h-7z M5.5 5.5v-2h7v7h-2":"M3.5 3.5h9v9h-9z",
        "M3 3l10 10M13 3L3 13"
    };
    for(int i=0;i<3;++i){
        string id="frame."+to_string(i);
        float x=width-(3-i)*buttonWidth;
        bool hover=hot==buttons[i],down=hover && pressed==hot;
        if(hover){
            Color bg=i==2?rgb(down?0xa4261a:0xc42b1c):rgb(down?0xdce6e0:0xeaf0ed);
            box(u,id+".bg",x,0,buttonWidth,buttonHeight,bg);
        }
        string svg=R"(<svg xmlns="http://www.w3.org/2000/svg" width="32" height="32" viewBox="0 0 16 16"><path fill="none" stroke="white" stroke-width="1.1" d=")";
        svg+=glyphs[i];
        svg+=R"("/></svg>)";
        u.svg(id).source(svg).position(x+(buttonWidth-16)/2,(buttonHeight-16)/2)
            .size(16,16).tint(hover && i==2?white:ink).build();
    }
}
} // namespace sprig
#else
namespace sprig {
WindowFrame::WindowFrame()=default;
WindowFrame::~WindowFrame()=default;
void WindowFrame::paint(Ui&,float){}
} // namespace sprig
#endif
