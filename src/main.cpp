#include "renderer.h"
#include "desktop.h"
#include "engine.h"
#include "assistant.h"
#include "indicator.h"
#include "widget.h"
#include "server.h"
#include <shellapi.h>
#include <shlobj.h>
#include <msctf.h>

constexpr UINT TrayMessage=WM_APP+61;
using InstallTipFn=BOOL(WINAPI*)(LPCWSTR,DWORD);

static bool installTip(bool add,bool check=false){
    HMODULE lib=LoadLibraryExW(L"input.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!lib)return false;
    auto fn=(InstallTipFn)GetProcAddress(lib,"InstallLayoutOrTip");
    bool ok=fn&&(check||fn(ProfileText,add?0:1));
    FreeLibrary(lib);return ok;
}
// ModeProperty is set only once the engine and pipe server are both ready.
// Check responsiveness in the installing user's session, not just the process name.
static bool hostReady(){
    HWND host=FindWindowW(hostClassName(),nullptr);
    if(!host||!GetPropW(host,ModeProperty))return false;
    DWORD_PTR reply=0;
    return SendMessageTimeoutW(host,WM_NULL,0,0,SMTO_ABORTIFHUNG|SMTO_BLOCK,200,&reply)!=0;
}
static int verifyStartup(){
    ULONGLONG until=GetTickCount64()+6500;
    do{
        if(hostReady())return 0;
        Sleep(75);
    }while(GetTickCount64()<until);
    if(!isolatedTest())MessageBoxW(nullptr,L"安装完成，但输入后台尚未就绪。请从开始菜单打开「流光拼音」，再运行「检测输入法」。",
        L"流光拼音 · 启动检查",MB_ICONWARNING);
    return 12;
}
// Read-only diagnostic. No keys or user text are collected.
static int diagnose(bool quiet){
    const GUID cls={0x33c53a50,0xf456,0x4884,{0xb0,0x49,0x85,0xfd,0x64,0x3e,0xcf,0xed}};
    const GUID iid={0x71c6e74c,0x0f28,0x11d8,{0xa8,0x2a,0x00,0x06,0x5b,0x84,0x43,0x5c}};
    HRESULT init=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    ITfInputProcessorProfileMgr* mgr=nullptr;
    HRESULT hr=CoCreateInstance(cls,nullptr,CLSCTX_INPROC_SERVER,iid,(void**)&mgr);
    bool ready=SUCCEEDED(hr)&&installTip(false,true);
    TF_INPUTPROCESSORPROFILE profile{};
    if(mgr){
        hr=mgr->GetProfile(TF_PROFILETYPE_INPUTPROCESSOR,0x0804,ServiceId,ProfileId,nullptr,&profile);
        mgr->Release();
    }
    if(SUCCEEDED(init))CoUninitialize();
    if(quiet)return ready?0:11;
    wchar_t info[512];bool registered=hr==S_OK&&profile.clsid==ServiceId;
    bool enabled=registered&&(profile.dwFlags&2);
    bool live=hostReady();
    swprintf(info,512,L"流光拼音 · 轻量版\n\n系统注册　%ls\n当前账户　%ls\n输入后台　%ls\n\n%ls",
        registered?L"已注册":L"未检测到",enabled?L"已启用":L"未启用",live?L"正在运行":L"未运行",
        !registered?L"请重新运行安装程序。":!enabled?L"请从开始菜单选择「为当前账户启用流光拼音」。":
        !live?L"请从开始菜单启动流光拼音。":L"按 Win + 空格选择流光拼音，然后在记事本试输 nihao。");
    MessageBoxW(nullptr,info,L"输入法检测",MB_OK|MB_ICONINFORMATION);return 0;
}
static void basePath(wchar_t* path){
    GetModuleFileNameW(nullptr,path,1024);
    if(auto s=wcsrchr(path,L'\\'))s[1]=0;
}
static void fileName(wchar_t* path,const wchar_t* file){basePath(path);wcscat(path,file);}

struct Host final:Services{
    PipeServer server;
    ModeIndicator indicator;
    QuickBar bar;
    bool inTray=false,profileActive=false,hideScheduled=false;
    bool localSearch=false,searchClick=false;
    DetailLayout searchOptions;
    DWORD profilePid=0,profileTid=0;
    // A keyboard layout alone cannot distinguish two Chinese input methods.
    static bool currentProfile(){
        const GUID cls={0x33c53a50,0xf456,0x4884,{0xb0,0x49,0x85,0xfd,0x64,0x3e,0xcf,0xed}};
        const GUID iid={0x71c6e74c,0x0f28,0x11d8,{0xa8,0x2a,0x00,0x06,0x5b,0x84,0x43,0x5c}};
        const GUID keyboard={0x34745c63,0xb2f0,0x4784,{0x8b,0x67,0x5e,0x12,0xc8,0x70,0x1a,0x31}};
        HRESULT init=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
        ITfInputProcessorProfileMgr* mgr=nullptr;
        TF_INPUTPROCESSORPROFILE p{};
        if(SUCCEEDED(CoCreateInstance(cls,nullptr,CLSCTX_INPROC_SERVER,iid,(void**)&mgr))){
            mgr->GetActiveProfile(keyboard,&p);mgr->Release();
        }
        if(SUCCEEDED(init))CoUninitialize();
        return p.clsid==ServiceId&&p.guidProfile==ProfileId;
    }
    void foregroundProfile(DWORD pid,DWORD tid){
        if(hideScheduled){KillTimer(hwnd,26);hideScheduled=false;}
        profilePid=pid;profileTid=tid;
        if(profileActive)return;
        profileActive=true;
        if(pref.widget)updateLauncher();
    }
    void scheduleLoss(){
        if(!profileActive||hideScheduled)return;
        hideScheduled=true;
        if(!SetTimer(hwnd,26,80,nullptr))lostProfile();
    }
    void lostProfile(){
        KillTimer(hwnd,26);
        if(!hideScheduled)return;
        hideScheduled=false;profileActive=false;profileTid=profilePid=0;
        bar.close();indicator.dismiss();
        if(!prefs&&(active()||shown)){invalidateContext();clearComposition();hide();}
    }
    ULONGLONG lastActivation=0;
    bool shown=false,testing=false,parked=false,checkFocus=false;
    NOTIFYICONDATAW icon{sizeof(icon)};
    UINT taskbar=0;
    HICON trayImage=nullptr;
    HANDLE timer=nullptr;
    int replies=0;
    bool configure(bool test){
        testing=test;init(test);
        wchar_t dll[1024]{},folder[1024]{};
        fileName(dll,L"rime.dll");fileName(folder,L"data");
        if(test){
            GetTempPathW(900,rimePath);
            wchar_t name[96];swprintf(name,96,L"FluentLite-check-%lu-%llu",GetCurrentProcessId(),GetTickCount64());
            wcscat(rimePath,name);
        }else{
            if(FAILED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,SHGFP_TYPE_CURRENT,rimePath)))return false;
            wcscat(rimePath,L"\\FluentPinyinLite");
            wchar_t key[16];
            for(int i=0;i<int(sizeof(icons)/sizeof(icons[0]));i++){
                swprintf(key,16,L"e%d",i);
                icons[i].hits=(int)GetPrivateProfileIntW(L"Emoji",key,0,pref.path);
            }
        }
        if(!CreateDirectoryW(rimePath,nullptr)&&GetLastError()!=ERROR_ALREADY_EXISTS)return false;
        if(!rime.start(dll,folder,rimePath))return false;
        traditional.folder=Text(folder)+L"\\build\\";
        wchar_t alt[1024];fileName(alt,L"FluentExtras.exe");helper=alt;
        // Test mode uses the fresh, isolated Rime directory above.
        applyOptions(true);
        if(test){
            wchar_t fixture[1024]{};
            DWORD n=GetEnvironmentVariableW(L"FLUENT_LITE_TEST_SHORTCUTS",fixture,1024);
            if(n&&n<1024&&!shortcuts.load(Text(fixture)+L"\\"))return false;
        }
        for(char c:"nihao")if(c)rime.type(c);
        refresh();
        bool good=words.count>0&&words.cn[0][0]>127;
        clearComposition();
        return good;
    }
    void tray(bool first=false){
        if(!first)PostMessageW(hwnd,WM_APP+74,0,0);
        SetPropW(hwnd,ModeProperty,(HANDLE)(ULONG_PTR)(cn?1:2));
        if(callback){
            DWORD pid=0;
            HWND dst=(HWND)(ULONG_PTR)callback;
            if(GetWindowThreadProcessId(dst,&pid)==ownerTid&&pid==ownerPid)
                PostMessageW(dst,ModeChangedMessage,0,0);
        }
        updateLauncher(first);
    }
    void refreshTrayImage(){
        DWORD light=1,len=sizeof(light);
        RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
            L"SystemUsesLightTheme",RRF_RT_REG_DWORD,nullptr,&light,&len);
        int id=light?104:105;
        HICON replacement=(HICON)LoadImageW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(id),IMAGE_ICON,
                                            GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),0);
        if(!replacement)return;
        if(trayImage)DestroyIcon(trayImage);
        trayImage=replacement;
    }
    void updateLauncher(bool first=false){
        if(pref.widget){
            // Desktop mode has no tray icon, including when another IME owns
            // the keyboard. Only the explicit menu/setting changes this mode.
            if(inTray&&(first||Shell_NotifyIconW(NIM_DELETE,&icon)))inTray=false;
            if(trayImage){DestroyIcon(trayImage);trayImage=nullptr;}
            if(!profileActive)bar.close();
            else if(!bar.show(hwnd,pref,cn,activePunctuation())&&prefs)notify(L"无法显示状态栏，请重试");
            return;
        }
        if(testing){bar.close();return;}
        if(!trayImage)refreshTrayImage();
        icon.hWnd=hwnd;icon.uID=1;icon.uFlags=NIF_MESSAGE|NIF_TIP|NIF_ICON;
        icon.uCallbackMessage=TrayMessage;
        wcscpy(icon.szTip,cn?L"流光拼音 · 轻量版  |  中文":L"流光拼音 · 轻量版  |  英文");
        icon.hIcon=trayImage?trayImage:LoadIconW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(101));
        if(first)inTray=false;
        if(!Shell_NotifyIconW(inTray?NIM_MODIFY:NIM_ADD,&icon)&&
           !Shell_NotifyIconW(inTray?NIM_ADD:NIM_MODIFY,&icon)){
            if(bar.window){pref.widget=true;pref.saveLauncher();}
            return;
        }
        inTray=true;bar.close();
    }
    void launcher(bool widget){
        if(widget&&!pref.widget&&!profileActive&&!testing)profileActive=currentProfile();
        pref.widget=widget;
        updateLauncher();pref.saveLauncher();repaint=true;
        if(prefs&&pref.widget!=widget)notify(L"切换失败，已保留现有入口");
    }
    void barTransparencyChanged()override{
        if(bar.window&&!bar.setTransparency(pref.values[BarTransparency]))
            notify(L"当前窗口无法调整透明度。");
    }
    void changeMode(){
        if(active()&&!predicting)return;
        invalidateContext();clearComposition();hide();cn=!cn;remember();tray();
    }
    void park(){
        // The tray needs the HWND while idle, but it must not have a surface
        // on a monitor. Detach the DWM material before returning to standby.
        shown=false;
        if(parked&&!IsWindowVisible(hwnd))return;
        parked=true;
        SetWindowPos(hwnd,HWND_NOTOPMOST,-32000,-32000,0,0,SWP_NOACTIVATE|SWP_HIDEWINDOW);
        SetWindowRgn(hwnd,nullptr,FALSE);
        DWORD none=1;MARGINS zero{};
        DwmSetWindowAttribute(hwnd,38,&none,sizeof(none));
        DwmExtendFrameIntoClientArea(hwnd,&zero);
        systemMica=false;regionDirty=true;
    }
    void hide(){
        if(prefs)return;
        park();cancelHint();notice=false;pendingMove=false;moving=false;animating=false;
        background.reset();g.glass.reset();stale=0;dirtySource=dirtyFilter=dirtyGlass=true;
        if(g.surface.h>physical(mainHeight))g.surface.reset();
        KillTimer(hwnd,9);
    }
    bool foreground(DWORD pid,DWORD tid){
        if(testing&&!checkFocus)return true;
        DWORD focusPid=0;
        HWND focused=GetForegroundWindow();
        DWORD focusTid=GetWindowThreadProcessId(focused,&focusPid);
        if(!focused||focusPid!=pid)return false;
        if(focusTid==tid)return true;
        GUITHREADINFO gi{sizeof(gi)};
        return GetGUIThreadInfo(0,&gi)&&gi.hwndFocus&&GetWindowThreadProcessId(gi.hwndFocus,nullptr)==tid;
    }
    void position(const KeyPacket& k){
        int space=physical(4);
        POINT point{k.x,k.y+int(limit((float)k.h,1,150))+space};
        RECT work=workArea({k.x,k.y});
        if(k.h>170||k.h<=0||k.x<work.left-4||k.x>work.right+4||k.y<work.top-4||k.y>work.bottom+4)
            GetCursorPos(&point);
        int popupHeight=physical(picker.open?Picker::height+2.f:
                                 maxBarH()+2+((stats||notice)?33:0));
        if(point.y+popupHeight>work.bottom)point.y=k.y-popupHeight-space;
        point=clamp(point);
        if(!shown||!IsWindowVisible(hwnd)){
            parked=false;pendingMove=false;
            applyBackdrop();
            if(!resizeWindow(point)||!frame(now(),true)){hide();return;}
            shown=true;
            SetWindowPos(hwnd,HWND_TOPMOST,0,0,0,0,SWP_NOSIZE|SWP_NOMOVE|SWP_NOACTIVATE|SWP_SHOWWINDOW);
            g.present();
            SetTimer(hwnd,9,170,nullptr);
        }else if(abs(point.x-anchor.x)>1||abs(point.y-anchor.y)>1){desired=point;pendingMove=true;}
    }
    bool stillFocused()override{return foreground(ownerPid,ownerTid);}
    void refreshSearch(){
        if(!localSearch||!callback)return;
        DWORD pid=0;auto dst=(HWND)(ULONG_PTR)callback;
        if(GetWindowThreadProcessId(dst,&pid)==ownerTid&&pid==ownerPid)
            PostMessageW(dst,SearchUpdate,0,0);
    }
    void reshow()override{
        if(localSearch){if(!searchClick)refreshSearch();return;}
        if(!panelVisible()){hide();return;}
        position(lastKey);repaint=true;
    }
    // Only a search client that owns this composition may request its pixels.
    // No desktop sampling, document text or user dictionary crosses this path.
    bool paintSearch(const KeyPacket& k,Reply& a,PipeServer::Slot& slot){
        if(!panelVisible()||prefs)return false;
        if(shown)hide();
        float target=float(clipi(int(k.dpi),384));if(target<96)target=96;
        // The Search client requests a single frame, never leave it mid-transition.
        motion.finish();
        g.setDpi(target);expand.set(drawer?1.f:0.f,true);
        layoutStrip(true);
        StripBitmap size{DWORD(nearest(width()*g.scale)),DWORD(nearest(extent()*g.scale))};
        if(!size.bytes()||!g.resize(size.width,size.height,target))return false;
        bool oldMica=mica,oldSystem=systemMica,oldDark=background.dark;
        mica=true;systemMica=false;
        background.dark=pref.textMode==2||(!pref.textMode&&systemDark);
        bool night=background.dark;
        bool good=compose()&&g.used==int(size.height);
        mica=oldMica;systemMica=oldSystem;background.dark=oldDark;
        if(!good)return false;
        // Keep the first bitmap exactly the same height. Allocate and rasterize
        // the detached choices only on demand, never on ordinary keystrokes.
        SearchMenuFrame extra{};
        bool withMenu=(k.mod&SearchMenus)&&variants.open();
        if(withMenu){
            searchOptions.arrangeMenu(g,variants,360);
            extra.center=DWORD(nearest(hintCenter(variants.row,variants.col)*g.scale));
            extra.size={DWORD(nearest(searchOptions.width*g.scale)),DWORD(nearest(searchOptions.height*g.scale))};
            if(!extra.size.bytes()||extra.center>size.width)return false;
        }
        DWORD primary=sizeof(a)+sizeof(size)+size.bytes();
        DWORD bytes=primary+(withMenu?sizeof(extra)+extra.size.bytes():0);
        auto data=(BYTE*)HeapAlloc(GetProcessHeap(),0,bytes);if(!data)return false;
        Reply tagged=a;tagged.version=withMenu?SearchMenuVersion:SearchVersion;
        memcpy(data,&tagged,sizeof(tagged));memcpy(data+sizeof(a),&size,sizeof(size));
        memcpy(data+sizeof(a)+sizeof(size),g.surface.bits,size.bytes());
        if(withMenu){
            Graphics tile;LocalBackdrop empty;
            if(!tile.resize(extra.size.width,extra.size.height,target)||
               !DetailPopup::compose(tile,empty,searchOptions,pref,0,night,false)){
                HeapFree(GetProcessHeap(),0,data);return false;
            }
            memcpy(data+primary,&extra,sizeof(extra));
            memcpy(data+primary+sizeof(extra),tile.surface.bits,extra.size.bytes());
        }
        slot.frame=data;slot.frameSize=bytes;return true;
    }
    void setupHotkey(){
        if(testing)return;
        UnregisterHotKey(hwnd,81);
        auto k=options.hotkey;
        if(options.correct&&!RegisterHotKey(hwnd,81,MOD_NOREPEAT|((k&256)?MOD_CONTROL:0)|((k&512)?MOD_SHIFT:0)|((k&1024)?MOD_ALT:0),k&255))
            MessageBoxW(nullptr,L"划词纠错快捷键已被占用，请在 AI 服务中更换。",L"流光拼音",MB_ICONINFORMATION);
    }
    void extras(int mode){
        if(testing)return;
        if(prefs)closeSettings();
        if(active()){clearComposition();hide();}
        invalidateContext();personal.save();
        wchar_t args[100];
        if(mode==2)swprintf(args,100,L"--correct %llu",(unsigned long long)(ULONG_PTR)GetForegroundWindow());
        else swprintf(args,100,L"--settings %d",mode);
        if((INT_PTR)ShellExecuteW(nullptr,L"open",helper.c_str(),args,nullptr,SW_SHOWNORMAL)<=32)
            MessageBoxW(nullptr,L"无法启动扩展程序，请关闭设置后重新覆盖安装。",L"流光拼音",MB_ICONWARNING);
    }
    void onRequest(const KeyPacket& k,Reply& a,DWORD pid,PipeServer::Slot& slot){
        if(k.kind==TestPing){a.eaten=1;return;}
        if(prefs||(!testing&&pid==GetCurrentProcessId()))return;
        if(k.kind!=Cancel&&!foreground(pid,k.tid))return;
        bool owner=pid==ownerPid&&k.tid==ownerTid&&k.hwnd==window&&k.callback==callback;
        if(k.kind==SearchRefresh){
            if(localSearch&&owner&&(k.mod&SearchView))paintSearch(k,a,slot);
            return;
        }
        bool previous=cn,priorPunctuation=activePunctuation();
        if(k.kind==Cancel&&(pid!=ownerPid||k.tid!=ownerTid))return;
        if(k.kind==Cancel||pid!=ownerPid||k.tid!=ownerTid||k.hwnd!=window)invalidateContext();
        if(k.kind!=Cancel)focusApp(pid);
        bool request=(k.mod&SearchView)&&(testing||searchApplication(app.c_str()));
        if(k.kind==Cancel)localSearch=false;
        if(k.kind==Process&&!k.up)localSearch=request;
        if(k.kind==MousePick&&request){
            if(!owner||!localSearch||!panelVisible())return;
            searchClick=true;
            if((k.mod&SearchSelect)&&(k.mod&SearchMenus)&&variants.open()){
                int choice=searchOptions.hit(LOWORD(k.w)/g.scale,HIWORD(k.w)/g.scale);
                if(variants.enabled(choice))commandFromMouse(TranslationMenu::Commit+choice);
            }else if(k.mod&SearchClick){
                cancelHint();
                mx=LOWORD(k.w)/g.scale;my=HIWORD(k.w)/g.scale;
                activateHit(hit());
                if(variants.open()&&!(k.mod&SearchMenus)){
                    // An older text service can only display a single frame.
                    cancelHint();commandFromMouse(Confirm);
                }
            }else if(k.mod&(SearchPrev|SearchNext)){
                cancelHint();
                int direction=k.mod&SearchPrev?-1:1;
                if(picker.open)picker.switchTo(picker.tab,picker.page+direction);else change(direction);
            }
            searchClick=false;
        }
        if(k.kind==Process&&!k.up){
            if(!mica&&!localSearch&&shown)sampleAt=0;
            lastKey=k;
            if(!predicting)KillTimer(hwnd,24);
        }
        handle(k,a,pid);
        // Probes and key-ups can outlive the input method that received the
        // key-down (especially Win+Space). They are never proof of focus.
        // Real input still recovers a missing activation from older clients.
        if(k.kind==Process&&!k.up&&!hideScheduled&&
            ((k.vk>='A'&&k.vk<='Z')||(a.eaten&&k.vk!=VK_SPACE&&k.vk!=VK_LWIN&&k.vk!=VK_RWIN)))
            foregroundProfile(pid,k.tid);
        if(previous!=cn)remember();
        if(!panelVisible()){hide();}
        else if(localSearch&&request){
            if(!k.up&&(k.kind==Process||k.kind==MousePick)&&!paintSearch(k,a,slot)){
                localSearch=false;position(k);
            }
        }else if(k.kind==Process||k.kind==MousePick){
            if(k.kind==Process)position(k);
            repaint=true;
        }
        if(previous!=cn)tray();
        else if(priorPunctuation!=activePunctuation()&&bar.window)bar.show(hwnd,pref,cn,activePunctuation());
        ++replies;
    }
    void showSettings(){
        if(prefs){SetForegroundWindow(hwnd);return;}
        invalidateContext();hide();
        clearComposition();
        parked=false;
        SetWindowLongPtrW(hwnd,GWL_EXSTYLE,GetWindowLongPtrW(hwnd,GWL_EXSTYLE)&~WS_EX_NOACTIVATE);
        togglePrefs();frame(now(),true);
        SetWindowPos(hwnd,HWND_TOPMOST,0,0,0,0,SWP_NOSIZE|SWP_NOMOVE|SWP_SHOWWINDOW|(testing?SWP_NOACTIVATE:0));
        g.present();if(!testing)SetForegroundWindow(hwnd);
    }
    void closeSettings()override{
        if(!prefs)return;
        ShowWindow(hwnd,SW_HIDE);
        SetWindowLongPtrW(hwnd,GWL_EXSTYLE,GetWindowLongPtrW(hwnd,GWL_EXSTYLE)|WS_EX_NOACTIVATE);
        togglePrefs();hide();
    }
    void commandFromMouse(int id)override{
        if(prefs){if(id==Settings)closeSettings();return;}
        if(id==Settings){
            if(!active())showSettings();
            else{commandFromMouse(Reset);SetTimer(hwnd,10,95,nullptr);}
            return;
        }
        if(!active()||!foreground(ownerPid,ownerTid))return;
        if(id==Picker::Toggle){
            if(!picker.open&&pref.tail!=Tail::Library)return;
            showPicker(!picker.open);reshow();return;
        }
        bool selectVariant=id>=TranslationMenu::Commit&&id<TranslationMenu::Commit+MaxSenses;
        if(id==Confirm||id==Reset||id>=Picker::Cell||selectVariant){
            DWORD pid=0;auto dst=(HWND)(ULONG_PTR)callback;
            if(GetWindowThreadProcessId(dst,&pid)!=ownerTid||pid!=ownerPid)return;
            if(selectVariant){
                if(!variants.open()||!variants.enabled(id-TranslationMenu::Commit))return;
                pending=id;
            }else if(id>=Picker::Cell){
                int item=picker.idAt(id-Picker::Cell);if(!picker.open||item<0)return;
                pending=Picker::Cell+item;
            }else pending=id==Reset?99:row*MaxChoices+index;
            pendingAt=GetTickCount64();
            if(!searchClick&&!PostMessageW(dst,PickMessage,0,0))pending=-1;
        }else if(id==Translate){
            if(!drawer)translations();
            if(words.english&&words.japanese)invoke(id);else notify(L"暂无译文");
        }else if(id==PreviousPage||id==NextPage)change(id==NextPage?1:-1);
        repaint=true;
    }
    void menu(){
        HMENU m=CreatePopupMenu();
        AppendMenuW(m,MF_STRING,1,L"输入法设置…");
        AppendMenuW(m,MF_STRING,11,pref.widget?L"收回系统托盘":L"切换到桌面状态栏");
        if(pref.widget){
            HMENU themes=CreatePopupMenu(),layouts=CreatePopupMenu();
            const wchar_t* tones[]={L"浅色",L"深色",L"跟随系统"};
            const wchar_t* styles[]={L"精简",L"带快捷短语",L"文字状态"};
            for(int i=0;i<3;i++){
                AppendMenuW(themes,MF_STRING|(pref.barTheme==i?MF_CHECKED:0),20+i,tones[i]);
                AppendMenuW(layouts,MF_STRING|(pref.barLayout==i?MF_CHECKED:0),30+i,styles[i]);
            }
            AppendMenuW(m,MF_POPUP,(UINT_PTR)themes,L"状态栏配色");
            AppendMenuW(m,MF_POPUP,(UINT_PTR)layouts,L"状态栏布局");
        }
        AppendMenuW(m,MF_STRING,8,L"输入与个人词库…");
        AppendMenuW(m,MF_STRING,10,L"快捷短语…");
        AppendMenuW(m,MF_STRING,9,L"AI 服务与纠错…");
        AppendMenuW(m,MF_STRING,2,cn?L"切换到英文":L"切换到中文");
        AppendMenuW(m,MF_STRING,3,L"为当前账户启用流光拼音");
        AppendMenuW(m,MF_STRING,7,L"检测输入法");
        AppendMenuW(m,MF_SEPARATOR,0,nullptr);

        AppendMenuW(m,MF_STRING|(stats?MF_CHECKED:0),4,L"候选窗显示性能");
        AppendMenuW(m,MF_STRING,6,L"使用说明");
        AppendMenuW(m,MF_STRING,5,L"退出流光拼音");
        POINT p;GetCursorPos(&p);SetForegroundWindow(hwnd);
        UINT cmd=TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,0,hwnd,nullptr);
        PostMessageW(hwnd,WM_NULL,0,0);DestroyMenu(m);
        if(cmd==11)launcher(!pref.widget);
        if(cmd>=20&&cmd<=22){pref.barTheme=cmd-20;launcher(true);}
        if(cmd>=30&&cmd<=32){pref.barLayout=cmd-30;launcher(true);}
        if(cmd==1)showSettings();
        if(cmd==8||cmd==9)extras(cmd-8);
        if(cmd==10)extras(3);
        if(cmd==7)diagnose(false);
        if(cmd==2)changeMode();
        if(cmd==3&&!installTip(true))MessageBoxW(nullptr,L"请打开简体中文的语言选项，手动添加「流光拼音 · 轻量版」。",L"流光拼音",MB_ICONINFORMATION);
        if(cmd==4)invoke(Background);
        if(cmd==5)running=false;
        if(cmd==6){wchar_t path[1024];fileName(path,L"使用说明.txt");ShellExecuteW(nullptr,L"open",path,nullptr,nullptr,SW_SHOW);}
    }
    LRESULT dispatch(UINT msg,WPARAM w,LPARAM l)override{
        if(msg==WM_APP+77&&w<=1&&prefs){launcher(w!=0);return 0;}
        if(msg==QuickBar::action&&bar.window){
            if(w==0)changeMode();
            if(w==1){activePunctuation()=!activePunctuation();bar.show(hwnd,pref,cn,activePunctuation());}
            if(w==2||w==3)extras(w==2?0:3);
            if(w==4){
                if(prefs)showSettings();
                else{section=1;commandFromMouse(Settings);}
            }
            if(w==5)menu();
            if(w==6)launcher(false);
            return 0;
        }
        if(msg==WM_APP+74){if(profileActive||prefs)indicator.show(cn,pref);return 0;}
        if(msg==InactiveMessage||msg==ProfileOffMessage){
            // Focus events concern only their owner. A confirmed profile change
            // on the foreground thread can also retire a stale owner record.
            if(w!=GetCurrentProcessId()&&profileActive&&
               ((profilePid==DWORD(w)&&profileTid==DWORD(l))||
                ((!profilePid||msg==ProfileOffMessage)&&foreground(DWORD(w),DWORD(l)))))
                scheduleLoss();
            return 0;
        }
        if(msg==ActivatedMessage||msg==FocusedMessage){
            if(w==GetCurrentProcessId()||!foreground(DWORD(w),DWORD(l)))return 0;
            foregroundProfile(DWORD(w),DWORD(l));
            if(msg==FocusedMessage)return 0;
            if(!testing&&!prefs&&!active()){
                auto ticks=GetTickCount64();
                if(ticks-lastActivation>600||DWORD(w)!=modePid){
                    lastActivation=ticks;focusApp(DWORD(w));tray();
                }
            }
            return 0;
        }
        if(msg==WM_APP+72&&w<=1){extras((int)w);return 0;}
        if(msg==WM_APP+73&&!testing){SetTimer(hwnd,25,80,nullptr);return 0;}
        if(msg==WM_HOTKEY&&w==81&&options.correct&&!active()){extras(2);return 0;}
        if(msg==WM_TIMER){
            if(w==26){lostProfile();return 0;}
            if(w==21){discardStandby();return 0;}
            if(w==22){
                KillTimer(hwnd,22);
                auto now=predictionClock();
                // A queued timer from the previous selection can arrive after
                // the next one started. Never cut its undo interval short.
                if(learningDue>now)SetTimer(hwnd,22,UINT(learningDue-now),nullptr);
                else{settleLearning(true);personal.save();}
                return 0;
            }
            if(w==23){suggest();return 0;}
            if(w==24){KillTimer(hwnd,24);if(predicting&&!picker.open){clearComposition();hide();refreshSearch();}return 0;}
            if(w==25){
                if(!active()&&!prefs){KillTimer(hwnd,25);applyOptions(false);setupHotkey();}
                return 0;
            }
            if(w==2&&options.explain&&!shortcutMode&&!blocked&&!prefs&&hoverId>=0&&hoverId<words.count&&!drawer&&!emoji&&!predicting)
                aiRequest(2,words.cn[hoverId]);
        }
        if(msg==ToggleModeMessage){
            if(!active()){invalidateContext();cn=!cn;remember();tray();}
            return 0;
        }
        if(msg==WM_WINDOWPOSCHANGING&&!shown&&!prefs){
            auto pos=(WINDOWPOS*)l;
            pos->flags&=~SWP_SHOWWINDOW;
        }
        if(msg==WM_SHOWWINDOW&&w&&!shown&&!prefs){
            PostMessageW(hwnd,WM_APP+67,0,0);return 0;
        }
        if(msg==WM_APP+67){if(!shown&&!prefs){parked=false;park();}return 0;}
        if(msg==WM_PAINT&&(shown||prefs)&&g.surface.bits&&g.used>0){
            PAINTSTRUCT ps{};BeginPaint(hwnd,&ps);g.present();EndPaint(hwnd,&ps);return 0;
        }
        if(msg==WM_MOUSEACTIVATE&&!prefs)return MA_NOACTIVATE;
        if(msg==WM_TIMER&&w==10){KillTimer(hwnd,10);showSettings();return 0;}
        if(msg==WM_CLOSE){if(prefs)closeSettings();else running=false;return 0;}
        if(msg==WM_APP+65){running=false;return 0;}
        if(msg==WM_APP+66){showSettings();return 0;}
        if(msg==WM_TIMER&&w==9){
            if(shown&&!foreground(ownerPid,ownerTid)){invalidateContext();clearComposition();hide();}
            return 0;
        }
        if(taskbar&&msg==taskbar){tray(true);return 0;}
        if((msg==WM_SETTINGCHANGE||msg==WM_THEMECHANGED)&&inTray&&!pref.widget){
            refreshTrayImage();updateLauncher();
        }
        if(msg==TrayMessage){
            if(l==WM_RBUTTONUP||l==WM_CONTEXTMENU)menu();
            if(l==WM_LBUTTONUP)showSettings();
            return 0;
        }
        if(!prefs&&(msg==WM_KEYDOWN||msg==WM_SYSKEYDOWN))return DefWindowProcW(hwnd,msg,w,l);
        return Desktop::dispatch(msg,w,l);
    }
    bool initWindow(HINSTANCE h){
        WNDCLASSEXW wc{sizeof(wc)};
        wc.lpfnWndProc=proc;wc.hInstance=h;wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
        wc.lpszClassName=hostClassName();
        wc.hIcon=LoadIconW(h,MAKEINTRESOURCEW(101));

        if(!RegisterClassExW(&wc))return false;
        dpi=int(GetDpiForSystem());
        if(!CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,hostClassName(),L"流光拼音 · 轻量版",
            WS_POPUP,-32000,-32000,0,0,nullptr,nullptr,h,(Desktop*)this))return false;
        if(!g.init(hwnd))return false;
        mica=pref.material==0;liquid=pref.material==2;
        park();
        startedWindow=true;taskbar=RegisterWindowMessageW(L"TaskbarCreated");
        timer=CreateWaitableTimerExW(nullptr,nullptr,2,TIMER_ALL_ACCESS);
        setupHotkey();updateStats(true);return true;
    }
    int loop(){
        profileActive=testing||(pref.widget&&currentProfile());
        tray(true);
        while(pump()){
            double t=now();
            double next=t+3600;
            if(shown||prefs){
                if((!prefs&&sampleAt<=t)||((pendingMove||animating||repaint)&&displayAt<=t))
                    if(!frame(t))return 6;
                if(!prefs)next=sampleAt;
                if(stats&&!prefs){
                    if(statsSince+1.0<=t)updateStats(false);
                    next=fmin(next,statsSince+1.0);
                }
                if(animating||repaint||pendingMove)next=fmin(next,displayAt);
            }
            int n=server.N;
            // Ready keystrokes take priority over a simultaneously arriving
            // answer. The helper thread itself is a waitable completion signal.
            bool waitingForReply=job&&job->thread;
            if(waitingForReply)server.waits[n++]=job->thread;
            DWORD timeout=INFINITE;
            if(next-t<3000){
                double left=next-now();
                if(left<=0)continue;
                if(left<=.025&&timer){
                    LARGE_INTEGER due;due.QuadPart=-(LONGLONG)(left*1.e7+1);
                    if(SetWaitableTimer(timer,&due,0,nullptr,nullptr,FALSE))server.waits[n++]=timer;
                    else timeout=(DWORD)ceil(left*1000);
                }else timeout=DWORD(ceil(left*1000));
            }
            DWORD hit=MsgWaitForMultipleObjectsEx(n,server.waits,timeout,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
            if(hit==WAIT_FAILED)return 7;
            if(hit<server.N)server.dispatch(hit,*this);
            else if(waitingForReply&&hit==server.N){
                complete();
                if(!job&&localSearch&&active())refreshSearch();
            }
        }
        return 0;
    }
    ~Host(){
        if(hwnd){UnregisterHotKey(hwnd,81);RemovePropW(hwnd,ModeProperty);}
        detail.dismiss();bar.close();
        if(inTray)Shell_NotifyIconW(NIM_DELETE,&icon);
        if(trayImage)DestroyIcon(trayImage);
        if(timer)CloseHandle(timer);
        if(!testing)pref.save();
        if(IsWindow(hwnd))DestroyWindow(hwnd);
    }
};

