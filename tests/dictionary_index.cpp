#include "../src/renderer.h"
#include "../src/desktop.h"
#include "../src/engine.h"
#include <cstdio>
#define REQUIRE(x) do{if(!(x)){printf("Dictionary check failed at %d: %s\n",__LINE__,#x);return 1;}}while(false)
int wmain(int argc,wchar_t** argv){
    if(!isolatedTest()||argc<2)return 2;
    Dictionaries packs;LARGE_INTEGER freq{},a{},b{};
    QueryPerformanceFrequency(&freq);QueryPerformanceCounter(&a);
    packs.load(Text(argv[1])+L"\\");
    QueryPerformanceCounter(&b);
    const bool real=argc==3;
    printf("PACK_LOAD files=%zu keys=%zu elapsed_ms=%.4f\n",packs.index.packs.size(),packs.index.allKeys,
           (b.QuadPart-a.QuadPart)*1000./freq.QuadPart);
    REQUIRE(packs.index.packs.size()==size_t(real?6:2));
    std::vector<Personal::Match> hits;
    auto lookup=[&](const wchar_t* key,const wchar_t* word){
        hits.clear();packs.match(key,hits,{});
        return std::any_of(hits.begin(),hits.end(),[&](const auto& h){return h.library&&h.word==word;});
    };
    for(auto key:{L"chuanyuehuoxian",L"chuanyuehuox",L"chuanyuehx",L"chuanyhx",L"cyhx"})
        REQUIRE(lookup(key,L"穿越火线"));
    REQUIRE(lookup(L"amibafnz",L"阿米巴肺脓肿"));
    REQUIRE(!lookup(L"chuanyueh",L"穿越火线"));
    REQUIRE(!lookup(L"chuanyuehy",L"穿越火线"));
    REQUIRE(!lookup(L"c",L"穿越火线"));
    if(!real){
        REQUIRE(lookup(L"wangzhery",L"王者荣耀"));
        REQUIRE(!lookup(L"jueduitingyong",L"绝对停用"));
        REQUIRE(!lookup(L"pth",L"普通话"));
        REQUIRE(lookup(L"chuanyuehx",L"穿越火线")&&hits[0].score+1000>100);
        REQUIRE(lookup(L"cyhx",L"穿越火线")&&hits[0].score+1000<100);
        hits.clear();packs.match(L"chuanyuehx",hits,{L"穿越火线"});REQUIRE(hits.empty());
    }
    int count=0;QueryPerformanceCounter(&a);
    for(int run=0;run<2000;++run)
        for(auto key:{L"chuanyuehx",L"cyhx",L"wangzhery",L"amibafnz",L"nihao",L"hyjl",L"gongzuo",L"shurufa"}){
            hits.clear();packs.match(key,hits,{});count++;
        }
    QueryPerformanceCounter(&b);
    printf("PACK_INDEX_OK full, mixed, initials, lookup_mean_us=%.4f over %d warm queries\n",
           (b.QuadPart-a.QuadPart)*1.e6/freq.QuadPart/count,count);
    return 0;
}
