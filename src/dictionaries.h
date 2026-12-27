#pragma once
#include <algorithm>
#include <vector>

// Each enabled file is immutable and mapped read-only. No startup scan, YAML
// parsing or private copy of the word lists in the long-lived input process.
// FPD2 = magic + rows + total keys + source bytes + full/initial key count.
// Slots: ASCII FNV-1a bucket, row offset (bit 31 initials or 30 mixed), then TSV.
struct Dictionaries {
    struct Pack {
        const BYTE* data;
        unsigned keys,bytes;
        bool online;
    };
    struct Index {
        std::vector<Pack> packs;
        size_t total=0,allKeys=0;
        bool empty()const{return total==0;}
        size_t size()const{return total;}
        Index()=default;
        Index(const Index&)=delete;
        Index& operator=(const Index&)=delete;
        void clear(){
            for(auto& p:packs)UnmapViewOfFile(p.data);
            packs.clear();total=allKeys=0;
        }
        ~Index(){clear();}
    } index;
    static unsigned read(const BYTE* ptr){
        unsigned n;memcpy(&n,ptr,sizeof(n));return n;
    }
    void open(const Text& file,unsigned expected,bool online){
        auto h=CreateFileW(file.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,
            nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
        if(h==INVALID_HANDLE_VALUE)return;
        LARGE_INTEGER len{};HANDLE mapping=nullptr;
        if(GetFileSizeEx(h,&len)&&len.QuadPart>=20&&len.QuadPart<=32*1024*1024)
            mapping=CreateFileMappingW(h,nullptr,PAGE_READONLY,0,0,nullptr);
        CloseHandle(h);if(!mapping)return;
        auto base=(const BYTE*)MapViewOfFile(mapping,FILE_MAP_READ,0,0,0);
        CloseHandle(mapping);if(!base)return;
        unsigned rows=read(base+4),keys=read(base+8),bytes=read(base+12),normal=read(base+16);
        if(memcmp(base,"FPD2",4)||!rows||rows!=expected||rows>300000||normal<rows||normal>rows*2||keys<normal||keys>2500000||
           20ULL+8ULL*keys+bytes!=static_cast<unsigned long long>(len.QuadPart)||index.allKeys+keys>10000000){
            UnmapViewOfFile(base);return;
        }
        index.packs.push_back({base,keys,bytes,online});index.total+=normal;index.allKeys+=keys;
    }
    void load(const Text& dir){
        index.clear();
        auto f=_wfopen((dir+L"dictionaries.tsv").c_str(),L"rb");if(!f)return;
        char line[1024]{};
        // Manifest fields: @indexed, enabled, opaque id, row count, source, title.
        for(int i=0;i<64&&fgets(line,sizeof(line),f);i++){
            if(strncmp(line,"@indexed\t1\t",11))continue;
            auto id=line+11;
            if(strspn(id,"abcdef0123456789")!=32||id[32]!='\t')continue;
            char* source=nullptr;
            auto rows=strtoul(id+33,&source,10);
            if(!rows||!source||*source!='\t')continue;
            id[32]=0;
            wchar_t guid[33];toWide(id,guid,33);
            open(dir+L"Dictionaries\\"+guid+L".fpd",unsigned(rows),strncmp(source+1,"-\t",2)!=0);
        }
        fclose(f);
    }
    void match(const Text& code,std::vector<Personal::Match>& out,const std::vector<Text>& demote,
               const wchar_t (*stock)[256]=nullptr,int stockCount=0)const{
        if(index.empty()||code.empty())return;
        unsigned key=2166136261u;
        for(auto c:code)key=(key^unsigned(c))*16777619u;
        int localCount=0,onlineCount=0;
        // Check custom packs first, so a professional pack cannot mask a
        // user's own entry. Keep broad industry abbreviations off single keys.
        for(bool online:{false,true})for(auto& p:index.packs){
            if(p.online!=online||(online&&(onlineCount>=3||code.size()<3))||(!online&&localCount>=32))continue;
            const auto entries=p.data+20;
            unsigned lo=0,hi=p.keys;
            while(lo<hi){
                unsigned mid=(lo+hi)/2;
                if(read(entries+mid*8)<key)lo=mid+1;else hi=mid;
            }
            const auto records=entries+p.keys*8;
            unsigned stop=(std::min)(lo+96,p.keys);
            for(unsigned i=lo;i<stop&&read(entries+i*8)==key;i++){
                unsigned ref=read(entries+i*8+4),off=ref&0x3fffffffu;
                bool initials=(ref>>30)==2,mixed=(ref>>30)==1;
                if((ref>>30)==3||off>=p.bytes||(online&&initials&&code.size()<4))continue;
                const char* row=(const char*)records+off;
                const auto end=(const char*)memchr(row,'\n',(std::min)(320u,p.bytes-off));
                if(!end)continue;
                const auto split=(const char*)memchr(row,'\t',end-row);
                if(!split||split==row||end-split<2||end-split>91)continue;
                // The bucket is a lookup hint, never an equality test.
                size_t pos=0;bool first=true,whole=!initials;
                int extra=mixed?int(code.size())-1-int(std::count(split+1,end,' ')):0;
                if(mixed&&extra<=0)continue;
                for(auto c=split+1;c<end;c++){
                    if(*c==' '){first=true;continue;}
                    if((*c<'a'||*c>'z')&&*c!=';'){pos=0;break;}
                    if(mixed&&first)whole=extra>0;
                    if(whole||first){
                        if(mixed&&!first&&--extra<0){pos=0;break;}
                        if(pos>=code.size()||code[pos]!=*c){pos=0;break;}
                        ++pos;
                    }
                    first=false;
                }
                if(pos!=code.size()||extra)continue;
                wchar_t value[65]{};
                int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,row,int(split-row),value,64);
                if(!n||(online&&n<2)||std::any_of(value,value+n,[](wchar_t c){return c<32;}))continue;
                if(std::find(demote.begin(),demote.end(),value)!=demote.end()||
                   std::any_of(out.begin(),out.end(),[&](auto& m){return m.word==value;}))continue;
                if(online&&stock&&stockCount&&!wcscmp(stock[0],value))continue;
                // The engine adds 1000. Familiar defaults (100) stay ahead
                // of plain initials and two-character terms. Specific complete
                // domain names outrank automatic Rime sentence assembly.
                int score=online?(initials?-903:n>=3?60:-901):(initials?450:1800);
                out.push_back({value,Text(split+1,end),score,true});
                if(online?++onlineCount>=3:++localCount>=32)break;
            }
        }
    }
};