int WINAPI wWinMain(HINSTANCE h,HINSTANCE,wchar_t* args,int){
    if(wcsstr(args,L"--verify-startup"))return verifyStartup();
    if(wcsstr(args,L"--check-components"))return diagnose(true);
    if(wcsstr(args,L"--diagnose"))return diagnose(false);
    if(wcsstr(args,L"--enable")){
        if(installTip(true))return 0;
        MessageBoxW(nullptr,L"未能自动添加键盘。请确认已安装中文（简体，中国），再从开始菜单运行「为当前账户启用流光拼音」。",L"流光拼音 · 轻量版",MB_ICONWARNING);
        return 1;
    }
    if(wcsstr(args,L"--disable"))return installTip(false)?0:1;
    bool test=wcsstr(args,L"--test-host")!=nullptr;
    if(test&&!isolatedTest())return 12;
    HWND previous=FindWindowW(hostClassName(),nullptr);
    if(wcsstr(args,L"--quit")){
        if(previous){
            PostMessageW(previous,WM_APP+65,0,0);
            for(int i=0;i<80&&IsWindow(previous);i++)Sleep(25);
        }
        return 0;
    }
    bool background=wcsstr(args,L"--background")!=nullptr;
    HANDLE instance=CreateMutexW(nullptr,TRUE,isolatedTest()?L"Local\\FluentPinyinLiteTestHostV1":L"Local\\FluentPinyinLiteHostV1");
    if(!instance||GetLastError()==ERROR_ALREADY_EXISTS){
        if(previous&&!background&&!test)PostMessageW(previous,WM_APP+66,0,0);
        return test?10:0;
    }
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    int exit=0;
    {
        Host host;
        host.checkFocus=test&&wcsstr(args,L"--require-focus")!=nullptr;
        if(!host.configure(test))exit=2;
        else if(!host.initWindow(h)||!host.server.start())exit=3;
        else{
            if(!test&&!background)host.showSettings();
            exit=host.loop();
        }
        if(exit&&!test)MessageBoxW(nullptr,exit==2?L"未能加载拼音词库。请重新安装完整版本。":L"输入法后台启动失败，请确认没有另一个实例。",L"流光拼音",MB_ICONERROR);
        if(test){
            FILE* f=_wfopen(L"host-memory.txt",L"wb");
            if(f){fprintf(f,"process_ws=%.2f MiB private_ws=%.2f MiB cpu_ms=%.1f replies=%d\n",
                residentMiB(),privateResidentMiB(),processMs(),host.replies);fclose(f);}
        }
    }
    ReleaseMutex(instance);CloseHandle(instance);return exit;
}
