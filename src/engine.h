#pragma once
#include "rime.h"
#include "link.h"
#include "personal.h"
#include "dictionaries.h"
#include "segment.h"
#include "shortcuts.h"
#include "inline.h"
struct Entry{const wchar_t *key,*meaning,*en[3],*jp[3];bool fixedTranslation=false;};
struct GlossOptions{const wchar_t* term;struct Pair{const wchar_t *word,*meaning;} items[3];};
struct Reading{const wchar_t *mixed,*hira,*natural;};
struct Emoji{const wchar_t *glyph,*meaning,*tags;int rank,hits=0;};
#include "../.cache/lexicon.inc"

inline const Entry* lookup(const wchar_t* word){
    for(auto& e:lexicon)if(!wcscmp(e.key,word))return &e;
    return nullptr;
}
inline void toTraditional(wchar_t* out,const wchar_t* in){
    static constexpr const wchar_t* terms[][2]={
        {L"软件",L"軟體"},{L"鼠标",L"滑鼠"},{L"内存",L"記憶體"},{L"人工智能",L"人工智慧"},
        {L"网络",L"網路"},{L"浏览器",L"瀏覽器"},{L"默认",L"預設"},{L"程序",L"程式"}};
    for(auto& t:terms)if(!wcscmp(in,t[0])){lstrcpynW(out,t[1],256);return;}
    if(!LCMapStringEx(L"zh-CN",LCMAP_TRADITIONAL_CHINESE,in,-1,out,256,nullptr,nullptr,0))
        lstrcpynW(out,in,256);
}
struct Engine : Desktop{
    Rime rime;
    Personal personal;
    Dictionaries dictionaries;
    Shortcuts shortcuts;
    Features options;
    Traditional traditional;
    bool blocked=false,partial=false,merged=false;
    Text originalCode,app;
    int sourceIndex[MaxChoices]{};
    std::vector<Personal::Match> matches;
    std::vector<Text> demote;
    virtual void aiRequest(int,const Text&){}
    virtual void cancelAi(){}
    virtual void committed(){}
    virtual void wordTyped(){}
    virtual void interruptPrediction(){}
    virtual void saveSoon(){}
    virtual ULONGLONG predictionClock()const{return GetTickCount64();}

