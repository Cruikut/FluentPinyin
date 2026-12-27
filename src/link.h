#pragma once
#include <windows.h>
constexpr GUID ServiceId={0xde63d3d1,0xf83e,0x4d99,{0xb8,0xd5,0x3e,0xdc,0x42,0xb9,0x4f,0xc4}};
constexpr GUID ProfileId={0x1860cc66,0x970d,0x4a6c,{0xa3,0x4c,0xb2,0x6d,0x61,0x88,0xc5,0x77}};
constexpr wchar_t ProfileText[]=L"0x0804:{DE63D3D1-F83E-4D99-B8D5-3EDC42B94FC4}{1860CC66-970D-4A6C-A34C-B26D6188C577}";
// Only the verification subprocesses opt into this separate local channel.
// Never publish test keystrokes to an installed host in the same session.
constexpr wchar_t TestChannel[]=L"FLUENT_LITE_ISOLATED_TEST";
inline bool isolatedTest(){
    wchar_t flag[2]{};
    return GetEnvironmentVariableW(TestChannel,flag,2)==1&&flag[0]==L'1';
}
inline const wchar_t* hostClassName(){
    return isolatedTest()?L"FluentPinyinLiteTestHostV1":L"FluentPinyinLiteHostV1";
}
inline void pipeName(wchar_t* out) {
    DWORD sid=0;
    ProcessIdToSessionId(GetCurrentProcessId(),&sid);
    wsprintfW(out,isolatedTest()?L"\\\\.\\pipe\\FluentPinyinLite_test_v1_%lu":L"\\\\.\\pipe\\FluentPinyinLite_v1_%lu",sid);
}
constexpr UINT PickMessage=WM_APP+127;
constexpr UINT ModeChangedMessage=WM_APP+128;
constexpr UINT ToggleModeMessage=WM_APP+68;
constexpr UINT ActivatedMessage=WM_APP+69;
constexpr UINT InactiveMessage=WM_APP+78;
constexpr UINT FocusedMessage=WM_APP+79;
constexpr UINT ProfileOffMessage=WM_APP+80;
inline const wchar_t* barClassName(){
    return isolatedTest()?L"FluentLiteBarTest":L"FluentLiteBar";
}
inline const wchar_t* indicatorClassName(){
    return isolatedTest()?L"FluentLiteModeTest":L"FluentLiteMode";
}
constexpr wchar_t ModeProperty[]=L"FluentLite.InputState";
constexpr GUID InputModeItem={0x2c77a81e,0x41cc,0x4178,{0xa3,0xa7,0x5f,0x8a,0x98,0x75,0x68,0xe6}};
constexpr DWORD Version=0x4C504601;
enum PacketKind:DWORD { Probe=1,Process,Cancel,TestPing,MousePick,SearchRefresh };
// Opt-in only. The ordinary key packet and reply stay wire-compatible with
// applications that have not restarted since an upgrade.
constexpr DWORD SearchView=0x10000,SearchClick=0x20000,SearchPrev=0x40000,SearchNext=0x80000;
// Extra pixels are sent only to clients that can display a second window.
constexpr DWORD SearchMenus=0x100000,SearchSelect=0x200000;
constexpr DWORD SearchVersion=0x4C504602,SearchMenuVersion=0x4C504603;
constexpr UINT SearchUpdate=WM_APP+129;
struct StripBitmap {
    DWORD width=0,height=0;
    DWORD bytes()const{return width&&height&&width<=3072&&height<=1080?4*width*height:0;}
};
struct SearchMenuFrame {DWORD center=0;StripBitmap size;};
inline bool searchApplication(const wchar_t* name){
    return !lstrcmpiW(name,L"SearchHost.exe")||!lstrcmpiW(name,L"SearchApp.exe")||
           !lstrcmpiW(name,L"StartMenuExperienceHost.exe");
}
struct KeyPacket {
    DWORD version=Version,kind=Probe,vk=0,mod=0,up=0,hwnd=0,tid=0;
    LONG x=0,y=0,w=0,h=0;
    DWORD dpi=96,callback=0;
};
struct Reply {
    DWORD version=Version,eaten=0,end=0;
    wchar_t text[256]{};
};
static_assert(sizeof(KeyPacket)==52 && sizeof(Reply)==524);
