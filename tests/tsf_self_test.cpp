#include "../src/tsf/Protocol.h"
#include <stdio.h>
#define CHECK(x) do { if(!(x)){printf("FAIL line %d %s\n",__LINE__,#x);return 1;} } while(0)
static DWORD WINAPI echo(void* p) {
    HANDLE h=(HANDLE)p;
    if(!ConnectNamedPipe(h,nullptr) && GetLastError()!=ERROR_PIPE_CONNECTED) return 1;
    KeyPacket packet;DWORD n=0;
    if(!ReadFile(h,&packet,sizeof(packet),&n,nullptr)||n!=sizeof(packet))return 2;
    Reply r;r.eaten=packet.kind==TestPing;lstrcpyW(r.text,L"流光🌸😂");
    return !(WriteFile(h,&r,sizeof(r),&n,nullptr)&&n==sizeof(r));
}
int main(){
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(nullptr,path,MAX_PATH);
    auto q=path+lstrlenW(path);
    while(q>path && q[-1]!=L'\\') --q;
    lstrcpyW(q,sizeof(void*)==8?L"FluentLiteTsf64.dll":L"FluentLiteTsf32.dll");
    HMODULE m=LoadLibraryW(path); CHECK(m);
    int sizes[]={16,20,24,32,40,48,64};
    for(int side:sizes){
        HICON icon=(HICON)LoadImageW(m,MAKEINTRESOURCEW(101),IMAGE_ICON,side,side,0);CHECK(icon);
        ICONINFO details{};CHECK(GetIconInfo(icon,&details));
        BITMAPINFO info{};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth=side;info.bmiHeader.biHeight=-side;
        info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;
        DWORD pixels[64*64]{};HDC dc=GetDC(nullptr);
        CHECK(GetDIBits(dc,details.hbmColor,0,side,pixels,&info,DIB_RGB_COLORS)==side);
        ReleaseDC(nullptr,dc);
        int transparent=0,solid=0;
        for(int j=0;j<side*side;j++){transparent+=(pixels[j]>>24)==0;solid+=(pixels[j]>>24)>215;}
        CHECK(transparent>side*side*55/100&&solid>side*side/25);
        DeleteObject(details.hbmColor);DeleteObject(details.hbmMask);DestroyIcon(icon);
    }
    printf("ICON_ALPHA_OK x%d seven sizes\n",int(sizeof(void*)*8));
    auto factory=(HRESULT(WINAPI*)(REFCLSID,REFIID,void**))GetProcAddress(m,"DllGetClassObject");
    auto unload=(HRESULT(WINAPI*)())GetProcAddress(m,"DllCanUnloadNow");
    CHECK(factory && unload && GetProcAddress(m,"DllRegisterServer") && GetProcAddress(m,"DllUnregisterServer"));
    IClassFactory* f=nullptr;
    CHECK(factory(ServiceId,IID_IClassFactory,(void**)&f)==S_OK);
    ITfTextInputProcessorEx* tip=nullptr;
    CHECK(f->CreateInstance(nullptr,IID_ITfTextInputProcessorEx,(void**)&tip)==S_OK);
    CHECK(unload()==S_FALSE);
    GUID ids[]={IID_ITfInputProcessorProfileActivationSink,IID_ITfThreadFocusSink,IID_ITfKeyEventSink,IID_ITfThreadMgrEventSink,IID_ITfCompositionSink,IID_ITfTextInputProcessor};
    for(auto& id:ids){
        IUnknown* u=nullptr; CHECK(tip->QueryInterface(id,(void**)&u)==S_OK); u->Release();
    }
    tip->Release(); f->Release(); CHECK(unload()==S_OK);
    FreeLibrary(m);
    CHECK(SetEnvironmentVariableW(TestChannel,L"1")&&isolatedTest());
    wchar_t name[100]; pipeName(name);
    auto server=CreateNamedPipeW(name,PIPE_ACCESS_DUPLEX|FILE_FLAG_FIRST_PIPE_INSTANCE,PIPE_TYPE_BYTE,1,512,512,1000,nullptr);
    CHECK(server!=INVALID_HANDLE_VALUE);
    auto thread=CreateThread(nullptr,0,echo,server,0,nullptr); CHECK(thread);
    Client pipe;
    KeyPacket msg;msg.kind=TestPing;
    Reply reply;
    CHECK(pipe.call(msg,reply)&&reply.eaten&&!lstrcmpW(reply.text,L"流光🌸😂"));
    CHECK(WaitForSingleObject(thread,1000)==WAIT_OBJECT_0);
    CloseHandle(thread);CloseHandle(server);pipe.close();
    DWORD t=GetTickCount();
    for(int i=0;i<100;i++) CHECK(!pipe.call(msg,reply));
    CHECK(GetTickCount()-t<30);
    CoUninitialize();
    printf("TSF_SELF_TEST_OK x%d exports COM UTF16 pipe offline\n",int(sizeof(void*)*8));
}
