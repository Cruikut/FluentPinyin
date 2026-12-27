#include "Protocol.h"
#include <inputscope.h>
inline void* operator new(size_t,void* p) noexcept {return p;}

static HMODULE module;
static LONG locks;
extern "C" BOOL WINAPI _DllMainCRTStartup(HINSTANCE h,DWORD reason,LPVOID){
    if(reason==DLL_PROCESS_ATTACH){module=h;DisableThreadLibraryCalls(h);}
    return TRUE;
}
extern "C" void* memcpy(void* d,const void* s,size_t n){
    for(size_t i=0;i<n;i++) ((volatile BYTE*)d)[i]=((const BYTE*)s)[i];
    return d;
}
extern "C" void* memset(void* d,int value,size_t n){
    for(size_t i=0;i<n;i++) ((volatile BYTE*)d)[i]=(BYTE)value;
    return d;
}
template<class T> T* make(){
    void* p=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,sizeof(T));
    return p ? new(p) T() : nullptr;
}
template<class T> void release(T*& obj){
    if(obj){auto ptr=obj;obj=nullptr;ptr->Release();}
}
#define REFCOUNT(T) \
    LONG refs=1; \
    T(){InterlockedIncrement(&locks);} \
    ULONG STDMETHODCALLTYPE AddRef() override {return InterlockedIncrement(&refs);} \
    ULONG STDMETHODCALLTYPE Release() override { \
        LONG n=InterlockedDecrement(&refs); \
        if(!n){this->~T(); HeapFree(GetProcessHeap(),0,this);InterlockedDecrement(&locks);} \
        return n; \
    }
