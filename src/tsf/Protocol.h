#pragma once
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <initguid.h>
#include <msctf.h>
#ifndef __ITfTextInputProcessorEx_INTERFACE_DEFINED__
#define __ITfTextInputProcessorEx_INTERFACE_DEFINED__
struct ITfTextInputProcessorEx : ITfTextInputProcessor {
    virtual HRESULT STDMETHODCALLTYPE ActivateEx(ITfThreadMgr*, TfClientId, DWORD) = 0;
};
DEFINE_GUID(IID_ITfTextInputProcessorEx,0x6e4e2102,0xf9cd,0x433d,0xb4,0x96,0x30,0x3c,0xe0,0x3a,0x65,0x07);
#endif
#include "../link.h"
struct Client {
    HANDLE h=INVALID_HANDLE_VALUE;
    DWORD retry=0;
    ~Client(){ close(); }
    void close(){
        if(h!=INVALID_HANDLE_VALUE) CloseHandle(h);
        h=INVALID_HANDLE_VALUE;
    }
    bool transfer(bool write,void* buffer,DWORD size,DWORD start){
        auto p=(BYTE*)buffer;
        while(size){
            OVERLAPPED o{};
            DWORD n=0;
            BOOL ok=write ? WriteFile(h,p,size,&n,&o) : ReadFile(h,p,size,&n,&o);
            if(!ok && GetLastError()==ERROR_IO_PENDING){
                DWORD elapsed=GetTickCount()-start;
                if(elapsed>=45 || WaitForSingleObject(h,45-elapsed)!=WAIT_OBJECT_0){
                    CancelIoEx(h,&o);
                    GetOverlappedResult(h,&o,&n,TRUE);
                    return false;
                }
                ok=GetOverlappedResult(h,&o,&n,TRUE);
            }
            if(!ok || !n) return false;
            p+=n; size-=n;
        }
        return true;
    }
    bool call(const KeyPacket& key,Reply& reply){
        DWORD t=GetTickCount();
        if(h==INVALID_HANDLE_VALUE){
            if(retry&&LONG(t-retry)<0)return false;
            wchar_t name[100];pipeName(name);
            h=CreateFileW(name,GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_EXISTING,
                         FILE_FLAG_OVERLAPPED|SECURITY_SQOS_PRESENT|SECURITY_IDENTIFICATION,nullptr);
        }
        if(h!=INVALID_HANDLE_VALUE && transfer(true,(void*)&key,sizeof(key),t)
           && transfer(false,&reply,sizeof(reply),t) &&
           (reply.version==Version||((key.mod&SearchView)&&reply.version==SearchVersion)||
            ((key.mod&SearchMenus)&&reply.version==SearchMenuVersion))){
            reply.text[255]=0;return true;
        }
        close();retry=GetTickCount()+200;return false;
    }
};
