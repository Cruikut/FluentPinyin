#include "../src/tsf/Protocol.h"
#include <stdio.h>
static HMODULE module;
#include "../src/tsf/SearchView.h"
#define CHECK(x) do{if(!(x)){printf("FAIL search view %d %s\n",__LINE__,#x);return 1;}}while(0)

// No user input or search process required. Route clicks from the actual popup
// to an isolated IME host, restricting all window access to this test session.
int main(){
    if(!isolatedTest())return 2;
    module=GetModuleHandleW(nullptr);
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CHECK(searchApplication(L"SearchHost.exe")&&searchApplication(L"SearchApp.exe")&&
          searchApplication(L"StartMenuExperienceHost.exe")&&!searchApplication(L"notepad.exe"));
    StripBitmap oversized{0xffffffffu,0xffffffffu};
    CHECK(!oversized.bytes());
    Client client;
    HWND callback=CreateWindowExW(0,L"STATIC",L"",0,0,0,0,0,HWND_MESSAGE,nullptr,module,nullptr);
    SearchPopup view;
    CHECK(callback&&view.create(nullptr,callback));
    HWND host=FindWindowW(hostClassName(),nullptr);CHECK(host);
    // The preceding TSF process may still have a deferred focus-loss timer.
    // Mirror OnSetThreadFocus before the first key, just as the real bridge does.
    SendMessageW(host,FocusedMessage,GetCurrentProcessId(),GetCurrentThreadId());
    Reply reply;KeyPacket key;
    key.tid=GetCurrentThreadId();key.callback=DWORD(ULONG_PTR(callback));
    key.x=140;key.y=126;key.h=24;key.dpi=120;
    DWORD features=0;
    auto send=[&](int vk,DWORD mod=0,PacketKind kind=Process,LPARAM point=0){
        key.kind=kind;key.mod=SearchView|features|mod;key.vk=vk;key.w=LONG(point);
        if(!client.call(key,reply))return false;
        view.update(client,reply,key);
        return !IsWindowVisible(host)&&(reply.version!=SearchVersion||IsWindowVisible(view.window));
    };
    auto click=[&](int x,int y){
        SendMessageW(view.window,WM_LBUTTONUP,0,MAKELPARAM(x,y));
        MSG m{};
        if(!PeekMessageW(&m,callback,PickMessage,PickMessage,PM_REMOVE)||m.wParam!=SearchClick)return false;
        return send(0,DWORD(m.wParam),MousePick,m.lParam);
    };
    for(const char* s="NIHAO";*s;s++)CHECK(send(*s));
    CHECK(view.size.height==45&&view.size.width>100&&view.pixels);
    CHECK(GetForegroundWindow()!=view.window);
    auto bytes=view.size.bytes();
    view.refresh(client);
    CHECK(view.size.bytes()==bytes);
    CHECK(click(28,21)&&reply.end&&!lstrcmpW(reply.text,L"你好"));
    CHECK(!IsWindowVisible(view.window)&&!view.pixels&&view.capacity==0);
    CHECK(send('E',768)&&view.size.height==285&&!reply.text[0]);
    CHECK(send(VK_ESCAPE)&&!view.pixels&&!IsWindowVisible(view.window));
    // A previous editor may have left the picker on Symbols or Recent.
    CHECK(send('E',768)&&click(40,25)&&click(33,79)&&reply.end&&!lstrcmpW(reply.text,L"😀"));
    CHECK(send('S')&&send('H')&&send('I'));
    CHECK(click(int(view.size.width)-15,22));
    CHECK(view.size.height==125);
    CHECK(click(25,101)&&reply.end&&reply.text[0]>127&&!IsWindowVisible(view.window));
    for(const char* s="ZHONGGUO";*s;s++)CHECK(send(*s));
    CHECK(send(VK_OEM_5)&&click(95,102)&&reply.end&&!lstrcmpW(reply.text,L"中国")); // old bridge
    features=SearchMenus;
    for(int j=0;j<2;++j){
        for(auto s=j?"GONGZUO":"ZHONGGUO";*s;s++)CHECK(send(*s));
        CHECK(send(VK_OEM_5)&&view.size.height==130);
        int y=j?65:102;
        CHECK(click(95,y)&&reply.version==SearchMenuVersion&&!reply.end&&view.menu.pixels);
        CHECK(IsWindowVisible(view.menu.window)&&GetForegroundWindow()!=view.menu.window);
        RECT bar{},menu{};GetWindowRect(view.window,&bar);GetWindowRect(view.menu.window,&menu);
        CHECK(menu.top>bar.bottom||menu.bottom<bar.top);
        CHECK(send(VK_ESCAPE)&&!reply.end&&!view.menu.pixels&&view.pixels);
        CHECK(click(95,y)&&view.menu.pixels);
        view.refresh(client);CHECK(view.menu.pixels&&view.size.height==130);
        SendMessageW(view.menu.window,WM_LBUTTONUP,0,MAKELPARAM(80,70));
        MSG m{};CHECK(PeekMessageW(&m,callback,PickMessage,PickMessage,PM_REMOVE)&&m.wParam==SearchSelect);
        CHECK(send(0,DWORD(m.wParam),MousePick,m.lParam)&&reply.end&&!lstrcmpW(reply.text,j?L"job":L"ちゅうごく"));
        CHECK(!view.pixels&&!view.menu.pixels&&!IsWindowVisible(view.menu.window));
    }
    puts("SEARCH_TRANSLATIONS_OK legacy client, 2 windows, dismiss, reopen, English, Japanese");
    CHECK(send('N'));int previous=view.size.width;
    key.callback=0;key.kind=SearchRefresh;
    CHECK(client.call(key,reply)&&reply.version==Version); // stale target
    key.callback=DWORD(ULONG_PTR(callback));
    CHECK(send(0,0,SearchRefresh)&&int(view.size.width)==previous);
    CHECK(send(VK_ESCAPE)&&reply.end&&!view.pixels);
    key.kind=Cancel;CHECK(client.call(key,reply));
    view.close();DestroyWindow(callback);
    printf("SEARCH_PICK_OK x%zu IPC, pixels, click, expand, third row, stale owner, cancel and release\n",sizeof(void*)*8);
    return 0;
}