#include "ModeItem.h"
#include "SearchView.h"
struct Processor;
struct Edit final: ITfEditSession {
    REFCOUNT(Edit)
    Processor* tip=nullptr;
    ITfContext* context=nullptr;
    RECT caret{};
    bool password=false,readOnly=true,end=false;
    ULONGLONG focusEpoch=0,revision=0;
    wchar_t text[2048]{};
    ~Edit();
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** p) override {
        if(!p)return E_POINTER;
        *p=nullptr;
        if(id!=IID_IUnknown && id!=IID_ITfEditSession)return E_NOINTERFACE;
        *p=this;AddRef();return S_OK;
    }
    HRESULT STDMETHODCALLTYPE DoEditSession(TfEditCookie ec) override;
};
struct Processor final: ITfTextInputProcessorEx,ITfThreadMgrEventSink,ITfKeyEventSink,ITfCompositionSink,ITfThreadFocusSink,ITfInputProcessorProfileActivationSink {
    REFCOUNT(Processor)
    ITfThreadMgr* mgr=nullptr;
    ITfComposition* composition=nullptr;
    TfClientId client=0;
    DWORD cookie=TF_INVALID_COOKIE;
    bool keySinkAdvised=false;
    DWORD focusCookie=TF_INVALID_COOKIE,profileCookie=TF_INVALID_COOKIE;
    bool switchedOut=false,discardHostInput=false;
    ULONGLONG focusEpoch=1,revision=0;
    void profileEvent(UINT message){
        if(auto host=FindWindowW(hostClassName(),nullptr))
            PostMessageW(host,message,GetCurrentProcessId(),GetCurrentThreadId());
    }
    HRESULT STDMETHODCALLTYPE OnActivated(DWORD type,LANGID,REFCLSID id,REFGUID category,
                                           REFGUID profile,HKL,DWORD flags)override{
        // The focused app's TSF manager knows which TIP owns the keyboard.
        // The same Chinese keyboard layout can represent several IMEs.
        if(type!=TF_PROFILETYPE_KEYBOARDLAYOUT&&category!=GUID_TFCAT_TIP_KEYBOARD)return S_OK;
        const bool ours=id==ServiceId&&profile==ProfileId;
        const bool active=(flags&TF_IPSINK_FLAG_ACTIVE)!=0;
        if(!active&&!ours)return S_OK;
        switchedOut=!ours||!active;
        if(switchedOut){++focusEpoch;search.dismiss();}
        profileEvent(switchedOut?ProfileOffMessage:FocusedMessage);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnSetThreadFocus()override{if(!switchedOut)profileEvent(FocusedMessage);return S_OK;}
    HRESULT STDMETHODCALLTYPE OnKillThreadFocus()override{++focusEpoch;search.dismiss();profileEvent(InactiveMessage);return S_OK;}
    Client pipe;
    SearchPopup search;
    Reply response;
    HWND callback=nullptr;
    ModeItem* mode=nullptr;
    static LRESULT CALLBACK onCallback(HWND h,UINT msg,WPARAM w,LPARAM l){
        auto p=(Processor*)GetWindowLongPtrW(h,GWLP_USERDATA);
        if(msg==ModeChangedMessage&&p&&p->mode){p->mode->sync();return 0;}
        if(msg==SearchUpdate&&p&&p->mgr&&!p->switchedOut){
            p->search.refresh(p->pipe);return 0;
        }
        if(msg==PickMessage && p && p->mgr){
            p->AddRef();
            ITfDocumentMgr* doc=nullptr;
            if(SUCCEEDED(p->mgr->GetFocus(&doc))&&doc){
                ITfContext* context=nullptr;
                if(SUCCEEDED(doc->GetTop(&context))&&context){
                    BOOL eat=FALSE;
                    p->key(context,w,l,&eat,false,false,true);context->Release();
                }
                doc->Release();
            }
            p->Release();return 0;
        }
        return DefWindowProcW(h,msg,w,l);
    }
    ~Processor(){Deactivate();}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** p) override {
        if(!p)return E_POINTER;
        if(id==IID_IUnknown||id==IID_ITfTextInputProcessor||id==IID_ITfTextInputProcessorEx)
            *p=static_cast<ITfTextInputProcessorEx*>(this);
        else if(id==IID_ITfThreadMgrEventSink)*p=static_cast<ITfThreadMgrEventSink*>(this);
        else if(id==IID_ITfInputProcessorProfileActivationSink)*p=static_cast<ITfInputProcessorProfileActivationSink*>(this);
        else if(id==IID_ITfThreadFocusSink)*p=static_cast<ITfThreadFocusSink*>(this);
        else if(id==IID_ITfKeyEventSink)*p=static_cast<ITfKeyEventSink*>(this);
        else if(id==IID_ITfCompositionSink)*p=static_cast<ITfCompositionSink*>(this);
        else {*p=nullptr;return E_NOINTERFACE;}
        AddRef();return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Activate(ITfThreadMgr* m,TfClientId c) override {return ActivateEx(m,c,0);}
    HRESULT STDMETHODCALLTYPE ActivateEx(ITfThreadMgr* m,TfClientId c,DWORD) override {
        if(!m || mgr)return E_INVALIDARG;
        switchedOut=false;
        mgr=m;mgr->AddRef();client=c;
        ITfSource* source=nullptr;
        HRESULT hr=m->QueryInterface(IID_ITfSource,(void**)&source);
        if(SUCCEEDED(hr)){
            hr=source->AdviseSink(IID_ITfThreadMgrEventSink,static_cast<ITfThreadMgrEventSink*>(this),&cookie);
            if(SUCCEEDED(hr)){
                source->AdviseSink(IID_ITfThreadFocusSink,static_cast<ITfThreadFocusSink*>(this),&focusCookie);
                source->AdviseSink(IID_ITfInputProcessorProfileActivationSink,static_cast<ITfInputProcessorProfileActivationSink*>(this),&profileCookie);
            }
            source->Release();
        }
        ITfKeystrokeMgr* keys=nullptr;
        if(SUCCEEDED(hr))hr=m->QueryInterface(IID_ITfKeystrokeMgr,(void**)&keys);
        if(SUCCEEDED(hr)){
            hr=keys->AdviseKeyEventSink(c,this,TRUE);
            keySinkAdvised=SUCCEEDED(hr);
            keys->Release();
        }
        if(FAILED(hr))Deactivate();
        else {
            ITfLangBarItemMgr* bar=nullptr;
            if(SUCCEEDED(mgr->QueryInterface(IID_ITfLangBarItemMgr,(void**)&bar))){
                mode=make<ModeItem>();
                if(mode){mode->sync();if(FAILED(bar->AddItem(mode)))release(mode);}
                bar->Release();
            }
            profileEvent(ActivatedMessage);
            callback=CreateWindowExW(0,L"STATIC",L"",0,0,0,0,0,HWND_MESSAGE,nullptr,module,nullptr);
            if(callback){
                SetWindowLongPtrW(callback,GWLP_USERDATA,(LONG_PTR)this);
                SetWindowLongPtrW(callback,GWLP_WNDPROC,(LONG_PTR)onCallback);
            }
        }
        return hr;
    }
    HRESULT STDMETHODCALLTYPE Deactivate() override {
        search.close();
        if(callback){DestroyWindow(callback);callback=nullptr;}
        if(!mgr)return S_OK;
        if(keySinkAdvised)profileEvent(ProfileOffMessage);
        if(mode){
            ITfLangBarItemMgr* bar=nullptr;
            if(SUCCEEDED(mgr->QueryInterface(IID_ITfLangBarItemMgr,(void**)&bar))){
                bar->RemoveItem(mode);bar->Release();
            }
            release(mode);
        }
        ITfKeystrokeMgr* keys=nullptr;
        if(keySinkAdvised&&SUCCEEDED(mgr->QueryInterface(IID_ITfKeystrokeMgr,(void**)&keys))){
            keySinkAdvised=false;
            keys->UnadviseKeyEventSink(client);keys->Release();
        }
        ITfSource* source=nullptr;
        if(cookie!=TF_INVALID_COOKIE && SUCCEEDED(mgr->QueryInterface(IID_ITfSource,(void**)&source))){
            if(profileCookie!=TF_INVALID_COOKIE){source->UnadviseSink(profileCookie);profileCookie=TF_INVALID_COOKIE;}
            if(focusCookie!=TF_INVALID_COOKIE){source->UnadviseSink(focusCookie);focusCookie=TF_INVALID_COOKIE;}
            source->UnadviseSink(cookie); source->Release();cookie=TF_INVALID_COOKIE;
        }
        reset();release(mgr);pipe.close();return S_OK;
    }
    HRESULT reset(){
        ++focusEpoch;
        search.dismiss();search.last={};
        release(composition);
        if(pipe.h!=INVALID_HANDLE_VALUE){
            KeyPacket key;key.kind=Cancel;key.tid=GetCurrentThreadId();
            discardHostInput=!pipe.call(key,response);pipe.close();
        }
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnInitDocumentMgr(ITfDocumentMgr*) override{return S_OK;}
    HRESULT STDMETHODCALLTYPE OnUninitDocumentMgr(ITfDocumentMgr*) override{return S_OK;}
    HRESULT STDMETHODCALLTYPE OnSetFocus(ITfDocumentMgr* a,ITfDocumentMgr* b) override{return a!=b?reset():S_OK;}
    HRESULT STDMETHODCALLTYPE OnPushContext(ITfContext*) override{return reset();}
    HRESULT STDMETHODCALLTYPE OnPopContext(ITfContext*) override{return reset();}
    HRESULT STDMETHODCALLTYPE OnSetFocus(BOOL on) override{
        if(on&&switchedOut)return S_OK;
        profileEvent(on?FocusedMessage:InactiveMessage);
        if(on&&mode)mode->sync();
        return on?S_OK:reset();
    }
    HRESULT STDMETHODCALLTYPE OnCompositionTerminated(TfEditCookie,ITfComposition* comp) override{
        return comp==composition?reset():S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnPreservedKey(ITfContext*,REFGUID,BOOL* eat) override{*eat=FALSE;return S_OK;}
    HRESULT STDMETHODCALLTYPE OnTestKeyDown(ITfContext* c,WPARAM k,LPARAM l,BOOL* e) override{return key(c,k,l,e,false,true);}
    HRESULT STDMETHODCALLTYPE OnTestKeyUp(ITfContext* c,WPARAM k,LPARAM l,BOOL* e) override{return key(c,k,l,e,true,true);}
    HRESULT STDMETHODCALLTYPE OnKeyDown(ITfContext* c,WPARAM k,LPARAM l,BOOL* e) override{return key(c,k,l,e,false,false);}
    HRESULT STDMETHODCALLTYPE OnKeyUp(ITfContext* c,WPARAM k,LPARAM l,BOOL* e) override{return key(c,k,l,e,true,false);}
    HRESULT key(ITfContext* c,WPARAM k,LPARAM l,BOOL* eat,bool up,bool test,bool mouse=false){
        *eat=FALSE;
        if(switchedOut||k==VK_LWIN||k==VK_RWIN||
           (k==VK_SPACE&&((GetKeyState(VK_LWIN)|GetKeyState(VK_RWIN))&0x8000)))return S_OK;
        if(!c || (pipe.retry && LONG(GetTickCount()-pipe.retry)<0))return S_OK;
        if(k==VK_LCONTROL||k==VK_RCONTROL)k=VK_CONTROL;
        if(k==VK_LSHIFT||k==VK_RSHIFT)k=VK_SHIFT;
        if(k==VK_LMENU||k==VK_RMENU)k=VK_MENU;
        if(k==VK_PACKET && (!composition||up))return S_OK;
        auto job=make<Edit>();if(!job)return E_OUTOFMEMORY;
        job->tip=this;AddRef();job->context=c;c->AddRef();
        HWND hwnd=GetFocus();
        GUITHREADINFO g{sizeof(g)};
        if(GetGUIThreadInfo(0,&g) && g.hwndCaret){
            job->caret=g.rcCaret;
            MapWindowPoints(g.hwndCaret,nullptr,(POINT*)&job->caret,2);
        } else if(hwnd) GetWindowRect(hwnd,&job->caret);
        job->password=hwnd && (GetWindowLongW(hwnd,GWL_STYLE)&ES_PASSWORD) &&
            (SendMessageW(hwnd,EM_GETPASSWORDCHAR,0,0)!=0);
        HRESULT result=E_FAIL;
        c->RequestEditSession(client,job,TF_ES_SYNC|TF_ES_READ,&result);
        RECT& r=job->caret;
        if(job->password){reset();job->Release();return S_OK;}
        int mods=(GetKeyState(VK_SHIFT)<0?512:0)|(GetKeyState(VK_CONTROL)<0?256:0)|
                 (GetKeyState(VK_MENU)<0?1024:0)|(GetKeyState(VK_CAPITAL)&1?2048:0);
        // The keypad becomes navigation keys with Shift. Dedicated cursor
        // keys carry the extended flag and must keep their navigation role.
        unsigned scan=(unsigned(l)>>16)&255;
        if(!(l&0x01000000)&&(scan==0x4f||scan==0x50||scan==0x51||scan==0x4b||scan==0x4c||scan==0x4d||scan==0x47||scan==0x48))mods|=4096;
        KeyPacket key;
        key.callback=(DWORD)(ULONG_PTR)callback;
        key.kind=mouse?MousePick:test?Probe:Process;key.vk=UINT(k);key.mod=mods;key.up=up;
        key.hwnd=(DWORD)(ULONG_PTR)hwnd;key.tid=GetCurrentThreadId();
        key.x=r.left;key.y=r.top;key.w=r.right-r.left;key.h=r.bottom-r.top;
        key.dpi=hwnd?GetDpiForWindow(hwnd):96;
        bool local=search.applies()&&k!=VK_PACKET&&search.create(hwnd,callback);
        if(mouse)key.vk=0;
        if(local){
            key.mod|=SearchView|SearchMenus;
            if(mouse){key.mod|=DWORD(k)&(SearchClick|SearchNext|SearchPrev|SearchSelect);key.w=LONG(l);}
        }
        // After a timeout the application may already have handled several
        // keys itself. Do not resume a stale host composition on reconnect.
        if(k!=VK_PACKET&&discardHostInput){
            KeyPacket cancel;cancel.kind=Cancel;cancel.tid=key.tid;
            Reply ignored{};
            if(!pipe.call(cancel,ignored)){job->Release();return S_OK;}
            discardHostInput=false;
        }
        bool ok=k==VK_PACKET||pipe.call(key,response);
        if(ok&&k!=VK_PACKET){
            *eat=response.eaten!=0;
            if(test&&!*eat){
                key.kind=Process;ok=pipe.call(key,response);test=false;
            }
        }
        if(!ok){++focusEpoch;discardHostInput=true;release(composition);}
        if(local){
            if(!ok)search.dismiss();
            else if(!test&&(!up||response.end))search.update(pipe,response,key);
        }
        if(k==VK_PACKET||(ok&&!test)){
            bool packet=k==VK_PACKET;
            job->end=packet||response.end;
            if(!packet)lstrcpynW(job->text,response.text,256);
            // Even an empty cancellation with no physical composition must
            // invalidate text waiting for the editor's asynchronous write lock.
            if(job->text[0]||job->end){
                job->focusEpoch=focusEpoch;
                job->revision=++revision;
            }
            if(job->text[0]||(job->end&&composition)){
                job->readOnly=false;
                HRESULT hr=mouse?E_FAIL:c->RequestEditSession(client,job,TF_ES_SYNC|TF_ES_READWRITE,&result);
                if(FAILED(hr)||FAILED(result)){
                    hr=c->RequestEditSession(client,job,TF_ES_ASYNC|TF_ES_READWRITE,&result);
                    if(FAILED(hr)||FAILED(result)){*eat=FALSE;reset();}
                }
            }
        }
        job->Release();return S_OK;
    }
};
Edit::~Edit(){release(context);release(tip);}
HRESULT Edit::DoEditSession(TfEditCookie ec){
    if(!readOnly){
        if(focusEpoch!=tip->focusEpoch||tip->switchedOut)return S_OK;
        // A final, non-empty commit is a real user action. Only transient
        // preedits and obsolete cancellations can be superseded by later keys.
        if((!end||!*text)&&revision!=tip->revision)return S_OK;
        if(end&&!*text&&!tip->composition)return S_OK;
    }
    TF_SELECTION sel{}; ULONG fetched=0;
    HRESULT hr=context->GetSelection(ec,TF_DEFAULT_SELECTION,1,&sel,&fetched);
    if(FAILED(hr)||!fetched)return E_FAIL;
    ITfRange* range=sel.range;
    auto& comp=tip->composition;
    if(readOnly){
        ITfContextView* view=nullptr;
        if(SUCCEEDED(context->GetActiveView(&view))){
            BOOL clipped=FALSE;RECT rect;
            if(SUCCEEDED(view->GetTextExt(ec,range,&rect,&clipped)) && rect.bottom>rect.top)caret=rect;
            view->Release();
        }
        TF_STATUS status{};
        // A transitory context is the normal TSF adapter for many Win32
        // editors. Its lifetime says nothing about password protection.
        if(SUCCEEDED(context->GetStatus(&status)) && (status.dwDynamicFlags&TS_SD_READONLY)) password=true;
        ITfReadOnlyProperty* prop=nullptr;
        if(SUCCEEDED(context->GetAppProperty(GUID_PROP_INPUTSCOPE,&prop))){
            VARIANT v{};
            if(SUCCEEDED(prop->GetValue(ec,range,&v)) && v.vt==VT_UNKNOWN && v.punkVal){
                ITfInputScope* scope=nullptr;
                if(SUCCEEDED(v.punkVal->QueryInterface(IID_ITfInputScope,(void**)&scope))){
                    InputScope* scopes=nullptr; UINT count=0;
                    if(SUCCEEDED(scope->GetInputScopes(&scopes,&count))){
                        for(UINT i=0;i<count;i++){
                            const auto scope=scopes[i];
                            if(scope==IS_PASSWORD||scope==IS_PRIVATE||scope==IS_NUMERIC_PASSWORD||
                               scope==IS_NUMERIC_PIN||scope==IS_ALPHANUMERIC_PIN||scope==IS_ALPHANUMERIC_PIN_SET)
                                password=true;
                        }
                        CoTaskMemFree(scopes);
                    }
                    scope->Release();
                }
                v.punkVal->Release();
            }
            prop->Release();
        }
    }else{
        if(!comp && !end){
            ITfContextComposition* cc=nullptr;
            hr=context->QueryInterface(IID_ITfContextComposition,(void**)&cc);
            if(SUCCEEDED(hr)){hr=cc->StartComposition(ec,range,tip,&comp);cc->Release();}
            if(!comp)hr=E_FAIL;
        }
        if(comp){release(range);hr=comp->GetRange(&range);}
        if(SUCCEEDED(hr))hr=range->SetText(ec,0,text,lstrlenW(text));
        if(SUCCEEDED(hr)){
            range->Collapse(ec,TF_ANCHOR_END);
            sel.range=range;sel.style={TF_AE_NONE,FALSE};context->SetSelection(ec,1,&sel);
        }
        if(end && comp){auto old=comp;comp=nullptr;old->EndComposition(ec);old->Release();}
    }
    release(range);return hr;
}
struct Factory final:IClassFactory{
    REFCOUNT(Factory)
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** p) override{
        if(!p)return E_POINTER;
        *p=nullptr;if(id!=IID_IUnknown&&id!=IID_IClassFactory)return E_NOINTERFACE;
        *p=this;AddRef();return S_OK;
    }
    HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown* outer,REFIID id,void** p) override{
        if(outer)return CLASS_E_NOAGGREGATION;
        auto tip=make<Processor>();if(!tip)return E_OUTOFMEMORY;
        HRESULT hr=tip->QueryInterface(id,p);tip->Release();return hr;
    }
    HRESULT STDMETHODCALLTYPE LockServer(BOOL b) override{InterlockedExchangeAdd(&locks,b?1:-1);return S_OK;}
};
STDAPI DllCanUnloadNow(){return locks?S_FALSE:S_OK;}
STDAPI DllGetClassObject(REFCLSID id,REFIID iid,void** p){
    if(id!=ServiceId)return CLASS_E_CLASSNOTAVAILABLE;
    auto f=make<Factory>();if(!f)return E_OUTOFMEMORY;
    HRESULT hr=f->QueryInterface(iid,p);f->Release();return hr;
}
DEFINE_GUID(CLSID_TF_InputProcessorProfiles,0x33c53a50,0xf456,0x4884,0xb0,0x49,0x85,0xfd,0x64,0x3e,0xcf,0xed);
DEFINE_GUID(CLSID_TF_CategoryMgr,0xa4b544a1,0x438d,0x4b41,0x93,0x25,0x86,0x95,0x23,0xe2,0xd6,0xc7);
DEFINE_GUID(GUID_TFCAT_TIP_KEYBOARD,0x34745c63,0xb2f0,0x4784,0x8b,0x67,0x5e,0x12,0xc8,0x70,0x1a,0x31);
DEFINE_GUID(GUID_TFCAT_TIPCAP_UIELEMENTENABLED,0x49d2f9cf,0x1f5e,0x11d7,0xa6,0xd3,0x00,0x06,0x5b,0x84,0x43,0x5c);
DEFINE_GUID(GUID_TFCAT_TIPCAP_IMMERSIVESUPPORT,0x13a016df,0x560b,0x46cd,0x94,0x7a,0x4c,0x3a,0xf1,0xe0,0xe3,0x5d);
DEFINE_GUID(GUID_TFCAT_TIPCAP_SYSTRAYSUPPORT,0x25504fb4,0x7bab,0x4bc1,0x9c,0x69,0xcf,0x81,0x89,0x0f,0x0e,0xf5);
#ifdef _WIN64
// An upgrade keeps the enabled profile and its position. TSF otherwise keeps
// the old versioned DLL path for the keyboard switcher icon indefinitely.
static HRESULT refreshIconPath(const wchar_t* path,DWORD chars){
    wchar_t service[40],profile[40],key[180];
    StringFromGUID2(ServiceId,service,40);StringFromGUID2(ProfileId,profile,40);
    wsprintfW(key,L"SOFTWARE\\Microsoft\\CTF\\TIP\\%s\\LanguageProfile\\0x00000804\\%s",service,profile);
    const REGSAM views[]={KEY_WOW64_64KEY,KEY_WOW64_32KEY};
    for(auto view:views){
        HKEY entry=nullptr;
        LONG err=RegOpenKeyExW(HKEY_LOCAL_MACHINE,key,0,KEY_SET_VALUE|view,&entry);
        if(err==ERROR_FILE_NOT_FOUND||err==ERROR_PATH_NOT_FOUND)continue;
        if(err)return HRESULT_FROM_WIN32(err);
        err=RegSetValueExW(entry,L"IconFile",0,REG_SZ,(const BYTE*)path,(chars+1)*sizeof(wchar_t));
        const DWORD firstIcon=0;
        if(!err)err=RegSetValueExW(entry,L"IconIndex",0,REG_DWORD,(const BYTE*)&firstIcon,sizeof(firstIcon));
        RegCloseKey(entry);
        if(err)return HRESULT_FROM_WIN32(err);
    }
    return S_OK;
}
#endif
static HRESULT registration(bool add){
    wchar_t guid[64],key[128],path[MAX_PATH];
    StringFromGUID2(ServiceId,guid,64);
    wsprintfW(key,L"CLSID\\%s\\InprocServer32",guid);
    DWORD len=GetModuleFileNameW(module,path,MAX_PATH);
    if(!len||len>=MAX_PATH)return E_FAIL;
    if(add){
        HKEY reg;
        LONG err=RegCreateKeyExW(HKEY_CLASSES_ROOT,key,0,nullptr,0,KEY_WRITE,nullptr,&reg,nullptr);
        if(err)return HRESULT_FROM_WIN32(err);
        err=RegSetValueExW(reg,nullptr,0,REG_SZ,(BYTE*)path,(len+1)*2);
        if(!err)err=RegSetValueExW(reg,L"ThreadingModel",0,REG_SZ,(BYTE*)L"Apartment",sizeof(L"Apartment"));
        RegCloseKey(reg);if(err)return HRESULT_FROM_WIN32(err);
    }
#ifndef _WIN64
    if(!add){
        RegDeleteKeyW(HKEY_CLASSES_ROOT,key);
        wsprintfW(key,L"CLSID\\%s",guid);
        LONG err=RegDeleteKeyW(HKEY_CLASSES_ROOT,key);
        if(err && err!=ERROR_FILE_NOT_FOUND)return HRESULT_FROM_WIN32(err);
    }
    return S_OK;
#else
    HRESULT init=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    ITfInputProcessorProfileMgr* pm=nullptr;
    HRESULT hr=CoCreateInstance(CLSID_TF_InputProcessorProfiles,nullptr,CLSCTX_INPROC_SERVER,
                                IID_ITfInputProcessorProfileMgr,(void**)&pm);
    if(SUCCEEDED(hr)){
        const wchar_t title[]=L"流光拼音 · 轻量版";
        TF_INPUTPROCESSORPROFILE existing{};
        const bool registered=pm->GetProfile(TF_PROFILETYPE_INPUTPROCESSOR,0x0804,ServiceId,ProfileId,nullptr,&existing)==S_OK;
        if(add&&!registered)
            hr=pm->RegisterProfile(ServiceId,0x0804,ProfileId,title,lstrlenW(title),path,len,0,nullptr,0,TRUE,0);
        else if(add&&registered)hr=refreshIconPath(path,len);
        else if(!add&&registered)
            hr=pm->UnregisterProfile(ServiceId,0x0804,ProfileId,0);
        else hr=S_OK;
        pm->Release();
    }
    ITfCategoryMgr* cm=nullptr;
    HRESULT res=CoCreateInstance(CLSID_TF_CategoryMgr,nullptr,CLSCTX_INPROC_SERVER,IID_ITfCategoryMgr,(void**)&cm);
    if(FAILED(res))hr=res;
    else{
        GUID categories[]={GUID_TFCAT_TIP_KEYBOARD,GUID_TFCAT_TIPCAP_UIELEMENTENABLED,
                           GUID_TFCAT_TIPCAP_IMMERSIVESUPPORT,GUID_TFCAT_TIPCAP_SYSTRAYSUPPORT};
        for(auto& id:categories){
            res=add?cm->RegisterCategory(ServiceId,id,ServiceId):cm->UnregisterCategory(ServiceId,id,ServiceId);
            if(FAILED(res))hr=res;
        }
        cm->Release();
    }
    if(!add){
        RegDeleteKeyW(HKEY_CLASSES_ROOT,key);
        wsprintfW(key,L"CLSID\\%s",guid);
        LONG err=RegDeleteKeyW(HKEY_CLASSES_ROOT,key);
        if(err && err!=ERROR_FILE_NOT_FOUND)hr=HRESULT_FROM_WIN32(err);
    }
    if(SUCCEEDED(init))CoUninitialize();
    return hr;
#endif
}
STDAPI DllRegisterServer(){return registration(true);}
STDAPI DllUnregisterServer(){return registration(false);}
