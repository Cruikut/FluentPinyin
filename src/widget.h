#pragma once
#include "link.h"
#include <algorithm>
#include <commctrl.h>
#include "vector_icon.h"

// A separate no-activate tool window. It never owns a composition, timer or
// background thread. Only a mode change, hover, DPI or display change repaints it.
struct QuickBar{
    static constexpr int height=34,grip=16,gripHover=-2;
    static constexpr UINT action=WM_APP+76;
    HWND window=nullptr,host=nullptr,tips=nullptr;
    Graphics* canvas=nullptr;
    Options* prefs=nullptr;
    bool cn=true,punct=true,dark=false,dragging=false,placing=false,mica=false;
    int style=0,themeMode=-1,appliedTransparency=0;
    POINT grab{};
    int hover=-1,pressed=-1;
    ~QuickBar(){close();}
    static int width(int layout){return layout==0?148:layout==1?180:188;}
    static Box button(int i,int layout){
        // language, punctuation, input, phrases, menu
        constexpr float left[][6]={{grip,47,79,112,112,144},{grip,47,79,112,144,176},{grip,66,143,143,143,184}};
        float x=left[layout][i];return {x,0,left[layout][i+1]-x,height};
    }
    static void marks(Graphics& g,Box b,unsigned c,bool full){
        float cx=b.x+b.w/2,cy=b.mid();
        if(full){
            float x=cx-4.6f,y=cy-2.6f;
            int l=nearest(x*g.scale),t=nearest(y*g.scale),r=nearest(5*g.scale);
            for(int a=-r;a<=r;a++)for(int j=-r;j<=r;j++){
                float d=sqrtf(float(a*a+j*j));
                float cov=unit(3.25f*g.scale+.5f-d)*unit(d-1.62f*g.scale+.5f);
                if(cov&&t+a>=0&&t+a<g.used&&l+j>=0&&l+j<g.surface.w)
                    Graphics::put(g.surface.bits[(t+a)*g.surface.w+l+j],c,nearest(255*cov));
            }
        }else g.dot(cx-3.5f,cy+3,1.65f,c);
        float x=cx+3.7f,y=cy+(full?2.5f:3.f);
        g.dot(x,y,full?1.95f:1.65f,c);
        for(int i=0;i<9;i++){
            float t=i/8.f;g.dot(x+.8f-2.9f*t*t,y+.8f+3.2f*t,.95f-.38f*t,c);
        }
    }
    static void paint(Graphics& g,bool chinese,bool night,int hot=-1,bool full=true,int layout=0,bool system=false){
        g.clear(system?0:night?0xff222222:0xfffafafa,height);
        if(system)g.fill({0,0,float(width(layout)),height},0,night?0x181818:0xffffff,night?.22f:.38f);
        controls(g,chinese,night,hot,full,layout,0,0);
    }
    static void controls(Graphics& g,bool chinese,bool night,int hot,bool full,int layout,float left,float top){
        unsigned fg=night?0xf5f5f5:0x242424,accent=night?0xffffff:0x111111;
        // The cue is deliberately narrower than the draggable area.
        bool gripHot=hot==gripHover;
        float handleWidth=nearest(2.4f*g.scale)/g.scale;
        float handleX=nearest((left+9.5f-handleWidth*.5f)*g.scale)/g.scale;
        float handleHeight=gripHot?16.f:13.f;
        g.fill({handleX,top+(height-handleHeight)*.5f,handleWidth,handleHeight},
               handleWidth*.5f,fg,gripHot?.54f:night?.29f:.23f);
        float divider=button(layout==2?1:2,layout).x;
        g.stroke(left+divider,top+9,left+divider,top+height-9,fg,1,.16f);
        for(int i=0;i<5;i++){
            auto b=button(i,layout);if(!b.w)continue;
            b.x+=left;b.y+=top;
            if(i==hot)g.fill({b.x+2,top+3,b.w-4,height-6},6,fg,night?.14f:.07f);
            auto ink=i==hot?accent:fg;
            if(i==0)g.text(layout==2?(chinese?L"中文":L"英文"):(chinese?L"中":L"英"),
                b,layout==2?14.f:16.f,ink,0,400,1,false,L"Microsoft YaHei UI",true);
            else if(i==1){
                if(layout==2)g.text(full?L"中文标点":L"英文标点",b,13.5f,ink,0,400,1,false,L"Microsoft YaHei UI",true);
                else marks(g,b,ink,full);
            }else if(i==2)paintIcon(g,Phosphor::keyboard,b,19.5f,ink);
            else if(i==3)paintIcon(g,Phosphor::chat_circle_dots,b,18.5f,ink);
            else paintIcon(g,Phosphor::gear_six,b,18.5f,ink);
        }
    }
    void repaint(){
        if(!canvas||!canvas->surface.bits)return;
        paint(*canvas,cn,dark,hover,punct,style,mica);canvas->present();
    }
    void tooltips(){
        if(tips){DestroyWindow(tips);tips=nullptr;}
        INITCOMMONCONTROLSEX icc{sizeof(icc),ICC_WIN95_CLASSES};InitCommonControlsEx(&icc);
        tips=CreateWindowExW(WS_EX_TOPMOST|WS_EX_NOACTIVATE,TOOLTIPS_CLASSW,nullptr,
            WS_POPUP|TTS_ALWAYSTIP|TTS_NOPREFIX,0,0,0,0,window,nullptr,GetModuleHandleW(nullptr),nullptr);
        if(!tips)return;
        const wchar_t* labels[]={L"拖动状态栏",L"切换中英文",L"切换中英文标点",L"输入习惯与词库",L"快捷短语",L"输入法设置（右键打开菜单）"};
        for(int i=0;i<=5;++i){
            Box b=i?button(i-1,style):Box{0,0,grip,height};if(!b.w)continue;
            float s=canvas->scale;
            TOOLINFOW tool{sizeof(tool)};tool.uFlags=TTF_SUBCLASS;tool.uId=i+1;tool.hwnd=window;
            tool.rect={nearest(b.x*s),0,nearest((b.x+b.w)*s),nearest(height*s)};
            tool.lpszText=const_cast<wchar_t*>(labels[i]);SendMessageW(tips,TTM_ADDTOOLW,0,(LPARAM)&tool);
        }
        SendMessageW(tips,TTM_SETDELAYTIME,TTDT_INITIAL,350);
    }
    void close(){
        if(tips)DestroyWindow(tips);tips=nullptr;
        if(window){
            // Withdraw the composited surface before destroying its HWND.
            if(appliedTransparency)SetLayeredWindowAttributes(window,0,0,LWA_ALPHA);
            ShowWindow(window,SW_HIDE);
            DestroyWindow(window);window=nullptr;
        }
        delete canvas;canvas=nullptr;hover=pressed=-1;dragging=false;appliedTransparency=0;
    }
    int hit(LPARAM p)const{
        if(!canvas)return -1;
        float x=GET_X_LPARAM(p)/canvas->scale,y=GET_Y_LPARAM(p)/canvas->scale;
        for(int i=0;i<5;i++)if(button(i,style).has(x,y))return i;
        return -1;
    }
    static POINT clamp(RECT area,int w,int h,POINT pos){
        pos.x=(std::max)(area.left,(std::min)(pos.x,area.right-w));
        pos.y=(std::max)(area.top,(std::min)(pos.y,area.bottom-h));return pos;
    }
    bool place(POINT pos,bool first=false){
        if(placing)return true;
        MONITORINFO mi{sizeof(mi)};
        HMONITOR m=first?MonitorFromWindow(GetForegroundWindow(),MONITOR_DEFAULTTOPRIMARY):
            MonitorFromPoint(pos,MONITOR_DEFAULTTONEAREST);
        if(!GetMonitorInfoW(m,&mi))return false;
        placing=true;
        if(!IsWindowVisible(window)||MonitorFromWindow(window,MONITOR_DEFAULTTONEAREST)!=m)
            SetWindowPos(window,nullptr,mi.rcWork.left,mi.rcWork.top,1,1,SWP_NOACTIVATE|SWP_NOZORDER|SWP_HIDEWINDOW);
        int dpi=GetDpiForWindow(window);if(dpi<=0)dpi=96;
        int w=MulDiv(width(style),dpi,96),h=MulDiv(height,dpi,96);
        if(first)pos={mi.rcWork.right-w-MulDiv(24,dpi,96),mi.rcWork.bottom-h-MulDiv(108,dpi,96)};
        pos=clamp(mi.rcWork,w,h,pos);
        bool redraw=canvas->scale!=dpi/96.f||canvas->surface.w!=w||canvas->surface.h!=h;
        bool ok=canvas->resize(w,h,float(dpi));
        if(ok){
            if(redraw)paint(*canvas,cn,dark,hover,punct,style,mica);
            ok=SetWindowPos(window,HWND_TOPMOST,pos.x,pos.y,w,h,SWP_NOACTIVATE|SWP_SHOWWINDOW)!=FALSE;
            if(redraw){canvas->present();tooltips();}
        }
        placing=false;return ok;
    }
    void savePosition(){
        RECT rc{};if(!GetWindowRect(window,&rc))return;
        prefs->barX=rc.left;prefs->barY=rc.top;prefs->saveLauncher();
    }
    bool setTransparency(int percent){
        if(!window)return false;
        percent=clipi(percent,param[BarTransparency].high);
        if(percent==appliedTransparency)return true;
        // A single compositor alpha preserves DWM corners and affects text,
        // icons and backdrop together. Leave the default window unlayered.
        const LONG_PTR styleBits=GetWindowLongPtrW(window,GWL_EXSTYLE);
        const bool layered=bool(styleBits&WS_EX_LAYERED);
        if(!layered&&!SetWindowLongPtrW(window,GWL_EXSTYLE,styleBits|WS_EX_LAYERED))return false;
        if(!SetLayeredWindowAttributes(window,0,BYTE(MulDiv(100-percent,255,100)),LWA_ALPHA)){
            if(!layered)SetWindowLongPtrW(window,GWL_EXSTYLE,styleBits);
            return false;
        }
        if(!percent&&!SetWindowLongPtrW(window,GWL_EXSTYLE,styleBits&~WS_EX_LAYERED))return false;
        appliedTransparency=percent;
        if(!layered||!percent)repaint();
        return true;
    }
    void theme(){
        themeMode=prefs->barTheme;
        DWORD light=1,cb=sizeof(light);
        RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",L"AppsUseLightTheme",RRF_RT_REG_DWORD,nullptr,&light,&cb);
        dark=prefs->barTheme==1||(prefs->barTheme==2&&light==0);
        MARGINS full{-1,-1,-1,-1};DWORD backdrop=2;
        DwmExtendFrameIntoClientArea(window,&full);
        mica=SUCCEEDED(DwmSetWindowAttribute(window,38,&backdrop,sizeof(backdrop)));
        DWORD round=2,mode=dark;COLORREF edge=dark?RGB(78,78,78):RGB(221,221,221);
        DwmSetWindowAttribute(window,33,&round,4);DwmSetWindowAttribute(window,20,&mode,4);DwmSetWindowAttribute(window,34,&edge,4);
    }
    bool show(HWND owner,Options& options,bool chinese,bool full){
        cn=chinese;punct=full;host=owner;prefs=&options;
        bool resized=style!=prefs->barLayout;style=prefs->barLayout;
        if(window){
            if(themeMode!=prefs->barTheme)theme();
            setTransparency(options.values[BarTransparency]);
            if(resized){RECT rc{};GetWindowRect(window,&rc);if(!place({rc.left,rc.top}))return false;}
        }
        if(!window){
            WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandleW(nullptr);
            wc.hIcon=LoadIconW(wc.hInstance,MAKEINTRESOURCEW(101));
            wc.lpszClassName=barClassName();wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
            RegisterClassW(&wc);
            window=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST|WS_EX_NOACTIVATE,
                wc.lpszClassName,L"流光拼音 · 桌面状态栏",WS_POPUP,0,0,1,1,nullptr,nullptr,wc.hInstance,this);
            if(!window)return false;
            canvas=new Graphics;canvas->init(window);theme();
            setTransparency(options.values[BarTransparency]);
            if(!place({options.barX,options.barY},options.barX==Options::unsetPosition)){close();return false;}
            return true;
        }
        repaint();return true;
    }
    static LRESULT CALLBACK proc(HWND window,UINT msg,WPARAM w,LPARAM l){
        if(msg==WM_NCCREATE)SetWindowLongPtrW(window,GWLP_USERDATA,(LONG_PTR)((CREATESTRUCTW*)l)->lpCreateParams);
        auto self=(QuickBar*)GetWindowLongPtrW(window,GWLP_USERDATA);
        if(!self)return DefWindowProcW(window,msg,w,l);
        if(msg==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
        if(msg==WM_ERASEBKGND)return 1;
        if(msg==WM_PAINT){
            PAINTSTRUCT ps;BeginPaint(window,&ps);
            if(self->canvas&&self->canvas->surface.bits)self->canvas->present();
            EndPaint(window,&ps);return 0;
        }
        if(!self->canvas)return DefWindowProcW(window,msg,w,l);
        switch(msg){
        case WM_MOUSEMOVE:{
            if(self->dragging){
                POINT pt{};GetCursorPos(&pt);self->place({pt.x-self->grab.x,pt.y-self->grab.y});
            }else{
                TRACKMOUSEEVENT track{sizeof(track),TME_LEAVE,window,0};TrackMouseEvent(&track);
                int i=self->hit(l);
                if(i<0&&GET_X_LPARAM(l)<grip*self->canvas->scale)i=gripHover;
                if(i!=self->hover){self->hover=i;self->repaint();}
                SetCursor(LoadCursorW(nullptr,i<0?IDC_SIZEALL:IDC_HAND));
            }
            return 0;
        }
        case WM_MOUSELEAVE:self->hover=-1;self->repaint();return 0;
        case WM_LBUTTONDOWN:
            self->pressed=self->hit(l);self->dragging=self->pressed<0;
            self->grab={GET_X_LPARAM(l),GET_Y_LPARAM(l)};SetCapture(window);return 0;
        case WM_LBUTTONUP:{
            int picked=self->pressed;
            if(self->dragging)self->savePosition();
            self->dragging=false;self->pressed=-1;
            if(GetCapture()==window)ReleaseCapture();
            if(picked>=0&&picked==self->hit(l))PostMessageW(self->host,action,picked,0);
            return 0;
        }
        case WM_CAPTURECHANGED:self->dragging=false;self->pressed=-1;return 0;
        case WM_RBUTTONUP:PostMessageW(self->host,action,5,0);return 0;
        case WM_CLOSE:PostMessageW(self->host,action,6,0);return 0;
        case WM_SETTINGCHANGE:case WM_DISPLAYCHANGE:case WM_DPICHANGED:{
            if(self->placing)return 0;
            RECT r{};GetWindowRect(window,&r);
            if(msg==WM_DPICHANGED)r=*(RECT*)l;
            self->theme();self->place({r.left,r.top});self->repaint();return 0;
        }}
        return DefWindowProcW(window,msg,w,l);
    }
};
