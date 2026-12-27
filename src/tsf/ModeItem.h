#pragma once
#include <ctfutb.h>

// Native TSF mode indicator ABI (ctfutb.h). Some MinGW header sets supply
// ITfLangBarItem but omit ITfLangBarItemButton and the button style constants.
constexpr GUID ButtonInterface={0x28c7f1d0,0xde25,0x11d2,{0xaf,0xdd,0x00,0x10,0x5a,0x27,0x99,0xb5}};
struct ModeButton:ITfLangBarItem{
    virtual HRESULT STDMETHODCALLTYPE OnClick(int,POINT,const RECT*)=0;
    virtual HRESULT STDMETHODCALLTYPE InitMenu(IUnknown*)=0;
    virtual HRESULT STDMETHODCALLTYPE OnMenuSelect(UINT)=0;
    virtual HRESULT STDMETHODCALLTYPE GetIcon(HICON*)=0;
    virtual HRESULT STDMETHODCALLTYPE GetText(BSTR*)=0;
};

struct ModeItem final:ModeButton,ITfSource {
    REFCOUNT(ModeItem)
    ITfLangBarItemSink* sink=nullptr;
    bool chinese=true;
    ~ModeItem(){release(sink);}
    static HWND host(){return FindWindowW(hostClassName(),nullptr);}
    bool readMode()const{
        HWND h=host();
        return !h || (ULONG_PTR)GetPropW(h,ModeProperty)!=2;
    }
    void sync(){
        bool state=readMode();
        if(state==chinese)return;
        chinese=state;
        if(sink)sink->OnUpdate(7); // icon, tooltip, and text
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out) override{
        if(!out)return E_POINTER;
        if(id==IID_IUnknown||id==IID_ITfLangBarItem||id==ButtonInterface)*out=static_cast<ModeButton*>(this);
        else if(id==IID_ITfSource)*out=static_cast<ITfSource*>(this);
        else{*out=nullptr;return E_NOINTERFACE;}
        AddRef();return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetInfo(TF_LANGBARITEMINFO* info) override{
        if(!info)return E_POINTER;
        *info={};info->clsidService=ServiceId;info->guidItem=InputModeItem;
        info->dwStyle=0x10000|0x02|0x20; // button, show in tray, text-colour icon
        lstrcpynW(info->szDescription,L"流光拼音 · 中英文",32);return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetStatus(DWORD* status) override{
        if(!status)return E_POINTER;*status=0;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Show(BOOL) override{return S_OK;}
    HRESULT STDMETHODCALLTYPE GetTooltipString(BSTR* label) override{
        if(!label)return E_POINTER;
        *label=SysAllocString(readMode()?L"流光拼音（中文）· 点击切换到英文":L"流光拼音（英文）· 点击切换到中文");
        return *label?S_OK:E_OUTOFMEMORY;
    }
    HRESULT STDMETHODCALLTYPE OnClick(int click,POINT,const RECT*) override{
        if(click==2){
            HWND h=host();if(h)PostMessageW(h,ToggleModeMessage,0,0);
        }
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE InitMenu(IUnknown*) override{return S_OK;}
    HRESULT STDMETHODCALLTYPE OnMenuSelect(UINT) override{return S_OK;}
    HRESULT STDMETHODCALLTYPE GetIcon(HICON* icon) override{
        if(!icon)return E_POINTER;
        int side=GetSystemMetrics(SM_CXSMICON);
        *icon=(HICON)LoadImageW(module,MAKEINTRESOURCEW(readMode()?102:103),IMAGE_ICON,side,side,0);
        return *icon?S_OK:E_FAIL;
    }
    HRESULT STDMETHODCALLTYPE GetText(BSTR* text) override{
        if(!text)return E_POINTER;*text=SysAllocString(readMode()?L"中":L"英");
        return *text?S_OK:E_OUTOFMEMORY;
    }
    HRESULT STDMETHODCALLTYPE AdviseSink(REFIID riid,IUnknown* obj,DWORD* cookie) override{
        if(!obj||!cookie)return E_POINTER;*cookie=TF_INVALID_COOKIE;
        if(riid!=IID_ITfLangBarItemSink)return E_NOINTERFACE;
        if(sink)return HRESULT_FROM_WIN32(ERROR_ALREADY_EXISTS);
        HRESULT hr=obj->QueryInterface(riid,(void**)&sink);
        if(SUCCEEDED(hr))*cookie=1;
        return hr;
    }
    HRESULT STDMETHODCALLTYPE UnadviseSink(DWORD cookie) override{
        if(cookie!=1||!sink)return E_INVALIDARG;release(sink);return S_OK;
    }
};
