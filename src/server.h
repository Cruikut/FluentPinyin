#pragma once
#include <sddl.h>
#include "link.h"

// All engine calls are serialized on the UI thread. Pending clients consume
// an event and a small fixed packet, not a thread or a copy of the dictionary.
struct PipeServer{
    struct Slot{
        HANDLE pipe=INVALID_HANDLE_VALUE;
        OVERLAPPED io{};
        KeyPacket request{};
        Reply reply{};
        BYTE* frame=nullptr;DWORD frameSize=0;
        void discardFrame(){if(frame)HeapFree(GetProcessHeap(),0,frame);frame=nullptr;frameSize=0;}
        DWORD pid=0;
        enum Phase { Connecting, Reading, Writing } phase=Connecting;
    };
    static constexpr int N=24;
    Slot entries[N]{};
    HANDLE waits[N+2]{}; // client pipes, completed helper thread, frame timer
    PSECURITY_DESCRIPTOR sd=nullptr;
    wchar_t name[100]{};
    void waitClient(Slot& s){
        s.discardFrame();s.phase=Slot::Connecting;
        DisconnectNamedPipe(s.pipe);ResetEvent(s.io.hEvent);s.pid=0;
        if(ConnectNamedPipe(s.pipe,&s.io)||GetLastError()==ERROR_PIPE_CONNECTED)SetEvent(s.io.hEvent);
    }
    void read(Slot& s){
        s.discardFrame();s.phase=Slot::Reading;ResetEvent(s.io.hEvent);s.request={};
        DWORD bytes=0;
        if(!ReadFile(s.pipe,&s.request,sizeof(KeyPacket),&bytes,&s.io)&&GetLastError()!=ERROR_IO_PENDING)waitClient(s);
    }
    bool start(){
        pipeName(name);
        HANDLE token=nullptr;
        if(!OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&token))return false;
        alignas(TOKEN_USER) BYTE buf[512]{};DWORD size=0;
        BOOL ok=GetTokenInformation(token,TokenUser,buf,sizeof(buf),&size);
        CloseHandle(token);
        LPWSTR sid=nullptr;
        if(!ok||!ConvertSidToStringSidW(((TOKEN_USER*)buf)->User.Sid,&sid))return false;
        wchar_t text[384];
        swprintf(text,384,L"D:P(A;;GA;;;%ls)(A;;GRGW;;;AC)S:(ML;;NW;;;LW)",sid);
        LocalFree(sid);
        if(!ConvertStringSecurityDescriptorToSecurityDescriptorW(text,SDDL_REVISION_1,&sd,nullptr))return false;
        SECURITY_ATTRIBUTES security{sizeof(security),sd,FALSE};
        for(int i=0;i<N;i++){
            Slot& s=entries[i];
            s.io.hEvent=waits[i]=CreateEventW(nullptr,TRUE,FALSE,nullptr);
            s.pipe=CreateNamedPipeW(name,PIPE_ACCESS_DUPLEX|FILE_FLAG_OVERLAPPED|(i==0?FILE_FLAG_FIRST_PIPE_INSTANCE:0),
                PIPE_TYPE_BYTE|PIPE_READMODE_BYTE|PIPE_WAIT|PIPE_REJECT_REMOTE_CLIENTS,N,1024,1024,0,&security);
            if(s.pipe==INVALID_HANDLE_VALUE||!s.io.hEvent)return false;
            waitClient(s);
        }
        return true;
    }
    template<class T>void dispatch(int i,T& app){
        auto& s=entries[i];DWORD bytes=0;
        if(s.phase==Slot::Connecting){
            if(!GetNamedPipeClientProcessId(s.pipe,&s.pid)){waitClient(s);return;}
            read(s);return;
        }
        if(!GetOverlappedResult(s.pipe,&s.io,&bytes,FALSE)){waitClient(s);return;}
        if(s.phase==Slot::Writing){read(s);return;}
        auto& key=s.request;
        if(bytes!=sizeof(KeyPacket)||key.version!=Version||key.kind<Probe||key.kind>SearchRefresh||key.vk>255){
            waitClient(s);return;
        }
        s.reply={};
        app.onRequest(key,s.reply,s.pid,s);
        ResetEvent(s.io.hEvent);s.phase=Slot::Writing;
        const void* data=s.frame?static_cast<const void*>(s.frame):static_cast<const void*>(&s.reply);
        if(!WriteFile(s.pipe,data,s.frame?s.frameSize:DWORD(sizeof(Reply)),&bytes,&s.io)&&GetLastError()!=ERROR_IO_PENDING)waitClient(s);
    }
    ~PipeServer(){
        for(auto& s:entries){
            if(s.pipe!=INVALID_HANDLE_VALUE){
                DWORD n=0;CancelIoEx(s.pipe,&s.io);GetOverlappedResult(s.pipe,&s.io,&n,TRUE);CloseHandle(s.pipe);
            }
            s.discardFrame();
            if(s.io.hEvent)CloseHandle(s.io.hEvent);
        }
        if(sd)LocalFree(sd);
    }
};
