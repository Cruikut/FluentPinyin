#pragma once
#include "link.h"

// One independent, non-activating popup. Never borrow the TSF candidate HWND.
struct ModeIndicator {
    HWND window=nullptr;
    Graphics* canvas=nullptr;
    static constexpr int width=135,height=46,margin=22;
    static constexpr UINT duration=1250;
    ~ModeIndicator(){if(window)DestroyWindow(window);delete canvas;}
    static RECT bounds(RECT area,UINT dpi,int corner){
        int w=MulDiv(width,dpi,96),h=MulDiv(height,dpi,96),gap=MulDiv(margin,dpi,96);
        LONG x=corner&1?area.right-gap-w:area.left+gap;
        LONG y=corner&2?area.bottom-gap-h:area.top+gap;
        return {x,y,x+w,y+h};
    }
    static void draw(Graphics& g,bool cn,bool dark,unsigned accent){
        g.clear(dark?0xff25272b:0xfffafbfc,height);
        auto fg=dark?0xf9fbff:0x202732;
        g.fill({10,8,30,30},7,accent,dark?.32f:.14f);
        g.text(cn?L"中":L"EN",{10,8,30,30},cn?16:13,fg,0,500,1,false,
               cn?L"Microsoft YaHei UI":L"Segoe UI",true);
        g.text(cn?L"中文输入":L"英文输入",{47,0,76,height},15,fg,0,400,1,false,L"Microsoft YaHei UI",true);
    }
    static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
        if(m==WM_NCCREATE)SetWindowLongPtrW(h,GWLP_USERDATA,(LONG_PTR)((CREATESTRUCTW*)l)->lpCreateParams);
        auto self=(ModeIndicator*)GetWindowLongPtrW(h,GWLP_USERDATA);
        if(m==WM_ERASEBKGND)return 1;
        if(m==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
        if(m==WM_NCHITTEST)return HTTRANSPARENT;
        if(m==WM_TIMER&&self&&w==1){self->dismiss();return 0;}
        if(m==WM_PAINT&&self){
            PAINTSTRUCT ps;BeginPaint(h,&ps);
            if(self->canvas)self->canvas->present();
            EndPaint(h,&ps);return 0;
        }
        return DefWindowProcW(h,m,w,l);
    }
    void dismiss(){
        if(!window)return;
        KillTimer(window,1);
        SetWindowPos(window,HWND_NOTOPMOST,-32000,-32000,0,0,SWP_HIDEWINDOW|SWP_NOACTIVATE);
        delete canvas;canvas=nullptr;
    }
    void show(bool cn,const Options& opt){
        if(opt.modeCorner>=4){dismiss();return;}
        HWND fg=GetForegroundWindow();
        MONITORINFO mi{sizeof(mi)};
        auto monitor=MonitorFromWindow(fg,MONITOR_DEFAULTTOPRIMARY);
        if(!GetMonitorInfoW(monitor,&mi))return;
        auto area=mi.rcWork;
        if(!window){
            WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandleW(nullptr);
            wc.hIcon=LoadIconW(wc.hInstance,MAKEINTRESOURCEW(101));
            wc.lpszClassName=indicatorClassName();RegisterClassW(&wc);
            window=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST|WS_EX_NOACTIVATE|WS_EX_TRANSPARENT,
                wc.lpszClassName,L"",WS_POPUP,area.left,area.top,1,1,nullptr,nullptr,wc.hInstance,this);
            if(!window)return;
            DWORD corner=2;DwmSetWindowAttribute(window,33,&corner,sizeof(corner));
        }
        if(!canvas){canvas=new Graphics;canvas->init(window);}
        if(!IsWindowVisible(window)||MonitorFromWindow(window,MONITOR_DEFAULTTONEAREST)!=monitor)
            SetWindowPos(window,nullptr,area.left,area.top,1,1,SWP_NOACTIVATE|SWP_NOZORDER|SWP_HIDEWINDOW);
        UINT dpi=GetDpiForWindow(window);
        auto r=bounds(area,dpi,opt.modeCorner);
        if(!canvas->resize(r.right-r.left,r.bottom-r.top,float(dpi))){dismiss();return;}
        DWORD light=1,cb=4;
        RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",L"AppsUseLightTheme",RRF_RT_REG_DWORD,nullptr,&light,&cb);
        BOOL dark=light==0;DwmSetWindowAttribute(window,20,&dark,sizeof(dark));
        draw(*canvas,cn,dark,opt.markerColor(dark));
        SetWindowTextW(window,cn?L"中文输入":L"英文输入");
        SetWindowPos(window,HWND_TOPMOST,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_NOACTIVATE|SWP_SHOWWINDOW);
        canvas->present();
        if(!SetTimer(window,1,duration,nullptr))dismiss();
    }
};
