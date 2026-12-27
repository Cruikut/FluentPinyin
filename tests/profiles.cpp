#include "../src/tsf/Protocol.h"
#include <stdio.h>
#include <wchar.h>
int main(){
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    const GUID cls={0x33c53a50,0xf456,0x4884,{0xb0,0x49,0x85,0xfd,0x64,0x3e,0xcf,0xed}};
    const GUID cat={0x34745c63,0xb2f0,0x4784,{0x8b,0x67,0x5e,0x12,0xc8,0x70,0x1a,0x31}};
    ITfInputProcessorProfileMgr* p=nullptr;
    if(FAILED(CoCreateInstance(cls,nullptr,CLSCTX_INPROC_SERVER,IID_ITfInputProcessorProfileMgr,(void**)&p)))return 2;
    auto report=[](const char* label,HRESULT hr,TF_INPUTPROCESSORPROFILE& pr){
        wchar_t cid[70]{},guid[70]{},category[70]{};
        StringFromGUID2(pr.clsid,cid,70); StringFromGUID2(pr.guidProfile,guid,70); StringFromGUID2(pr.catid,category,70);
        printf("%s hr=%08lx lang=%04x id=%ls%ls cat=%ls flags=0x%lx type=%lu\n",label,hr,pr.langid,cid,guid,category,pr.dwFlags,pr.dwProfileType);
    };
    TF_INPUTPROCESSORPROFILE a{};
    HRESULT hr=p->GetActiveProfile(cat,&a);report("active",hr,a);
    TF_INPUTPROCESSORPROFILE lite{};
    hr=p->GetProfile(TF_PROFILETYPE_INPUTPROCESSOR,0x0804,ServiceId,ProfileId,nullptr,&lite);
    report("lite",hr,lite);
    IEnumTfInputProcessorProfiles *profiles=nullptr;
    if(SUCCEEDED(p->EnumProfiles(0x804,&profiles))){
        TF_INPUTPROCESSORPROFILE item{};ULONG n;
        while(profiles->Next(1,&item,&n)==S_OK)report("0804",S_OK,item);
        profiles->Release();
    }
    p->Release();CoUninitialize();return 0;
}
