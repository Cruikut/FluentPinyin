#include "../src/renderer.h"
#include "../src/desktop.h"
#include "../src/engine.h"
#include <stdio.h>
struct SentenceProbe : Engine {
    void commandFromMouse(int) override {}
    void closeSettings() override {}
};
int wmain(int argc,wchar_t** argv){
    if(argc!=4||!isolatedTest())return 11;
    SetConsoleOutputCP(65001);
    Text folder=argv[1];
    SentenceProbe t;t.init(true);
    t.options.learning=t.options.local=t.options.translate=t.options.predict=t.options.composeWords=false;
    if(!t.rime.start((folder+L"\\rime.dll").c_str(),(folder+L"\\data").c_str(),argv[2]))return 12;
    auto api=t.rime.api;
    auto source=_wfopen(argv[3],L"rb");
    if(!source)return 13;
    char line[1024];puts("syllables|code|expected|aliases|native|stock|fluent|preedit|rawRank|fluentRank|rawTop5");
    while(fgets(line,sizeof(line),source)){
        line[strcspn(line,"\r\n")]=0;if(!*line)continue;
        char* expected=strchr(line,'|');if(!expected)return 14;*expected++=0;
        char* aliases=strchr(expected,'|');if(!aliases)return 14;*aliases++=0;
        std::string code;
        for(auto c=line;*c;c++)if(*c>='a'&&*c<='z')code+=*c;
        t.clearComposition();
        for(char c:code)t.rime.type(c);
        RIME_STRUCT(RimeContext,ctx);
        if(!api->get_context(t.rime.id,&ctx))return 15;
        std::string top=ctx.menu.num_candidates?ctx.menu.candidates[0].text:"";
        std::string pre=ctx.composition.preedit?ctx.composition.preedit:"",options;
        int rawRank=0,finalRank=0;
        for(int i=0;i<ctx.menu.num_candidates;i++){
            auto s=ctx.menu.candidates[i].text;
            if(i)options+=",";
            options+=s;if(!strcmp(s,expected))rawRank=i+1;
        }
        api->free_context(&ctx);
        t.clearComposition();
        for(char c:code){
            KeyPacket k{};k.vk=c-'a'+'A';k.kind=Process;k.tid=GetCurrentThreadId();Reply a{};
            t.handle(k,a,GetCurrentProcessId());
        }
        for(int i=0;i<t.words.count;i++)if(utf8(t.words.cn[i])==expected)finalRank=i+1;
        printf("%s|%s|%s|%s|%s|%s|%s|%s|%d|%d|%s\n",line,code.c_str(),expected,aliases,top.c_str(),
            t.stockCount?utf8(t.stock[0]).c_str():"",t.words.count?utf8(t.words.cn[0]).c_str():"",pre.c_str(),rawRank,finalRank,options.c_str());
    }
    fclose(source);
}
