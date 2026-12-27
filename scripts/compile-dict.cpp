#include "../src/rime.h"
#include <map>
#include <cmath>
// Read the bundled lexicon once at build time. Count the variety of
// surrounding words, not repeated hits in any user's personal dictionary.
static bool statistics(){
    struct Counts{int weight=0,predicates=0,endings=0;};
    std::map<unsigned,Counts> stats;
    auto pair=[](wchar_t a,wchar_t b){return (unsigned(a)<<16)|unsigned(b);};
    for(auto path:{"assets/cn_dicts/8105.dict.yaml","assets/cn_dicts/base.dict.yaml"}){
        auto file=fopen(path,"rb");if(!file)return false;
        char row[2048];
        while(fgets(row,sizeof(row),file)){
            auto split=strchr(row,'\t');if(!split||row[0]=='#')continue;*split=0;
            auto frequency=strchr(split+1,'\t');if(!frequency)continue;
            int n=atoi(frequency+1);if(n<=0)continue;
            wchar_t word[64]{};toWide(row,word,64);int len=int(wcslen(word));
            if(!len)continue;
            if(len<=2){
                auto& count=stats[pair(word[0],word[1])];
                if(n>count.weight)count.weight=n;
                continue;
            }
            auto& last=stats[pair(word[len-2],word[len-1])];++last.endings;
            if(wcschr(L"你我他她您请再也去想要就先会已不在能可未没将来该并",word[len-3]))++last.predicates;
            if(wcschr(L"了着过到出来去得",word[2]))++stats[pair(word[0],word[1])].predicates;
        }
        fclose(file);
    }
    FILE* out=fopen(".cache/context.inc","wb");if(!out)return false;
    auto quant=[](int n){return unsigned(lround(log2(double(n)+1)*4));};
    for(auto& [key,c]:stats){
        if(c.weight<12000&&c.predicates<3&&c.endings<40)continue;
        unsigned score=quant(c.weight)|(quant(c.predicates)<<8)|(quant(c.endings)<<16);
        fprintf(out,"0x%08x%08xULL,\n",key,score);
    }
    return fclose(out)==0;
}
int wmain(int argc,wchar_t** argv){
    if(argc!=4||!statistics())return 1;
    Rime r;
    if(!r.start(argv[1],argv[2],argv[3],true)){puts("DEPLOY_FAILED");return 2;}
    for(char c:"nihao")if(c)r.type(c);
    wchar_t word[256]{};
    if(!r.commit(0,word,256)||wcscmp(word,L"你好")){puts("DEPLOY_NO_CANDIDATE");return 3;}
    puts("PREBUILT_RIME_OK");return 0;
}
