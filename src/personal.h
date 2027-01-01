#pragma once
#include "traditional.h"
#include <algorithm>
#include <ctime>
#include <map>

inline std::string utf8(const Text& s){
    if(s.empty())return {};
    int n=WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),nullptr,0,nullptr,nullptr);
    std::string r(n,0);WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),r.data(),n,nullptr,nullptr);
    return r;
}
inline Text compact(const Text& code,bool initials=false){
    Text out;bool start=true;
    for(auto c:code){
        if(c==' '||c=='\''){start=true;continue;}
        if(!initials||start)out+=c;
        start=false;
    }
    return out;
}
inline bool han(const Text& s){
    if(s.empty())return false;
    for(wchar_t ch:s)if(ch<0x3400||ch>0x9fff)return false;
    return true;
}
struct LearningRules {
    int repeat=3,minutes=30;
    static constexpr long long day=86400;
    static constexpr int temporary=3,established=4,maximum=8;
    long long shortLife()const{return minutes*60LL;}
    int habitThreshold()const{return (std::max)(2,repeat);}
    // A day is a local calendar date. Crossing midnight counts, including
    // time zones where UTC and local dates change at different times.
    static int date(long long stamp){
        if(stamp<=0)return 0;
        time_t instant=stamp;std::tm value{};
        if(localtime_s(&value,&instant)!=0)return 0;
        return (value.tm_year+1900)*366+value.tm_yday;
    }
};
struct Features{
    LearningRules rules;
    int pauseMs=350,minChars=4,intervalSeconds=5;
    bool skipWhenLocal=false;
    bool perApp=true,learning=true,local=true,translate=false,explain=false,predict=false,shareSuggestions=false,correct=false;
    bool naturalJapanese=false,composeWords=false,composeHints=false,composeSearch=false;
    bool wordCompletion=false,inlineEnglish=true,inlineEmoji=true;
    int fuzzyMask=127; // Existing fuzzy configurations used the first seven groups.
    int schema=0,region=1,hotkey=1024|'C';
    Text blocked;
    void read(const Text& dir){
        auto file=dir+L"features.ini";
        auto get=[&](const wchar_t* k,int value){return int(GetPrivateProfileIntW(L"Options",k,value,file.c_str()));};
        perApp=get(L"PerApp",1);learning=get(L"Learn",1);local=get(L"Local",1);
        fuzzyMask=get(L"FuzzyMask",127);
        if(fuzzyMask<0||fuzzyMask>255)fuzzyMask=127;
        schema=clipi(get(L"Scheme",0),4)+(get(L"Fuzzy",0)&&fuzzyMask?5:0);
        inlineEnglish=get(L"InlineEnglish",1)!=0;
        inlineEmoji=get(L"InlineEmoji",1)!=0;
        region=clipi(get(L"Region",1),2);
        // Legacy values 1 and 2 were kana overrides. Both now use mixed writing.
        naturalJapanese=get(L"JapaneseForm",0)==3;
        composeWords=get(L"ComposeWords",0)!=0;
        wordCompletion=get(L"WordCompletion",0)!=0;
        composeHints=get(L"ComposeHints",0)!=0;
        composeSearch=get(L"ComposeSearch",0)!=0;
        translate=get(L"Translate",0);predict=get(L"Predict",0);explain=get(L"Explain",0);correct=get(L"Correct",0);
        auto bounded=[&](const wchar_t* k,int value,int low,int high){
            int n=get(k,value);return n>=low&&n<=high?n:value;
        };
        rules.repeat=bounded(L"LearnRepeat",3,1,10);
        rules.minutes=bounded(L"LearnMinutes",30,1,1440);
        // Earlier Regular* and Habit* settings no longer govern ranking.
        pauseMs=bounded(L"PredictPauseMs",350,100,3000);
        // 0.5.1 saved the old 1200 ms default along with unrelated preferences.
        if(get(L"TimingRev",1)<2&&pauseMs==1200)pauseMs=350;
        minChars=bounded(L"PredictMinChars",4,1,12);
        intervalSeconds=bounded(L"PredictInterval",5,2,60);
        skipWhenLocal=get(L"SkipCloudWhenLocal",0)!=0;
        shareSuggestions=get(L"ShareSuggestions",0)!=0;
        hotkey=get(L"CorrectionKey",1024|'C');
        wchar_t list[1024]{};GetPrivateProfileStringW(L"Options",L"Blocked",L"",list,1024,file.c_str());blocked=list;
    }
    bool denied(const Text& name)const{
        if(name.empty())return true;
        Text list=L";1password;bitwarden;keepass;keepassxc;credentialuibroker;logonui;fluentextras;"+blocked+L";";
        Text n=name;
        for(auto* s:{&list,&n}){
            CharLowerBuffW(s->data(),(DWORD)s->size());
            for(size_t i=0;(i=s->find(L".exe",i))!=Text::npos;)s->erase(i,4);
        }
        return list.find(L";"+n+L";")!=Text::npos;
    }
};
struct Personal{
    struct Entry{
        Text word,code,full,abbr,after;
        int priority=0,hits=0;
        long long last=0,since=0,until=0;
        int streak=0,days=0,votes=0,scheme=0;
        int steady=0,temporary=0;
        int strength(long long now)const{
            if(steady>0)return steady;
            return since>0&&last<=now&&until>now?temporary:0;
        }
        bool live(long long now)const{return strength(now)>0;}
        void index(){full=compact(code);abbr=compact(code,true);}
    };
    struct Match{Text word,code;int score;bool library=false;};
    std::vector<Entry> manual,learned;
    // Large lists use first-letter buckets. Store offsets rather than a second
    // copy of each entry, and refresh only after reload, growth or eviction.
    struct InitialIndex {
        std::vector<unsigned short> bucket[27];
        size_t size=0;
        static unsigned slot(wchar_t c){return c>=L'a'&&c<=L'z'?unsigned(c-L'a'):26;}
        void invalidate(){size=0;}
        template<class F> void visit(const std::vector<Entry>& list,wchar_t initial,F add){
            if(list.size()<64){for(auto& e:list)add(e);return;}
            if(size!=list.size()){
                for(auto& b:bucket)b.clear();
                for(size_t i=0;i<list.size();++i)if(!list[i].full.empty())
                    bucket[slot(list[i].full.front())].push_back(static_cast<unsigned short>(i));
                size=list.size();
            }
            for(auto i:bucket[slot(initial)])add(list[i]);
        }
    } manualIndex,learnedIndex;
    static constexpr int limit=2048;
    Text dir,previous,context;
    struct Part{Text word,code;};
    std::vector<Part> chain;
    ULONGLONG lastTick=0;
    int spelling=0,fresh=0;
    static constexpr long long day=LearningRules::day;
    LearningRules rules;
    bool dirty=false;
    // One shared handle during disk I/O only. No per-keystroke work. The
    // settings editor takes exclusive access while clearing both lists.
    struct Revision {
        HANDLE file=INVALID_HANDLE_VALUE;
        ULONGLONG value=0;
        bool ok=false;
        explicit Revision(const Text& root){
            file=CreateFileW((root+L"personal.rev").c_str(),GENERIC_READ,FILE_SHARE_READ,
                             nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
            if(file==INVALID_HANDLE_VALUE)return;
            DWORD n=0;
            ok=ReadFile(file,&value,sizeof(value),&n,nullptr)&&(n==0||n==sizeof(value));
        }
        ~Revision(){if(file!=INVALID_HANDLE_VALUE)CloseHandle(file);}
    };
    ULONGLONG revision=0;
    void reset(){fresh=0;context.clear();chain.clear();previous.clear();lastTick=0;}
    static bool valid(const Entry& e){
        return !e.word.empty()&&e.word.size()<=64&&!e.full.empty()&&e.code.size()<=90&&
            e.code.find_first_not_of(L"abcdefghijklmnopqrstuvwxyz; '")==Text::npos&&e.word.find_first_of(L"\t\n\r")==Text::npos;
    }
    void readFile(const Text& file,std::vector<Entry>& dest,size_t maxCount){
        dest.clear();
        FILE* f=_wfopen(file.c_str(),L"rb");if(!f)return;
        char line[2048];int lines=0;
        while(dest.size()<maxCount&&lines++<20000&&fgets(line,sizeof(line),f)){
            wchar_t w[2048]{};toWide(line,w,2048);
            Text s=w;if(s.empty())continue;if(s[0]==0xfeff)s.erase(0,1);
            s=s.substr(0,s.find_first_of(L"\r\n"));Text cols[14];
            for(int j=0;j<14;j++){auto i=s.find(L'\t');cols[j]=s.substr(0,i);if(i==Text::npos)break;s.erase(0,i+1);}
            Entry e;e.word=cols[0];e.code=cols[1];e.index();
            if(!valid(e))continue;
            e.priority=_wtoi(cols[2].c_str());e.hits=clipi(_wtoi(cols[3].c_str()),1000000);
            e.last=_wtoi64(cols[4].c_str());e.after=cols[5].substr(0,12);
            // Older files contain lifetime hits only. They cannot establish
            // that several deliberate choices were made across distinct days.
            e.streak=clipi(_wtoi(cols[6].c_str()),10);e.days=clipi(_wtoi(cols[7].c_str()),365);
            e.since=_wtoi64(cols[8].c_str());e.until=_wtoi64(cols[9].c_str());
            e.votes=clipi(_wtoi(cols[10].c_str()),1000000);e.scheme=clipi(_wtoi(cols[11].c_str()),4);
            if(&dest==&learned&&e.priority==0){
                if(cols[12].empty()){
                    // Older formats can prove a habit only with dates, votes
                    // and an earned bonus. Lifetime frequency alone is not enough.
                    int first=LearningRules::date(e.since),last=LearningRules::date(e.last);
                    if(e.until>0&&first&&last>first&&e.days>=2&&e.votes>=rules.habitThreshold()){
                        e.steady=LearningRules::established;e.until=0;
                    }else if(e.until>0)e.temporary=LearningRules::temporary;
                    dirty=true;
                }else{
                    e.steady=clipi(_wtoi(cols[12].c_str()),LearningRules::maximum);
                    e.temporary=clipi(_wtoi(cols[13].c_str()),LearningRules::temporary);
                }
            }
            dest.push_back(e);
        }
        fclose(f);
    }
    void load(const Text& folder,LearningRules configured={}){
        rules=configured;
        dir=folder;reset();dirty=false;
        manualIndex.invalidate();learnedIndex.invalidate();
        Revision current(dir);
        if(!current.ok){manual.clear();learned.clear();return;}
        revision=current.value;
        readFile(dir+L"personal.tsv",manual,5000);
        readFile(dir+L"learned.tsv",learned,limit);
        // Negative ratings in learned.tsv were automatic Backspace penalties.
        // Only personal.tsv carries deliberate manual demotions.
        for(auto& e:learned)if(e.priority==-1){e.priority=0;e.until=e.since=0;e.days=e.streak=e.votes=0;dirty=true;}
        // Re-time active bonuses from their last use. Never revive expired
        // entries or change hand-pinned words on a settings reload.
        const auto now=time(nullptr);
        for(auto& e:learned)if(!e.steady&&e.temporary){
            if(e.live(now)&&e.until!=e.last+rules.shortLife()){e.until=e.last+rules.shortLife();dirty=true;}
            if(!e.live(now)){e.temporary=0;e.until=0;e.streak=0;dirty=true;}
        }
        if(dirty)save();
        // An explicit deletion drops the matching overlay record, leaving
        // the user's Rime dictionary and unrelated entries untouched.
        for(auto& m:manual)if(m.priority==-2){
            auto tail=std::remove_if(learned.begin(),learned.end(),[&](const Entry& e){
                return e.word==m.word&&e.full==m.full;
            });
            if(tail!=learned.end()){learned.erase(tail,learned.end());dirty=true;}
        }
        if(std::any_of(manual.begin(),manual.end(),[](auto& m){return m.priority==-2;})&&save()){
            manual.erase(std::remove_if(manual.begin(),manual.end(),[](auto& m){return m.priority==-2;}),manual.end());
            Text path=dir+L"personal.tsv",tmp=path+L".new";
            if(auto f=_wfopen(tmp.c_str(),L"wb")){
                bool ok=true;
                for(auto& e:manual)if(fprintf(f,"%s\t%s\t%d\n",utf8(e.word).c_str(),utf8(e.code).c_str(),e.priority)<0)ok=false;
                if(!fclose(f)&&ok)MoveFileExW(tmp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING);
            }
        }
    }
    bool save(){
        if(!dirty||dir.empty())return true;
        Revision current(dir);
        if(!current.ok)return false;
        if(current.value!=revision){
            // The learning timer, settings reload or shutdown ran after Clear.
            // Discard the stale in-memory snapshot instead of writing it back.
            load(dir,rules);return true;
        }
        Text path=dir+L"learned.tsv",tmp=path+L".new";
        FILE* f=_wfopen(tmp.c_str(),L"wb");if(!f)return false;
        bool ok=true;
        for(auto& e:learned){
            if(e.priority==-3&&e.streak<2)continue;
            if(literal(e.word)&&!e.steady&&!e.until&&e.votes<rules.repeat)continue;
            if(fprintf(f,"%s\t%s\t%d\t%d\t%lld\t%s\t%d\t%d\t%lld\t%lld\t%d\t%d\t%d\t%d\n",
                utf8(e.word).c_str(),utf8(e.code).c_str(),e.priority,e.hits,e.last,utf8(e.after).c_str(),
                e.streak,e.days,e.since,e.until,e.votes,e.scheme,e.steady,e.temporary)<0){ok=false;break;}
        }
        if(fclose(f)||!ok||!MoveFileExW(tmp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING))return false;
        dirty=false;return true;
    }
    static bool literal(const Text& word){
        return word.size()>=6&&word.size()<=32&&word.find_first_not_of(L"abcdefghijklmnopqrstuvwxyz")==Text::npos;
    }
    void bump(const Text& word,const Text& code,const Text& prior,bool joined,long long now,bool stockFirst=false,const Text& typed={}){
        if(code.empty()||code.size()>90)return;
        if(!han(word)||word.size()>12){if(joined||word!=code||!literal(word))return;}
        Entry* e=nullptr;
        auto full=compact(code);
        const Text& key=typed.empty()?full:typed;
        bool competing=false;
        for(auto& m:learned){
            if(m.scheme!=spelling)continue;
            if(m.full==full&&m.word==word)e=&m;
            // Use the exact spelling actually typed, never a common prefix,
            // alias or incidental chain formed by committing adjacent words.
            if(joined||m.full!=key||m.word==word)continue;
            if(m.streak){m.streak=0;dirty=true;}
            if(!m.live(now))continue;
            competing=dirty=true;
            if(m.steady>0)--m.steady;else --m.temporary;
            if(!m.steady&&!m.temporary){
                // Keep lifetime hits and the word. Fresh votes are needed
                // to establish a preference after it has been fully eroded.
                m.since=m.until=0;m.days=m.votes=0;
            }
        }
        // Do not log routine single-character defaults.
        if(!e&&word.size()==1&&stockFirst&&!competing)return;
        if(!e){
            Entry v;v.word=word;v.code=code;v.scheme=spelling;v.index();if(!valid(v))return;
            if(learned.size()>=limit){
                learnedIndex.invalidate();
                e=&*std::min_element(learned.begin(),learned.end(),[now](auto& a,auto& b){
                    if(a.strength(now)!=b.strength(now))return a.strength(now)<b.strength(now);
                    return a.last<b.last;
                });*e=v;
            }else{learned.push_back(v);e=&learned.back();}
        }
        if(!e->since){
            e->since=now;e->votes=e->days=e->streak=0;e->until=0;
        }
        if(!e->days)e->days=1;
        else if(LearningRules::date(now)>LearningRules::date(e->last))e->days=clipi(e->days+1,365);
        if(now<e->last||now-e->last>=rules.shortLife())e->streak=0;
        e->streak=clipi(e->streak+1,10);
        e->hits=clipi(e->hits+1,1000000);e->votes=clipi(e->votes+1,1000000);
        if(e->steady||(e->days>=2&&e->votes>=rules.habitThreshold())){
            e->steady=e->steady?clipi(e->steady+1,LearningRules::maximum):LearningRules::established;
            e->temporary=0;e->until=0;
        }else if(e->streak>=rules.repeat||e->live(now)){
            e->temporary=LearningRules::temporary;e->until=now+rules.shortLife();
        }else{e->temporary=0;e->until=0;}
        e->priority=joined&&!e->steady&&!e->temporary?-3:0;
        e->last=now;
        if(!prior.empty()&&han(prior)&&word.size()>1&&han(word))e->after=prior.substr(0,12);
        dirty=true;
    }
    void learnConfirmed(const Text& word,const Text& code,const Text& prior,bool stockFirst,long long stamp,const Text& typed={}){
        bump(word,code,prior,false,stamp,stockFirst,typed);
        if(han(word)&&word.size()<=6&&!code.empty()){
            chain.push_back({word,code});if(chain.size()>4)chain.erase(chain.begin());
            Text combined=word,spell=code;
            for(int i=int(chain.size())-2;i>=0;--i){
                combined=chain[i].word+combined;spell=chain[i].code+L" "+spell;
                if(combined.size()>12)break;
                bump(combined,spell,L"",true,stamp);
            }
        }else chain.clear();
    }
    void record(const Text& word,const Text& code,bool learn,bool stockFirst=false){
        if(!han(word)||word.size()>32){reset();return;}
        auto now=GetTickCount64();
        if(now-lastTick>6000)reset();
        if(now-lastTick>2800)chain.clear();
        context+=word;if(context.size()>64)context.erase(0,context.size()-64);
        if(!code.empty())fresh=clipi(fresh+int(word.size()),64);
        if(learn)learnConfirmed(word,code,previous,stockFirst,time(nullptr));
        lastTick=now;previous=word;
    }
    static bool mixedMatches(const Entry& e,const Text& typed){
        // Require every syllable to consume either its whole reading, its
        // initial, or zh/ch/sh. No prefix guesses or 2-character shortcuts.
        if(e.abbr.size()<3||e.abbr.size()!=e.word.size()||typed.size()<=e.abbr.size()||
           typed.size()>=e.full.size()||typed.size()>90||!han(e.word))return false;
        // Track reachable offsets in a fixed array. Descending offsets allow
        // one layer per syllable without allocating all spelling combinations.
        unsigned char layer[91]{};layer[0]=1;
        size_t pos=0,maximum=0;
        for(size_t i=0;i<e.abbr.size();i++){
            pos=e.code.find_first_not_of(L" '",pos);
            if(pos==Text::npos)return false;
            auto end=e.code.find_first_of(L" '",pos);
            if(end==Text::npos)end=e.code.size();
            size_t len=end-pos;
            bool digraph=len>1&&e.code[pos+1]==L'h'&&wcschr(L"zcs",e.code[pos]);
            bool found=false;
            for(size_t n=(std::min)(maximum+1,typed.size());n>i;){
                --n;
                if(layer[n]!=i+1||typed[n]!=e.code[pos])continue;
                found=true;
                layer[n+1]=static_cast<unsigned char>(i+2);
                if(digraph&&n+2<=typed.size()&&typed[n+1]==L'h')layer[n+2]=layer[n+1];
                if(n+len<=typed.size()&&typed.compare(n,len,e.code,pos,len)==0)layer[n+len]=layer[n+1];
            }
            if(!found)return false;
            maximum+=len;pos=end;
        }
        return layer[typed.size()]==e.abbr.size()+1;
    }
    bool matches(const Entry& e,const Text& typed)const{
        if(typed.empty()||e.full.empty()||typed[0]!=e.full[0])return false;
        if(typed==e.full||(typed.size()>=2&&typed==e.abbr))return true;
        if(typed.size()>=4&&e.word==e.full&&literal(e.word)&&e.full.starts_with(typed))return true;
        return spelling==0&&mixedMatches(e,typed);
    }
    void match(const Text& raw,bool learn,std::vector<Match>& hits,std::vector<Text>& demote){
        hits.clear();demote.clear();
        auto code=compact(raw);if(code.empty())return;
        auto stamp=time(nullptr);
        auto add=[&](const Entry& e,bool user){
            if(!user&&(e.scheme!=spelling||!e.live(stamp)))return;
            if(!matches(e,code)||e.priority==-3)return;
            for(auto& a:hits)if(a.word==e.word)return;
            for(auto& w:demote)if(w==e.word)return;
            if(e.priority<0){if(user)demote.push_back(e.word);return;}
            if(!user&&e.full!=code&&e.word.size()<3)return;
            int score=user?(e.priority>0?20000:10000):100+e.strength(stamp)*180+clipi(e.hits,30);
            if(e.full==code)score+=100;
            if(!user&&e.full==e.word&&literal(e.word))score+=3000;
            if(!previous.empty()&&e.after==previous&&GetTickCount64()-lastTick<6000)score+=40;
            hits.push_back({e.word,e.code,score});
        };
        manualIndex.visit(manual,code.front(),[&](const Entry& e){add(e,true);});
        if(learn)learnedIndex.visit(learned,code.front(),[&](const Entry& e){add(e,false);});
        std::stable_sort(hits.begin(),hits.end(),[](auto& a,auto& b){return a.score>b.score;});
    }
    // Rank model completions locally. No dictionary contents leave the
    // process unless sharing the small set of relevant hints was enabled.
    int preference(const Text& value,bool learn)const{
        int bonus=0;
        for(auto& e:manual){
            if(e.word==value||(!previous.empty()&&e.word==previous+value)){
                if(e.priority<0)return -1000;
                bonus=(std::max)(bonus,e.priority>0?90:28);
            }
        }
        auto stamp=time(nullptr);
        if(learn)for(auto& e:learned){
            if(e.scheme!=spelling||!e.live(stamp)||e.word!=value||e.priority==-3)continue;
            if(e.priority<0&&!bonus)return -1000;
            bonus=(std::max)(bonus,e.strength(stamp)*4+(!previous.empty()&&e.after==previous?30:0));
        }
        return bonus;
    }
    std::vector<Text> suggest(bool learn){
        std::vector<Text> out;
        if(previous.empty())return out;
        auto add=[&](Text w){if(!w.empty()&&out.size()<3&&std::find(out.begin(),out.end(),w)==out.end())out.push_back(w);};
        for(auto& e:manual)if(e.priority>0&&e.word.starts_with(previous))add(e.word.substr(previous.size()));
        if(learn){
            std::vector<Match> items;
            auto stamp=time(nullptr);
            for(auto& e:learned)if(e.scheme==spelling&&e.live(stamp)&&e.priority==0){
                Text s=e.after==previous?e.word:e.word.starts_with(previous)?e.word.substr(previous.size()):L"";
                if(!s.empty())items.push_back({s,L"",e.strength(stamp)*40+clipi(e.hits,30)});
            }
            std::sort(items.begin(),items.end(),[](auto& a,auto& b){return a.score>b.score;});
            for(auto& m:items)add(m.word);
        }
        for(auto& e:manual)if(e.priority>=0&&e.word.starts_with(previous))add(e.word.substr(previous.size()));
        static const wchar_t* pairs[][2]={{L"人工",L"智能"},{L"机器",L"学习"},{L"自然",L"语言处理"},{L"输入",L"法"},{L"操作",L"系统"},{L"谢谢",L"你"},{L"辛苦",L"了"},{L"早上",L"好"},{L"明天",L"见"},{L"流光",L"输入法"}};
        for(auto& p:pairs)if(context.ends_with(p[0]))add(p[1]);
        return out;
    }
};
