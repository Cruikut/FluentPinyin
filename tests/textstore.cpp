#include "../src/tsf/Protocol.h"
#include <textstor.h>
#include <stdio.h>
#include <wchar.h>
#include <stdlib.h>
#define MUST(x) do{HRESULT h=(x);if(FAILED(h)){printf("FAILED %d %s %08lx\n",__LINE__,#x,h);exit(10);}}while(0)
#define API HRESULT STDMETHODCALLTYPE
struct Editor final:ITextStoreACP,ITfContextOwnerCompositionSink{
    ULONG refs=1;
    ITextStoreACPSink* sink=nullptr;
    wchar_t text[1024]{};
    LONG begin=0,end=0;
    int opens=0,ends=0;
    bool defer=false;
    DWORD waiting=0;
    void flush(){
        defer=false;
        if(waiting){auto flags=waiting;waiting=0;MUST(sink->OnLockGranted(flags));}
    }
    HWND window=nullptr;
    API QueryInterface(REFIID id,void** out) override {
        *out=nullptr;
        if(id==IID_IUnknown||id==IID_ITextStoreACP)*out=static_cast<ITextStoreACP*>(this);
        else if(id==IID_ITfContextOwnerCompositionSink)*out=static_cast<ITfContextOwnerCompositionSink*>(this);
        else return E_NOINTERFACE;
        AddRef();return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override {return ++refs;}
    ULONG STDMETHODCALLTYPE Release() override {return --refs;}
    API OnStartComposition(ITfCompositionView*,BOOL* ok) override {*ok=TRUE;opens++;return S_OK;}
    API OnUpdateComposition(ITfCompositionView*,ITfRange*) override {return S_OK;}
    API OnEndComposition(ITfCompositionView*) override {ends++;return S_OK;}
    API AdviseSink(REFIID id,IUnknown* u,DWORD) override {
        return u->QueryInterface(id,(void**)&sink);
    }
    API UnadviseSink(IUnknown*) override {if(sink)sink->Release();sink=nullptr;return S_OK;}
    API RequestLock(DWORD flags,HRESULT* result) override{
        if(!sink)return E_FAIL;
        if(defer&&(flags&TS_LF_READWRITE)==TS_LF_READWRITE){
            if(flags&TS_LF_SYNC)*result=TS_E_SYNCHRONOUS;
            else{waiting=flags;*result=TS_S_ASYNC;}
            return S_OK;
        }
        *result=sink->OnLockGranted(flags);return S_OK;
    }
    API GetStatus(TS_STATUS*s)override{*s={0,0};return S_OK;}
    API QueryInsert(LONG a,LONG b,ULONG,LONG* x,LONG* y)override{*x=a;*y=b;return S_OK;}
    API GetSelection(ULONG,ULONG n,TS_SELECTION_ACP*s,ULONG*c)override{
        *c=n?1:0;if(n)*s={begin,end,{TS_AE_END,FALSE}};return S_OK;
    }
    API SetSelection(ULONG n,const TS_SELECTION_ACP* s)override{
        if(!n)return E_FAIL;begin=s->acpStart;end=s->acpEnd;return S_OK;
    }
    API GetText(LONG a,LONG b,WCHAR* t,ULONG maxN,ULONG* n,TS_RUNINFO* runs,ULONG count,ULONG* m,LONG* next)override{
        if(b<0)b=(LONG)wcslen(text);
        if(a<0||b<a||b>(LONG)wcslen(text))return TS_E_INVALIDPOS;
        ULONG chars=ULONG(b-a);if(maxN&&chars>maxN)chars=maxN;
        if(n)*n=t?chars:0;if(t&&chars)memcpy(t,text+a,chars*sizeof(wchar_t));
        if(m)*m=count&&chars?1:0;if(count&&runs&&chars)runs[0]={chars,TS_RT_PLAIN};
        if(next)*next=a+chars;return S_OK;
    }
    API SetText(DWORD,LONG a,LONG b,const WCHAR* t,ULONG n,TS_TEXTCHANGE* change)override{
        LONG length=(LONG)wcslen(text);if(a<0||b<a||b>length||length-b+a+n>=1024)return TS_E_INVALIDPOS;
        memmove(text+a+n,text+b,sizeof(wchar_t)*(length-b+1));
        if(n)memcpy(text+a,t,n*sizeof(wchar_t));
        if(change)*change={a,b,a+(LONG)n};begin=end=a+n;return S_OK;
    }
    API InsertTextAtSelection(DWORD flags,const WCHAR* t,ULONG n,LONG*a,LONG*b,TS_TEXTCHANGE*c)override{
        if(a)*a=begin;if(b)*b=(flags&TS_IAS_QUERYONLY)?end:begin+n;
        if(flags&TS_IAS_QUERYONLY)return S_OK;
        return SetText(0,begin,end,t,n,c);
    }
    API GetEndACP(LONG* n)override{*n=(LONG)wcslen(text);return S_OK;}
    API RequestSupportedAttrs(DWORD,ULONG,const TS_ATTRID*)override{return S_OK;}
    API RequestAttrsAtPosition(LONG,ULONG,const TS_ATTRID*,DWORD)override{return S_OK;}
    API RequestAttrsTransitioningAtPosition(LONG,ULONG,const TS_ATTRID*,DWORD)override{return S_OK;}
    API FindNextAttrTransition(LONG,LONG stop,ULONG,const TS_ATTRID*,DWORD,LONG*p,BOOL*f,LONG*o)override{*p=stop;*f=FALSE;*o=0;return S_OK;}
    API RetrieveRequestedAttrs(ULONG,TS_ATTRVAL*,ULONG*n)override{*n=0;return S_OK;}
    API GetActiveView(TsViewCookie*v)override{*v=1;return S_OK;}
    API GetTextExt(TsViewCookie,LONG a,LONG b,RECT*r,BOOL*c)override{*c=FALSE;*r={180+8*a,128,181+8*b,154};return S_OK;}
    API GetScreenExt(TsViewCookie,RECT*r)override{*r={0,0,800,600};return S_OK;}
    API GetWnd(TsViewCookie,HWND*w)override{*w=window;return S_OK;}
    API GetACPFromPoint(TsViewCookie,const POINT*,DWORD,LONG*p)override{*p=end;return S_OK;}
    API GetFormattedText(LONG,LONG,IDataObject**)override{return E_NOTIMPL;}
    API GetEmbedded(LONG,REFGUID,REFIID,IUnknown**)override{return E_NOTIMPL;}
    API QueryInsertEmbedded(const GUID*,const FORMATETC*,BOOL* ok)override{*ok=FALSE;return S_OK;}
    API InsertEmbedded(DWORD,LONG,LONG,IDataObject*,TS_TEXTCHANGE*)override{return E_NOTIMPL;}
    API InsertEmbeddedAtSelection(DWORD,IDataObject*,LONG*,LONG*,TS_TEXTCHANGE*)override{return E_NOTIMPL;}
};
static void pump(){
    MSG m;while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessageW(&m);}
}
int main(int argc,char** argv){
    bool search=argc==2&&!strcmp(argv[1],"--search")&&isolatedTest();
    if(search)SetEnvironmentVariableW(L"FLUENT_LITE_TEST_SEARCH",L"1");
    if(argc>3&&!strcmp(argv[3],"--local-bridge")){
        wchar_t path[MAX_PATH];GetModuleFileNameW(nullptr,path,MAX_PATH);
        wcscpy(wcsrchr(path,L'\\')+1,sizeof(void*)==8?L"app64.manifest":L"app32.manifest");
        ACTCTXW cfg{sizeof(cfg)};cfg.lpSource=path;
        auto act=CreateActCtxW(&cfg);ULONG_PTR cookie=0;
        if(act==INVALID_HANDLE_VALUE||!ActivateActCtx(act,&cookie))return 25;
    }
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    const GUID threadClass={0x529a9e6b,0x6587,0x4f23,{0xab,0x9e,0x9c,0x7d,0x68,0x3e,0x3c,0x50}};
    ITfThreadMgr* mgr=nullptr;
    MUST(CoCreateInstance(threadClass,nullptr,CLSCTX_INPROC_SERVER,IID_ITfThreadMgr,(void**)&mgr));
    TfClientId client,tipId;
    if(argc>1&&!strcmp(argv[1],"--registered"))MUST(mgr->Activate(&client));
    else{
        // A previously installed TIP must not occupy our direct test sink.
        ITfThreadMgrEx* tm=nullptr;
        MUST(mgr->QueryInterface(IID_ITfThreadMgrEx,(void**)&tm));
        MUST(tm->ActivateEx(&client,TF_TMAE_NOACTIVATETIP));tm->Release();
    }
    ITfClientId* ids=nullptr;MUST(mgr->QueryInterface(IID_ITfClientId,(void**)&ids));
    MUST(ids->GetClientId(ServiceId,&tipId));ids->Release();
    ITfDocumentMgr* doc=nullptr;MUST(mgr->CreateDocumentMgr(&doc));
    Editor editor;editor.window=CreateWindowW(L"STATIC",L"",WS_POPUP,0,0,200,80,nullptr,nullptr,nullptr,nullptr);
    ITfContext* ctx=nullptr;TfEditCookie ec;
    MUST(doc->CreateContext(client,0,static_cast<ITextStoreACP*>(&editor),&ctx,&ec));
    MUST(doc->Push(ctx));MUST(mgr->SetFocus(doc));
    if(argc>1 && !strcmp(argv[1],"--registered")){
        // Select an already installed profile for this thread only.
        const GUID cls={0x33c53a50,0xf456,0x4884,{0xb0,0x49,0x85,0xfd,0x64,0x3e,0xcf,0xed}};
        ITfInputProcessorProfileMgr* profiles=nullptr;
        MUST(CoCreateInstance(cls,nullptr,CLSCTX_INPROC_SERVER,IID_ITfInputProcessorProfileMgr,(void**)&profiles));
        HRESULT activate=profiles->ActivateProfile(TF_PROFILETYPE_INPUTPROCESSOR,0x804,ServiceId,ProfileId,nullptr,0);
        printf("Activate current test thread: %08lx\n",activate);
        pump();
        ITfDocumentMgr* old=nullptr;
        if(argc>2&&!strcmp(argv[2],"--focus")){
            SetWindowTextW(editor.window,L"流光 · Windows 输入测试");
            SetWindowPos(editor.window,HWND_TOP,140,250,230,42,SWP_SHOWWINDOW);
            SetForegroundWindow(editor.window);
        }
        MUST(mgr->AssociateFocus(editor.window,doc,&old));if(old)old->Release();
        SetFocus(editor.window);
        MUST(mgr->SetFocus(doc));pump();
        activate=profiles->ActivateProfile(TF_PROFILETYPE_INPUTPROCESSOR,0x804,ServiceId,ProfileId,nullptr,0);
        for(int i=0;i<10;i++){Sleep(15);pump();}
        const GUID keyboard={0x34745c63,0xb2f0,0x4784,{0x8b,0x67,0x5e,0x12,0xc8,0x70,0x1a,0x31}};
        TF_INPUTPROCESSORPROFILE selected{};profiles->GetActiveProfile(keyboard,&selected);
        printf("after focus, hr=%08lx active=%08lx fg=%d\n",activate,selected.clsid.Data1,GetForegroundWindow()==editor.window);
        ITfKeystrokeMgr* router=nullptr;
        MUST(mgr->QueryInterface(IID_ITfKeystrokeMgr,(void**)&router));
        CLSID front{};auto fhr=router->GetForeground(&front);
        printf("foreground key sink=%08lx actual=%08lx expected=%08lx\n",fhr,front.Data1,ServiceId.Data1);
        if(front!=ServiceId)return 21;
        wchar_t source[MAX_PATH]{};
        HMODULE bridge=GetModuleHandleW(sizeof(void*)==8?L"FluentLiteTsf64.dll":L"FluentLiteTsf32.dll");
        if(!bridge&&argc<=3)bridge=GetModuleHandleW(sizeof(void*)==8?L"FluentLiteTsf64-1207.dll":L"FluentLiteTsf32-1207.dll");
        if(!bridge&&argc<=3)bridge=GetModuleHandleW(sizeof(void*)==8?L"FluentLiteTsf64-100.dll":L"FluentLiteTsf32-100.dll");
        if(!bridge&&argc<=3)bridge=GetModuleHandleW(sizeof(void*)==8?L"FluentLiteTsf64-063.dll":L"FluentLiteTsf32-063.dll");
        if(!bridge&&argc<=3)bridge=GetModuleHandleW(sizeof(void*)==8?L"FluentLiteTsf64-062.dll":L"FluentLiteTsf32-062.dll");
        if(!bridge&&argc<=3)bridge=GetModuleHandleW(sizeof(void*)==8?L"FluentLiteTsf64-061.dll":L"FluentLiteTsf32-061.dll");
        if(!bridge&&argc<=3)bridge=GetModuleHandleW(sizeof(void*)==8?L"FluentLiteTsf64-060.dll":L"FluentLiteTsf32-060.dll");
        if(!bridge&&argc<=3)bridge=GetModuleHandleW(sizeof(void*)==8?L"FluentLiteTsf64-051.dll":L"FluentLiteTsf32-051.dll");
        if(!bridge&&argc<=3)bridge=GetModuleHandleW(sizeof(void*)==8?L"FluentLiteTsf64-050.dll":L"FluentLiteTsf32-050.dll");
        if(!bridge&&argc<=3)bridge=GetModuleHandleW(sizeof(void*)==8?L"FluentLiteTsf64-042.dll":L"FluentLiteTsf32-042.dll");
        if(!bridge&&argc<=3)bridge=GetModuleHandleW(sizeof(void*)==8?L"FluentLiteTsf64-041.dll":L"FluentLiteTsf32-041.dll");
        if(!bridge&&argc<=3)bridge=GetModuleHandleW(sizeof(void*)==8?L"FluentLiteTsf64-040.dll":L"FluentLiteTsf32-040.dll");
        if(!bridge&&argc<=3)bridge=GetModuleHandleW(sizeof(void*)==8?L"FluentLiteTsf64-035.dll":L"FluentLiteTsf32-035.dll");
        if(!bridge&&argc<=3)bridge=GetModuleHandleW(sizeof(void*)==8?L"FluentLiteTsf64-034.dll":L"FluentLiteTsf32-034.dll");
        if(!bridge&&argc<=3)bridge=GetModuleHandleW(sizeof(void*)==8?L"FluentLiteTsf64-033.dll":L"FluentLiteTsf32-033.dll");
        if(!bridge&&argc<=3)bridge=GetModuleHandleW(sizeof(void*)==8?L"FluentLiteTsf64-032.dll":L"FluentLiteTsf32-032.dll");
        if(!bridge&&argc<=3)bridge=GetModuleHandleW(sizeof(void*)==8?L"FluentLiteTsf64-031.dll":L"FluentLiteTsf32-031.dll");
        if(!bridge||!GetModuleFileNameW(bridge,source,MAX_PATH))return 26;
        wchar_t expected[MAX_PATH]{};GetModuleFileNameW(nullptr,expected,MAX_PATH);
        wcscpy(wcsrchr(expected,L'\\')+1,sizeof(void*)==8?L"FluentLiteTsf64.dll":L"FluentLiteTsf32.dll");
        printf("active TSF binary=%s\n",!_wcsicmp(expected,source)?"local test build":"installed bridge");
        if(argc>3&&_wcsicmp(expected,source))return 27;
        ITfDocumentMgr* current=nullptr;HRESULT focus=mgr->GetFocus(&current);
        printf("test document %08lx matches=%d active window=%d\n",focus,current==doc,GetFocus()==editor.window);
        if(current)current->Release();
        BOOL focused=FALSE;mgr->IsThreadFocus(&focused);
        printf("TSF focus=%d foreground=%d\n",focused,GetForegroundWindow()==editor.window);
        BYTE clean[256]{};SetKeyboardState(clean);
        auto fire=[&](int v,bool release=false){
            BOOL eat=FALSE;
            auto l=1|(MapVirtualKeyW(v,0)<<16)|(release?0xc0000000:0);
            if(release){MUST(router->TestKeyUp(v,l,&eat));if(eat)MUST(router->KeyUp(v,l,&eat));}
            else{MUST(router->TestKeyDown(v,l,&eat));if(eat)MUST(router->KeyDown(v,l,&eat));}
            pump();return eat;
        };
        for(char c:"NIHAO")if(c){if(!fire(c)){printf("FAIL KEYS PASSED THROUGH; no composition\n");return 22;}fire(c,true);}
        Sleep(80);pump();
        auto popup=FindWindowW(hostClassName(),nullptr);
        printf("nihao: composition=%d, candidate visible=%d\n",editor.opens,IsWindowVisible(popup));
        if(!IsWindowVisible(popup))return 37;
        fire(VK_ESCAPE);fire(VK_ESCAPE,true);
        for(char c:"RUANJIAN")if(c){if(!fire(c))return 22;fire(c,true);}
        BYTE state[256]{};
        state[VK_SHIFT]=state[VK_LSHIFT]=0x80;SetKeyboardState(state);fire(VK_SHIFT);fire('1');fire('1',true);
        state[VK_SHIFT]=state[VK_LSHIFT]=0;SetKeyboardState(state);fire(VK_SHIFT,true);
        if(wcscmp(editor.text,L"軟體")){printf("FAIL TSF Shift+1, expected traditional, first UTF16=U+%04x\n",editor.text[0]);return 23;}
        puts("REGISTERED_TSF_SHIFT_OK");
        for(char c:"NIHAO")if(c){if(!fire(c))return 31;fire(c,true);}
        fire(VK_SPACE);fire(VK_SPACE,true);
        if(wcscmp(editor.text,L"軟體你好"))return 32;
        for(char c:"ZHONGGUO")if(c){if(!fire(c))return 33;fire(c,true);}
        state[VK_SHIFT]=state[VK_RSHIFT]=0x80;SetKeyboardState(state);
        fire(VK_RSHIFT);fire('1');fire('1',true);
        state[VK_SHIFT]=state[VK_RSHIFT]=0;SetKeyboardState(state);fire(VK_RSHIFT,true);
        if(wcscmp(editor.text,L"軟體你好中國"))return 34;
        if(editor.opens!=4||editor.ends!=4)return 35;
        Sleep(50);pump();
        if(IsWindowVisible(FindWindowW(hostClassName(),nullptr)))return 36;
        puts("REGISTERED_TSF_COMMIT_OK x3 (Shift+1, Space, right Shift+1), idle hidden");
        router->Release();profiles->Release();mgr->SetFocus(nullptr);doc->Pop(TF_POPF_ALL);
        ctx->Release();doc->Release();mgr->Deactivate();mgr->Release();
        DestroyWindow(editor.window);CoUninitialize();return 0;
    }
    wchar_t path[MAX_PATH]{};GetModuleFileNameW(nullptr,path,MAX_PATH);
    wcscpy(wcsrchr(path,L'\\')+1,sizeof(void*)==8?L"FluentLiteTsf64.dll":L"FluentLiteTsf32.dll");
    auto module=LoadLibraryW(path);if(!module)return 12;
    auto get=(HRESULT (WINAPI*)(REFCLSID,REFIID,void**))GetProcAddress(module,"DllGetClassObject");
    IClassFactory* factory=nullptr;MUST(get(ServiceId,IID_IClassFactory,(void**)&factory));
    ITfTextInputProcessorEx* tip=nullptr;MUST(factory->CreateInstance(nullptr,IID_ITfTextInputProcessorEx,(void**)&tip));
    ITfKeyEventSink* keys=nullptr;MUST(tip->QueryInterface(IID_ITfKeyEventSink,(void**)&keys));
    auto active=tip->ActivateEx(mgr,tipId,0);
    if(active==E_INVALIDARG){
        printf("Isolated text-store test: calling COM key sink directly\n");
    }else MUST(active);
    auto press=[&](int k){
        BOOL eaten=0;MUST(keys->OnTestKeyDown(ctx,k,0,&eaten));
        if(!eaten){printf("Key rejected %d\n",k);exit(13);}
        MUST(keys->OnKeyDown(ctx,k,0,&eaten));pump();
    };
    auto expect=[&](const wchar_t* expected){
        if(wcscmp(editor.text,expected)){
            char buf[4096];WideCharToMultiByte(CP_UTF8,0,editor.text,-1,buf,sizeof(buf),nullptr,nullptr);
            printf("Wrong composition [%s], started %d ended %d\n",buf,editor.opens,editor.ends);exit(15);
        }
    };
    if(!search&&isolatedTest()){
        auto extraBack=[&](){
            BOOL eaten=TRUE;MUST(keys->OnTestKeyDown(ctx,VK_BACK,0,&eaten));
            if(eaten){puts("FAIL idle Backspace eaten");exit(80);}
        };
        const char* letters="QWERTYUIOPASDFGHJKLZXCVBNMQWERTYUIOPASDFGHJKLZXCVBNM";
        for(auto p=letters;*p;p++)press(*p);
        for(auto p=letters;*p;p++)press(VK_BACK);
        expect(L"");extraBack();pump();expect(L"");
        puts("BACKSPACE_SYNC_OK");
        editor.defer=true;
        for(char k:"NIHAO")if(k)press(k);
        for(int n=0;n<5;n++)press(VK_BACK);
        extraBack();
        if(!editor.waiting)return 82;
        editor.flush();pump();expect(L"");
        if(editor.opens!=editor.ends)return 81;
        // Queue a burst while the field already contains a live preedit.
        press('N');editor.defer=true;
        for(auto p=letters;*p;p++)press(*p);
        for(auto p=letters;*p;p++)press(VK_BACK);
        press(VK_BACK);extraBack();
        editor.flush();pump();expect(L"");
        if(editor.opens!=editor.ends)return 83;
        editor.defer=true;
        for(auto p=letters;*p;p++)press(*p);
        for(auto p=letters;*p;p++)press(VK_BACK);
        extraBack();press('S');
        editor.flush();pump();expect(L"s");
        press(VK_BACK);extraBack();expect(L"");
        editor.defer=true;
        for(char c:"NIHAO")if(c)press(c);
        press(VK_SPACE);editor.flush();pump();expect(L"你好");
        wcscpy(editor.text,L"");editor.begin=editor.end=0;
        puts("BACKSPACE_ASYNC_OK");
    }
    press('N');expect(L"n");press('I');expect(L"ni");press('H');press('A');press('O');
    // The installed search service may keep an identically named hidden
    // popup. Never inspect or send test events to a different client.
    auto pane=[](){
        HWND win=nullptr;
        while((win=FindWindowExW(nullptr,win,L"STATIC",L"流光拼音 · 搜索候选"))){
            if(GetWindowThreadProcessId(win,nullptr)==GetCurrentThreadId())return win;
        }
        return HWND(nullptr);
    };
    auto verifySearch=[&](){
        HWND win=pane();DWORD pid=0;GetWindowThreadProcessId(win,&pid);
        RECT bounds{};GetWindowRect(win,&bounds);
        printf("search window owned=%d visible=%d w=%ld h=%ld\n",pid==GetCurrentProcessId(),IsWindowVisible(win),bounds.right-bounds.left,bounds.bottom-bounds.top);
        if(!win||pid!=GetCurrentProcessId()||!IsWindowVisible(win)||IsWindowVisible(FindWindowW(hostClassName(),nullptr)))exit(70);
        if(GetForegroundWindow()==win||!(GetWindowLongW(win,GWL_EXSTYLE)&WS_EX_NOACTIVATE))exit(71);
        if(bounds.right-bounds.left<180||bounds.bottom-bounds.top<28)exit(72);
        HDC dc=GetDC(win);int lo=255,hi=0;
        for(int y=6;y<bounds.bottom-bounds.top-6;y+=2)for(int x=12;x<bounds.right-bounds.left-12;x+=2){
            COLORREF pixel=GetPixel(dc,x,y);if(pixel==CLR_INVALID)continue;
            int value=GetGValue(pixel);if(value<lo)lo=value;if(value>hi)hi=value;
        }
        ReleaseDC(win,dc);if(hi-lo<64)exit(73);
    };
    if(search){verifySearch();expect(L"ni hao");}
    press(VK_SPACE);
    if(search&&IsWindowVisible(pane()))return 74;
    expect(L"你好");
    for(char c:"SHIJIE")if(c)press(c);press('1');expect(L"你好世界");
    press('N');press(VK_ESCAPE);expect(L"你好世界");
    press('A');press('B');press(VK_RETURN);expect(L"你好世界ab");
    if(argc==2&&!strcmp(argv[1],"--shortcuts")){
        press(VK_OEM_2);press('H');press('F');expect(L"你好世界ab/hf");
        press('2');expect(L"你好世界ab已收到，谢谢你的提醒！");
        BOOL eaten=FALSE;MUST(keys->OnTestKeyDown(ctx,VK_RETURN,0,&eaten));
        if(eaten||editor.opens!=editor.ends)return 40;
        press(VK_OEM_2);press('H');press('F');press(VK_SPACE);
        expect(L"你好世界ab已收到，谢谢你的提醒！收到，我稍后回复。");
        press(VK_OEM_2);press('H');press(VK_ESCAPE);
        expect(L"你好世界ab已收到，谢谢你的提醒！收到，我稍后回复。");
        printf("SHORTCUT_TSF_OK x%zu inserted text only, next Enter passes through\n",sizeof(void*)*8);
    }
    if(argc==2&&!strcmp(argv[1],"--shortcuts")&&isolatedTest()){
        HWND h=FindWindowW(hostClassName(),nullptr);if(!h)return 51;
        auto wait=[](int ticks){for(int i=0;i<ticks;i++){Sleep(10);pump();}};
        auto visible=[](){return IsWindowVisible(FindWindowW(barClassName(),nullptr));};
        PostMessageW(h,WM_APP+66,0,0);wait(15);
        PostMessageW(h,WM_APP+77,1,0);wait(10);
        PostMessageW(h,WM_CLOSE,0,0);wait(10);
        MUST(keys->OnSetFocus(TRUE));wait(10);
        if(!visible())return 52;
        MUST(keys->OnSetFocus(FALSE));wait(18);
        if(visible())return 53;
        ITfThreadFocusSink* focus=nullptr;MUST(tip->QueryInterface(IID_ITfThreadFocusSink,(void**)&focus));
        MUST(focus->OnSetThreadFocus());wait(12);if(!visible())return 54;
        MUST(focus->OnKillThreadFocus());wait(18);if(visible())return 55;
        MUST(keys->OnSetFocus(TRUE));wait(12);if(!visible())return 56;
        ITfInputProcessorProfileActivationSink* profile=nullptr;
        MUST(tip->QueryInterface(IID_ITfInputProcessorProfileActivationSink,(void**)&profile));
        const GUID category={0x34745c63,0xb2f0,0x4784,{0x8b,0x67,0x5e,0x12,0xc8,0x70,0x1a,0x31}};
        GUID microsoft{},pinyin{};
        MUST(CLSIDFromString(L"{81D4E9C9-1D3B-41BC-9E6C-4B40BF79E35E}",&microsoft));
        MUST(CLSIDFromString(L"{FA550B04-5AD7-411F-A5AC-CA038EC515D7}",&pinyin));
        auto activate=[&](bool on){
            MUST(profile->OnActivated(TF_PROFILETYPE_INPUTPROCESSOR,0x804,ServiceId,category,ProfileId,nullptr,on?TF_IPSINK_FLAG_ACTIVE:0));
        };
        // Inject profile events through the actual DLL without changing the
        // desktop language or focusing an application.
        MUST(profile->OnActivated(TF_PROFILETYPE_INPUTPROCESSOR,0x804,microsoft,GUID{},pinyin,nullptr,TF_IPSINK_FLAG_ACTIVE));
        wait(12);if(!visible())return 57;
        activate(false);
        MUST(keys->OnSetFocus(TRUE));MUST(focus->OnSetThreadFocus());
        BOOL eaten=TRUE;MUST(keys->OnTestKeyUp(ctx,VK_SPACE,0,&eaten));
        if(eaten)return 58;
        wait(15);if(visible())return 59;
        activate(true);wait(12);if(!visible())return 60;
        MUST(profile->OnActivated(TF_PROFILETYPE_INPUTPROCESSOR,0x804,microsoft,category,pinyin,nullptr,TF_IPSINK_FLAG_ACTIVE));
        wait(15);if(visible())return 61;
        activate(true);wait(12);if(!visible())return 62;
        MUST(profile->OnActivated(TF_PROFILETYPE_KEYBOARDLAYOUT,0x409,GUID{},GUID{},GUID{},nullptr,TF_IPSINK_FLAG_ACTIVE));
        wait(15);if(visible())return 63;
        activate(true);wait(12);if(!visible())return 64;
        printf("PROFILE_SWITCH_OK x%zu deactivation, stale focus, Chinese TIP, keyboard layout, resume\n",sizeof(void*)*8);
        profile->Release();focus->Release();
        PostMessageW(FindWindowW(barClassName(),nullptr),WM_CLOSE,0,0);wait(10);
        printf("PROFILE_TSF_OK x%zu focus loss and return through both DLL sinks\n",sizeof(void*)*8);
    }
    printf("WINDOWS_TSF_OK x%zu ITextStoreACP preedit, space, number, Escape, Enter; start=%d end=%d\n",sizeof(void*)*8,editor.opens,editor.ends);
    if(search){
        press('S');press('H');press('I');press(VK_OEM_PLUS);verifySearch();
        RECT compactRect{},expandedRect{};
        GetWindowRect(pane(),&compactRect);
        BYTE mods[256]{};mods[VK_CONTROL]=mods[VK_LCONTROL]=128;SetKeyboardState(mods);
        press(VK_DOWN);mods[VK_CONTROL]=mods[VK_LCONTROL]=0;SetKeyboardState(mods);
        verifySearch();GetWindowRect(pane(),&expandedRect);
        if(expandedRect.bottom-expandedRect.top<=compactRect.bottom-compactRect.top)return 77;
        press(VK_ESCAPE);verifySearch();
        press(VK_OEM_MINUS);press(VK_ESCAPE);if(IsWindowVisible(pane()))return 75;
        press('N');verifySearch();MUST(keys->OnSetFocus(FALSE));if(IsWindowVisible(pane()))return 76;
        printf("SEARCH_VIEW_OK x%zu editor-local, pixels, no activate, space, numbers, page, escape, blur\n",sizeof(void*)*8);
    }
    keys->Release();tip->Deactivate();tip->Release();factory->Release();
    mgr->SetFocus(nullptr);doc->Pop(TF_POPF_ALL);ctx->Release();doc->Release();mgr->Deactivate();mgr->Release();
    DestroyWindow(editor.window);FreeLibrary(module);CoUninitialize();return 0;
}
