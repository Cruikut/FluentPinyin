#pragma once
// The high 32 bits index one or two Han characters, the low bytes hold
// log-scaled frequency, predicate contexts and word-final diversity.
struct ContextScore {
    int frequency,predicate,finals;
    static ContextScore of(wchar_t first,wchar_t last=0){
        static constexpr unsigned long long data[]={
#include "../.cache/context.inc"
        };
        auto key=(static_cast<unsigned long long>(first)<<48)|(static_cast<unsigned long long>(last)<<32);
        auto e=std::end(data),p=std::lower_bound(std::begin(data),e,key);
        if(p==e||(*p>>32)!=(key>>32))return {};
        return {int(*p&255),int((*p>>8)&255),int((*p>>16)&255)};
    }
    static ContextScore pair(const wchar_t* w){return of(w[0],w[1]);}
    int action()const{return frequency+predicate*3/2;}
    int ending()const{return frequency+finals;}
};
struct Segmenter {
    struct Alternative {Text text;int score;};
    std::vector<Alternative> choices;
    struct Terms{
        wchar_t word[Rime::referenceCount][256]{};
        int count=0;
        bool read(Rime& rime,const Text& key,int units,bool requireFull){
            bool full=false;wchar_t split[128]{};
            count=rime.stockPage(key.c_str(),word,full,split);
            if(!count||!*split||(requireFull&&!full)||int(wcslen(word[0]))!=units)return false;
            Text parsed=split;
            for(auto& ch:parsed)if(ch==L'ü')ch=L'v';
            return compact(parsed)==key;
        }
    };
    void add(const Text& candidate,const wchar_t* base,int score){
        if(candidate==base)return;
        for(auto& c:choices)if(c.text==candidate){c.score=(std::max)(score,c.score);return;}
        choices.push_back({candidate,score});
    }
    static Text complement(Rime& rime,const Text& code,const Text& current){
        Terms endings;
        if(!endings.read(rime,code,2,false))return current;
        int best=ContextScore::pair(current.c_str()).ending()+2;
        int bestIndex=-1;
        for(int i=0;i<endings.count;i++){
            if(wcslen(endings.word[i])!=2)continue;
            auto stat=ContextScore::pair(endings.word[i]);
            if(stat.finals>=24&&stat.ending()>best){best=stat.ending();bestIndex=i;}
        }
        return bestIndex>=0?Text(endings.word[bestIndex]):current;
    }
    void analyze(Rime& rime,const wchar_t* raw,const wchar_t* split,const wchar_t* base){
        choices.clear();
        if(!*split)return;
        size_t n=wcslen(base);
        if(n<3||n>8)return;
        Text reading=split;
        for(auto& c:reading){if(c==L'ü')c=L'v';if(c==L'\'')c=L' ';}
        if(compact(reading)!=compact(raw)||std::count(reading.begin(),reading.end(),L' ')+1!=int(n))return;

        // Compare two cuts: the original sentence and a possible subject
        // followed by an independently converted predicate and complement.
        size_t start=reading.find(L' ');
        // Only repair an abbreviated complement when its preceding word
        // agrees with the original whole. Two bare initials are too ambiguous.
        if(n==4&&reading.back()!=' '&&reading[reading.size()-2]==' '){
            size_t cut=reading.find(L' ',start+1);
            Terms prefix;
            if(reading.size()-cut>=5&&prefix.read(rime,compact(reading.substr(0,cut)),2,true)&&
               !wcsncmp(base,prefix.word[0],2)&&ContextScore::pair(prefix.word[0]).predicate>=8){
                Text ending=complement(rime,compact(reading.substr(cut+1)),Text(base+2));
                if(ending!=base+2)add(Text(prefix.word[0])+ending,base,102);
            }
        }
        if(start==0||start>3)return;
        Terms heads;
        if(!heads.read(rime,reading.substr(0,start),1,false))return;
        const wchar_t* subjects=L"你我他她它您请咱";
        wchar_t subject=wcschr(subjects,base[0])?base[0]:heads.word[0][0];
        if(!wcschr(subjects,subject))return;
        if(subject!=base[0]&&ContextScore::of(subject).frequency<ContextScore::of(base[0]).frequency+12)return;
        Text suffix=reading.substr(start+1);
        size_t boundary=suffix.find(L' ',suffix.find(L' ')+1);
        Text coreCode=compact(suffix.substr(0,boundary));
        Terms cores;
        if(!cores.read(rime,coreCode,2,true))return;
        auto core=ContextScore::pair(cores.word[0]);
        if(core.frequency<62||core.predicate<6)return;
        auto old=ContextScore::pair(base+1);
        Text tail,other;
        if(n>3){
            Terms rest;
            if(!rest.read(rime,compact(suffix),int(n-1),false))return;
            tail=Text(rest.word[0]).substr(2);
            if(n==5&&boundary!=Text::npos){
                // A final abbreviated syllable can complete several different
                // complements. Weigh how often each one ends a longer phrase.
                Text endCode=compact(suffix.substr(boundary+1));
                auto better=complement(rime,endCode,tail);
                if(better!=tail){other=tail;tail=better;}
            }
        }
        Text primary=Text(1,subject)+cores.word[0]+tail;
        bool stronger=core.action()>=old.action()+8||subject!=base[0]||!other.empty();
        // A frequent noun with little predicate evidence should not displace
        // the current reading merely because it starts at the proposed cut.
        if(core.predicate*3<core.finals)stronger=false;
        add(primary,base,stronger?103:99);
        if(!other.empty())add(Text(1,subject)+cores.word[0]+other,base,98);
        // Preserve alternate words from the same reading, including near
        // homophones with a different sense. Avoid filling the entire page.
        for(int i=1;i<cores.count&&i<3&&choices.size()<2;i++){
            if(wcslen(cores.word[i])!=2)continue;
            auto alt=ContextScore::pair(cores.word[i]);
            if(alt.frequency<60&&alt.predicate<6)continue;
            add(Text(1,subject)+cores.word[i]+tail,base,97-i);
        }
    }
};
