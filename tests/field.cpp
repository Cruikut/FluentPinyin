#include "../src/tsf/Protocol.h"
#include <stdio.h>
#include <initializer_list>
#include <wchar.h>
#include <dwmapi.h>
#include "../src/meters.h"

// Operate on a single locally spawned test host. No messages are sent to
// other editor windows and all synthetic keys stay inside this test session.
int main(int argc,char** argv){
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    HWND h=FindWindowW(hostClassName(),nullptr);
    DWORD pid=0;GetWindowThreadProcessId(h,&pid);
    if(argc!=2||pid!=strtoul(argv[1],nullptr,10)||!h)return 2;
    int failures=0;
    auto check=[&](bool ok,const char* name){
        printf("%s %s\n",ok?"PASS":"FAIL",name);if(!ok)failures++;
    };
    auto idle=[&](const char* name){
        Sleep(60);DwmFlush();
        RECT r{};GetWindowRect(h,&r);
        DWORD material=0;DwmGetWindowAttribute(h,38,&material,4);
        bool onScreen=MonitorFromRect(&r,MONITOR_DEFAULTTONULL)!=nullptr;
        printf("  visible=%d onScreen=%d size=%ldx%ld backdrop=%lu\n",IsWindowVisible(h),onScreen,r.right-r.left,r.bottom-r.top,material);
        check(!IsWindowVisible(h)&&(!onScreen||r.right==r.left||r.bottom==r.top)&&material!=2,name);
    };
    idle("startup leaves no desktop surface");
    ShowWindowAsync(h,SW_SHOWNOACTIVATE);
    idle("unexpected show cannot leave blank rectangle");
    Client c; KeyPacket k; Reply a;k.tid=GetCurrentThreadId();k.kind=Process;
    k.x=170;k.y=180;k.h=22;
    auto send=[&](int vk,int mods=0,bool up=false){
        k.vk=vk;k.mod=mods;k.up=up;if(!c.call(k,a)){puts("IPC unavailable");exit(4);}
    };
    auto type=[&](){for(char ch:"RUANJIAN")if(ch)send(ch);};
    auto cancel=[&](){k.kind=Cancel;if(!c.call(k,a))exit(6);k.kind=Process;};
    send('S');Sleep(95);DwmFlush();
    RECT r{};GetWindowRect(h,&r);
    int stripHeight=MulDiv(36,GetDpiForWindow(h),96);
    printf("  single-key popup=%ldx%ld dpi=%u\n",r.right-r.left,r.bottom-r.top,GetDpiForWindow(h));
    check(!a.end&&!wcscmp(a.text,L"s")&&IsWindowVisible(h)&&r.bottom-r.top==stripHeight,
          "S remains in the editor with a one-row candidate window");
    send('1');check(a.end&&a.text[0]>127,"select Chinese after S");
    type();Sleep(135);DwmFlush();
    GetWindowRect(h,&r);
    check(r.bottom-r.top==stripHeight,"full pinyin keeps a single row");
    check(IsWindowVisible(h)&&r.right-r.left>100,"can show candidate on input");
    HRGN shape=CreateRectRgn(0,0,0,0);
    int region=GetWindowRgn(h,shape);
    DWORD corners=0;
    check(region==ERROR&&SUCCEEDED(DwmGetWindowAttribute(h,33,&corners,sizeof(corners)))&&corners==2,
          "default Mica requests DWM rounding with no binary region");
    DeleteObject(shape);
    HDC dc=GetDC(h);int hi=0,lo=255;
    if(dc){
        for(int y=(r.bottom-r.top)/2;y<r.bottom-r.top-10;y+=2)
            for(int x=13;x<(r.right-r.left)/2;x+=3){
                COLORREF c=GetPixel(dc,x,y);if(c==CLR_INVALID)continue;
                int v=GetGValue(c);if(v>hi)hi=v;if(v<lo)lo=v;
            }
        ReleaseDC(h,dc);
    }
    check(hi-lo>50,"candidate has visible text after paint");
    DWORD material=0;DwmGetWindowAttribute(h,38,&material,4);check(material==2,"Mica attribute at display time");
    send('1',512);check(a.end&&!wcscmp(a.text,L"軟體"),"Shift + 1 regular path");
    idle("after commit leaves no stale material");
    type();send(VK_LSHIFT);send('1',512);check(a.end&&!wcscmp(a.text,L"軟體"),"left Shift reported independently");
    send(VK_LSHIFT,0,true);cancel();
    type();send(VK_RSHIFT,512);send('1',0);check(a.end&&!wcscmp(a.text,L"軟體"),"right Shift held, modifier not repeated");
    send(VK_RSHIFT,0,true);cancel();
    type();send(VK_NUMPAD1,512);check(a.end&&!wcscmp(a.text,L"軟體"),"Shift + numpad 1");cancel();
    type();send(VK_END,512|4096);check(a.end&&!wcscmp(a.text,L"軟體"),"Shift + numpad navigation alias");cancel();
    type();send(VK_END,512);check(!a.eaten&&!a.end,"dedicated Shift + End not a candidate");cancel();
    type();cancel();idle("cancel or lost focus");
    for(char ch:"RENGONG")if(ch)send(ch);
    send(VK_SPACE);check(a.end&&!wcscmp(a.text,L"人工"),"commit ahead of local suggestion");
    Sleep(420);DwmFlush();
    check(IsWindowVisible(h),"local suggestion appears in actual host");
    send(VK_TAB);check(a.end&&!wcscmp(a.text,L"智能"),"accept local suggestion with Tab");
    idle("prediction closes after commit");
    cancel();
    for(char ch:"NIHAOSHIJIE")if(ch)send(ch);
    send(VK_OEM_5);send(VK_TAB);send('1');
    check(a.end&&!wcscmp(a.text,L"Hello, world!"),"expanded offline sentence translation");
    cancel();
    send('S');PostMessageW(h,WM_RBUTTONUP,0,0);Sleep(285);
    GetWindowRect(h,&r);
    check(IsWindowVisible(h)&&r.right-r.left>660,"right click opens settings from candidate strip");
    auto indicator=[&](){return FindWindowW(indicatorClassName(),nullptr);};
    auto click=[&](int x,int y){
        int dpi=int(GetDpiForWindow(h));LPARAM pt=MAKELPARAM(MulDiv(x,dpi,96),MulDiv(y,dpi,96));
        PostMessageW(h,WM_LBUTTONDOWN,MK_LBUTTON,pt);PostMessageW(h,WM_LBUTTONUP,0,pt);
        Sleep(70);DwmFlush();
    };
    click(365,426); // Tail > emoji & symbols
    PostMessageW(h,WM_CLOSE,0,0);Sleep(100);
    HWND bridge=CreateWindowExW(0,L"STATIC",L"",0,0,0,0,0,HWND_MESSAGE,nullptr,nullptr,nullptr);
    if(!bridge)return 7;
    k.callback=(DWORD)(ULONG_PTR)bridge;
    for(int test=0;test<4;test++){
        cancel();
        for(auto s=test==3?"GONGZUO":"ZHONGGUO";*s;s++)send(*s);
        send(VK_OEM_5);Sleep(370);DwmFlush();GetWindowRect(h,&r);
        check(r.bottom-r.top==MulDiv(104,GetDpiForWindow(h),96),"translation pane stays three rows");
        click(96,83);MSG m{};
        if(test==3)click(96,52); // Switch to another entry without picking a reading.
        PostMessageW(h,WM_MOUSELEAVE,0,0);Sleep(70);
        auto card=FindWindowW(L"FluentLiteDetailTest",nullptr);
        DWORD cardPid=0;GetWindowThreadProcessId(card,&cardPid);
        bool owned=card&&cardPid==pid&&GetWindow(card,GW_OWNER)==h;
        check(owned&&IsWindowVisible(card)&&GetForegroundWindow()!=card&&
              (GetWindowLongPtrW(card,GWL_EXSTYLE)&WS_EX_NOACTIVATE),"menu survives crossing the gap without focus");
        check(!PeekMessageW(&m,bridge,PickMessage,PickMessage,PM_REMOVE),"opening or switching menus does not commit");
        if(!owned)continue;
        if(test==0){
            send(VK_ESCAPE);Sleep(70);
            check(!a.end&&a.eaten&&!IsWindowVisible(card)&&IsWindowVisible(h),"Esc closes only translation menu");
            click(96,83);card=FindWindowW(L"FluentLiteDetailTest",nullptr);
            if(!card||GetWindow(card,GW_OWNER)!=h){check(false,"reopen menu after Esc");continue;}
        }
        int dpi=GetDpiForWindow(card),choice=test==3?1:test;
        LPARAM pt=MAKELPARAM(MulDiv(80,dpi,96),MulDiv(22+34*choice,dpi,96));
        PostMessageW(card,WM_MOUSEMOVE,0,pt);PostMessageW(card,WM_LBUTTONDOWN,MK_LBUTTON,pt);
        PostMessageW(card,WM_LBUTTONUP,0,pt);Sleep(100);
        check(!!PeekMessageW(&m,bridge,PickMessage,PickMessage,PM_REMOVE),"menu click posts to focused editor");
        k.kind=MousePick;if(!c.call(k,a))exit(6);k.kind=Process;
        const wchar_t* expected[]={L"中国",L"ちゅうごく",L"チュウゴク",L"job"};
        check(a.end&&a.eaten&&!wcscmp(a.text,expected[test]),"insert only the selected translation");
    }
    cancel();
    auto openPicker=[&](){
        Sleep(85);GetWindowRect(h,&r);
        click(MulDiv(r.right-r.left,96,GetDpiForWindow(h))-46,18);
        Sleep(80);GetWindowRect(h,&r);
        check(IsWindowVisible(h)&&GetForegroundWindow()!=h&&
              r.bottom-r.top==MulDiv(228,GetDpiForWindow(h),96),"picker opens without activation");
    };
    auto pick=[&](const wchar_t* expected){
        MSG event{};
        check(!!PeekMessageW(&event,bridge,PickMessage,PickMessage,PM_REMOVE),"pick posted to current editor");
        k.kind=MousePick;if(!c.call(k,a))exit(6);k.kind=Process;
        check(a.end&&a.eaten&&!wcscmp(a.text,expected),"picker commits only the chosen Unicode text");
        idle("picker closes after picking");
    };
    send('E',768);Sleep(120);DwmFlush();GetWindowRect(h,&r);
    check(a.eaten&&!*a.text&&IsWindowVisible(h)&&r.bottom-r.top==MulDiv(228,GetDpiForWindow(h),96),
          "emoji hotkey opens without preedit");
    click(26,63);pick(L"😀");
    send('E',768);Sleep(90);send('E',768);idle("emoji hotkey toggles off");
    send('S');openPicker();
    send(VK_ESCAPE);Sleep(90);GetWindowRect(h,&r);
    check(a.eaten&&!a.end&&r.bottom-r.top==stripHeight,"Escape restores candidate strip");
    send('U');check(!wcscmp(a.text,L"su"),"picker retained composition");
    openPicker();click(26,63);pick(L"😀");
    send('S');openPicker();click(88,21);
    PostMessageW(h,WM_RBUTTONUP,0,MAKELPARAM(MulDiv(26,GetDpiForWindow(h),96),MulDiv(63,GetDpiForWindow(h),96)));Sleep(40);
    click(145,21);click(26,63);pick(L"，");
    send('S');openPicker();send(VK_TAB);send(VK_SPACE);
    check(a.end&&!wcscmp(a.text,L"，"),"recent symbol by keyboard");
    send('S');openPicker();send('U');check(!wcscmp(a.text,L"su"),"typing exits picker without dropping letters");cancel();
    PostMessageW(h,WM_APP+66,0,0);Sleep(160);
    click(482,381); // eight items per row
    PostMessageW(h,WM_CLOSE,0,0);Sleep(100);
    auto stripRows=[&](int lines){
        Sleep(85);DwmFlush();GetWindowRect(h,&r);
        return IsWindowVisible(h)&&r.bottom-r.top==MulDiv(36+32*(lines-1),GetDpiForWindow(h),96);
    };
    send('S');send('H');send('I');
    check(stripRows(1),"eight candidates start collapsed");
    click(MulDiv(r.right-r.left,96,GetDpiForWindow(h))-14,18);
    check(stripRows(3),"down arrow reveals three candidate rows");
    send(VK_ESCAPE);check(!a.end&&stripRows(1),"Escape collapses the grid and retains pinyin");
    send(VK_DOWN,256);check(stripRows(3),"Ctrl+Down reopens the grid");
    click(24,82);
    MSG gotPick{};
    check(!!PeekMessageW(&gotPick,bridge,PickMessage,PickMessage,PM_REMOVE),"third row posts a selection");
    k.kind=MousePick;if(!c.call(k,a))exit(6);k.kind=Process;
    check(a.end&&a.eaten&&a.text[0]>127,"third row commits Chinese");
    cancel();send('S');send('H');send('I');send('8');
    check(a.end&&a.eaten&&a.text[0]>127,"eighth candidate commits by number");
    cancel();
    PostMessageW(h,WM_APP+66,0,0);Sleep(160);
    click(210,381);click(621,381); // four, manual expansion disabled
    PostMessageW(h,WM_CLOSE,0,0);Sleep(100);send('S');send('H');send('I');send(VK_DOWN,256);
    check(!a.eaten&&stripRows(1),"disabled expansion leaves Ctrl+Down available");
    send('4');check(a.end&&a.text[0]>127,"fourth candidate in compact layout");
    cancel();PostMessageW(h,WM_APP+66,0,0);Sleep(160);click(278,381);click(621,381);
    PostMessageW(h,WM_CLOSE,0,0);Sleep(80);
    DestroyWindow(bridge);k.callback=0;
    PostMessageW(h,WM_APP+66,0,0);Sleep(160);
    click(232,426); // restore hints
    click(177,43); // appearance
    click(682,369);
    // The settings click posts a second WM_APP message to create the window.
    // Synchronize on the actual test bar, not a fixed compositor frame count.
    HWND quick=nullptr;
    for(int attempt=0;attempt<40;attempt++){
        quick=FindWindowW(barClassName(),nullptr);
        if(quick&&IsWindowVisible(quick))break;
        Sleep(10);
    }
    auto flags=GetWindowLongW(quick,GWL_EXSTYLE);
    check(quick&&IsWindowVisible(quick)&&(flags&WS_EX_TOPMOST)&&(flags&WS_EX_NOACTIVATE)&&
          GetForegroundWindow()!=quick,"desktop bar topmost and nonactivating");
    RECT qr{};GetWindowRect(quick,&qr);
    check(quick&&qr.right-qr.left==MulDiv(180,GetDpiForWindow(quick),96)&&
          qr.bottom-qr.top==MulDiv(34,GetDpiForWindow(quick),96),"desktop bar DPI");
    DWORD barPid=0;GetWindowThreadProcessId(quick,&barPid);
    if(!quick||barPid!=pid)return 5;
    auto tapBar=[&](int x){
        int dpi=GetDpiForWindow(quick);LPARAM pt=MAKELPARAM(MulDiv(x,dpi,96),MulDiv(17,dpi,96));
        PostMessageW(quick,WM_LBUTTONDOWN,MK_LBUTTON,pt);PostMessageW(quick,WM_LBUTTONUP,0,pt);
        Sleep(80);DwmFlush();
    };
    PostMessageW(h,WM_CLOSE,0,0);idle("bar stays accessible after leaving settings");
    // Sample only the isolated host while the widget is the sole visible UI.
    HANDLE process=OpenProcess(PROCESS_QUERY_INFORMATION|PROCESS_VM_READ,FALSE,pid);
    if(!process)return 6;
    Sleep(200);
    auto before=processMs(process);
    auto start=GetTickCount64();
    Sleep(2000);
    auto elapsed=GetTickCount64()-start;
    double cpu=processMs(process)-before;
    printf("WIDGET_IDLE elapsed_ms=%llu cpu_ms=%.1f ws=%.2f MiB private_ws=%.2f MiB\n",
           elapsed,cpu,residentMiB(process),privateResidentMiB(process));
    CloseHandle(process);
    check(IsWindowVisible(quick)&&!IsWindowVisible(h),"idle with desktop bar only");
    auto signal=[&](UINT msg,DWORD tid,int delay){
        PostMessageW(h,msg,GetCurrentProcessId(),tid);Sleep(delay);DwmFlush();
    };
    auto tid=GetCurrentThreadId();
    signal(InactiveMessage,tid,150);
    check(!IsWindowVisible(quick),"switch to another IME hides desktop bar");
    signal(ActivatedMessage,tid,130);
    quick=FindWindowW(barClassName(),nullptr);
    check(IsWindowVisible(quick),"return to Fluent restores desktop bar");
    signal(InactiveMessage,tid+1,130);
    check(IsWindowVisible(quick),"stale loss ignored");
    signal(InactiveMessage,tid,0);signal(FocusedMessage,tid,140);
    check(IsWindowVisible(quick),"editor handoff does not flicker");
    signal(InactiveMessage,tid,140);
    check(!IsWindowVisible(quick),"focus loss hides desktop bar");
    send(VK_OEM_COMMA);Sleep(100);quick=FindWindowW(barClassName(),nullptr);
    check(IsWindowVisible(quick)&&a.eaten,"key from already loaded bridge restores desktop bar");
    tapBar(63);send(VK_OEM_COMMA);check(!a.eaten,"bar toggles to ASCII punctuation");
    tapBar(63);send(VK_OEM_COMMA);check(a.eaten&&a.text[0]==L'，',"bar restores Chinese punctuation");
    tapBar(31);send('N');check(!a.eaten&&GetPropW(h,ModeProperty)==(HANDLE)2,"bar switches to English");
    send(VK_OEM_COMMA);check(!a.eaten,"English uses ASCII punctuation by default");
    tapBar(63);send(VK_OEM_COMMA);check(a.eaten&&a.text[0]==L'，',"bar enables Chinese punctuation in English");
    tapBar(63);tapBar(31);check(GetPropW(h,ModeProperty)==(HANDLE)1,"bar switches back to Chinese");
    send(VK_OEM_COMMA);check(a.eaten&&a.text[0]==L'，',"Chinese retains separate punctuation choice");
    tapBar(160);Sleep(120);GetWindowRect(h,&r);
    check(IsWindowVisible(h)&&r.right-r.left>660,"left click gear opens settings directly");
    auto alphaIs=[&](BYTE expected){
        DWORD flags=0;BYTE amount=0;
        LONG_PTR style=GetWindowLongPtrW(quick,GWL_EXSTYLE);
        if(!(style&WS_EX_TOPMOST)||!(style&WS_EX_NOACTIVATE))return false;
        if(expected==255)return !(style&WS_EX_LAYERED);
        return !!(style&WS_EX_LAYERED)&&GetLayeredWindowAttributes(quick,nullptr,&amount,&flags)&&
               (flags&LWA_ALPHA)&&amount==expected;
    };
    check(alphaIs(255),"default widget has no extra compositing layer");
    click(239,310);
    check(alphaIs(153),"40 percent transparency is applied to the complete bar");
    click(312,310);
    check(alphaIs(51),"80 percent transparency maximum");
    click(257,310);check(alphaIs(128),"reproduce 50 percent desktop transparency");
    RECT placement{};GetWindowRect(quick,&placement);
    PostMessageW(h,WM_CLOSE,0,0);Sleep(100);
    signal(InactiveMessage,tid,150);
    check(!IsWindowVisible(quick),"translucent bar also hides on IME switch");
    send(VK_SPACE,0,true);Sleep(100);
    check(!IsWindowVisible(FindWindowW(barClassName(),nullptr)),"late key release cannot resurrect hidden bar");
    signal(FocusedMessage,tid,120);quick=FindWindowW(barClassName(),nullptr);
    signal(InactiveMessage,tid,15);
    k.kind=Probe;send(VK_LWIN,0,true);k.kind=Process;send(VK_LWIN,0,true);
    Sleep(140);DwmFlush();
    check(!IsWindowVisible(FindWindowW(barClassName(),nullptr)),"trailing Win release cannot cancel profile loss");
    signal(FocusedMessage,tid,150);quick=FindWindowW(barClassName(),nullptr);
    check(quick&&IsWindowVisible(quick)&&alphaIs(128),"restored widget retains alpha and no-activate style");
    RECT restored{};GetWindowRect(quick,&restored);
    check(EqualRect(&placement,&restored),"restored translucent bar retains placement");
    signal(InactiveMessage,tid,12);
    k.kind=Probe;send('N');k.kind=Process;
    Sleep(150);check(!IsWindowVisible(FindWindowW(barClassName(),nullptr)),"probe alone cannot undo pending hide");
    signal(FocusedMessage,tid,120);quick=FindWindowW(barClassName(),nullptr);
    check(IsWindowVisible(quick)&&alphaIs(128),"repeated activation preserves transparency");
    tapBar(31);check(IsWindowVisible(quick)&&GetPropW(h,ModeProperty)==(HANDLE)2,"bar clickable after reactivation");
    tapBar(31);check(IsWindowVisible(quick)&&GetPropW(h,ModeProperty)==(HANDLE)1,"internal language switch never hides bar");
    tapBar(160);Sleep(100);click(665,427);
    check(alphaIs(255),"reset effects restores full opacity");
    click(575,369);
    check(!IsWindowVisible(quick),"return to tray dismisses bar");
    click(682,369);
    quick=FindWindowW(barClassName(),nullptr);
    check(quick&&IsWindowVisible(quick),"bar can be enabled twice");
    PostMessageW(quick,WM_CLOSE,0,0);Sleep(90);
    check(!IsWindowVisible(quick),"closing desktop bar returns to tray");
    click(289,43); // keyboard page
    for(int pos:{0,1,2,3,4}){
        click(178+pos*88,427);
        HWND tip=indicator();
        if(pos==4){check(!IsWindowVisible(tip),"disable mode popup");break;}
        RECT rr{};GetWindowRect(tip,&rr);
        MONITORINFO mi{sizeof(mi)};GetMonitorInfoW(MonitorFromWindow(tip,MONITOR_DEFAULTTONEAREST),&mi);
        auto m=mi.rcWork;
        int gap=MulDiv(22,GetDpiForWindow(tip),96);
        bool ok=IsWindowVisible(tip)&&(pos&1?m.right-rr.right:rr.left-m.left)==gap&&
            (pos&2?m.bottom-rr.bottom:rr.top-m.top)==gap;
        auto style=GetWindowLongW(tip,GWL_EXSTYLE);
        check(ok&&(style&WS_EX_TOPMOST)&&(style&WS_EX_NOACTIVATE)&&GetForegroundWindow()!=tip,"topmost work-area corner without activation");
    }
    click(178+3*88,427);
    PostMessageW(h,WM_CLOSE,0,0);
    idle("settings closed");
    auto label=[&](const wchar_t* expected){
        Sleep(90);auto tip=indicator();wchar_t s[48]{};
        GetWindowTextW(tip,s,48);
        return IsWindowVisible(tip)&&!wcscmp(s,expected)&&GetForegroundWindow()!=tip;
    };
    send(VK_LSHIFT,512);send(VK_LSHIFT,0,true);
    check(label(L"英文输入"),"left Shift to English");
    send(VK_RSHIFT,512);send(VK_RSHIFT,0,true);
    check(label(L"中文输入"),"right Shift to Chinese");
    Sleep(1320);check(!IsWindowVisible(indicator()),"mode popup expires");
    printf("FIELD_FAILURES=%d\n",failures);return failures?1:0;
}
