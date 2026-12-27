#pragma once
#include <dpapi.h>
#include <vector>
#include <string>

// The settings app writes an account-protected UTF-16 list. Keep complete
// bodies separate from single-line previews and from Rime's learning path.
struct Shortcuts {
    struct Item { Text code,body; };
    std::vector<Item> items;
    std::vector<size_t> matches;
    bool enabled=false;
    static constexpr size_t maxItems=1000, maxCode=24, maxBody=255;

    static bool validCode(const Text& s){
        return !s.empty()&&s.size()<=maxCode&&s.front()>=L'a'&&s.front()<=L'z'&&
            s.find_first_not_of(L"abcdefghijklmnopqrstuvwxyz0123456789")==Text::npos;
    }
    bool parse(const wchar_t* ptr,size_t len){
        size_t cursor=0;
        auto read=[&](Text& s,size_t cap){
            if(cursor>=len)return false;
            auto first=ptr+cursor;
            auto zero=wmemchr(first,0,len-cursor);
            if(!zero||size_t(zero-first)>cap||zero==first)return false;
            s.assign(first,zero-first);cursor+=s.size()+1;return true;
        };
        Text signature,flag;
        if(!read(signature,4)||signature!=L"FS1"||!read(flag,1)||(flag!=L"0"&&flag!=L"1"))return false;
        std::vector<Item> loaded;
        while(cursor<len){
            Item pair;
            if(loaded.size()>=maxItems||!read(pair.code,maxCode)||!validCode(pair.code)||
               !read(pair.body,maxBody)||pair.body.find_first_not_of(L" \t\r\n")==Text::npos)return false;
            if(flag==L"1")loaded.push_back(std::move(pair));
        }
        enabled=flag==L"1";items.swap(loaded);matches.clear();return true;
    }
    bool load(const Text& dir){
        enabled=false;items.clear();matches.clear();
        FILE* file=_wfopen((dir+L"shortcuts.dat").c_str(),L"rb");
        if(!file)return false;
        fseek(file,0,SEEK_END);long n=ftell(file);rewind(file);
        if(n<=0||n>1024*1024){fclose(file);return false;}
        std::vector<BYTE> blob(n);
        bool ok=fread(blob.data(),1,n,file)==size_t(n);fclose(file);
        if(!ok)return false;
        DATA_BLOB input{(DWORD)n,blob.data()},data{};
        if(!CryptUnprotectData(&input,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&data))return false;
        ok=data.cbData%2==0&&parse(reinterpret_cast<wchar_t*>(data.pbData),data.cbData/sizeof(wchar_t));
        SecureZeroMemory(data.pbData,data.cbData);LocalFree(data.pbData);
        return ok;
    }
    void filter(const Text& prefix){
        matches.clear();
        if(prefix.empty())return;
        for(size_t i=0;i<items.size();i++)if(items[i].code==prefix)matches.push_back(i);
        for(size_t i=0;i<items.size();i++)if(items[i].code.size()>prefix.size()&&items[i].code.starts_with(prefix))matches.push_back(i);
    }
    bool continues(const Text& prefix,wchar_t digit)const{
        for(auto i:matches){
            auto& code=items[i].code;
            if(code.size()>prefix.size()&&code[prefix.size()]==digit)return true;
        }
        return false;
    }
    const Item* at(size_t slot)const{
        return slot<matches.size()?&items[matches[slot]]:nullptr;
    }
    static Text preview(const Text& s){
        Text label;
        for(auto c:s){
            if(c==L'\n'||c==L'\t'||c==L'\r'||c==' '){
                if(!label.empty()&&label.back()!=' ')label+=' ';
            }else label+=c;
            if(label.size()>=44){
                if(IS_HIGH_SURROGATE(label.back()))label.pop_back();
                label+=L'…';break;
            }
        }
        return label;
    }
};
