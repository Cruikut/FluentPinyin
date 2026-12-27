#include "../src/renderer.h"
#include "../src/desktop.h"
#include <stdio.h>

#define CHECK(c) do{if(!(c)){printf("DETAIL_FAIL %d %s\n",__LINE__,#c);return 1;}}while(0)

struct Demo : Desktop{
    void commandFromMouse(int)override{}
    void closeSettings()override{}
};

// Paint our own matte behind two real DWM windows. Exercise automatic tone
// changes without simulating global mouse events or saving any captured pixels.
static int gray=230;
static LRESULT CALLBACK matteProc(HWND h,UINT m,WPARAM w,LPARAM l){
    if(m==WM_PAINT){
        PAINTSTRUCT ps{};auto dc=BeginPaint(h,&ps);RECT r{};GetClientRect(h,&r);
        auto b=CreateSolidBrush(RGB(gray,gray,gray));FillRect(dc,&r,b);DeleteObject(b);
        EndPaint(h,&ps);return 0;
    }
    return DefWindowProcW(h,m,w,l);
}
int main(){
    if(!isolatedTest())return 2;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    Demo v;v.init(true);v.dpi=GetDpiForSystem();v.g.setDpi(float(v.dpi));
    auto app=GetModuleHandleW(nullptr);
    WNDCLASSW wc{};wc.lpszClassName=L"FluentDetailMatteTest";wc.hInstance=app;wc.lpfnWndProc=matteProc;
    CHECK(RegisterClassW(&wc));
    DWORD flags=WS_EX_NOACTIVATE|WS_EX_TOPMOST|WS_EX_TOOLWINDOW;
    auto matte=CreateWindowExW(flags,wc.lpszClassName,L"",WS_POPUP,0,0,0,0,nullptr,nullptr,app,nullptr);
    CHECK(matte);
    v.words.count=5;v.more=true;
    const wchar_t* words[]={L"还以为",L"会因为",L"还有我",L"火药味",L"会以为"};
    for(int i=0;i<5;i++)wcscpy(v.words.cn[i],words[i]);
    v.words.def[4]=L"误以为，以为。";
    v.pref.tail=Tail::Library;v.pref.values[TypeSize]=15;
    v.layoutStrip(true);v.choose(0,4,true);
    const POINT anchor{68,74};
    CHECK(SetWindowPos(matte,HWND_TOPMOST,40,48,v.physical(v.width()+100),v.physical(244),
        SWP_NOACTIVATE|SWP_SHOWWINDOW));
    RedrawWindow(matte,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW);DwmFlush();
    v.hwnd=CreateWindowExW(flags,L"STATIC",L"",WS_POPUP,0,0,1,1,nullptr,nullptr,app,nullptr);
    CHECK(v.hwnd&&v.g.init(v.hwnd));
    auto advance=[&](int ms){
        double end=v.now()+ms/1000.;
        do{
            if(!v.pump())return false;
            auto t=v.now();
            if(((v.repaint||v.animating||v.pendingMove)&&t>=v.displayAt)||v.sampleAt<=t)
                if(!v.frame(t))return false;
            Sleep(4);
        }while(v.now()<end);
        return true;
    };
    for(int style:{0,1,2}){
        v.style(style);v.dpi=GetDpiForWindow(v.hwnd);
        CHECK(v.resizeWindow(anchor)&&v.frame(v.now(),true));
        CHECK(SetWindowPos(v.hwnd,HWND_TOPMOST,anchor.x,anchor.y,0,0,
            SWP_SHOWWINDOW|SWP_NOACTIVATE|SWP_NOSIZE));
        CHECK(v.g.present());DwmFlush();
        RECT before{};GetWindowRect(v.hwnd,&before);
        v.mouseIn=true;v.requestHint(4);v.showHint();CHECK(advance(75));
        HWND card=v.detail.window;
        CHECK(card&&IsWindowVisible(card)&&v.detail.material==style);
        CHECK(GetWindow(card,GW_OWNER)==v.hwnd&&GetForegroundWindow()!=card);
        auto bits=GetWindowLongW(card,GWL_EXSTYLE);
        CHECK((bits&WS_EX_NOACTIVATE)&&(bits&WS_EX_TOOLWINDOW)&&(bits&WS_EX_TOPMOST));
        CHECK(SendMessageW(card,WM_NCHITTEST,0,0)==HTTRANSPARENT);
        DWORD corners=0;CHECK(SUCCEEDED(DwmGetWindowAttribute(card,33,&corners,4))&&corners==2);
        RECT bar{},rect{};GetWindowRect(v.hwnd,&bar);GetWindowRect(card,&rect);
        CHECK(EqualRect(&bar,&before)&&rect.top-bar.bottom==v.physical(8));
        CHECK(rect.right-rect.left<(bar.right-bar.left)/2);
        if(!style)CHECK(!v.detail.backdrop.reads&&!v.background.reads);
        if(style==2){
            // Simulate a previously idle window before each switch.
            for(int value:{112,230,48,188}){
                v.stale=30;v.sampleAt=v.now()+LocalBackdrop::interval(30,true);
                auto start=v.now();gray=value;
                RedrawWindow(matte,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW);
                DwmFlush();
                do{CHECK(advance(4));}while(v.now()-start<.32&&
                    (v.dark()!=(value<123)||v.detail.backdrop.dark!=(value<123)));
                printf("TONE_SWITCH gray=%d bar=%d card=%d elapsed_ms=%.1f\n",
                       value,v.dark(),v.detail.backdrop.dark,(v.now()-start)*1000);
                CHECK(v.dark()==(value<123)&&v.detail.backdrop.dark==(value<123));
                CHECK(advance(50));
            }
            auto passes=v.g.glass.passes,details=v.detail.canvas->glass.passes;
            auto beforeCpu=processMs();auto begin=v.now();CHECK(advance(560));
            printf("STEADY_GLASS ms=%.1f cpu_ms=%.2f extra_passes=%d private_ws=%.2f\n",
                   1000*(v.now()-begin),processMs()-beforeCpu,v.g.glass.passes-passes,privateResidentMiB());
            CHECK(v.g.glass.passes==passes&&v.detail.canvas->glass.passes==details);
        }
        v.words.def[4]=L"指把某种情况理解错了，常用于解释之前形成的看法。";
        v.displayHint(4);CHECK(advance(45));CHECK(v.detail.layout.count>=2);
        v.words.def[4]=L"误以为，以为。";
        v.requestHint(2);v.displayHint(4);CHECK(advance(50));
        CHECK(!IsWindowVisible(card)&&v.displayed==-1&&!v.detail.canvas);
        v.requestHint(4);v.showHint();CHECK(advance(45));CHECK(v.detail.window);
        v.dispatch(WM_MOUSELEAVE,0,0);
        CHECK(!v.detail.window&&!v.detail.canvas&&!v.detail.backdrop.mem);
        CHECK(v.extent()==36);
        printf("DETACHED_HINT_OK style=%d gap=%ld owner=%ld card=%ld\n",style,
            rect.top-bar.bottom,bar.right-bar.left,rect.right-rect.left);
        v.drawer=true;v.expand.set(1,true);v.words.english=v.words.japanese=1;
        v.words.translatedIndex=4;wcscpy(v.words.en[0],L"assume");wcscpy(v.words.jp[0],L"思う");
        wcscpy(v.words.hira[0],L"おもう");wcscpy(v.words.kata[0],L"オモウ");
        v.words.addSense(L"assume",L"以为");v.words.addSense(L"think",L"认为");
        CHECK(v.resizeWindow(anchor)&&v.frame(v.now(),true));
        for(int r:{EnglishRow,JapaneseRow}){
            v.mouseIn=true;int code=r*MaxChoices;
            v.requestHint(code);v.showHint();CHECK(advance(50));
            CHECK(v.detail.window&&!v.detail.interactive&&v.detail.layout.count>0);
            CHECK(SendMessageW(v.detail.window,WM_NCHITTEST,0,0)==HTTRANSPARENT);
            v.activateHit(code);CHECK(advance(50));v.dispatch(WM_MOUSELEAVE,0,0);
            CHECK(v.detail.window&&v.detail.interactive&&v.detail.material==style&&v.variants.open());
            CHECK(SendMessageW(v.detail.window,WM_NCHITTEST,0,0)==HTCLIENT);
            CHECK(v.detail.layout.hit(30,56)==1&&v.extent()==104);
            v.cancelHint();CHECK(!v.detail.window&&!v.detail.canvas&&!v.detail.backdrop.mem);
        }
        v.drawer=false;v.expand.set(0,true);v.choose(0,4,true);
        printf("HOVER_TO_MENU_OK style=%d, both languages, original height, focus and release\n",style);
        ShowWindow(v.hwnd,SW_HIDE);
    }
    DestroyWindow(v.hwnd);DestroyWindow(matte);
    CoUninitialize();return 0;
}
