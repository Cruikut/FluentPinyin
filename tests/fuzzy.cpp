#include "../src/rime.h"
#include "../src/link.h"
#include <initializer_list>
#define CHECK(x) do{if(!(x)){printf("FAIL fuzzy line %d: %s\n",__LINE__,#x);return 2;}}while(0)

int wmain(int argc,wchar_t** argv){
    if(argc!=3||!isolatedTest())return 1;
    Rime r;std::wstring app=argv[1];
    CHECK(r.start((app+L"\\rime.dll").c_str(),(app+L"\\data").c_str(),argv[2]));
    auto first=[&](const wchar_t* input){
        r.clear();for(auto p=input;*p;++p)r.type(*p);
        RIME_STRUCT(RimeContext,ctx);wchar_t top[256]{};
        if(r.api->get_context(r.id,&ctx)){
            if(ctx.menu.num_candidates)toWide(ctx.menu.candidates[0].text,top,256);
            r.api->free_context(&ctx);
        }
        return std::wstring(top);
    };
    struct Case{const wchar_t* input;const wchar_t* expected;};
    const Case tests[]={{L"zongguo",L"中国"},{L"cuguo",L"出国"},{L"sijie",L"世界"},{L"lihao",L"你好"},
                        {L"shanhai",L"上海"},{L"zengme",L"怎么"},{L"beijin",L"北京"},{L"feise",L"黑色"}};
    // Read from a real user session and the independent baseline in turn,
    // including consecutive changes within the same fuzzy scheme.
    for(int mask:{0,1,2,4,8,16,32,64,128,9,127,255,8,0}){
        CHECK(r.schema(5,mask));
        for(int i=0;i<8;i++){
            const auto& check=tests[i];bool expected=(mask&(1<<i))!=0;
            if((first(check.input)==check.expected)!=expected){printf("fuzzy mask=%d group=%d\n",mask,i);return 3;}
            bool whole=false;wchar_t stock[5][256]{};
            CHECK(r.stockPage(check.input,stock,whole)>0);
            CHECK((wcscmp(stock[0],check.expected)==0)==expected);
        }
        wchar_t more[2][256]{};
        CHECK(r.suffixWords(L"jiaoshizige",more)==2);
        char name[128]{};
        CHECK(r.api->get_current_schema(r.suffix,name,sizeof(name))&&r.suffixName==name);
    }
    for(int i=1;i<=4;i++){
        auto code=i==1?L"lihc":L"lihk";
        CHECK(r.schema(i+5,8));CHECK(first(code)==L"你好");
        CHECK(r.schema(i+5,1));CHECK(first(code)!=L"你好");
        CHECK(r.schema(i));CHECK(first(code)!=L"你好");
    }
    puts("FUZZY_GROUPS_OK 8 pairs, legacy, exact, mixed mask, all keyboards, live/baseline/completion");
    return 0;
}
