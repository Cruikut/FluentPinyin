#pragma once
// Offline lookups. The sorted index and its zero-terminated text pool live in
// read-only image pages, not a heap dictionary rebuilt for every application.
namespace Inline {
struct Index {unsigned offset;unsigned short rank;};
#include "../.cache/inline.inc"
constexpr int English=-3,Face=-4;
inline bool syllable(const char* unit){
    auto match=std::lower_bound(std::begin(syllables),std::end(syllables),unit,
        [](const char* a,const char* b){return strcmp(a,b)<0;});
    return match!=std::end(syllables)&&!strcmp(*match,unit);
}
inline bool fullPinyin(const char* letters,size_t length){
    bool reachable[25]={true};
    for(size_t i=0;i<length;i++)if(reachable[i]){
        char unit[7]{};
        for(size_t j=i;j<length&&j<i+6;++j){
            unit[j-i]=letters[j];
            if(syllable(unit))reachable[j+1]=true;
        }
    }
    return reachable[length];
}
inline Text english(const wchar_t* raw,bool& lead){
    lead=false;
    size_t length=wcslen(raw);
    if(length<3||length>24)return {};
    char prefix[25]{};
    for(size_t n=0;n<length;n++){
        if(raw[n]<L'a'||raw[n]>L'z')return {};
        prefix[n]=char(raw[n]);
    }
    auto first=std::lower_bound(std::begin(entries),std::end(entries),prefix,
        [](const Index& e,const char* code){return strcmp(pool+e.offset,code)<0;});
    if(first==std::end(entries)||strncmp(pool+first->offset,prefix,length))return {};
    bool phonetic=fullPinyin(prefix,length);
    if(phonetic&&(length==3||syllable(prefix)))return {};
    const Index* best=first;
    for(auto it=first;it!=std::end(entries)&&!strncmp(pool+it->offset,prefix,length);++it)
        if(it->rank<best->rank)best=it;
    // Never displace a valid complete spelling or a short abbreviation.
    lead=length>=4&&!phonetic;
    const char* result=pool+best->offset;
    return Text(result,result+strlen(result));
}
inline int emoji(const wchar_t* raw,const wchar_t* chinese,bool fullMode){
    // Aliases cover colloquial spellings and words whose CLDR label differs
    // from the natural input. Other complete words use the shared name index.
    struct Alias {const wchar_t *letters,*word,*name;};
    static constexpr Alias aliases[]={
        {L"zan",L"赞",L"拇指向上"},{L"ai",L"爱",L"红心"},
        {L"mao",L"猫",L"猫脸"},{L"gou",L"狗",L"狗脸"},
        {L"xiao",L"笑",L"大笑"},{L"daku",L"大哭",L"放声大哭"},
        {L"jushou",L"举手",L"举手"},{L"bixin",L"比心",L"做成心形的双手"},
        {L"qingzhu",L"庆祝",L"拉炮彩带"},{L"xinniankuaile",L"新年快乐",L"拉炮彩带"},
        {L"gongxi",L"恭喜",L"拉炮彩带"},{L"aini",L"爱你",L"红心"},
        {L"pingguo",L"苹果",L"红苹果"},{L"xiaoku",L"笑哭",L"笑哭了"},
        {L"haha",L"哈哈",L"大笑"},{L"hahaha",L"哈哈哈",L"笑得满地打滚"},
        {L"weixiao",L"微笑",L"微笑"},{L"xiaolian",L"笑脸",L"嘿嘿"},
        {L"wulian",L"捂脸",L"捂脸"},{L"dianzan",L"点赞",L"拇指向上"},
        {L"bangbangda",L"棒棒哒",L"拇指向上"},{L"aixin",L"爱心",L"红心"},
        {L"hongxin",L"红心",L"红心"},{L"xihuan",L"喜欢",L"红心"},
        {L"woaini",L"我爱你",L"红心"},{L"qinqin",L"亲亲",L"亲亲"},
        {L"xiexie",L"谢谢",L"双手合十"},{L"baibai",L"拜拜",L"挥手"},
        {L"zaijian",L"再见",L"挥手"},{L"nihao",L"你好",L"挥手"},
        {L"guzhang",L"鼓掌",L"鼓掌"},{L"woshou",L"握手",L"握手"},
        {L"shengri",L"生日",L"生日蛋糕"},{L"dangao",L"蛋糕",L"生日蛋糕"},
        {L"shengrikuaile",L"生日快乐",L"生日蛋糕"},{L"liwu",L"礼物",L"礼物"},
        {L"kafei",L"咖啡",L"热饮"},{L"meigui",L"玫瑰",L"玫瑰"},
        {L"xigua",L"西瓜",L"西瓜"},{L"caomei",L"草莓",L"草莓"},
        {L"pijiu",L"啤酒",L"啤酒"},{L"ganbei",L"干杯",L"碰杯"},
        {L"gougou",L"狗狗",L"狗脸"},{L"maomao",L"猫猫",L"猫脸"},
        {L"xiaogou",L"小狗",L"狗脸"},{L"xiaomao",L"小猫",L"猫脸"},
        {L"taiyang",L"太阳",L"太阳"},{L"xuehua",L"雪花",L"雪花"},
        {L"huoyan",L"火焰",L"火焰"},{L"shengli",L"胜利",L"胜利手势"}
    };
    if(!raw[0]||!raw[1])return -1;
    for(auto& a:aliases)
        if((fullMode&&!wcscmp(a.letters,raw))||(chinese&&!wcscmp(a.word,chinese)))
            return Picker::findByName(a.name);
    return chinese&&chinese[0]&&chinese[1]&&wcslen(raw)>=4?Picker::findByName(chinese):-1;
}
}
