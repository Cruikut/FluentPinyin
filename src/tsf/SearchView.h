#pragma once
#include <dwmapi.h>

// Windows Search is above ordinary desktop windows. Present only our own
// candidate DIB in the text-service UI thread, in the editor's own UI band.
struct SearchLayer {
    HWND window=nullptr,callback=nullptr;
    WNDPROC original=nullptr;
    StripBitmap size{};
    BYTE* pixels=nullptr;
    DWORD capacity=0;
    bool isMenu=false;
    static LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l){
        auto self=(SearchLayer*)GetWindowLongPtrW(h,GWLP_USERDATA);
        if(!self)return DefWindowProcW(h,msg,w,l);
        if(msg==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
        if(msg==WM_ERASEBKGND)return 1;
        if(msg==WM_PAINT){
            PAINTSTRUCT ps{};HDC dc=BeginPaint(h,&ps);
            if(self->pixels&&self->size.bytes()){
                auto w=self->size.width,ht=self->size.height;
                BITMAPINFO bi{};auto& b=bi.bmiHeader;
                b.biSize=sizeof(b);b.biWidth=w;b.biHeight=-LONG(ht);
                b.biPlanes=1;b.biBitCount=32;b.biCompression=BI_RGB;
                SetDIBitsToDevice(dc,0,0,w,ht,0,0,0,ht,self->pixels,&bi,DIB_RGB_COLORS);
            }
            EndPaint(h,&ps);return 0;
        }
        if(msg==WM_LBUTTONUP||msg==WM_MOUSEWHEEL){
            if(self->isMenu&&msg==WM_MOUSEWHEEL)return 0;
            UINT action=msg==WM_LBUTTONUP?(self->isMenu?SearchSelect:SearchClick):(GET_WHEEL_DELTA_WPARAM(w)>0?SearchPrev:SearchNext);
            if(self->callback)PostMessageW(self->callback,PickMessage,action,l);
            return 0;
        }
        if(msg==WM_NCDESTROY){
            self->window=nullptr;SetWindowLongPtrW(h,GWLP_USERDATA,0);
        }
        return CallWindowProcW(self->original,h,msg,w,l);
    }
    void dismiss(){
        if(window&&IsWindowVisible(window))ShowWindow(window,SW_HIDE);
        if(pixels){HeapFree(GetProcessHeap(),0,pixels);pixels=nullptr;capacity=0;}
        size={};
    }
    void close(){
        dismiss();
        if(window){DestroyWindow(window);window=nullptr;}
        callback=nullptr;
    }
    ~SearchLayer(){close();}
    bool create(HWND focus,HWND receiver){
        if(window)return true;
        HWND owner=focus?GetAncestor(focus,GA_ROOT):nullptr;
        if(owner&&GetWindowThreadProcessId(owner,nullptr)!=GetCurrentThreadId())owner=nullptr;
        window=CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW|WS_EX_TOPMOST,L"STATIC",
            isMenu?L"流光拼音 · 译文选项":L"流光拼音 · 搜索候选",WS_POPUP,0,0,1,1,owner,nullptr,module,nullptr);
        if(!window)return false;
        callback=receiver;
        SetWindowLongPtrW(window,GWLP_USERDATA,(LONG_PTR)this);
        original=(WNDPROC)SetWindowLongPtrW(window,GWLP_WNDPROC,(LONG_PTR)proc);
        if(!original){close();return false;}
        DWORD corners=2;DwmSetWindowAttribute(window,33,&corners,sizeof(corners));
        return true;
    }
    bool readPixels(Client& pipe,DWORD start){
        StripBitmap frame{};
        if(!pipe.transfer(false,&frame,sizeof(frame),start)||!frame.bytes())return false;
        if(capacity<frame.bytes()){
            auto fresh=(BYTE*)(pixels?HeapReAlloc(GetProcessHeap(),0,pixels,frame.bytes()):
                                      HeapAlloc(GetProcessHeap(),0,frame.bytes()));
            if(!fresh)return false;
            pixels=fresh;capacity=frame.bytes();
        }
        if(!pipe.transfer(false,pixels,frame.bytes(),start))return false;
        size=frame;return true;
    }
    bool present(LONG x,LONG y){
        if(!SetWindowPos(window,HWND_TOPMOST,x,y,size.width,size.height,SWP_NOACTIVATE|SWP_NOOWNERZORDER|SWP_SHOWWINDOW))return false;
        RedrawWindow(window,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW);return true;
    }
};
struct SearchPopup : SearchLayer {
    SearchLayer menu;
    void dismiss(){menu.dismiss();SearchLayer::dismiss();}
    void close(){menu.close();SearchLayer::close();last={};}
    KeyPacket last{};
    int eligible=-1;
    bool applies(){
        if(eligible<0){
            wchar_t path[MAX_PATH]{};
            DWORD n=GetModuleFileNameW(nullptr,path,MAX_PATH);
            const wchar_t* file=path;
            if(n&&n<MAX_PATH)for(DWORD i=0;i<n;i++)if(path[i]=='\\')file=path+i+1;
            eligible=n&&n<MAX_PATH&&searchApplication(file);
            if(isolatedTest()){
                wchar_t flag[2]{};
                eligible=GetEnvironmentVariableW(L"FLUENT_LITE_TEST_SEARCH",flag,2)==1&&flag[0]=='1';
            }
        }
        return eligible!=0;
    }
    bool receive(Client& pipe,const KeyPacket& k,bool withMenu){
        DWORD start=GetTickCount(),center=0;
        if(!window||!readPixels(pipe,start))return false;
        if(withMenu){
            if(!pipe.transfer(false,&center,sizeof(center),start)||center>size.width||
               !menu.readPixels(pipe,start))return false;
        }else menu.dismiss();
        last=k;
        RECT ownerRect{};
        HWND owner=GetWindow(window,GW_OWNER);
        bool valid=owner&&GetWindowRect(owner,&ownerRect);
        POINT pt{k.x,k.y};
        int dpi=int(k.dpi);if(dpi<96||dpi>384)dpi=96;
        int gap=MulDiv(4,dpi,96);
        bool caret=k.h>0&&k.h<MulDiv(112,dpi,96)&&(!valid||PtInRect(&ownerRect,pt));
        if(!caret){
            if(valid)pt={ownerRect.left+MulDiv(40,dpi,96),ownerRect.top+MulDiv(76,dpi,96)};
            else GetCursorPos(&pt);
        }
        MONITORINFO mi{sizeof(mi)};
        if(!GetMonitorInfoW(MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST),&mi))return false;
        auto bounds=mi.rcWork;
        LONG x=pt.x,y=pt.y+(caret?k.h:0)+gap;
        if(y+LONG(size.height)>bounds.bottom)y=pt.y-LONG(size.height)-gap;
        if(x+LONG(size.width)>bounds.right)x=bounds.right-LONG(size.width);
        if(x<bounds.left)x=bounds.left;
        if(y<bounds.top)y=bounds.top;
        if(!present(x,y))return false;
        if(!withMenu)return true;
        menu.isMenu=true;
        if(!menu.create(window,callback))return false;
        LONG mw=LONG(menu.size.width),mh=LONG(menu.size.height);
        LONG left=x+LONG(center)-mw/2,top=y+LONG(size.height)+2*gap;
        if(left+mw>bounds.right)left=bounds.right-mw;
        if(left<bounds.left)left=bounds.left;
        if(top+mh>bounds.bottom)top=y-mh-2*gap;
        if(top<bounds.top)top=bounds.top;
        return menu.present(left,top);
    }
    void update(Client& pipe,const Reply& r,const KeyPacket& k){
        if(r.version!=SearchVersion&&r.version!=SearchMenuVersion){dismiss();return;}
        if(!receive(pipe,k,r.version==SearchMenuVersion)){pipe.close();dismiss();}
    }
    void refresh(Client& pipe){
        if(!window||!last.tid)return;
        KeyPacket k=last;k.kind=SearchRefresh;k.up=0;k.vk=0;k.mod=SearchView|(last.mod&SearchMenus);
        Reply r{};
        if(pipe.call(k,r))update(pipe,r,k);else dismiss();
    }
};
