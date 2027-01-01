#pragma once
#include <windows.h>
#include <wchar.h>
#include <stdio.h>
#include "../native/rime_api.h"

static void toWide(const char* s,wchar_t* out,int cap){
    *out=0;if(!s)return;
    if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s,-1,out,cap))out[0]=0;
}
static bool path8(const wchar_t* dir,char* out){
    wchar_t shortName[2048];
    DWORD n=GetShortPathNameW(dir,shortName,2048);
    if(n&&n<2048)dir=shortName;
    return WideCharToMultiByte(CP_UTF8,0,dir,-1,out,4096,nullptr,nullptr)!=0;
}
#include "fuzzy.h"
struct Rime {
    HMODULE mod=nullptr;
    RimeApi* api=nullptr;
    RimeSessionId id=0,stock=0;
    RimeSessionId suffix=0;
    int spelling=0,suffixSpelling=-1;
    std::string suffixName;
    char shared[4096]{},user[4096]{};
    bool active=false;
    RimeTraits traits{};
    // Fixed-size, in-memory cache for dictionary-only prefixes. The user
    // session is never cached, so selections take effect immediately.
    // The base schema's five reference words are independent of how many
    // items the UI shows. Resizing must not change the ranking window.
    static constexpr int referenceCount=5;
    struct Page {char code[7]{}; int count=0; wchar_t words[referenceCount][8]{},split[24]{};bool whole=false;};
    Page cache[64]{};
    bool start(const wchar_t* dll,const wchar_t* data,const wchar_t* work,bool build=false){
        if(!path8(data,shared)||!path8(work,user))return false;
        mod=LoadLibraryExW(dll,nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(!mod)return false;
        auto fn=(RimeApi*(*)())GetProcAddress(mod,"rime_get_api");
        if(!fn||!(api=fn())||!RIME_API_AVAILABLE(api,candidate_list_from_index))return false;
        RIME_STRUCT_INIT(RimeTraits,traits);
        traits.shared_data_dir=shared;traits.user_data_dir=user;
        traits.distribution_name="Fluent Pinyin Lite";traits.distribution_code_name="fluentlite";
        traits.distribution_version="1.3.0";traits.app_name="rime.fluentlite";
        traits.min_log_level=build?2:3;traits.log_dir="";
        api->setup(&traits);api->initialize(&traits);active=true;
        if(build&&api->start_maintenance(1))api->join_maintenance_thread();
        if(!build)stock=api->create_session();
        id=api->create_session();return id&&schema(0);
    }
    bool schema(int index,int fuzzyMask=127){
        if(index>=5&&!fuzzyMask)index-=5;
        const auto n=std::to_string(index);
        std::string live=index?"fluent_lite_"+n:"fluent_lite";
        std::string base="fluent_base_"+n,extra="fluent_suffix_"+n;
        if(index>=5&&fuzzyMask!=127&&!Fuzzy::prepare(api,traits,index%5,fuzzyMask,live,base,extra))return false;
        for(auto& entry:cache)entry.code[0]=0;
        if(stock){
            api->clear_composition(stock);
            if(!api->select_schema(stock,base.c_str()))return false;
        }
        if(!api->select_schema(id,live.c_str()))return false;
        spelling=index;suffixName=extra;suffixSpelling=-1;
        return true;
    }
    // A full-spelling baseline may be a different *segmentation* of the
    // same input. Never use an unconsumed prefix or initial-only guess as
    // a replacement for a valid sentence from the live session.
    static bool fullBaseline(const RimeContext& ctx){
        if(!ctx.menu.num_candidates||!ctx.commit_text_preview||!ctx.menu.candidates[0].text||
           strcmp(ctx.commit_text_preview,ctx.menu.candidates[0].text))return false;
        auto p=ctx.composition.preedit;if(!p)return false;
        int syllables=0;
        while(*p){
            p+=strspn(p," '");if(!*p)break;
            size_t n=strcspn(p," '");
            if((n==1&&!strchr("aoe",p[0]))||(n==2&&p[1]=='h'&&strchr("zcs",p[0])))return false;
            ++syllables;p+=n;
        }
        return syllables>=2;
    }
    int stockPage(const wchar_t* raw,wchar_t (&out)[referenceCount][256],bool& whole,wchar_t* split=nullptr){
        if(split)*split=0;
        whole=false;
        if(!stock||!*raw)return 0;
        char code[96];
        if(!WideCharToMultiByte(CP_UTF8,0,raw,-1,code,sizeof(code),nullptr,nullptr))return 0;
        Page* entry=nullptr;
        if(strlen(code)<=6){
            unsigned slot=0;for(const char* c=code;*c;c++)slot=(slot*31+unsigned(*c))%64;
            entry=&cache[slot];
            if(!strcmp(entry->code,code)){
                whole=entry->whole;
                if(split)wcscpy(split,entry->split);
                for(int i=0;i<entry->count;i++)wcscpy(out[i],entry->words[i]);
                return entry->count;
            }
        }
        if(!api->set_input(stock,code))return 0;
        RIME_STRUCT(RimeContext,ctx);int count=0;wchar_t syllables[128]{};
        if(api->get_context(stock,&ctx)){
            whole=fullBaseline(ctx);
            if(ctx.menu.num_candidates>0&&ctx.commit_text_preview&&ctx.menu.candidates[0].text&&
               !strcmp(ctx.commit_text_preview,ctx.menu.candidates[0].text))
                toWide(ctx.composition.preedit,syllables,128);
            if(split)wcscpy(split,syllables);
            for(int i=0;i<ctx.menu.num_candidates&&count<referenceCount;i++){
                toWide(ctx.menu.candidates[i].text,out[count],256);
                if(*out[count])++count;
            }
            api->free_context(&ctx);
        }
        api->clear_composition(stock);
        if(entry&&count){
            for(int i=0;i<count;i++)if(wcslen(out[i])>=8)return count;
            if(wcslen(syllables)>=24)return count;
            strcpy(entry->code,code);entry->count=count;entry->whole=whole;
            wcscpy(entry->split,syllables);
            for(int i=0;i<count;i++)wcscpy(entry->words[i],out[i]);
        }
        return count;
    }
    // Inspect the remaining *input*, not the number of Unicode characters
    // in a translation. Highlighting does not commit or train the user DB.
    int unconverted(int index,const wchar_t* word){
        if(!RIME_API_AVAILABLE(api,get_candidate_preview)||
           !RIME_API_AVAILABLE(api,free_candidate_preview)||
           !RIME_API_AVAILABLE(api,highlight_candidate))return -1;
        api->highlight_candidate(id,index); // false also means already highlighted
        RIME_STRUCT(RimeCandidatePreview,parts);
        if(!api->get_candidate_preview(id,&parts))return -1;
        wchar_t selected[256]{};toWide(parts.selected_text,selected,256);
        int left=wcscmp(selected,word)?-1:
            (parts.text_after_selection?int(strlen(parts.text_after_selection)):0);
        api->free_candidate_preview(&parts);
        return left;
    }
    // The live Rime session also learns on select_candidate. Hold a completed
    // selection in this session until the undo grace period has passed.
    int held=-1;
    bool stage(int index,const wchar_t* word,wchar_t* result,int capacity){
        if(index<0||!RIME_API_AVAILABLE(api,get_candidate_preview)||
           !RIME_API_AVAILABLE(api,free_candidate_preview)||
           !RIME_API_AVAILABLE(api,highlight_candidate))return false;
        api->highlight_candidate(id,index);
        RIME_STRUCT(RimeCandidatePreview,preview);
        if(!api->get_candidate_preview(id,&preview))return false;
        wchar_t head[256]{},chosen[256]{};
        toWide(preview.text_before_selection,head,256);
        toWide(preview.selected_text,chosen,256);
        bool full=(!preview.text_after_selection||!*preview.text_after_selection)&&
            *chosen&&!wcscmp(chosen,word)&&wcslen(head)+wcslen(chosen)<size_t(capacity);
        if(full){wcscpy(result,head);wcscat(result,chosen);held=index;}
        api->free_candidate_preview(&preview);
        return full;
    }
    void settle(bool accept){
        if(held<0)return;
        int index=held;held=-1;
        if(accept){wchar_t ignored[256]{};commit(index,ignored,256);}
        clear();
    }
    void clear(){if(id&&held<0)api->clear_composition(id);}
    // Never change the main or baseline translator to obtain predictions.
    // A composition has one fixed pair, reused on redraws and page changes.
    int suffixWords(const wchar_t* raw,wchar_t (&out)[2][256]){
        if(!*raw||!api||!id)return 0;
        if(!suffix)suffix=api->create_session();
        if(!suffix)return 0;
        if(suffixSpelling!=spelling){
            if(!api->select_schema(suffix,suffixName.c_str()))return 0;
            suffixSpelling=spelling;
        }
        char code[96];
        if(!WideCharToMultiByte(CP_UTF8,0,raw,-1,code,sizeof(code),nullptr,nullptr))return 0;
        api->clear_composition(suffix);
        if(!api->set_input(suffix,code))return 0;
        int n=0,tones=0;
        RIME_STRUCT(RimeContext,ctx);
        if(api->get_context(suffix,&ctx)){
            const char* p=ctx.composition.preedit;
            while(p&&*p){
                p+=strspn(p," '");if(!*p)break;
                ++tones;p+=strcspn(p," '");
            }
            api->free_context(&ctx);
        }
        RimeCandidateListIterator it{};
        if(tones>0&&api->candidate_list_begin(suffix,&it)){
            for(int scan=0;scan<32&&n<2&&api->candidate_list_next(&it);++scan){
                wchar_t buf[256]{};toWide(it.candidate.text,buf,256);
                int chars=0;
                for(auto s=buf;*s;++s)if(!IS_LOW_SURROGATE(*s))++chars;
                if(chars<=tones||!wcscmp(buf,raw)||(n&&wcscmp(buf,out[0])==0))continue;
                wcscpy(out[n++],buf);
            }
            api->candidate_list_end(&it);
        }
        api->clear_composition(suffix);
        return n;
    }
    bool type(int k){return api->process_key(id,k,0)!=0;}
    bool commit(int index,wchar_t* result,int cap){
        if(index<0||!api->select_candidate(id,index))return false;
        RIME_STRUCT(RimeCommit,c);
        if(!api->get_commit(id,&c))return false;
        toWide(c.text,result,cap);api->free_commit(&c);
        return result[0]!=0;
    }
    ~Rime(){
        if(suffix)api->destroy_session(suffix);
        if(stock)api->destroy_session(stock);
        if(id)api->destroy_session(id);
        if(active)api->finalize();
        if(mod)FreeLibrary(mod);
    }
};
