#pragma once
#include <string>
#include <vector>
using Text=std::wstring;
struct Traditional {
    struct Table{
        std::vector<unsigned char> bytes;
        int count=0,longest=0;
        const int* offsets{};
        const wchar_t* strings{};
        bool load(const Text& path){
            if(count)return true;
            FILE* f=_wfopen(path.c_str(),L"rb");if(!f)return false;
            fseek(f,0,SEEK_END);long size=ftell(f);rewind(f);
            if(size<16||size>8*1024*1024){fclose(f);return false;}
            bytes.resize(size);
            bool ok=fread(bytes.data(),1,size,f)==size;fclose(f);if(!ok)return false;
            auto p=(const int*)bytes.data();
            if(p[0]<1||p[0]>(size-12)/4||p[1]<1||p[1]>255)return false;
            offsets=p+2;strings=(const wchar_t*)(offsets+p[0]);
            auto limit=(size-8-4*p[0])/2;
            for(int i=0;i<p[0];i++){
                int end=i+1<p[0]?offsets[i+1]:limit;
                if(offsets[i]<0||end>limit||end-offsets[i]<4||strings[end-1]!=0||
                   !wmemchr(strings+offsets[i],0,end-offsets[i]-2))return false;
            }
            count=p[0];longest=p[1];return true;
        }
        const wchar_t* find(const wchar_t* s,int len)const{
            int a=0,b=count;
            while(a<b){
                int mid=(a+b)/2;auto t=strings+offsets[mid];
                int cmp=wcsncmp(s,t,len);
                if(!cmp){if(t[len]==0)return t+len+1;cmp=-1;}
                if(cmp<0)b=mid;else a=mid+1;
            }
            return nullptr;
        }
        Text apply(const Text& input)const{
            Text out;
            for(int i=0;i<int(input.size());){
                int n=(std::min)(longest,int(input.size())-i);
                const wchar_t* match=nullptr;
                while(n&&!(match=find(input.c_str()+i,n)))--n;
                if(n){out+=match;i+=n;}else out+=input[i++];
            }
            return out;
        }
    } base,tw,variants,hk;
    Text folder;
    bool convert(wchar_t* out,const wchar_t* in,int region){
        if(folder.empty()||!base.load(folder+L"traditional.bin"))return false;
        auto t=base.apply(in);
        if(region==1&&tw.load(folder+L"taiwan.bin")&&variants.load(folder+L"variants.bin"))t=variants.apply(tw.apply(t));
        if(region==2&&hk.load(folder+L"hongkong.bin"))t=hk.apply(t);
        if(t.size()>255)return false;
        wcscpy(out,t.c_str());return true;
    }
};