    // A commit must reach the editor right away. Wait before teaching either
    // dictionary so Backspace never needs to undo a persistent frequency change.
    static constexpr UINT LearningDelay=1600;
    ULONGLONG learningDue=0;
    struct DeferredChoice {
        Text word,code,prior,context,typed;
        ULONGLONG lastTick=0;
        long long stamp=0;
        int fresh=0;
        bool stockFirst=false;
    } deferred;
    void settleLearning(bool accept){
        if(!learningDue)return;
        learningDue=0;
        rime.settle(accept);
        if(accept){
            personal.learnConfirmed(deferred.word,deferred.code,deferred.prior,deferred.stockFirst,deferred.stamp,deferred.typed);
            if(!han(deferred.word))personal.reset();
        }else{
            personal.previous=std::move(deferred.prior);
            personal.context=std::move(deferred.context);
            personal.lastTick=deferred.lastTick;
            personal.fresh=deferred.fresh;
        }
        deferred={};
    }
    void stageLearning(const Text& word,const Text& code,bool stockFirst=false){
        // Private applications and disabled learning never invoke this path.
        // Keep the short-lived context available for opt-in next-word hints.
        auto now=GetTickCount64();
        deferred.word=word;deferred.code=code;deferred.typed=compact(raw);deferred.stockFirst=stockFirst;
        deferred.stamp=time(nullptr);
        if(now-personal.lastTick<=6000){
            deferred.prior=personal.previous;deferred.context=personal.context;
            deferred.lastTick=personal.lastTick;deferred.fresh=personal.fresh;
        }
        if(han(word))personal.record(word,code,false);
        learningDue=predictionClock()+LearningDelay;
        saveSoon();
    }
    bool drawerReady()const{return words.english||words.japanese;}
    void displayPredictions(const std::vector<Text>& choices){
        if(choices.empty()||*raw)return;
        clearComposition();predicting=true;
        for(auto& t:choices){
            if(t.empty()||t.size()>64||words.count>=3)continue;
            wcscpy(words.cn[words.count++],t.c_str());
        }
        if(!words.count)predicting=false;
        layoutStrip(true);regionDirty=repaint=true;
    }
    wchar_t stock[Rime::referenceCount][256]{};
    int stockCount=0;
    wchar_t suffixWords[2][256]{};
    int suffixCount=0;
    Text inlineWord;
    bool leadEnglish=false;
    int inlineFace=-1;
    bool wholeBaseline=false;
    wchar_t baselineSplit[128]{};
    Segmenter segments;
    Text cloudWord;
    int cloudSlot=-1;
    bool fromSearch=false;
    void clearCloud(){cloudWord.clear();cloudSlot=-1;fromSearch=false;}
    bool hasSuggestion()const{return cloudSlot>=0&&!cloudWord.empty();}
    int pageStart()const{return page*capacity();}
    int currentChoice(int command)const{
        int col=choiceIndex(command);
        if(col<0||col>=pref.columns)return -1;
        int target=row?col:index-index%pref.columns+col;
        return target<rowLength(row)?target:-1;
    }
    bool needsRanking(bool incompleteHead){
        suffixCount=0;
        inlineWord.clear();inlineFace=-1;leadEnglish=false;
        wholeBaseline=false;segments.choices.clear();
        if(partial){stockCount=0;return false;}
        stockCount=rime.stockPage(raw,stock,wholeBaseline,baselineSplit);
        wholeBaseline=wholeBaseline&&options.schema%5==0;
        if(stockCount&&options.schema==0)segments.analyze(rime,raw,baselineSplit,stock[0]);
        personal.spelling=options.schema%5;
        // Default for an isolated initial, independent of the frequencies of
        // complete syllables (lai, li, le...). Real preferences still win.
        if(!personal.spelling&&raw[0]==L'l'&&!raw[1]){
            for(int i=1;i<stockCount;++i)if(!wcscmp(stock[i],L"了")){
                for(int j=i;j>0;--j)wcscpy(stock[j],stock[j-1]);
                wcscpy(stock[0],L"了");break;
            }
        }
        if(!blocked)personal.match(raw,options.learning,matches,demote);
        else{matches.clear();demote.clear();}
        if(!options.inlineEnglish&&!matches.empty()){
            matches.erase(std::remove_if(matches.begin(),matches.end(),[&](const auto& m){
                return Personal::literal(m.word)&&m.code==m.word&&m.word!=raw;
            }),matches.end());
        }
        if(!blocked&&!dictionaries.index.empty())dictionaries.match(compact(raw),matches,demote,stock,stockCount);
        bool same=words.count==stockCount||!stockCount;
        for(int i=0;same&&i<stockCount;i++)same=!wcscmp(words.cn[i],stock[i]);
        if(options.wordCompletion&&raw[1]&&!blocked)
            suffixCount=rime.suffixWords(raw,suffixWords);
        // Prefix lookups run only on edits, not while paging or repainting.
        // An explicit user match or a full double-pinyin reading stays first.
        if(!blocked&&options.inlineEnglish&&raw[1]){
            inlineWord=Inline::english(raw,leadEnglish);
            if(std::find(demote.begin(),demote.end(),inlineWord)!=demote.end())inlineWord.clear();
            if(!matches.empty()||options.schema%5||wholeBaseline)leadEnglish=false;
        }
        if(!blocked&&options.inlineEmoji&&raw[1]){
            const wchar_t* head=words.count&&!incompleteHead?words.cn[0]:nullptr;
            inlineFace=Inline::emoji(raw,head,options.schema%5==0);
            if(inlineFace>=0&&!leadEnglish&&inlineWord==raw)inlineWord.clear();
        }
        return !inlineWord.empty()||inlineFace>=0||suffixCount||incompleteHead||!same||
               !matches.empty()||!demote.empty()||!segments.choices.empty();
    }
    void setChoice(int source,const wchar_t* word){
        int j=words.count++;
        sourceIndex[j]=source;wcscpy(words.cn[j],word);
        auto found=lookup(word);words.def[j]=found?found->meaning:nullptr;
    }
    // Rime's native pages contain five entries. Keep the fast first-page
    // path; for larger windows and subsequent pages seek by absolute index.
    void nativePage(){
        const int cap=capacity();
        if(!page){
            if(words.count>=cap||!more){
                more=more||words.count>cap;
                words.count=(std::min)(words.count,cap);
                return;
            }
        }else words.count=0;
        more=false;
        RimeCandidateListIterator it{};
        if(!rime.api->candidate_list_from_index(rime.id,&it,pageStart()+words.count))return;
        while(rime.api->candidate_list_next(&it)){
            if(words.count==cap){more=true;break;}
            wchar_t buf[256];toWide(it.candidate.text,buf,256);
            if(*buf)setChoice(it.index,buf);
        }
        rime.api->candidate_list_end(&it);
    }
    void rerank(){
        // Keep the live engine's absolute indices: even a reordered partial
        // candidate must continue the original composition when selected.
        struct Choice{Text word;int source,score;int left=0;};
        constexpr int windowSize=16;
        std::vector<Choice> picks;
        for(auto& m:matches)picks.push_back({m.word,-1,1000+m.score});
        size_t bound=picks.size();
        RimeCandidateListIterator it{};
        if(rime.api->candidate_list_begin(rime.id,&it)){
            const int want=pageStart()+capacity()+1+(hasSuggestion()?1:0);
            int seen=0;
            while((int(picks.size())<want||seen<windowSize)&&rime.api->candidate_list_next(&it)){
                ++seen;wchar_t buf[256]{};toWide(it.candidate.text,buf,256);
                if(!*buf)continue;
                Text word=buf;bool duplicate=false;
                for(size_t i=0;i<matches.size();++i)if(picks[i].word==word){
                    if(!matches[i].library)picks[i].source=it.index;
                    duplicate=true;break;
                }
                if(duplicate)continue;
                int score=0;
                if(seen<=windowSize){
                    for(int j=0;j<stockCount;j++)if(word==stock[j]){score=100-j;break;}
                    if(std::find(demote.begin(),demote.end(),word)!=demote.end())score=-1;
                }
                picks.push_back({word,it.index,score});
                if(seen<=windowSize)bound=picks.size();
            }
            rime.api->candidate_list_end(&it);
        }
        // A stock prefix must not overtake a sentence generated by the live
        // session. Only the fixed ranking window is inspected, even on page 50.
        bool coverage=true;
        if(raw[1]&&bound>1){
            bool changed=false;
            for(size_t j=0;j<bound;j++){
                auto& p=picks[j];
                if(p.source<0||p.source>=windowSize)continue;
                p.left=rime.unconverted(p.source,p.word.c_str());
                changed|=p.source!=0;
                if(p.left<0){coverage=false;break;}
            }
            if(changed&&RIME_API_AVAILABLE(rime.api,highlight_candidate))
                rime.api->highlight_candidate(rime.id,0);
        }
        // Rime may return just one generated sentence. Learning its prefix
        // can replace that sentence entirely, so scoring existing choices
        // alone cannot recover the original. Reinsert it at baseline strength.
        auto includeComplete=[&](const Text& word,int score){
            if(std::find(demote.begin(),demote.end(),word)!=demote.end())score=-1;
            auto found=std::find_if(picks.begin(),picks.end(),[&](const Choice& p){return p.word==word;});
            if(found!=picks.end()&&size_t(found-picks.begin())<bound){
                if(!found->left)found->score=(std::max)(found->score,score);
                return;
            }
            if(found!=picks.end())picks.erase(found);
            picks.insert(picks.begin()+bound,{word,-1,score,0});++bound;
        };
        if(wholeBaseline&&stockCount)includeComplete(stock[0],100);
        for(auto& alt:segments.choices)includeComplete(alt.text,alt.score);
        std::stable_sort(picks.begin(),picks.begin()+bound,[coverage](const Choice& a,const Choice& b){
            if(coverage&&a.left!=b.left)return a.left<b.left;
            return a.score>b.score;
        });
        // Insert into the absolute list, rather than decorating a visible page:
        // the number, click target and corresponding commit must be identical.
        auto insertExtra=[&](const Text& value,int source,size_t slot){
            if(value.empty()||std::any_of(picks.begin(),picks.end(),[&](auto& item){return item.word==value;}))return;
            picks.insert(picks.begin()+(std::min)(slot,picks.size()),{value,source,0});
        };
        if(!blocked&&!partial){
            if(inlineFace>=0&&options.inlineEmoji)
                insertExtra(Picker::value(inlineFace),Inline::Face,2);
            if(options.inlineEnglish&&!inlineWord.empty())
                insertExtra(inlineWord,Inline::English,leadEnglish?0:3);
        }
        // Cloud additions occupy one ordinary numbered slot. Move the
        // displaced local pick forward onto the next page, without duplicates.
        if(hasSuggestion()){
            auto found=std::find_if(picks.begin(),picks.end(),[&](auto& p){return p.word==cloudWord;});
            int source=-1;
            if(found!=picks.end()){source=found->source;picks.erase(found);}
            picks.insert(picks.begin()+(std::min)(cloudSlot,int(picks.size())),{cloudWord,source,0});
        }
        // Keep absolute positions stable when expanding or paging. No more
        // than two extra words across the entire composition. Never give a
        // predicted word the source index of an ordinary Rime candidate.
        if(suffixCount&&!picks.empty()&&options.wordCompletion&&!partial&&!blocked){
            size_t pos=(std::min)(size_t(3),picks.size());
            if(hasSuggestion()&&cloudSlot>=0)pos=(std::min)(picks.size(),(std::max)(pos,size_t(cloudSlot+1)));
            for(int i=0;i<suffixCount;i++){
                Text word=suffixWords[i];
                if(std::find(demote.begin(),demote.end(),word)!=demote.end())continue;
                if(std::any_of(picks.begin(),picks.end(),[&](auto& item){return item.word==word;}))continue;
                picks.insert(picks.begin()+pos++,{word,-2,0});
            }
        }
        words.faceSlot=words.faceId=-1;
        words.count=0;more=int(picks.size())>pageStart()+capacity();
        for(int n=pageStart();n<int(picks.size())&&words.count<capacity();++n)
            setChoice(picks[n].source,picks[n].word.c_str());
        for(int i=0;i<words.count;i++){
            if(sourceIndex[i]==-2)words.def[i]=L"长词补全";
            if(sourceIndex[i]==Inline::English)words.def[i]=L"英文单词补全";
            if(sourceIndex[i]==Inline::Face){
                words.faceSlot=i;words.faceId=inlineFace;
                words.def[i]=Picker::name(inlineFace);
            }
        }
        int cloudIndex=cloudSlot-pageStart();
        if(hasSuggestion()&&cloudIndex>=0&&cloudIndex<words.count&&!words.def[cloudIndex])
            words.def[cloudIndex]=fromSearch?L"云词库 · 已联网检索":L"云词库 · 模型联想";
    }
    wchar_t raw[96]{},rimePath[1024]{};
    DWORD ownerPid=0,ownerTid=0,window=0,callback=0;
    ULONGLONG tap=0;
    bool holdingShift=false;
    int pending=-1,emojiList[sizeof(icons)/sizeof(icons[0])]{};
    ULONGLONG pendingAt=0;
    bool& activePunctuation(){return cn?punctuation:englishPunctuation;}
    bool cn=true,englishPunctuation=false,punctuation=true,emoji=false,numberBefore=false,quote=false;
    int rowLength(int r)const{return words.length(r);}
    bool active()const{return *raw!=0||predicting||picker.open;}
    bool panelVisible()const{return picker.open||((*raw||predicting)&&words.count);}
    void clearComposition(){
        clearCloud();selectionTouched=false;motion.finish();
        if(picker.open)picker.close();
        expanded=false;
        cancelAi();predicting=merged=partial=shortcutMode=false;originalCode.clear();
        shortcuts.matches.clear();
        rime.clear();words={};raw[0]=0;index=row=page=0;pending=-1;
        drawer=false;expand.set(0,true);emoji=more=false;cancelHint();regionDirty=true;
    }
    void end(Reply& answer,const wchar_t* text,bool traditional=false){
        if(traditional){if(!this->traditional.convert(answer.text,text,options.region))toTraditional(answer.text,text);}else lstrcpynW(answer.text,text,256);
        answer.end=1;answer.eaten=1;clearComposition();
    }
    void renderShortcuts(bool refilter){
        cancelHint();words={};row=index=0;pending=-1;
        if(refilter){page=0;shortcuts.filter(raw+1);}
        wcscpy(words.code,raw);
        more=shortcuts.matches.size()>size_t(pageStart()+capacity());
        for(int i=0;i<capacity();i++){
            auto hit=shortcuts.at(pageStart()+i);if(!hit)break;
            auto label=Shortcuts::preview(hit->body);
            wcscpy(words.cn[i],label.c_str());
            words.def[i]=hit->code.c_str();++words.count;
        }
        regionDirty=true;layoutStrip(true);motion.finish();
    }
    // Probes must never mutate the in-progress filter. Only an explicit
    // choice inserts a body, through the existing TSF composition.
    void shortcutKey(Reply& a,int vk,int mods,int command,bool test){
        size_t len=wcslen(raw);
        bool letter=!mods&&vk>='A'&&vk<='Z';
        bool digit=!mods&&vk>='0'&&vk<='9'&&shortcuts.continues(raw+1,wchar_t(vk));
        int choice=currentChoice(command);
        bool pageKey=command==NextPage||command==PreviousPage||command==Down||command==Up||command==ExpandCandidates;
        bool nav=command==Next||command==Previous;
        bool accept=words.count&&(choice>=0||command==Confirm);
        bool literalSlash=vk==VK_OEM_2&&!mods;
        bool handled=letter||digit||literalSlash||accept||command==Back||command==Reset||
                     command==Raw||(words.count&&(pageKey||nav));
        a.eaten=handled;if(test)return;
        if(!handled){
            // Leave unmatched punctuation and app shortcuts to the editor.
            end(a,raw);a.eaten=0;return;
        }
        if(command==Reset&&expanded){toggleExpanded();return;}
        if(command==Reset){end(a,L"");return;}
        if(command==Raw){end(a,raw);return;}
        if(command==Back){
            if(len<=1){end(a,L"");return;}
            raw[len-1]=0;renderShortcuts(true);
        }else if(letter||digit||literalSlash){
            raw[len]=letter?wchar_t(vk-'A'+'a'):literalSlash?L'/':wchar_t(vk);
            raw[len+1]=0;renderShortcuts(true);
            if(!words.count){end(a,raw);return;}
        }else if(accept){
            chooseWord(a,choice>=0?choice:index,false);return;
        }else if(nav){
            cancelHint();choose(0,(index+words.count+(command==Next?1:-1))%words.count);
        }else if(command==ExpandCandidates)toggleExpanded();
        else if(command==Up||command==Down)moveLine(command==Down?1:-1);
        else if(pageKey)change(command==NextPage?1:-1);
        lstrcpynW(a.text,raw,256);
    }
    // Match a written form to a reading. Never guess a kanji pronunciation
    // by applying a kana offset to the original ideographs.
    static bool makeKana(const wchar_t* reading,wchar_t* hira,wchar_t* kata){
        if(!reading||!*reading||wcslen(reading)>=96)return false;
        bool kana=false;
        for(int i=0;reading[i];++i){
            wchar_t h=reading[i];
            if(h>=0x30a1&&h<=0x30f6)h-=0x60;
            if(h>=0x3041&&h<=0x3096){
                hira[i]=h;kata[i]=h+0x60;kana=true;
            }else if(wcschr(L"ー、。！？・　…「」『』（）!?., -",h))hira[i]=kata[i]=h;
            else return false;
        }
        hira[wcslen(reading)]=kata[wcslen(reading)]=0;
        return kana;
    }
    void appendJapanese(const wchar_t* spelling,const wchar_t* reading){
        if(!spelling||!*spelling||wcslen(spelling)>=96)return;
        int col=0;while(col<words.japanese&&wcscmp(words.jp[col],spelling))++col;
        if(col==words.japanese){
            if(col>=2)return;
            wcscpy(words.jp[col],spelling);++words.japanese;
            words.hira[col][0]=words.kata[col][0]=0;
        }
        if(words.hira[col][0])return;
        if(makeKana(reading,words.hira[col],words.kata[col])||
           makeKana(spelling,words.hira[col],words.kata[col]))++words.kana;
        else words.hira[col][0]=words.kata[col][0]=0;
    }
    void addJapanese(const wchar_t* mixed,const wchar_t* reading=nullptr,
                     const wchar_t* original=nullptr,const wchar_t* originalReading=nullptr){
        if(!mixed||!*mixed||words.japanese>=2)return;
        // Resolve whole entries only. A model may also supply two spellings in
        // one reply. Order them here, never by the order responses arrive.
        for(const auto& entry:japaneseReadings){
            if(wcscmp(entry.mixed,mixed)&&wcscmp(entry.natural,mixed))continue;
            if(!original||!*original){
                mixed=entry.mixed;original=entry.natural;
                reading=originalReading=entry.hira;
            }else if(!reading||!*reading)reading=entry.hira;
            break;
        }
        if(options.naturalJapanese)appendJapanese(original,originalReading);
        appendJapanese(mixed,reading);
        if(!options.naturalJapanese)appendJapanese(original,originalReading);
    }
    bool translations(){
        words.english=words.japanese=words.kana=words.senseCount=0;words.translatedIndex=index;
        words.faces=emoji;
        if(emoji){
            const wchar_t *first[]={L"(≧▽≦)",L"(＾▽＾)",L"(>﹏<)"};
            const wchar_t *second[]={L"(╥﹏╥)",L"(•̀ᴗ•́)و",L"(｡♥‿♥｡)"};
            for(int i=0;i<3;i++){wcscpy(words.en[i],first[i]);wcscpy(words.jp[i],second[i]);}
            words.english=words.japanese=3;
        }else if(auto p=lookup(words.cn[index])){
            for(const auto& group:senseTable)if(!wcscmp(p->key,group.term)){
                for(auto& pair:group.items)if(pair.word)words.addSense(pair.word,pair.meaning);
                break;
            }
            for(int i=0;i<3;i++){
                if(p->en[i]){
                    if(words.english<2)lstrcpynW(words.en[words.english++],p->en[i],96);
                    words.addSense(p->en[i],L"");
                }
                if(p->jp[i])addJapanese(p->jp[i]);
            }
            // Nationality singular/plural forms are grammar variants of one word.
            if(!p->fixedTranslation)words.fillEnglishRow();
            return p->fixedTranslation;
        }
        return false;
    }
    void refresh(bool resetPage=true,bool typing=false){
        if(resetPage){clearCloud();selectionTouched=false;}
        std::wstring previous[MaxChoices];
        int count=typing&&animationMs()&&!drawer&&!partial&&!emoji&&!predicting&&!shortcutMode?words.count:0;
        for(int i=0;i<count;i++)previous[i]=words.cn[i];
        cancelHint();pending=-1;words={};row=index=0;drawer=false;expand.set(0,true);regionDirty=true;
        if(resetPage)page=0;
        emoji=!wcsncmp(raw,L"emj",3);more=false;
        lstrcpynW(words.code,raw,128);
        if(emoji){
            int n=0;
            for(int j=0;j<int(sizeof(icons)/sizeof(icons[0]));j++){
                const wchar_t* s=icons[j].tags;
                bool match=raw[3]==0;
                while(s&&*s&&!match){
                    if(!wcsncmp(s,raw+3,wcslen(raw+3)))match=true;
                    s=wcschr(s,L' ');if(s)s++;
                }
                if(!match)continue;
                int pos=n++;
                while(pos>0){
                    auto& left=icons[emojiList[pos-1]];
                    if(left.hits>icons[j].hits||(left.hits==icons[j].hits&&left.rank>=icons[j].rank))break;
                    emojiList[pos]=emojiList[pos-1];pos--;
                }
                emojiList[pos]=j;
            }
            more=n>pageStart()+capacity();
            for(int j=pageStart();j<n&&words.count<capacity();++j){
                auto& value=icons[emojiList[j]];
                words.def[words.count]=value.meaning;wcscpy(words.cn[words.count++],value.glyph);
            }
            merged=false;
        }else{
            bool incompleteHead=false;
            RIME_STRUCT(RimeContext,ctx);
            if(rime.api->get_context(rime.id,&ctx)){
                if(ctx.composition.preedit&&*ctx.composition.preedit)toWide(ctx.composition.preedit,words.code,128);
                more=!ctx.menu.is_last_page;
                if(!partial&&ctx.menu.num_candidates>0&&ctx.commit_text_preview&&ctx.menu.candidates[0].text){
                    auto first=ctx.menu.candidates[0].text;
                    size_t n=strlen(first);
                    incompleteHead=n&&!strncmp(first,ctx.commit_text_preview,n)&&ctx.commit_text_preview[n];
                }
                if(!page)for(int i=0;i<ctx.menu.num_candidates&&words.count<Rime::referenceCount;++i){
                    wchar_t buf[256];toWide(ctx.menu.candidates[i].text,buf,256);
                    if(*buf)setChoice(i,buf);
                }
                rime.api->free_context(&ctx);
            }
            if(!partial){
                Text code=words.code;
                for(auto& ch:code)if(ch==L'ü')ch=L'v';
                originalCode=compact(code)==compact(raw)?code:Text(raw);
            }
            if(resetPage)merged=needsRanking(incompleteHead);
            if(merged)rerank();else nativePage();
        }
        if(merged&&words.count&&sourceIndex[0]==Inline::English)lstrcpynW(words.code,raw,128);
        if(words.count==1&&!wcscmp(words.cn[0],raw)&&(!merged||sourceIndex[0]!=Inline::English))words.count=0;
        layoutStrip(true);
        motion.update(previous,emoji?0:count,words,animationMs(),now());
        if(typing&&options.composeWords)wordTyped();
    }
    void rebuild(){
        partial=false;rime.clear();
        if(wcsncmp(raw,L"emj",3)){
            // Replaying every letter on each deletion can exhaust the bridge's
            // key deadline. Replace long full-pinyin inputs in one engine edit.
            // Keep the key path for schemes and separators with special handling.
            bool restored=false;
            auto letters=wcsspn(raw,L"abcdefghijklmnopqrstuvwxyz");
            if(!options.schema&&letters>=8&&!raw[letters]){
                char code[96];
                if(WideCharToMultiByte(CP_UTF8,0,raw,-1,code,sizeof(code),nullptr,nullptr))
                    restored=rime.api->set_input(rime.id,code)!=0;
                if(!restored)rime.clear();
            }
            if(!restored)for(auto p=raw;*p;++p)rime.type(*p);
        }
        refresh(true,true);
    }
    void chooseWord(Reply& answer,int target,bool trad){
        if(!words.count){end(answer,raw);return;}
        if(target<0||target>=rowLength(row)||(row&&!drawer))return;
        if(shortcutMode){
            if(auto hit=shortcuts.at(pageStart()+target)){personal.reset();end(answer,hit->body.c_str());}
            return;
        }
        wchar_t chosen[256]{};lstrcpynW(chosen,item(row,target),256);
        if(!row&&merged&&!emoji&&!predicting){
            if(sourceIndex[target]==Inline::Face){
                if(!blocked)picker.used(words.faceId,pref.path);
                personal.reset();end(answer,chosen);return;
            }
            if(sourceIndex[target]==Inline::English){
                // Learn the full English word, never the prefix as a Chinese reading.
                if(!blocked&&options.learning&&Personal::literal(chosen))stageLearning(chosen,chosen);
                else personal.reset();
                end(answer,chosen);return;
            }
        }
        // Do not teach shortened spelling as the full reading of a long phrase.
        bool learn=row==0&&!emoji&&!predicting&&!(merged&&sourceIndex[target]==-2);
        // When the user picks an alias, keep the syllable boundaries for
        // later abbreviation matches and consecutive phrase learning.
        Text code=originalCode;bool imported=false;
        if(learn&&merged)for(auto& m:matches)if(m.word==chosen){
            imported=m.library;
            // Preserve the complete reading on exact, initial and mixed
            // matches. A prefix selection renews the original entry.
            code=m.code;
            break;
        }
        if(learn&&(!merged||sourceIndex[target]>=0)){
            wchar_t actual[256]{};
            if(rime.stage(sourceIndex[target],chosen,actual,256)||rime.commit(sourceIndex[target],actual,256))
                lstrcpynW(chosen,actual,256);
            else{
                // A partial selection (e.g. the first syllable in a sentence)
                // must leave the remaining phonetic input available to Rime.
                auto in=rime.api->get_input(rime.id);
                if(in&&*in&&wcscmp(chosen,raw)){partial=true;refresh();return;}
            }
        }else if(row==0&&emoji&&wcscmp(chosen,raw)){
            const int id=emojiList[pageStart()+target];
            auto& value=icons[id];value.hits++;
            if(!verify){
                wchar_t idText[16],count[16];swprintf(idText,16,L"e%d",id);swprintf(count,16,L"%d",value.hits);
                WritePrivateProfileStringW(L"Emoji",idText,count,pref.path);
            }
        }
        if(learn&&!blocked&&options.learning&&!imported){
            stageLearning(chosen,code,stockCount&&!wcscmp(chosen,stock[0]));
        }else{
            rime.settle(false);
            if(learn&&!blocked)personal.record(chosen,code,false);
            else if(predicting&&!blocked)personal.record(chosen,L"",false);
            else personal.reset();
        }
        end(answer,chosen,trad);
        if(learn&&!blocked&&han(chosen))committed();
    }
    void toggleExpanded()override{
        selectionTouched=true;
        if(!pref.expandable||predicting||!words.count||(!expanded&&!more&&!page))return;
        const int absolute=pageStart()+(row?0:index);
        cancelAi();cancelHint();
        expanded=!expanded;page=absolute/capacity();
        if(shortcutMode)renderShortcuts(false);else refresh(false);
        if(words.count)choose(0,(std::min)(absolute%capacity(),words.count-1),true);
    }
    void change(int direction){
        selectionTouched=true;
        if(direction==1?!more:page==0)return;
        page+=direction;
        if(shortcutMode)renderShortcuts(false);else refresh(false);
    }
    void moveLine(int direction){
        if(!expanded){change(direction);return;}
        const int col=index%pref.columns;
        int start=index-col+direction*pref.columns;
        if(start<0||start>=words.count){
            if(direction>0?!more:page==0)return;
            change(direction);
            if(!words.count)return;
            start=direction>0?0:(words.count-1)/pref.columns*pref.columns;
        }
        cancelHint();choose(0,(std::min)(start+col,words.count-1));
    }
    int lookupKey(int key)const{
        if(!key)return -1;
        for(int i:keyActions){
            if(pref.keys[i]==key&&choiceIndex(i)<pref.columns)return i;
        }
        return -1;
    }
    static const wchar_t* symbol(int vk,int mods){
        if(mods==0)switch(vk){
            case VK_OEM_COMMA:return L"，";case VK_OEM_PERIOD:return L"。";
            case VK_OEM_1:return L"；";case VK_OEM_5:return L"、";
            case VK_OEM_4:return L"【";case VK_OEM_6:return L"】";
        }
        if(mods==512)switch(vk){
            case VK_OEM_2:return L"？";case VK_OEM_1:return L"：";
            case '9':return L"（";case '0':return L"）";
            case VK_OEM_COMMA:return L"《";case VK_OEM_PERIOD:return L"》";
        }
        return nullptr;
    }
    void showPicker(bool open){
        cancelHint();pending=-1;repaint=regionDirty=true;
        if(open){
            interruptPrediction();cancelAi();
            if(hwnd)KillTimer(hwnd,24);
            picker.show(pref.path);
        }else{
            picker.close();
            if(predicting&&hwnd)SetTimer(hwnd,24,4000,nullptr);
        }
    }
    void insertPicker(Reply& a,int id){
        auto text=Picker::value(id);
        if(!picker.open||!text||!active())return;
        if(!blocked)picker.used(id,pref.path);
        personal.reset();
        end(a,text);
    }
    bool pickerKey(int vk,int command,int mods,bool test,Reply& a){
        bool esc=command==Reset||(!mods&&vk==VK_ESCAPE);
        bool accept=command==Confirm||command==Raw||(!mods&&(vk==VK_SPACE||vk==VK_RETURN));
        int step=command==Previous?-1:command==Next?1:command==Up?-Picker::cols:command==Down?Picker::cols:0;
        int by=command==PreviousPage||(!mods&&vk==VK_PRIOR)?-1:command==NextPage||(!mods&&vk==VK_NEXT)?1:0;
        bool tab=command==Example||(!mods&&vk==VK_TAB);
        bool group=mods==256&&(vk==VK_LEFT||vk==VK_RIGHT);
        if(!esc&&!accept&&!step&&!by&&!tab&&!group){
            if(!test)showPicker(false);
            return false;
        }
        a.eaten=1;if(test)return true;
        if(esc){if(!picker.dismissCategories())showPicker(false);}
        else if(accept){if(!picker.confirmCategory())insertPicker(a,picker.idAt(picker.selection));}
        else if(group)picker.cycleCategory(vk==VK_LEFT?-1:1);
        else if(tab)picker.switchTo((picker.tab+1)%4);
        else if(step)picker.move(step);
        else if(by)picker.switchTo(picker.tab,picker.page+by);
        repaint=true;return true;
    }

