// Interactive release check for the standard Win32 and RichEdit controls.
// Run only on an idle interactive desktop, after selecting Chinese input.
// The test never submits a form, sends Enter or touches the clipboard.
#include "../src/tsf/Protocol.h"
#include <stdio.h>
#include <initializer_list>
#include <wchar.h>
#include <imm.h>
#include <richedit.h>
#include <ctfutb.h>
struct ModeButtonTest:ITfLangBarItem{
    virtual HRESULT STDMETHODCALLTYPE OnClick(int,POINT,const RECT*)=0;
    virtual HRESULT STDMETHODCALLTYPE InitMenu(IUnknown*)=0;
    virtual HRESULT STDMETHODCALLTYPE OnMenuSelect(UINT)=0;
    virtual HRESULT STDMETHODCALLTYPE GetIcon(HICON*)=0;
    virtual HRESULT STDMETHODCALLTYPE GetText(BSTR*)=0;
};

static void pump(int duration=25){
    MSG m;auto end=GetTickCount64()+duration;
    do{
        while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessageW(&m);}
        Sleep(1);
    }while(GetTickCount64()<end);
}
static bool press(HWND editor,WORD vk){
    if(GetFocus()!=editor||GetForegroundWindow()!=GetAncestor(editor,GA_ROOT))return false;
    for(int k:{VK_CONTROL,VK_SHIFT,VK_MENU,VK_LWIN,VK_RWIN})if(GetAsyncKeyState(k)<0)return false;
    INPUT pair[2]{};
    pair[0].type=INPUT_KEYBOARD;pair[0].ki.wVk=vk;pair[0].ki.wScan=(WORD)MapVirtualKeyW(vk,0);
    pair[1]=pair[0];pair[1].ki.dwFlags=KEYEVENTF_KEYUP;
    if(SendInput(2,pair,sizeof(INPUT))!=2)return false;
    pump(62);return true;
}
static int test(HWND parent,ITfInputProcessorProfileMgr* profiles,ITfThreadMgr* tm,int kind){
    const bool secure=kind==2;
    HWND editor=CreateWindowExW(WS_EX_CLIENTEDGE,kind==1?MSFTEDIT_CLASS:L"EDIT",L"",
        WS_CHILD|WS_VISIBLE|ES_LEFT|ES_AUTOHSCROLL|(secure?ES_PASSWORD:0),12,8,360,35,parent,(HMENU)101,GetModuleHandleW(nullptr),nullptr);
    if(!editor)return 2;
    SetFocus(editor);pump(90);
    HRESULT hr=profiles->ActivateProfile(TF_PROFILETYPE_INPUTPROCESSOR,0x804,ServiceId,ProfileId,nullptr,0);
    pump(120);
    const GUID cat={0x34745c63,0xb2f0,0x4784,{0x8b,0x67,0x5e,0x12,0xc8,0x70,0x1a,0x31}};
    TF_INPUTPROCESSORPROFILE active{};
    profiles->GetActiveProfile(cat,&active);
    if(FAILED(hr)||active.clsid!=ServiceId||GetForegroundWindow()!=parent){puts("Profile or focus unavailable");return 3;}
    ITfDocumentMgr* doc=nullptr;ITfContext* context=nullptr;
    TF_STATUS status{};
    if(SUCCEEDED(tm->GetFocus(&doc))&&doc){
        if(SUCCEEDED(doc->GetTop(&context))&&context){context->GetStatus(&status);context->Release();}
        doc->Release();
    }
    // Exercise the state Windows supplied without forcing the IME open.
    if(auto imc=ImmGetContext(editor)){printf("open=%d ",ImmGetOpenStatus(imc));ImmReleaseContext(editor,imc);}
    for(char ch:"NIHAO")if(ch&&!press(editor,ch))return 4;
    auto popup=FindWindowW(hostClassName(),nullptr);
    bool visible=popup&&IsWindowVisible(popup);
    if(!secure&&!press(editor,VK_SPACE))return 4;
    pump(65);
    wchar_t text[80]{};
    if(!secure)GetWindowTextW(editor,text,80);
    bool correct=secure?!visible&&GetWindowTextLengthW(editor)==5:visible&&!wcscmp(text,L"你好")&&!IsWindowVisible(popup);
    printf("%s transitory=%d popup=%d %s\n",secure?"PASSWORD":kind==1?"RICHEDIT":"EDIT",!!(status.dwStaticFlags&TF_SS_TRANSITORY),visible,correct?"PASS":"FAIL");
    DestroyWindow(editor);pump(35);return correct?0:5;
}
static bool checkMode(ITfThreadMgr* tm){
    ITfLangBarItemMgr* mgr=nullptr;ITfLangBarItem* item=nullptr;
    if(FAILED(tm->QueryInterface(IID_ITfLangBarItemMgr,(void**)&mgr)))return false;
    HRESULT hr=mgr->GetItem(InputModeItem,&item);mgr->Release();
    if(FAILED(hr)||!item)return false;
    TF_LANGBARITEMINFO info{};BSTR label=nullptr;
    bool ok=SUCCEEDED(item->GetInfo(&info))&&info.clsidService==ServiceId&&
        SUCCEEDED(item->GetTooltipString(&label))&&label&&wcsstr(label,L"流光拼音");
    if(label)SysFreeString(label);
    const GUID iid={0x28c7f1d0,0xde25,0x11d2,{0xaf,0xdd,0x00,0x10,0x5a,0x27,0x99,0xb5}};
    ModeButtonTest* button=nullptr;
    if(FAILED(item->QueryInterface(iid,(void**)&button)))ok=false;
    if(button){
        HICON icon=nullptr;
        if(FAILED(button->GetIcon(&icon))||!icon)ok=false;
        if(icon)DestroyIcon(icon);
        // Toggle only an explicitly isolated test host, and restore its state.
        if(GetEnvironmentVariableW(L"FLUENT_TEST_MODE_TOGGLE",nullptr,0)){
            auto is=[&](const wchar_t* expected){
                BSTR name=nullptr;HRESULT hr=button->GetText(&name);
                bool eq=SUCCEEDED(hr)&&name&&wcscmp(name,expected)==0;
                if(name)SysFreeString(name);return eq;
            };
            if(!is(L"中"))ok=false;
            button->OnClick(2,POINT{},nullptr);pump(50);
            if(!is(L"英"))ok=false;
            button->OnClick(2,POINT{},nullptr);pump(50);
            if(!is(L"中"))ok=false;
        }
        button->Release();
    }
    item->Release();return ok;
}
int main(int argc,char** argv){
    if(argc<2||strcmp(argv[1],"--interactive"))return 40;
    bool local=argc>2&&!strcmp(argv[2],"--local");
    if(local){
        wchar_t path[MAX_PATH]{};GetModuleFileNameW(nullptr,path,MAX_PATH);
        wcscpy(wcsrchr(path,L'\\')+1,sizeof(void*)==8?L"app64.manifest":L"app32.manifest");
        ACTCTXW cfg{sizeof(cfg)};cfg.lpSource=path;ULONG_PTR cookie=0;
        auto ctx=CreateActCtxW(&cfg);
        if(ctx==INVALID_HANDLE_VALUE||!ActivateActCtx(ctx,&cookie))return 25;
    }
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    ITfThreadMgr* tm=nullptr;
    const GUID threadClass={0x529a9e6b,0x6587,0x4f23,{0xab,0x9e,0x9c,0x7d,0x68,0x3e,0x3c,0x50}};
    if(FAILED(CoCreateInstance(threadClass,nullptr,CLSCTX_INPROC_SERVER,IID_ITfThreadMgr,(void**)&tm)))return 1;
    TfClientId cid;if(FAILED(tm->Activate(&cid)))return 1;
    const GUID cls={0x33c53a50,0xf456,0x4884,{0xb0,0x49,0x85,0xfd,0x64,0x3e,0xcf,0xed}};
    ITfInputProcessorProfileMgr* profiles=nullptr;
    if(FAILED(CoCreateInstance(cls,nullptr,CLSCTX_INPROC_SERVER,IID_ITfInputProcessorProfileMgr,(void**)&profiles)))return 1;
    LoadLibraryExW(L"msftedit.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    HWND h=CreateWindowW(L"STATIC",L"流光 · 本地输入框验证",WS_OVERLAPPED|WS_CAPTION|WS_VISIBLE,
        160,260,405,104,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    SetForegroundWindow(h);pump(130);
    int rc=0;
    for(int kind=0;kind<3;kind++){
        int result=test(h,profiles,tm,kind);
        if(result)rc=result;
        if(result==3||result==4)break;
    }
    if(local&&rc!=3&&rc!=4){
        auto dll=GetModuleHandleW(sizeof(void*)==8?L"FluentLiteTsf64.dll":L"FluentLiteTsf32.dll");
        wchar_t path[MAX_PATH]{},expected[MAX_PATH]{};
        GetModuleFileNameW(nullptr,expected,MAX_PATH);
        wcscpy(wcsrchr(expected,L'\\')+1,sizeof(void*)==8?L"FluentLiteTsf64.dll":L"FluentLiteTsf32.dll");
        if(!dll||!GetModuleFileNameW(dll,path,MAX_PATH)||_wcsicmp(path,expected))rc=26;
        bool mode=checkMode(tm);printf("mode indicator=%s\n",mode?"PASS":"FAIL");if(!mode&&!rc)rc=27;
    }
    profiles->Release();DestroyWindow(h);tm->Deactivate();tm->Release();CoUninitialize();
    return rc;
}
