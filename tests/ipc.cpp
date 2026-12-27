#include "../src/tsf/Protocol.h"
#include <stdio.h>
#include <wchar.h>
#include <algorithm>

int main(){
    SetConsoleOutputCP(65001);
    Client c;Reply a;KeyPacket k;
    k.tid=GetCurrentThreadId();k.hwnd=(DWORD)(ULONG_PTR)GetConsoleWindow();
    k.x=100;k.y=100;k.h=19;k.dpi=96;
    LARGE_INTEGER freq{},t{};QueryPerformanceFrequency(&freq);QueryPerformanceCounter(&t);
    int passed=0,rounds=0;
    double latency[512]{};
    auto press=[&](int vk,DWORD mod=0,bool up=false){
        LARGE_INTEGER start,finish;
        QueryPerformanceCounter(&start);
        k.vk=vk;k.up=up;k.mod=mod;k.kind=Probe;
        if(!c.call(k,a)){printf("FAIL probe code=%d error=%lu\n",vk,GetLastError());exit(2);}
        bool eaten=a.eaten;
        k.kind=Process;
        if(!c.call(k,a)){printf("FAIL process code=%d\n",vk);exit(3);}
        if(a.eaten!=eaten){printf("FAIL probe inconsistency %d\n",vk);exit(4);}
        QueryPerformanceCounter(&finish);
        if(rounds>=512)exit(6);
        latency[rounds++]=(finish.QuadPart-start.QuadPart)*1000./freq.QuadPart;
        return a.eaten!=0;
    };
    auto type=[&](const char* text){while(*text)press(*text++);};
    auto check=[&](bool ok,const char* tag){
        if(!ok){char buf[1024];WideCharToMultiByte(CP_UTF8,0,a.text,-1,buf,sizeof(buf),nullptr,nullptr);
            printf("FAIL %s latest=[%s] end=%lu\n",tag,buf,a.end);exit(5);}
        passed++;
    };
    auto commit=[&](int vk,const wchar_t* expected,const char* name,DWORD mod=0){
        press(vk,mod);check(a.end&&!wcscmp(a.text,expected),name);
    };
    k.kind=TestPing;check(c.call(k,a)&&a.eaten,"bridge ping");
    type("NIHAO");commit(VK_SPACE,L"你好","hello");
    HWND popup=FindWindowW(hostClassName(),nullptr);
    type("NI");
    check(popup&&IsWindowVisible(popup),"visible candidate bar");
    check((GetWindowLongW(popup,GWL_EXSTYLE)&WS_EX_NOACTIVATE)&&
        SendMessageW(popup,WM_MOUSEACTIVATE,0,0)==MA_NOACTIVATE,"no activation");
    DWORD effect=0;
    auto dwm=LoadLibraryExW(L"dwmapi.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    auto getAttr=(HRESULT (WINAPI*)(HWND,DWORD,void*,DWORD))GetProcAddress(dwm,"DwmGetWindowAttribute");
    check(getAttr&&SUCCEEDED(getAttr(popup,38,&effect,4))&&effect==2,"Mica");
    FreeLibrary(dwm);
    press(VK_ESCAPE);
    check(!IsWindowVisible(popup),"hide on cancel");
    type("NIHAOSHIJIE");commit(VK_SPACE,L"你好世界","sentence");
    type("NIHAO");commit(VK_OEM_COMMA,L"你好，","punctuation during composition");
    // Two nihao commits must no longer replace the stock nh leader.
    type("NH");commit(VK_SPACE,L"女孩","stable abbreviation after two full spellings");
    type("ZHONGGUO");commit('1',L"中国","country");
    type("SHURUFA");commit(VK_SPACE,L"输入法","input method");
    type("LIUGUANG");commit('1',L"流光","liuguang");
    type("NIHAO");press(VK_OEM_5);press(VK_TAB);commit('1',L"hello","drawer English");
    type("NIHAO");press(VK_OEM_5);press(VK_TAB);press(VK_TAB);commit('1',L"こんにちは","drawer Japanese");
    type("RUANJIAN");commit('1',L"軟體","TW direct",512);
    type("NIHAO");commit(VK_OEM_4,L"你","head");
    type("NIHAO");commit(VK_OEM_6,L"好","tail");
    type("EMJHUA");commit(VK_SPACE,L"🌸","emoji");
    type("ABC");press(VK_BACK);commit(VK_RETURN,L"ab","raw");
    type("SHI");check(press(VK_OEM_PLUS),"page forward");check(press(VK_OEM_MINUS),"page back");commit(VK_ESCAPE,L"","escape");
    check(!press(VK_OEM_PLUS)&&!press(VK_OEM_MINUS)&&!press('1',512),"pass through");
    check(!press('3')&&!press(VK_OEM_PERIOD),"decimal");
    commit(VK_OEM_PERIOD,L"。","period");
    auto togglePunctuation=[&](){
        press(VK_CONTROL,256);
        check(press(VK_OEM_3,256)&&!a.end,"Ctrl+grave toggles punctuation without committing");
        press(VK_OEM_3,256,true);press(VK_CONTROL,0,true);
    };
    check(!press(VK_OEM_3),"bare grave passes through");
    commit(VK_OEM_COMMA,L"，","bare grave preserves Chinese punctuation");
    togglePunctuation();check(!press(VK_OEM_COMMA),"ASCII punctuation in Chinese");
    togglePunctuation();commit(VK_OEM_COMMA,L"，","Chinese punctuation restored");
    type("NI");togglePunctuation();type("HAO");commit(VK_SPACE,L"你好","punctuation toggle retains preedit");
    check(!press(VK_OEM_COMMA),"punctuation switched while composing");
    togglePunctuation();
    press(VK_SHIFT,512);press(VK_SHIFT,0,true);
    check(!press(VK_OEM_COMMA),"ASCII punctuation in English");
    togglePunctuation();commit(VK_OEM_COMMA,L"，","Chinese punctuation in English");
    togglePunctuation();check(!press(VK_OEM_COMMA),"ASCII punctuation restored in English");
    press(VK_SHIFT,512);press(VK_SHIFT,0,true);
    commit(VK_OEM_COMMA,L"，","independent Chinese punctuation retained");
    puts("PUNCTUATION_IPC_OK Ctrl+grave CN/EN, bare pass-through and live composition");
    press(VK_CONTROL,256);press('C',256);press(VK_CONTROL,0,true);
    check(press('N'),"ctrl chord");press(VK_ESCAPE);
    press(VK_CONTROL,256);press(VK_CONTROL,0,true);check(press('N'),"plain Ctrl stays in Chinese");press(VK_ESCAPE);
    press(VK_SHIFT,512);press('A',512);press(VK_SHIFT,0,true);
    check(press('N'),"Shift chord stays in Chinese");press(VK_ESCAPE);
    press(VK_SHIFT,512);press(VK_SHIFT,0,true);check(!press('N'),"en");
    press(VK_SHIFT,512);press(VK_SHIFT,0,true);check(press('N'),"cn");press(VK_ESCAPE);
    type("ZHONG");press(VK_BACK);press('G');commit(VK_SPACE,L"中","pinyin editing");
    type("ZHONGGUO");commit('1',L"中國","traditional",512);
    type("NIHAO");press(VK_OEM_5);press(VK_TAB);press(VK_TAB);press(VK_TAB);commit(VK_SPACE,L"你好","tab cycle");
    // Probes, key release and process messages must agree during rapid undo.
    for(int i=0;i<4;++i){
        type("Q");commit('2',L"去","Q second choice unchanged by quick deletion");
        check(!press(VK_BACK),"undo passes through to editor");
    }
    type("Q");commit('1',L"请","Q first choice unaffected");
    type("QING");commit('1',L"请","qing first choice unaffected");
    type("HEIYEJUNLIN");commit(VK_SPACE,L"黑夜君临","full composition");
    check(!press(VK_BACK),"delete last full phrase");
    type("HEIYEJUNLIN");commit(VK_SPACE,L"黑夜君临","same full composition after delete");
    for(int n=0;n<3;n++){
        type("ANTIGRAVITY");commit(VK_RETURN,L"antigravity","intentional literal");
    }
    type("ANTI");commit(VK_SPACE,L"antigravity","learned prefix first");
    for(auto code:{"WZRY","WANGZHERY","WANGZHERONGYAO"}){
        type(code);commit(VK_SPACE,L"王者荣耀","game name whole, initial or mixed");
    }
    type("WZRY");commit('2',L"文职人员","same abbreviation alternate retained");
    for(auto code:{"CYHX","CHUANYUEHX","CHUANYUEHUOXIAN"}){
        type(code);commit('1',L"穿越火线","second game name by number");
    }
    puts("NAMED_IPC_OK common names, abbreviation, mixed, full, retained alternative");
    puts("QUICK_UNDO_IPC_OK q, qing, long phrases and intentional literal prefix");
    LARGE_INTEGER done;QueryPerformanceCounter(&done);
    std::sort(latency,latency+rounds);
    printf("KEY_ROUNDTRIP x%zu median=%.4f ms p95=%.4f ms max=%.4f ms\n",
           sizeof(void*)*8,latency[rounds/2],latency[(95*rounds-1)/100],latency[rounds-1]);
    printf("IPC_OK x%zu %d checks %d keystrokes mean %.3f ms incl probes\n",sizeof(void*)*8,passed,rounds,(done.QuadPart-t.QuadPart)*1000./freq.QuadPart/rounds);
}