    void insertVariant(Reply& answer,int which){
        if(!drawer||!variants.open()||!variants.enabled(which))return;
        personal.reset();
        end(answer,variants.options[which].text);
    }
    bool variantKey(int vk,int command,int mods,bool test,Reply& a){
        if(!variants.open())return false;
        int choice=!mods&&vk>='1'&&vk<'1'+variants.count?vk-'1':-1;
        bool close=command==Reset||(!mods&&vk==VK_ESCAPE);
        bool confirm=command==Confirm||command==Raw;
        int step=command==Up?-1:command==Down||command==Example?1:0;
        if(!close&&!confirm&&!step&&choice<0){
            if(!test)cancelHint();
            return false;
        }
        a.eaten=1;if(test)return true;
        if(close)cancelHint();
        else if(step){
            int next=variants.current();
            for(int n=0;n<variants.count;n++){
                next=(next+step+variants.count)%variants.count;
                if(variants.enabled(next)){variants.selected=next;break;}
            }
            variants.hot=-1;detailDirty=repaint=true;
        }else insertVariant(a,choice>=0?choice:variants.current());
        return true;
    }
    void handle(const KeyPacket& k,Reply& a,DWORD pid){
        a={};
        if(k.kind==TestPing){a.eaten=1;return;}
        if(k.kind==Cancel||k.kind==MousePick||!k.up)interruptPrediction();
        if(k.kind==Cancel){
            if(pid==ownerPid&&k.tid==ownerTid){settleLearning(true);personal.reset();clearComposition();tap=0;holdingShift=false;window=0;numberBefore=false;}
            return;
        }
        if(k.kind==MousePick){
            if(pid==ownerPid&&k.tid==ownerTid&&k.hwnd==window&&pending>=0&&GetTickCount64()-pendingAt<500){
                settleLearning(true);
                int pick=pending;pending=-1;
                if(pick>=Picker::Cell)insertPicker(a,pick-Picker::Cell);
                else if(pick==99)end(a,L"");
                else if(pick>=TranslationMenu::Commit)insertVariant(a,pick-TranslationMenu::Commit);
                else if(candidateHit(pick)){
                    row=pick/MaxChoices;
                    chooseWord(a,pick%MaxChoices,false);
                }
                if(*raw)lstrcpynW(a.text,words.code,256);
            }
            return;
        }
        const bool test=k.kind==Probe;
        if(pid!=ownerPid||ownerTid!=k.tid||k.hwnd!=window){
            settleLearning(true);personal.reset();clearComposition();tap=0;holdingShift=false;numberBefore=quote=false;
            ownerPid=pid;ownerTid=k.tid;window=k.hwnd;
        }
        callback=k.callback;
        int vk=(int)k.vk,mods=int(k.mod)&1792;
        if(vk==VK_LSHIFT||vk==VK_RSHIFT)vk=VK_SHIFT;
        if(vk==VK_LCONTROL||vk==VK_RCONTROL)vk=VK_CONTROL;
        if(vk==VK_LMENU||vk==VK_RMENU)vk=VK_MENU;
        if(vk==VK_SHIFT&&!test)holdingShift=!k.up;
        if(active()){
            if(vk>=VK_NUMPAD1&&vk<=VK_NUMPAD8)vk='1'+vk-VK_NUMPAD1;
            if((k.mod&4096)&&(mods&512||holdingShift)){
                switch(vk){case VK_END:vk='1';break;case VK_DOWN:vk='2';break;
                    case VK_NEXT:vk='3';break;case VK_LEFT:vk='4';break;case VK_CLEAR:vk='5';break;
                    case VK_RIGHT:vk='6';break;case VK_HOME:vk='7';break;case VK_UP:vk='8';break;}
            }
            if(vk>='1'&&vk<='8'&&holdingShift)mods|=512;
        }
        const int code=vk|mods;
        const bool pure=vk==VK_SHIFT||vk==VK_CONTROL||vk==VK_MENU;
        int alone=vk==VK_CONTROL?256:vk==VK_SHIFT?512:1024;
        bool toggle=pure&&vk==pref.keys[Language];
        if(!test&&!k.up&&!toggle)tap=0;
        if(toggle){
            if(!test){
                ULONGLONG tick=GetTickCount64();
                if(!k.up){if(!tap&&!(mods&~alone))tap=tick;}
                else{
                    if(tap&&tick-tap<300){settleLearning(true);personal.reset();cn=!cn;if(active()){clearComposition();a.end=1;}}
                    tap=0;
                }
            }
            return;
        }
        if(k.up||pure)return;
        int command=lookupKey(code);
        if(!test&&(command==Previous||command==Next||command==PreviousPage||command==NextPage||
                   command==Up||command==Down||command==Example||command==Translate||
                   command==ExpandCandidates||choiceIndex(command)>=0))selectionTouched=true;
        bool undo=!test&&learningDue&&predictionClock()<learningDue&&vk==VK_BACK&&!mods;
        if(!test)settleLearning(!undo);
        if(command==OpenEmoji){
            // Use the existing non-activating picker. It needs no fake preedit.
            a.eaten=1;
            if(!test)showPicker(!picker.open);
            return;
        }
        if(variantKey(vk,command,mods,test,a))return;
        if(picker.open&&pickerKey(vk,command,mods,test,a))return;
        if(predicting){
            if(command==Example||currentChoice(command)>=0||command==Reset){
                a.eaten=1;
                if(!test){
                    if(command==Reset)clearComposition();
                    else chooseWord(a,command==Example?0:currentChoice(command),false);
                }
                return;
            }
            if(!test)clearComposition();
        }
        if(command==Language){
            a.eaten=1;if(!test){personal.reset();cn=!cn;if(active()){clearComposition();a.end=1;}}return;
        }
        if(command==ExpandCandidates&&(!pref.expandable||!words.count))return;
        if(shortcutMode){shortcutKey(a,vk,mods,command,test);return;}
        if(cn&&!blocked&&!*raw&&vk==VK_OEM_2&&!mods&&!(k.mod&2048)&&shortcuts.enabled&&!shortcuts.items.empty()){
            a.eaten=1;
            if(!test){
                clearComposition();personal.reset();numberBefore=false;
                shortcutMode=true;wcscpy(raw,L"/");renderShortcuts(true);
                wcscpy(a.text,raw);
            }
            return;
        }
        bool trad=false;
        if(*raw&&mods==512&&vk>='1'&&vk<='0'+pref.columns){
            const int number=lookupKey(vk);
            if(choiceIndex(number)>=0){command=number;trad=true;}
            else if(command<0){command=choiceAction(vk-'1');trad=true;}
        }
        if(command==Punctuation){
            a.eaten=1;if(!test)activePunctuation()=!activePunctuation();
            return;
        }
        if(!cn){
            if(englishPunctuation){
                bool digit=!mods&&((vk>='0'&&vk<='9')||(vk>=VK_NUMPAD0&&vk<=VK_NUMPAD9));
                bool decimal=numberBefore&&vk==VK_OEM_PERIOD;
                if(!test)numberBefore=digit;
                if(!decimal)if(auto mark=symbol(vk,mods)){a.eaten=1;if(!test)end(a,mark);}
            }
            return;
        }
        const bool letter=!mods&&!(k.mod&2048)&&vk>='A'&&vk<='Z';
        bool composing=*raw!=0;
        bool semicolon=vk==VK_OEM_1&&!mods&&composing&&options.schema%5>=3;
        bool separator=(vk==VK_OEM_7&&!mods&&composing)||semicolon;
        if(!composing&&!letter){
            if(!test&&!undo)personal.reset();
            if(!test&&mods==0&&((vk>='0'&&vk<='9')||(vk>=VK_NUMPAD0&&vk<=VK_NUMPAD9))){numberBefore=true;return;}
            bool decimal=numberBefore&&vk==VK_OEM_PERIOD;
            if(!test)numberBefore=false;
            if(!punctuation||decimal)return;
            auto s=symbol(vk,mods);
            bool quoted=vk==VK_OEM_7&&mods==512;
            if(quoted)s=quote?L"”":L"“";
            if(s){a.eaten=1;if(!test){if(quoted)quote=!quote;end(a,s);}}
            return;
        }
        bool known=letter||separator||command>=0;
        if(!known&&composing&&punctuation){
            if(auto mark=symbol(vk,mods)){
                a.eaten=1;
                if(!test){
                    chooseWord(a,index,false);
                    if(a.end&&wcslen(a.text)<254)wcscat(a.text,mark);
                    else if(active())lstrcpynW(a.text,words.code,256);
                }
                return;
            }
        }
        if(!known&&mods>=256)return;
        if(!known&&!mods){
            if(!test){clearComposition();a.end=1;}
            return;
        }
        a.eaten=1;
        if(test)return;
        numberBefore=false;cancelHint();cancelAi();
        if(notice){notice=false;regionDirty=true;}
        if(letter||separator){
            int len=int(wcslen(raw));
            if(len<89){
                wchar_t c=letter?wchar_t(vk-'A'+'a'):semicolon?L';':L'\'';
                raw[len]=c;raw[len+1]=0;
                if(!wcsncmp(raw,L"emj",3))rime.clear();else rime.type(c);
                refresh(true,true);
            }
        }else if(command==ExpandCandidates||(command==Reset&&expanded))toggleExpanded();
        else if(command==Reset)end(a,L"");
        else if(command==Raw){
            // Explicit raw commits in Chinese mode only: English passthrough,
            // shortcuts, emoji and interrupted compositions are never learned.
            if(options.learning&&!blocked&&!partial&&!emoji&&!drawer&&Personal::literal(raw))
                stageLearning(raw,raw);
            end(a,raw);
        }
        else if(command==Back){
            int len=int(wcslen(raw));if(len<=1)end(a,L"");else{raw[len-1]=0;rebuild();}
        }else if(choiceIndex(command)>=0)chooseWord(a,currentChoice(command),trad);
        else if(command==Confirm)chooseWord(a,index,trad);
        else if(command==Previous||command==Next){
            int n=rowLength(row);if(n)choose(row,(index+n+(command==Next?1:-1))%n);
        }else if(command==PreviousPage||command==NextPage)change(command==NextPage?1:-1);
        else if(command==Translate){
            if(drawer){cancelAi();invoke(Translate);}
            else{
                if(merged&&(sourceIndex[index]==Inline::Face||sourceIndex[index]==Inline::English)){
                    notify(sourceIndex[index]==Inline::Face?L"选中中文候选后可展开翻译":L"英文补全可直接按数字上屏");return;
                }
                bool fixed=translations();
                if(drawerReady())invoke(Translate);
                if(!fixed&&options.translate&&!blocked&&!emoji)aiRequest(1,words.cn[index]);
                else if(!drawerReady())notify(L"暂无离线译文");
            }
        }else if(command==Example||command==Up||command==Down){
            if(drawer){
                int next=row;
                int count=words.rows();
                for(int n=0;n<count;n++){next=(next+(command==Up?count-1:1))%count;if(rowLength(next))break;}
                int col=next==0?words.translatedIndex:0;
                choose(next,(std::min)(col,rowLength(next)-1));
            }
            else if(command!=Example)moveLine(command==Down?1:-1);
        }else if(command==FirstChar||command==LastChar){
            if(!row&&index==words.faceSlot){chooseWord(a,index,false);return;}
            auto word=item(row,index);wchar_t result[3]{};int len=int(wcslen(word));
            if(len>0){
                int pos=command==FirstChar?0:len-1;
                if(pos&&IS_LOW_SURROGATE(word[pos]))--pos;
                result[0]=word[pos];if(IS_HIGH_SURROGATE(word[pos]))result[1]=word[pos+1];end(a,result);
            }
        }
        if(active())lstrcpynW(a.text,words.code,256);
    }
};
