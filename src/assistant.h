#pragma once
// Transport only. Credentials, network handling and JSON stay in the opt-in helper.
// The foreground process never waits for an HTTP response.
struct AssistJob {
    Text path,request,reply,word;
    DWORD pid,tid,window,receiver;
    int kind,index;
    ULONGLONG intervalEnd=0; // Only accepted completions consume the shared interval.
    HANDLE thread=nullptr,cancelled=nullptr,ready=nullptr;
    volatile LONG refs=1;
    static DWORD WINAPI run(void* ctx){
        auto job=(AssistJob*)ctx;
        job->perform();job->release();return 0;
    }
    bool launch(bool waiting=false){
        cancelled=CreateEventW(nullptr,TRUE,FALSE,nullptr);
        if(waiting)ready=CreateEventW(nullptr,TRUE,FALSE,nullptr);
        if(!cancelled||(waiting&&!ready))return false;
        InterlockedIncrement(&refs);
        thread=CreateThread(nullptr,0,run,this,0,nullptr);
        if(!thread){release();return false;}
        return true;
    }
    void release(){
        if(InterlockedDecrement(&refs))return;
        if(thread)CloseHandle(thread);
        if(ready)CloseHandle(ready);
        if(cancelled)CloseHandle(cancelled);
        delete this;
    }
    void cancel(){if(cancelled)SetEvent(cancelled);release();}
    struct Handles{
        HANDLE inRead{},inWrite{},outRead{},outWrite{},proc{};
        static void close(HANDLE& h){if(h)CloseHandle(h);h=nullptr;}
        ~Handles(){close(inRead);close(inWrite);close(outRead);close(outWrite);close(proc);}
    };
    void perform(){
        Handles p;SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE};
        if(!CreatePipe(&p.inRead,&p.inWrite,&sa,8192)||!CreatePipe(&p.outRead,&p.outWrite,&sa,8192)||
           !SetHandleInformation(p.inWrite,HANDLE_FLAG_INHERIT,0)||!SetHandleInformation(p.outRead,HANDLE_FLAG_INHERIT,0))return;
        STARTUPINFOEXW si{};si.StartupInfo.cb=sizeof(si);
        si.StartupInfo.dwFlags=STARTF_USESTDHANDLES|STARTF_USESHOWWINDOW;
        si.StartupInfo.wShowWindow=SW_HIDE;
        si.StartupInfo.hStdInput=p.inRead;si.StartupInfo.hStdOutput=si.StartupInfo.hStdError=p.outWrite;
        SIZE_T size=0;InitializeProcThreadAttributeList(nullptr,1,0,&size);
        if(!size)return;
        std::vector<BYTE> data(size);
        si.lpAttributeList=(LPPROC_THREAD_ATTRIBUTE_LIST)data.data();
        if(!InitializeProcThreadAttributeList(si.lpAttributeList,1,0,&size))return;
        HANDLE pass[]={p.inRead,p.outWrite};
        PROCESS_INFORMATION pi{};
        Text cmd=L"\""+path+L"\" --worker";
        bool ok=UpdateProcThreadAttribute(si.lpAttributeList,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,pass,sizeof(pass),nullptr,nullptr)
             &&WaitForSingleObject(cancelled,0)==WAIT_TIMEOUT&&CreateProcessW(path.c_str(),cmd.data(),nullptr,nullptr,TRUE,EXTENDED_STARTUPINFO_PRESENT|CREATE_NO_WINDOW,
                nullptr,nullptr,&si.StartupInfo,&pi);
        DeleteProcThreadAttributeList(si.lpAttributeList);
        if(!ok)return;
        p.proc=pi.hProcess;CloseHandle(pi.hThread);
        p.close(p.inRead);p.close(p.outWrite);
        // A prepared worker has no request. Only the UI thread can publish
        // one, after rechecking the final spelling, foreground and budget.
        HANDLE events[]={cancelled,ready};
        if(ready&&WaitForMultipleObjects(2,events,FALSE,INFINITE)!=WAIT_OBJECT_0+1)return;
        auto s=utf8(request);DWORD n=0;
        if(WaitForSingleObject(cancelled,0)!=WAIT_TIMEOUT||s.size()>4096||
           !WriteFile(p.inWrite,s.data(),DWORD(s.size()),&n,nullptr)||s.size()!=n)return;
        events[1]=p.proc;
        if(WaitForMultipleObjects(2,events,FALSE,11200)!=WAIT_OBJECT_0+1)return;
        char bytes[4096]{};
        if(ReadFile(p.outRead,bytes,sizeof(bytes)-1,&n,nullptr)&&n){
            wchar_t out[2048]{};toWide(bytes,out,2048);reply=out;
            if(!reply.empty()&&reply[0]==0xfeff)reply.erase(0,1);
            while(!reply.empty()&&(reply.back()==L'\r'||reply.back()==L'\n'))reply.pop_back();
        }
    }
};
struct Services : Engine{
    Text helper;
    AssistJob *job=nullptr,*standby=nullptr;
    ULONGLONG prepareDue=0,nextPreparation=0;
    std::map<Text,Text> cache;
    std::map<Text,bool> language;
    wchar_t explanation[MaxChoices][96]{};
    KeyPacket lastKey{};
    bool scheduling=false;
    // Deadlines use monotonic time. A queued WM_TIMER from an older commit
    // may still arrive after KillTimer, so always recheck the live deadline.
    ULONGLONG localDue=0,cloudDue=0,wordDue=0,networkAllowed=0;
    ULONGLONG lastWordCache=0;
    struct PendingWord{
        Text spelling;
        DWORD pid,tid,window,receiver;
    } pendingWord{};
    ULONGLONG lastInterrupted=0,burstUntil=0;
    void forgetCompositions(){
        // The spelling is uncommitted text. Do not reuse it across editor
        // boundaries, even when two controls live inside the same process.
        for(auto it=cache.begin();it!=cache.end();){
            if(it->first.starts_with(L"5\n"))it=cache.erase(it);else ++it;
        }
        lastWordCache=0;
    }
    virtual bool stillFocused()=0;
    virtual void reshow()=0;
    void cancelAi()override{
        if(!job)return;
        job->cancel();job=nullptr;
    }
    void discardStandby(){
        if(!standby)return;
        if(hwnd)KillTimer(hwnd,21);
        standby->cancel();standby=nullptr;
    }
    void prepareWorker(ULONGLONG now){
        prepareDue=0;
        if(standby||job||now<nextPreparation||now+20>=wordDue)return;
        // At most one empty helper per second. Across edits it can only wait
        // for input. It owns no spelling, context, profile or API request.
        nextPreparation=now+1000;
        standby=new AssistJob{};
        standby->path=helper;
        if(!standby->launch(true)||!SetTimer(hwnd,21,750,nullptr))discardStandby();
    }
    void saveSoon()override{if(hwnd)SetTimer(hwnd,22,LearningDelay,nullptr);}
    void arm(ULONGLONG now){
        ULONGLONG due=wordDue?wordDue:(localDue?localDue:cloudDue);
        if(prepareDue&&prepareDue<due)due=prepareDue;
        scheduling=due!=0;
        if(scheduling&&hwnd)SetTimer(hwnd,23,UINT(due>now?due-now:1),nullptr);
    }
    bool canSuggestWord()const{
        if(!options.composeWords||blocked||!cn||app.empty()||!hwnd||!words.count||
           options.schema%5||partial||page||row||drawer||picker.open||prefs||moving||
           shortcutMode||expanded||predicting||emoji||pending>=0||variants.open()||hasSuggestion()||
           index||selectionTouched||mouseIn||hoverId>=0||Personal::literal(words.cn[0])||
           (merged&&sourceIndex[0]==Inline::English))return false;
        int letters=0;
        for(auto p=raw;*p;++p){
            if(*p>=L'a'&&*p<=L'z')++letters;
            else if(*p!=L'\''||p==raw||!p[1]||p[-1]==L'\'')return false;
        }
        return letters>=4&&wcslen(raw)<=48;
    }
    void wordTyped()override{
        if(!canSuggestWord())return;
        if(lastWordCache&&tryRequest(5,raw,true))return;
        auto now=predictionClock();
        // Keep one trailing input, including while a completed request is cooling down.
        pendingWord={raw,ownerPid,ownerTid,window,callback};
        ULONGLONG pause=options.pauseMs;
        if(now<burstUntil&&pause<350)pause=350;
        wordDue=(std::max)(now+pause,networkAllowed);
        // Never warm up for a short tap. Overlap at most the final 85 ms
        // with startup and never advance the network deadline.
        prepareDue=0;
        if(!standby&&wordDue>=now+110){
            auto wake=(std::max)(now+90,wordDue-85);
            if(wake>=nextPreparation)prepareDue=wake;
        }
        arm(now);
    }
    void committed()override{
        if(!hwnd||predicting||blocked||(!options.predict&&!options.local))return;
        auto now=predictionClock();
        localDue=options.local?now+80:0;
        cloudDue=options.predict&&personal.fresh>=options.minChars?now+options.pauseMs:0;
        arm(now);
    }
    void interruptPrediction()override{
        if(scheduling&&hwnd)KillTimer(hwnd,23);
        scheduling=false;localDue=cloudDue=wordDue=prepareDue=0;
        pendingWord.spelling.clear();
        if(job&&(job->kind==3||job->kind==5)){
            // A single mid-word pause must never cost the next spelling its turn.
            // Only pace repeated starts during a burst of stop-and-go typing.
            if(job->kind==5&&job->intervalEnd){
                auto now=predictionClock();
                if(lastInterrupted&&now-lastInterrupted<1000)burstUntil=now+1000;
                lastInterrupted=now;
            }
            cancelAi();
        }
    }
    void stopSchedule(){
        interruptPrediction();
        if(hwnd)KillTimer(hwnd,24);
    }
    void invalidateContext(){
        settleLearning(true);
        cancelAi();discardStandby();stopSchedule();forgetCompositions();personal.reset();
        lastInterrupted=burstUntil=0;
    }
    void aiRequest(int kind,const Text& word)override{tryRequest(kind,word,false);}
    bool tryRequest(int kind,const Text& word,bool cacheOnly){
        if(shortcutMode)return false;
        if(kind==5&&(!canSuggestWord()||job||word!=raw))return false;
        if(kind==2&&(!*raw||drawer||(job&&job->kind==1)))return false;
        if((kind==1||kind==2)&&merged){
            int slot=kind==1?index:hoverId;
            if(slot>=0&&slot<words.count&&(sourceIndex[slot]==Inline::English||sourceIndex[slot]==Inline::Face))return false;
        }
        if(blocked||app.empty()||word.empty()||word.size()>95||word.find_first_of(L"\n\r\t")!=Text::npos)return false;
        cancelAi();
        auto context=GetTickCount64()-personal.lastTick<6000?personal.context:L"";
        if(kind==5){
            if(lastWordCache&&predictionClock()-lastWordCache>=300000)forgetCompositions();
            if(context.size()>40)context.erase(0,context.size()-40);
            // The worker gets only relevant on-screen words with explicit consent.
            if(options.composeHints)for(int n=0;n<words.count&&n<3;n++){
                Text hint=words.cn[n];
                if(hint.size()<=16&&han(hint))context+=L"|"+hint;
            }
        }
        if(kind==3){
            context.clear();
            if(options.shareSuggestions&&options.local){
                for(const auto& hint:personal.suggest(options.learning)){
                    if(hint.size()>12||!han(hint))continue;
                    if(!context.empty())context+=L'|';
                    context+=hint;
                }
            }
        }
        Text request=std::to_wstring(kind)+L"\n"+app+L"\n"+context+L"\n"+word+L"\n";
        auto it=cache.find(request);
        if(cacheOnly&&it==cache.end())return false;
        // Cached results are free. Post-commit predictions expire, but an active
        // spelling must get a turn even if the user never presses another key.
        if((kind==3||kind==5)&&it==cache.end()){
            auto now=predictionClock();
            if(now<networkAllowed){
                if(kind==5){wordDue=networkAllowed;arm(now);}
                return false;
            }
        }
        if(standby&&(kind!=5||it!=cache.end()||WaitForSingleObject(standby->thread,0)!=WAIT_TIMEOUT))
            discardStandby();
        if(standby){
            KillTimer(hwnd,21);
            job=standby;standby=nullptr;
        }else job=new AssistJob{};
        job->kind=kind;job->index=index;job->pid=ownerPid;job->tid=ownerTid;job->window=window;job->receiver=callback;
        job->request=request;job->word=word;
        if(!job->ready)job->path=helper;
        if(it!=cache.end()){
            if(kind==3)personal.fresh=0;
            job->reply=it->second;complete();return true;
        }
        if(!(job->ready?SetEvent(job->ready):job->launch())){cancelAi();return false;}
        if(kind==3||kind==5){
            // There is only one current job. Keep the tentative deadline on it
            // so that cancelling a prefix cannot suppress the final spelling.
            job->intervalEnd=predictionClock()+1000ULL*options.intervalSeconds;
            if(kind==3)personal.fresh=0;
        }
        if(kind==1&&!drawer)notify(L"正在翻译…");
        return true;
    }
    void complete(){
        if(!job||(job->thread&&WaitForSingleObject(job->thread,0)!=WAIT_OBJECT_0))return;
        if(job->pid!=ownerPid||job->tid!=ownerTid||job->window!=window||blocked||prefs||!stillFocused()){cancelAi();return;}
        if(job->kind==5&&(!canSuggestWord()||job->word!=raw||job->receiver!=callback||index!=job->index)){
            cancelAi();return;
        }
        // Apply the original launch deadline once, including empty/error replies.
        // Cached jobs have no deadline and cannot extend or clear the interval.
        if(job->intervalEnd){
            networkAllowed=job->intervalEnd;
            lastInterrupted=burstUntil=0;
        }
        Text s=job->reply;int kind=job->kind,i=job->index;
        // Do not freeze an incomplete translation in the session cache.
        // Reopening the panel is an explicit retry, never a second automatic request.
        auto divider=kind==1?s.find(L'|'):Text::npos;
        bool cacheable=kind!=1||(divider!=Text::npos&&divider>0&&divider+1<s.size()&&s[divider+1]!=L'|');
        if(cacheable&&!s.empty()&&s[0]!=L'!'&&(kind!=5||s.size()>=4)){
            if(cache.size()>=24){cache.clear();lastWordCache=0;}
            if(kind==5&&!lastWordCache)lastWordCache=predictionClock();
            cache[job->request]=s;
        }
        Text word=job->word;cancelAi();
        if(s.empty()||s[0]==L'!'){
            if(kind==1)notify(s.size()>1?s.c_str()+1:L"翻译暂不可用");
            return;
        }
        if(kind==5){
            if(s.size()<4||s[1]!=L'|'||(s[0]!=L'A'&&s[0]!=L'W'&&s[0]!=L'V'))return;
            // V is produced by the helper only for a single spelling with
            // verified search metadata. A model's own assertions never qualify.
            bool sourced=options.composeSearch&&(s[0]==L'W'||s[0]==L'V');
            if(s[0]==L'V'&&(!sourced||s.find(L'|',2)!=Text::npos))return;
            bool promote=s[0]==L'V'&&
                std::none_of(matches.begin(),matches.end(),[&](auto& m){return m.word==words.cn[0];})&&
                personal.preference(words.cn[0],options.learning)<=0;
            // Resolve ties locally. Sharing hints with the model is optional;
            // local frequency and explicit demotions are always honoured.
            int best=-1000,rank=0;
            Text suggestion;
            for(size_t pos=2;pos<s.size()&&rank<3;++rank){
                size_t next=s.find(L'|',pos);
                Text candidate=s.substr(pos,next-pos);
                if(candidate.size()>=2&&candidate.size()<=16&&han(candidate)&&
                   candidate!=words.cn[0]&&(promote||
                   std::none_of(words.cn,words.cn+words.count,[&](auto& w){return candidate==w;}))){
                    int score=personal.preference(candidate,options.learning)-rank*9;
                    if(score>best){suggestion=candidate;best=score;}
                }
                if(next==Text::npos)break;
                pos=next+1;
            }
            if(suggestion.empty())return;
            int slot=promote?0:(std::min)(words.count,pref.columns-1);
            if(!promote&&slot<=index)return;
            // Use the same list as later page navigation. If a late answer
            // would move an earlier numbered candidate, keep the local page.
            int oldSources[MaxChoices]{};
            std::copy_n(sourceIndex,words.count,oldSources);
            Words visible=words;
            bool wasMerged=merged,hadMore=more;
            cloudSlot=slot;cloudWord=suggestion;fromSearch=sourced;
            merged=true;rerank();
            bool stable=slot<words.count&&suggestion==words.cn[slot];
            if(promote&&stable){
                // Moving a verified word may shift numbers by one. Keep the
                // other local choices in the same order, with no duplicate.
                int at=1;
                for(int n=0;n<visible.count&&at<words.count&&stable;n++){
                    if(suggestion==visible.cn[n])continue;
                    stable=!wcscmp(words.cn[at],visible.cn[n])&&sourceIndex[at]==oldSources[n];
                    ++at;
                }
            }
            for(int n=0;n<slot&&stable;n++)
                stable=oldSources[n]==sourceIndex[n]&&!wcscmp(visible.cn[n],words.cn[n]);
            if(!stable){
                clearCloud();words=visible;more=hadMore;merged=wasMerged;
                std::copy_n(oldSources,words.count,sourceIndex);return;
            }
            std::wstring before[MaxChoices];
            for(int n=0;n<visible.count;n++)before[n]=visible.cn[n];
            layoutStrip(true);motion.update(before,visible.count,words,animationMs(),now());
            regionDirty=dirtySource=repaint=true;reshow();return;
        }else if(kind==1){
            if(!*raw||row||index!=i||word!=words.cn[i])return;
            Text fields[11];int count=0;
            for(size_t at=0;at<=s.size()&&count<11;){
                size_t next=s.find(L'|',at);
                fields[count++]=s.substr(at,next==Text::npos?Text::npos:next-at);
                if(next==Text::npos)break;
                at=next+1;
            }
            if(count<2||fields[0].size()>95||fields[1].size()>95)return;
            words.addSense(fields[0].c_str(),fields[3].c_str());
            bool pair=count>=7&&fields[4]==L"JP2";
            for(int j=pair?7:4;j+1<count;j+=2)words.addSense(fields[j].c_str(),fields[j+1].c_str());
            words.fillEnglishRow();
            // A late pair can supply the other spelling of a known word.
            // Reorder only a matching pair, never unrelated translations.
            if(pair&&fields[5].empty())pair=false;
            if(pair&&words.japanese&&fields[1]!=fields[5]&&
               (fields[1]==words.jp[0]||fields[5]==words.jp[0])&&
               fields[5].size()<96){
                words.japanese=words.kana=0;
            }
            addJapanese(fields[1].c_str(),fields[2].c_str(),
                        pair?fields[5].c_str():nullptr,pair?fields[6].c_str():nullptr);
            if(!drawerReady()){notify(L"未获取到有效译文，请重试");return;}
            notice=false;regionDirty=true;
            if(!drawer)invoke(Translate);
            else layoutStrip(true);
            regionDirty=repaint=true;
        }else if(kind==2){
            if(!*raw||i<0||i>=words.count||hoverId!=i||word!=words.cn[i])return;
            lstrcpynW(explanation[i],s.c_str(),96);
            words.def[i]=explanation[i];displayHint(i);
        }else if(kind==3&&!*raw&&cn&&personal.context==word){
            if(predicting&&(pending>=0||moving||hoverId>=0))return;
            // Keep the already displayed choices at their existing indices.
            std::vector<Text> choices;
            if(predicting)for(int j=0;j<words.count;++j)choices.push_back(words.cn[j]);
            size_t existing=choices.size();
            std::vector<Personal::Match> additions;
            int rank=0;
            for(size_t start=0;start<s.size()&&rank<5;++rank){
                auto cut=s.find(L'|',start);
                auto t=s.substr(start,cut-start);
                if(!t.empty()&&t.size()<=20&&!word.ends_with(t)){
                    int score=(options.local?personal.preference(t,options.learning):0)-rank*9;
                    if(score>-1000)additions.push_back({t,L"",score});
                }
                if(cut==Text::npos)break;
                start=cut+1;
            }
            std::stable_sort(additions.begin(),additions.end(),[](auto& a,auto& b){return a.score>b.score;});
            for(auto& next:additions)if(choices.size()<3&&std::find(choices.begin(),choices.end(),next.word)==choices.end())
                choices.push_back(next.word);
            if(choices.size()>existing){displayPredictions(choices);reshow();SetTimer(hwnd,24,4000,nullptr);}
        }
    }
    void suggest(){
        KillTimer(hwnd,23);
        if(!scheduling)return;
        auto now=predictionClock();
        if(wordDue){
            if(pendingWord.pid!=ownerPid||pendingWord.tid!=ownerTid||pendingWord.window!=window||
               pendingWord.receiver!=callback||pendingWord.spelling!=raw||!canSuggestWord()||!stillFocused()){
                interruptPrediction();return;
            }
            if(prepareDue&&now>=prepareDue)prepareWorker(now);
            if(now<wordDue){arm(now);return;}
            wordDue=prepareDue=0;scheduling=false;
            aiRequest(5,raw);
            if(!wordDue)pendingWord.spelling.clear();
            return;
        }
        if(prefs||*raw||blocked||!cn||!stillFocused()||(!options.predict&&!options.local)||
           (predicting&&(pending>=0||moving||hoverId>=0))){
            interruptPrediction();return;
        }
        if(localDue&&now>=localDue){
            localDue=0;
            auto choices=personal.suggest(options.learning);
            if(!choices.empty()){
                if(options.skipWhenLocal)cloudDue=0;
                if(cloudDue&&choices.size()>2)choices.resize(2);
                displayPredictions(choices);reshow();SetTimer(hwnd,24,4000,nullptr);
            }
        }
        if(cloudDue&&now>=cloudDue){
            cloudDue=0;
            if(options.predict&&!personal.context.empty()&&personal.fresh>=options.minChars&&
               GetTickCount64()-personal.lastTick<6000)
                aiRequest(3,personal.context);
        }
        arm(now);
    }
    void remember(){
        if(!app.empty()&&options.perApp){
            if(language.size()>=128)language.clear();
            language[app]=cn;
        }
    }
    DWORD modePid=0;
    void focusApp(DWORD pid){
        if(pid==modePid&&!app.empty())return;
        modePid=pid;
        remember();
        wchar_t buf[1024]{};DWORD n=1024;
        HANDLE h=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
        app.clear();
        if(h){
            if(QueryFullProcessImageNameW(h,0,buf,&n)){
                auto file=wcsrchr(buf,L'\\');app=file?file+1:buf;
                for(auto& c:app)if(c=='\n'||c=='\r'||c=='\t')c='_';
            }
            CloseHandle(h);
        }
        blocked=options.denied(app);
        if(options.perApp){
            auto p=language.find(app);cn=p==language.end()?true:p->second;
        }
    }
    void applyOptions(bool initial){
        if(!initial){clearComposition();invalidateContext();cache.clear();if(!personal.save())return;}
        Text root=Text(rimePath)+L"\\";
        options.read(root);personal.load(root,options.rules);shortcuts.load(root);dictionaries.load(root);
        blocked=options.denied(app);
        if(!initial||options.schema){
            if(!rime.schema(options.schema,options.fuzzyMask)){
                // Keep the selected keyboard on an unavailable custom index.
                options.schema%=5;
                if(!rime.schema(options.schema)){options.schema=0;rime.schema(0);}
            }
        }
    }
    ~Services(){settleLearning(true);discardStandby();cancelAi();personal.save();}
};
