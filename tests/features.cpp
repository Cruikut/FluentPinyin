#include "../src/renderer.h"
#include "../src/desktop.h"
#include "../src/engine.h"
#include "../src/assistant.h"
#define CHECK(x) do {if(!(x)){printf("FAIL %d %s\n",__LINE__,#x);exit(9);}}while(0)
struct Fixture final:Services {
    ULONGLONG clockMs=10000;
    ULONGLONG predictionClock()const override{return clockMs;}
    void elapsed(int ms){clockMs+=ms;suggest();}
    void commandFromMouse(int)override{}
    void closeSettings()override{}
    bool stillFocused()override{return true;}
    void reshow()override{}
    Reply key(int vk,int mods=0,PacketKind kind=Process){
        KeyPacket k{};k.kind=kind;k.vk=vk;k.mod=mods;k.tid=GetCurrentThreadId();Reply a{};
        handle(k,a,GetCurrentProcessId());return a;
    }
    void type(const char* s){
        clearComposition();
        while(*s){auto c=*s++;key(c==';'?VK_OEM_1:c);}
    }
    Text pick(const Text& x){
        for(int t=0;t<100;t++){
            for(int i=0;i<words.count;i++)if(x==words.cn[i])return key('1'+i).text;
            if(!more)break;
            key(VK_OEM_PLUS);
        }
        return {};
    }
    void wait(){
        for(int n=0;n<200&&job;n++){Sleep(25);complete();}
        CHECK(!job);
    }
};
static void checkInline(Fixture& t){
    CHECK(t.options.inlineEnglish&&t.options.inlineEmoji);
    t.options.predict=t.options.local=false;t.options.composeWords=true;
    auto slot=[&](const wchar_t* word){
        for(int i=0;i<t.words.count;i++)if(!wcscmp(word,t.words.cn[i]))return i;
        return -1;
    };
    // English, native candidates, and emoji are a single numbered sequence.
    for(int columns=4;columns<=8;++columns){
        t.pref.columns=columns;t.type("ANTIGR");
        CHECK(slot(L"antigravity")==0&&t.sourceIndex[0]==Inline::English&&t.sourceIndex[1]>=0);
        CHECK(Text(t.words.code)==L"antigr"&&!t.wordDue&&!t.job);
        Text next=t.words.cn[1];
        t.toggleExpanded();CHECK(t.expanded&&slot(L"antigravity")==0&&next==t.words.cn[1]);
        t.toggleExpanded();t.change(1);CHECK(slot(L"antigravity")==-1);t.change(-1);
        CHECK(slot(L"antigravity")==0&&Text(t.key('1').text)==L"antigravity");t.key(VK_BACK);
        t.type("PINGGUO");int apple=t.words.faceSlot;
        CHECK(slot(L"苹果")==0&&apple>0&&apple<columns&&slot(L"🍎")==apple);
        CHECK(t.sourceIndex[apple]==Inline::Face&&t.words.faceId>=0&&t.wordDue);
        t.change(1);CHECK(t.words.faceSlot<0&&slot(L"🍎")==-1);
        t.change(-1);CHECK(t.words.faceSlot==apple&&slot(L"🍎")==apple);
        CHECK(Text(t.key('1'+apple).text)==L"🍎"&&!t.learningDue&&!t.scheduling);
    }
    t.pref.columns=5;
    t.type("ANTIGR");CHECK(Text(t.key(VK_SPACE).text)==L"antigravity");t.key(VK_BACK);
    t.type("ANTIGR");CHECK(Text(t.key(VK_RETURN).text)==L"antigr");t.key(VK_BACK);
    t.type("ANTIGR");t.key(VK_BACK);CHECK(Text(t.raw)==L"antig");t.key(VK_BACK);
    CHECK(Text(t.raw)==L"anti"&&slot(L"antigravity")!=0);
    t.type("HELLO");CHECK(slot(L"hello")==0);
    t.type("PYTH");CHECK(slot(L"python")==0);
    t.type("SOFTW");CHECK(slot(L"software")==0);
    t.type("XIAOKU");CHECK(slot(L"😂")>0);
    t.pending=t.words.faceSlot;t.pendingAt=GetTickCount64();
    CHECK(Text(t.key(0,0,MousePick).text)==L"😂"&&!t.learningDue);
    t.type("FEIJI");CHECK(slot(L"✈️")>0);
    t.type("NIHAO");CHECK(slot(L"你好")==0&&slot(L"👋")>0);
    CHECK(Text(t.key(VK_SPACE).text)==L"你好");t.key(VK_BACK);
    t.type("QING");CHECK(slot(L"请")==0&&slot(L"qing")==-1);
    t.type("ZHONG");CHECK(slot(L"zhong")==-1);
    t.type("NIHAOMA");CHECK(t.words.faceSlot<0);
    t.type("SHENGRIKUAILE");CHECK(slot(L"🎂")>0);
    t.options.inlineEmoji=false;t.type("PINGGUO");CHECK(slot(L"苹果")==0&&t.words.faceSlot<0);
    t.type("PYTH");CHECK(slot(L"python")==0);
    t.options.inlineEnglish=false;t.type("ANTIGR");CHECK(slot(L"antigravity")==-1);
    t.options.inlineEmoji=true;t.type("PINGGUO");CHECK(slot(L"🍎")>0);
    t.options.inlineEnglish=true;t.blocked=true;t.type("PINGGUO");CHECK(t.words.faceSlot<0);
    t.type("ANTIGR");CHECK(slot(L"antigravity")==-1);t.blocked=false;
    t.personal.manual.push_back({L"用户选择",L"an ti g r",L"antigr",L"atgr",L"",1});
    t.type("ANTIGR");CHECK(slot(L"用户选择")==0&&slot(L"antigravity")>0);
    t.personal.manual.clear();t.key(VK_ESCAPE);
    t.cn=false;CHECK(!t.key('A').eaten&&!t.active());t.cn=true;
    t.key('E',768);CHECK(t.picker.open&&t.picker.category==0);
    t.key(VK_RIGHT,256);CHECK(t.picker.category==1);
    t.picker.categoryAction(Picker::Category);t.key(VK_RIGHT);t.key(VK_RETURN);
    CHECK(!t.picker.categoryMenu&&t.picker.category==2&&t.picker.open);
    t.picker.categoryAction(Picker::Category);t.key(VK_ESCAPE);
    CHECK(t.picker.open&&!t.picker.categoryMenu);t.key(VK_ESCAPE);
    CHECK(!t.picker.open);
    puts("INLINE_OK mixed ranking, raw input, emoji, paging, uppercase passthrough, toggles, exclusions, hotkeys");
}
static void checkWordCompletion(Fixture& t,const Text& root){
    t.pref.columns=5;
    CHECK(!t.options.wordCompletion);
    auto set=[&](bool on){
        CHECK(WritePrivateProfileStringW(L"Options",L"WordCompletion",on?L"1":L"0",(root+L"features.ini").c_str()));
        t.clearComposition();t.options.read(root);CHECK(t.options.wordCompletion==on);
    };
    auto scan=[&](const char* input,const wchar_t* expected,int allowed){
        t.type(input);CHECK(t.words.count>0);
        if(expected)CHECK(!wcscmp(t.words.cn[0],expected));
        int extra=0;std::vector<Text> normal;
        for(int pg=0;pg<8;pg++){
            for(int i=0;i<t.words.count;i++){
                Text word=t.words.cn[i];
                if(t.sourceIndex[i]==-2){
                    CHECK(t.pageStart()+i>=3);++extra;
                }else{
                    if(expected&&Text(expected)==L"教师资格")CHECK(!word.starts_with(L"教师资格证")&&!word.starts_with(L"教师资格认定"));
                    if(expected&&Text(expected)==L"中华人民")CHECK(!word.starts_with(L"中华人民共和国"));
                    normal.push_back(word);
                }
            }
            if(!t.more)break;
            t.change(1);
        }
        CHECK(extra==allowed);
        return normal;
    };
    auto strict=scan("JIAOSHIZIGE",L"教师资格",0);
    CHECK(!t.rime.suffix);
    scan("JIAOSHIZIG",L"教师资格",0);
    scan("JSZG",L"教师资格",0);
    scan("ZHONGHUARENMIN",L"中华人民",0);
    scan("JIAOSHIZIGEZHENGKAOSHI",L"教师资格证考试",0);
    set(true);
    auto enabled=scan("JIAOSHIZIGE",L"教师资格",2);
    CHECK(enabled.size()>=8&&std::equal(enabled.begin(),enabled.begin()+8,strict.begin()));
    scan("ZHONGHUARENMIN",L"中华人民",2);
    t.type("JIAOSHIZIGE");
    CHECK(t.words.count==5&&t.sourceIndex[3]==-2&&t.sourceIndex[4]==-2);
    CHECK(Text(t.key('4').text)==L"教师资格证考试");
    CHECK(!t.learningDue);
    set(false);
    scan("JIAOSHIZIGE",L"教师资格",0);
    t.type("JIAOSHIZIGE");CHECK(Text(t.key(VK_SPACE).text)==L"教师资格");
    t.settleLearning(false);
    for(int n=0;n<10;n++)CHECK(t.rime.schema(n));
    puts("COMPLETION_OK default-off, explicit spelling, abbreviation, prefixes, cap=2, paging, selection, no prefix learning");
}
static void checkDecay(){
    Personal p;
    std::tm noon{};noon.tm_year=124;noon.tm_mon=0;noon.tm_mday=12;noon.tm_hour=12;noon.tm_isdst=-1;
    const auto zero=static_cast<long long>(std::mktime(&noon));
    auto select=[&](long long when){p.bump(L"视界",L"shi jie",L"",false,when);};
    select(zero);select(zero+2);
    CHECK(!p.learned[0].live(zero+2));
    p.bump(L"世界",L"shi jie",L"",false,zero+3);
    select(zero+4);select(zero+5);CHECK(!p.learned[0].live(zero+5));
    select(zero+6);CHECK(p.learned[0].live(zero+6+1799)&&!p.learned[0].live(zero+6+1800));
    for(int n=1;n<=60;++n)select(zero+6+n);
    CHECK(!p.learned[0].live(p.learned[0].last+1800)); // one busy day never establishes a habit
    select(zero+Personal::day);
    auto strength=p.learned[0].strength(zero+Personal::day);
    CHECK(p.learned[0].days==2&&strength==LearningRules::established);
    auto future=zero+500*Personal::day;
    CHECK(p.learned[0].strength(future)==strength);
    p.bump(L"石",L"shi",L"",false,future);
    p.bump(L"世界",L"shi jie",L"",true,future);
    p.spelling=1;p.bump(L"世界",L"shi jie",L"",false,future);p.spelling=0;
    p.bump(L"世界",L"shi jie",L"",false,future,false,L"sj");
    CHECK(p.learned[0].strength(future)==strength); // another key, scheme, chain or actual abbreviation
    for(int n=1;n<=strength;n++){
        p.bump(L"世界",L"shi jie",L"",false,future+n);
        CHECK(p.learned[0].strength(future+n)==strength-n);
    }
    CHECK(p.learned[0].word==L"视界"&&p.learned[0].hits>0&&!p.learned[0].live(future+20));
    puts("DECAY_OK two local dates, no time expiry, gradual decay only on real same-key selections");

    Personal tuned;tuned.rules={5,12};
    auto choose=[&](long long when){tuned.bump(L"视界",L"shi jie",L"",false,when);};
    for(int i=0;i<4;i++)choose(zero+i);
    CHECK(!tuned.learned[0].live(zero+4));choose(zero+4);
    CHECK(tuned.learned[0].live(zero+723)&&!tuned.learned[0].live(zero+724));
    tuned.bump(L"世界",L"shi jie",L"",false,zero+5);
    CHECK(tuned.learned[0].temporary==LearningRules::temporary-1);
    choose(zero+Personal::day+4);CHECK(tuned.learned[0].steady>0);
    Personal fast;fast.rules={1,1};
    fast.bump(L"她",L"ta",L"",false,zero);
    CHECK(fast.learned[0].live(zero+59)&&!fast.learned[0].live(zero+60));
    // No requirement for 24/48 elapsed hours: local midnight is the boundary.
    Personal boundary;
    auto midnight=zero+12*3600;
    for(int offset:{-2,-1,1})boundary.bump(L"去",L"q",L"",false,midnight+offset);
    CHECK(boundary.learned[0].days==2&&boundary.learned[0].steady>0);
    puts("PERSONAL_TUNING_OK thresholds 1/3/5, minutes 1/12/30 and crossing local midnight");
}
static void checkLearningMigration(Fixture& t){
    Text path=t.personal.dir+L"migration";
    CHECK(CreateDirectoryW(path.c_str(),nullptr)||GetLastError()==ERROR_ALREADY_EXISTS);
    path+=L"\\";
    auto config=_wfopen((path+L"features.ini").c_str(),L"wb");
    CHECK(config&&fprintf(config,"[Options]\r\nLearnRepeat=3\r\nLearnMinutes=12\r\nRegularDays=25\r\nHabitKeep=30\r\n")>0&&!fclose(config));
    auto now=time(nullptr);
    auto old=now-90*Personal::day;
    auto file=_wfopen((path+L"learned.tsv").c_str(),L"wb");CHECK(file);
    fprintf(file,"去\tq\t0\t8\t%lld\t\t3\t2\t%lld\t%lld\t8\t0\n",old,old-Personal::day,old+30*Personal::day);
    fprintf(file,"请\tqing\t0\t4\t%lld\t\t3\t1\t%lld\t%lld\t4\t0\n",now,now-10,now+1800);
    fprintf(file,"起\tq\t-1\t6\t%lld\t\t2\t2\t%lld\t%lld\t6\t0\n",now,now-Personal::day,now+1800);
    fprintf(file,"期\tq\t0\t50\t%lld\t\n",old); // old hit count, no earned preference
    CHECK(!fclose(file));
    Features f;f.read(path);CHECK(f.rules.repeat==3&&f.rules.minutes==12);
    Personal one;one.load(path,f.rules);CHECK(one.learned.size()==4);
    CHECK(one.learned[0].steady==LearningRules::established&&one.learned[0].live(now+365*Personal::day));
    CHECK(one.learned[1].temporary==LearningRules::temporary&&one.learned[1].until==now+720);
    CHECK(!one.learned[2].live(now)&&one.learned[2].priority==0&&!one.learned[3].live(now));
    one.bump(L"清",L"qing",L"",false,now);
    CHECK(one.learned[0].steady==LearningRules::established);
    one.bump(L"请",L"q",L"",false,now);CHECK(one.save());
    Personal two;two.load(path,f.rules);
    CHECK(two.learned[0].steady==LearningRules::established-1);
    CHECK(two.learned[1].temporary==LearningRules::temporary-1);
    auto exactScore=[&](){
        std::vector<Personal::Match> hits;std::vector<Text> penalties;
        two.match(L"q",true,hits,penalties);CHECK(!hits.empty()&&hits[0].word==L"去");return hits[0].score;
    };
    int score=exactScore();
    two.bump(L"请",L"q",L"",false,now);CHECK(exactScore()<score);
    CHECK(two.save());Personal three;three.load(path,f.rules);
    CHECK(three.learned[0].steady==LearningRules::established-2);
    puts("LEARNING_MIGRATION_OK legacy 6/12 fields, old settings, Q vs QING, graded scores, restart");
}
static void checkRanks(Fixture& t){
    auto first=[&](const char* spelling,const wchar_t* word){
        t.type(spelling);
        if(Text(t.words.cn[0])!=word)printf("first %s expected=%s got=%s\n",spelling,utf8(word).c_str(),utf8(t.words.cn[0]).c_str());
        CHECK(Text(t.words.cn[0])==word);
    };
    auto select=[&](const char* spelling,const wchar_t* word){t.type(spelling);CHECK(t.pick(word)==word);};
    first("D",L"的");select("DOU",L"都");first("D",L"的");first("DOU",L"都");
    select("D",L"都");first("D",L"的");select("D",L"都");first("D",L"的");
    select("D",L"都");first("D",L"都");first("DE",L"的");
    select("TA",L"她");first("T",L"他");first("TA",L"他");
    select("NI",L"泥");first("NI",L"你");
    select("SHIJIE",L"视界");first("SHIJIE",L"世界");first("SJ",L"时间");
    select("SHIJIE",L"视界");first("SHIJIE",L"世界");
    select("SHIJIE",L"视界");first("SHIJIE",L"视界");first("SJ",L"时间");
    select("SHIJIE",L"世界");first("SHIJIE",L"视界");
    for(auto& e:t.personal.learned)e.until=time(nullptr)-1;
    first("D",L"的");first("SHIJIE",L"世界");first("NI",L"你");
    t.personal.manual.push_back({L"都",L"d",L"d",L"d",L"",1});
    first("D",L"都");t.personal.manual.clear();
    first("D",L"的");t.personal.reset();
    select("NH",L"你好");first("NH",L"女孩");
    puts("RANKS_OK initial, full, homophones, abbreviation, 3 picks, manual pin, expiration");
}
static void checkUndoAndLiteral(Fixture& t){
    auto nativeFirst=[&](){
        RIME_STRUCT(RimeContext,ctx);CHECK(t.rime.api->get_context(t.rime.id,&ctx));
        CHECK(ctx.menu.num_candidates>0);Text result;
        for(int i=0;i<ctx.menu.num_candidates;++i){
            wchar_t word[256];toWide(ctx.menu.candidates[i].text,word,256);result+=word;result+=L"|";
        }
        t.rime.api->free_context(&ctx);return result;
    };
    auto q=[&](){
        t.type("Q");CHECK(Text(t.words.cn[0])==L"请"&&Text(t.words.cn[1])==L"去");
    };
    auto erase=[&](){
        CHECK(!t.key(VK_BACK,0,Probe).eaten&&t.learningDue);
        CHECK(!t.key(VK_BACK).eaten&&!t.learningDue&&t.rime.held<0);
    };
    q();auto original=nativeFirst();CHECK(t.pick(L"去")==L"去"&&t.rime.held>=0);
    t.clockMs+=1599;erase();
    CHECK(t.personal.learned.empty()&&!t.personal.dirty&&t.personal.context.empty());
    q();CHECK(nativeFirst()==original);CHECK(t.pick(L"去")==L"去");
    t.clockMs+=1600;t.key(VK_BACK); // exactly at deadline confirms even if the timer is delayed
    CHECK(t.personal.learned.size()==1);
    // A confirmed pair may add a joined phrase and reallocate the vector.
    // Always inspect the actual record at the time of each assertion.
    auto qRecord=[&]()->const Personal::Entry&{
        auto& list=t.personal.learned;
        auto it=std::find_if(list.begin(),list.end(),[](const auto& item){
            return item.word==L"去"&&item.full==L"q"&&item.scheme==0;
        });
        CHECK(it!=list.end());return *it;
    };
    CHECK(qRecord().word==L"去"&&qRecord().hits==1&&qRecord().streak==1&&qRecord().votes==1&&qRecord().priority==0);
    q();CHECK(t.pick(L"去")==L"去");
    q();CHECK(qRecord().hits==2&&qRecord().streak==2&&!qRecord().until);
    CHECK(t.pick(L"请")==L"请");erase();
    q();CHECK(qRecord().hits==2&&qRecord().streak==2&&t.personal.learned.size()==1);
    CHECK(t.pick(L"去")==L"去");erase();
    q();CHECK(qRecord().hits==2&&qRecord().streak==2&&!qRecord().until);
    CHECK(t.pick(L"去")==L"去");t.type("Q");CHECK(Text(t.words.cn[0])==L"去"&&qRecord().hits==3);
    CHECK(qRecord().streak==3&&qRecord().votes==3&&qRecord().live(time(nullptr)));
    auto until=qRecord().until;
    CHECK(t.pick(L"去")==L"去");erase();
    t.type("Q");CHECK(Text(t.words.cn[0])==L"去"&&qRecord().hits==3&&qRecord().streak==3&&qRecord().until==until);
    t.personal.manual.push_back({L"去",L"q",L"q",L"q",L"",-1});
    t.type("Q");CHECK(Text(t.words.cn[0])!=L"去");t.personal.manual.clear();
    t.clearComposition();t.personal.reset();
    puts("UNDO_OK Q unchanged before 1600ms, prior streak + active rank retained, explicit demotion only");

    auto rawWord=[&](){
        t.type("ANTIGRAVITY");
        CHECK(Text(t.key(VK_RETURN).text)==L"antigravity");
    };
    auto prefix=[&](bool expected){
        t.type("ANTI");CHECK((Text(t.words.cn[0])==L"antigravity")==expected);
    };
    t.blocked=true;rawWord();CHECK(!t.learningDue);t.blocked=false;
    t.options.learning=false;rawWord();CHECK(!t.learningDue);t.options.learning=true;
    t.cn=false;CHECK(!t.key('A').eaten&&!t.key(VK_RETURN).eaten&&!t.learningDue);t.cn=true;
    rawWord();erase();prefix(false);
    rawWord();prefix(false);
    rawWord();prefix(false);
    CHECK(t.personal.save());
    Personal disk;disk.load(t.personal.dir,t.options.rules);
    for(auto& row:disk.learned)CHECK(row.word!=L"antigravity");
    rawWord();prefix(true); // third explicit confirmation
    t.type("ANT");CHECK(Text(t.words.cn[0])!=L"antigravity");
    t.type("ANTIGRA");CHECK(Text(t.words.cn[0])==L"antigravity");
    CHECK(Text(t.key(VK_SPACE).text)==L"antigravity");
    t.settleLearning(true);CHECK(t.personal.save());
    t.personal.load(t.personal.dir,t.options.rules);
    prefix(true);
    auto entry=std::find_if(t.personal.learned.begin(),t.personal.learned.end(),[](auto& row){return row.word==L"antigravity";});
    CHECK(entry!=t.personal.learned.end()&&entry->full==L"antigravity"&&entry->hits==4&&entry->after.empty());
    t.blocked=true;prefix(false);t.blocked=false;
    t.options.learning=false;prefix(false);t.options.learning=true;
    entry->until=time(nullptr)-1;prefix(false);
    t.clearComposition();t.personal.reset();
    puts("LITERAL_OK raw Enter only, threshold, no early disk writes, prefix, renewal, reload, expiry and exclusions");
}
static void checkMixed(Fixture& t){
    struct Sample{const wchar_t *word,*pinyin;const char* typed;};
    const Sample cases[]={
        {L"穿越火线",L"chuan yue huo xian","CHUANYUEHX"},
        {L"王者荣耀",L"wang zhe rong yao","WANGZHERY"},
        {L"黑夜君临",L"hei ye jun lin","HEIYEJL"},
        {L"穿越火线",L"chuan yue huo xian","CHYHX"},
        {L"穿越火线",L"chuan yue huo xian","CYHUOXIAN"}};
    t.settleLearning(true);t.personal.reset();
    for(const auto& item:cases){
        Personal::Entry pin;pin.word=item.word;pin.code=item.pinyin;pin.priority=1;pin.index();
        t.personal.manual.push_back(pin);
        t.type(item.typed);
        CHECK(t.merged&&Text(t.words.cn[0])==item.word&&t.matches.front().word==item.word);
        CHECK(Text(t.key(VK_SPACE).text)==item.word);t.key(VK_BACK);
        t.personal.manual.clear();
    }
    Personal p;
    auto query=[&](const wchar_t* typed){
        std::vector<Personal::Match> hits;std::vector<Text> demote;
        p.match(typed,true,hits,demote);return hits;
    };
    auto stamp=time(nullptr);
    auto bump=[&](){p.bump(L"穿越火线",L"chuan yue huo xian",L"",false,stamp);};
    bump();bump();CHECK(query(L"chuanyuehx").empty());bump();
    CHECK(query(L"chuanyuehx").size()==1&&query(L"chuan'yue'h'x").size()==1);
    CHECK(query(L"chuan").empty()&&query(L"chuanyueh").empty()&&query(L"chuanyuehxi").empty());
    CHECK(query(L"cyhx").size()==1&&query(L"chuanyuehuoxian").size()==1);
    p.spelling=1;CHECK(query(L"chuanyuehx").empty());p.spelling=0;
    p.learned.front().until=stamp-1;CHECK(query(L"chuanyuehx").empty());
    for(int n=0;n<3;n++)p.bump(L"你好",L"ni hao",L"",false,stamp);
    CHECK(query(L"nh").empty()&&query(L"nih").empty()&&query(L"nihao").size()==1);
    for(int n=0;n<300;n++){
        Personal::Entry entry;entry.word=L"未命中";entry.code=L"wei ming zhong";entry.index();
        p.manual.push_back(entry);
    }
    Personal::Entry pin;pin.word=L"王者荣耀";pin.code=L"wang zhe rong yao";pin.priority=1;pin.index();
    p.manual.push_back(pin);
    auto hits=query(L"wangzhery");CHECK(hits.size()==1&&hits.front().word==pin.word);
    puts("MIXED_PERSONAL_OK pins, learned threshold, expiry, mixed initials, exact coverage, no two-character or double-pinyin leakage");
}
// A separate instance of the test executable replaces the network helper.
// Exercise real cancellation, pipe transport, timers and ordinary numbered slots.
static int spellingWorker(){
    char bytes[1024]{};
    DWORD n=0;
    if(!ReadFile(GetStdHandle(STD_INPUT_HANDLE),bytes,sizeof(bytes)-1,&n,nullptr))return 1;
    std::string request(bytes,n);
    auto reply=utf8(request.ends_with("\nxindela\n")?L"V|辛德拉":
                    request.ends_with("\nhyjl\n")?L"W|荒野精灵":L"A|");
    return WriteFile(GetStdHandle(STD_OUTPUT_HANDLE),reply.data(),DWORD(reply.size()),&n,nullptr)?0:1;
}
static void checkSpellingSchedule(Fixture& t){
    wchar_t exe[1024]{};
    CHECK(GetModuleFileNameW(nullptr,exe,1024));
    t.helper=exe;
    t.options.composeWords=t.options.composeSearch=true;
    t.options.predict=t.options.local=t.options.composeHints=t.options.learning=false;
    t.options.pauseMs=150;t.options.intervalSeconds=4;
    auto keys=[&](const char* text){
        for(;*text;++text){
            t.key(*text,0,Probe);t.key(*text);
            if(text[1]){t.elapsed(75);CHECK(!t.job);}
        }
    };
    auto expect=[&](const wchar_t* word){
        CHECK(t.job&&t.job->kind==5&&t.job->word==word&&!t.scheduling);
    };
    // A prefix request is cancelled in flight. Even stale timer ticks must
    // respect the final edit's pause, and no 4-second reservation can survive.
    keys("XIND");t.elapsed(150);expect(L"xind");
    keys("ELA");t.elapsed(89);CHECK(!t.standby&&!t.job);
    t.elapsed(1);auto prepared=t.standby;
    CHECK(prepared&&prepared->request.empty()&&!t.job&&WaitForSingleObject(prepared->ready,0)==WAIT_TIMEOUT);
    t.elapsed(59);CHECK(!t.job&&t.scheduling&&t.cache.empty()&&t.standby==prepared);
    t.elapsed(1);expect(L"xindela");CHECK(t.job->request==L"5\ntest.exe\n\nxindela\n");
    CHECK(t.job==prepared&&!t.standby);
    t.wait();CHECK(t.hasSuggestion()&&t.fromSearch&&t.cloudSlot==0&&Text(t.words.cn[0])==L"辛德拉");
    CHECK(t.cache.size()==1&&t.networkAllowed==t.clockMs+4000);
    CHECK(t.key(VK_SPACE,0,Probe).eaten&&Text(t.key(VK_SPACE).text)==L"辛德拉");
    auto deadline=t.networkAllowed;
    t.personal.reset();keys("XINDELA");
    CHECK(!t.scheduling&&!t.standby&&!t.job&&t.hasSuggestion()&&t.words.cn[0]==Text(L"辛德拉"));
    t.elapsed(150);
    CHECK(!t.job&&t.hasSuggestion()&&t.networkAllowed==deadline);t.key(VK_ESCAPE);
    // A finished request really does consume the interval. Replace a queued
    // spelling, never launch its prefix and deliver exactly once at the deadline.
    keys("HEIY");t.elapsed(150);CHECK(!t.job&&t.wordDue==deadline);
    t.key(VK_ESCAPE);keys("HYJL");t.elapsed(150);CHECK(!t.job&&t.wordDue==deadline);
    t.elapsed(int(deadline-t.clockMs)-1);CHECK(!t.job&&t.scheduling);
    t.elapsed(1);expect(L"hyjl");t.wait();
    CHECK(t.hasSuggestion()&&t.fromSearch&&t.cloudSlot==t.pref.columns-1&&Text(t.words.cn[t.cloudSlot])==L"荒野精灵");
    t.elapsed(4500);CHECK(!t.job&&!t.scheduling);
    CHECK(Text(t.key('1'+t.cloudSlot).text)==L"荒野精灵");
    t.personal.reset();keys("NIHAO");t.elapsed(150);expect(L"nihao");t.wait();
    CHECK(!t.hasSuggestion()&&!t.scheduling);
    keys("MA");t.elapsed(150);CHECK(!t.job&&t.wordDue==t.networkAllowed);
    t.key(VK_RIGHT);t.elapsed(4500);CHECK(!t.job&&!t.scheduling);
    t.key(VK_ESCAPE);keys("NIHAO");++t.callback;t.elapsed(150);
    CHECK(!t.job&&!t.scheduling);t.key(VK_ESCAPE);
    // Rapid repeated cancellations only widen the trailing pause briefly.
    keys("XIND");t.elapsed(150);expect(L"xind");
    t.key('E');t.elapsed(150);expect(L"xinde");
    t.key('L');t.elapsed(200);CHECK(!t.job&&t.scheduling);
    t.key('I');t.elapsed(349);CHECK(!t.job);t.elapsed(1);expect(L"xindeli");
    t.invalidateContext();t.elapsed(6000);CHECK(!t.job&&!t.scheduling&&t.cache.empty());
    t.key(VK_ESCAPE);keys("XINDELA");t.elapsed(150);expect(L"xindela");
    t.key(VK_BACK);t.elapsed(150);expect(L"xindel");t.key(VK_ESCAPE);
    t.elapsed(6000);CHECK(!t.job&&!t.scheduling&&!t.hasSuggestion());
    // Backspacing long inputs must query the shortened spelling and leave
    // the same preedit and choices as entering it directly.
    keys("CHUANYUEHUOXIAN");Text preedit=t.words.code;
    std::vector<Text> before;
    for(int i=0;i<t.words.count;++i)before.emplace_back(t.words.cn[i]);
    t.key('X');t.elapsed(150);expect(L"chuanyuehuoxianx");
    t.key(VK_BACK);t.elapsed(150);expect(L"chuanyuehuoxian");
    CHECK(preedit==t.words.code&&int(before.size())==t.words.count);
    for(int i=0;i<t.words.count;++i)CHECK(before[i]==t.words.cn[i]);
    t.key(VK_ESCAPE);t.elapsed(1500);
    // Cancelling a post-commit suggestion cannot suppress an active spelling.
    t.options.predict=true;t.options.minChars=1;t.personal.record(L"测试文字",L"ce shi wen zi",false);
    t.committed();t.elapsed(150);CHECK(t.job&&t.job->kind==3);
    keys("XINDELA");t.elapsed(150);expect(L"xindela");t.wait();
    CHECK(t.hasSuggestion()&&Text(t.words.cn[0])==L"辛德拉");
    t.clearComposition();
    t.invalidateContext();t.elapsed(6000);keys("XIND");t.elapsed(90);
    auto empty=t.standby;CHECK(empty&&empty->request.empty());
    t.key('E');t.elapsed(100);CHECK(!t.job&&t.standby==empty&&empty->request.empty());
    t.key('L');t.key('A');t.elapsed(150);expect(L"xindela");
    CHECK(t.job==empty&&t.job->request==L"5\ntest.exe\n\nxindela\n");t.wait();
    t.clearComposition();t.invalidateContext();t.elapsed(6000);
    keys("HYJL");t.elapsed(90);CHECK(t.standby&&t.standby->request.empty());
    t.invalidateContext();t.elapsed(6000);CHECK(!t.standby&&!t.job&&t.cache.empty()&&!t.scheduling);
    t.clearComposition();
    puts("CLOUD_SPEED_OK immediate exact hit, empty prelaunch, edit reuse, cancellation, no early send");
    puts("CLOUD_SCHEDULE_OK interrupted prefix, trailing spelling, verified Space, ordinary slot, cache, cooldown, stale timer, focus, burst, backspace, post-commit");
}
static void checkVerifiedCloud(Fixture& t){
    auto start=[&](){
        t.personal.reset();t.type("HYJL");t.interruptPrediction();
        CHECK(t.words.count==t.pref.columns&&!t.selectionTouched);
    };
    auto inject=[&](const Text& reply){
        CHECK(!t.job);
        auto job=t.job=new AssistJob{};
        job->kind=5;job->pid=t.ownerPid;job->tid=t.ownerTid;job->receiver=t.callback;
        job->window=t.window;job->index=t.index;job->word=t.raw;
        job->request=L"5\nmock";job->reply=reply;t.complete();CHECK(!t.job);
    };
    start();Text local=t.words.cn[0],moved=t.words.cn[t.words.count-1];
    inject(L"V|荒野精灵");
    CHECK(t.hasSuggestion()&&t.fromSearch&&t.cloudSlot==0&&Text(t.words.cn[0])==L"荒野精灵");
    CHECK(t.words.cn[1]==local);
    t.key(VK_OEM_PLUS);CHECK(t.words.cn[0]==moved);
    t.key(VK_OEM_MINUS);CHECK(Text(t.key(VK_SPACE).text)==L"荒野精灵");t.key(VK_BACK);
    start();Text second=t.words.cn[1];inject(L"V|"+second);
    CHECK(t.hasSuggestion()&&t.cloudSlot==0&&Text(t.words.cn[0])==second);
    CHECK(std::count_if(t.words.cn,t.words.cn+t.words.count,[&](auto& w){return w==second;})==1);
    start();inject(L"W|荒野精灵");
    CHECK(t.hasSuggestion()&&t.cloudSlot==t.pref.columns-1&&t.words.cn[0]==local);
    t.personal.manual.push_back({L"火焰精灵",L"huo yan jing ling",L"huoyanjingling",L"hyjl",L"",1});
    start();inject(L"V|荒野精灵");
    CHECK(t.cloudSlot==t.pref.columns-1&&Text(t.words.cn[0])==L"火焰精灵");
    t.personal.manual.clear();
    start();t.key(VK_RIGHT);t.key(VK_LEFT);CHECK(t.selectionTouched&&!t.index);
    inject(L"V|荒野精灵");CHECK(!t.hasSuggestion()&&t.words.cn[0]==local);
    start();auto b=t.cell(0,0);t.pointer(b.x+8,b.mid());t.dispatch(WM_MOUSELEAVE,0,0);
    CHECK(t.selectionTouched&&!t.mouseIn&&!t.index);
    inject(L"V|荒野精灵");CHECK(!t.hasSuggestion()&&t.words.cn[0]==local);
    start();t.key(VK_OEM_PLUS);t.key(VK_OEM_MINUS);
    CHECK(t.selectionTouched&&!t.page);inject(L"V|荒野精灵");CHECK(!t.hasSuggestion());
    t.clearComposition();t.personal.reset();
    puts("VERIFIED_CLOUD_OK first, duplicate, paging, pinned, mouse leave and keyboard selection");
}
static void checkSentenceRestoration(Fixture& t){
    // This is the very first input in the isolated "train" profile.
    CHECK(t.personal.learned.empty()&&t.personal.manual.empty());
    auto position=[&](const wchar_t* word){
        int i=0;while(i<t.words.count&&wcscmp(t.words.cn[i],word))++i;
        if(i==t.words.count)printf("Missing %s; first=%s\n",utf8(word).c_str(),utf8(t.words.cn[0]).c_str());
        CHECK(i<t.words.count);return i;
    };
    auto rank=[&](const char* code,const wchar_t* preferred,const wchar_t* other){
        t.type(code);
        CHECK(t.index==0&&position(preferred)==0&&position(other)>0);
    };
    auto submit=[&](int key,const wchar_t* result){
        auto a=t.key(key);CHECK(a.end&&a.eaten&&Text(a.text)==result&&!t.active());
    };
    t.type("NIJIE");submit(VK_SPACE,L"你接");
    // Typing the next code confirms the previous choice, allowing native
    // Rime to prefer 你接 + 和 while the read-only reference has 你 + 结合.
    rank("NIJIEHE",L"你结合",L"你接和");
    CHECK(t.stockCount&&Text(t.stock[0])==L"你结合"&&t.more);
    std::vector<Text> first;
    for(int i=0;i<t.words.count;i++)first.emplace_back(t.words.cn[i]);
    t.key(VK_OEM_PLUS);CHECK(t.page==1);
    for(int i=0;i<t.words.count;i++)
        CHECK(std::find(first.begin(),first.end(),t.words.cn[i])==first.end());
    t.key(VK_OEM_MINUS);CHECK(!t.page&&int(first.size())==t.words.count);
    for(int i=0;i<t.words.count;i++)CHECK(first[i]==t.words.cn[i]);
    submit(VK_SPACE,L"你结合");t.key(VK_BACK);
    auto both=[&](const char* code,const wchar_t* a,const wchar_t* b){
        t.type(code);CHECK(position(a)!=position(b));
        CHECK(t.index==0&&(Text(t.words.cn[0])==a||Text(t.words.cn[0])==b));
    };
    for(auto sample:{std::pair{"NIJIEJUE",L"你解决"},std::pair{"NIJIEHEYIXIA",L"你结合一下"},
                     std::pair{"NIJIEHEYIX",L"你结合一下"},std::pair{"NIJIEHEYX",L"你结合一下"},
                     std::pair{"NIQUERENYIX",L"你确认一下"},std::pair{"TAJIESHOULE",L"他接受了"}}){
        t.type(sample.first);CHECK(position(sample.second)==0);
        submit(VK_SPACE,sample.second);t.key(VK_BACK);
    }
    rank("NIJIEJUE",L"你解决",L"拟解决");
    rank("NIJIEHEYIXIA",L"你结合一下",L"你接合一下");
    rank("TAJIESHOULE",L"他接受了",L"他接收了");
    puts("DIALOGUE_OK full, abbreviated suffix, other readings retained and one-space commit");
    both("NIJIEGUO",L"你结果",L"你接过");
    both("NIJIESHI",L"你解释",L"你接是");
    both("NIJIESHOU",L"你接受",L"你接手");
    CHECK(position(L"你接收")>0);
    for(int n=0;n<3;n++){
        t.type("NIJIESHOU");submit('1'+position(L"你接手"),L"你接手");
    }
    rank("NIJIESHOU",L"你接手",L"你接受");CHECK(position(L"你接收")>0);
    for(int n=0;n<3;n++){
        t.type("NIJIESHOU");submit('1'+position(L"你接收"),L"你接收");
    }
    rank("NIJIESHOU",L"你接收",L"你接手");CHECK(position(L"你接受")>0);
    for(auto sample:{std::pair{"NIQUEREN",L"你确认"},std::pair{"WOLIANXINI",L"我联系你"},
                     std::pair{"NIJIEHETA",L"你结合他"},std::pair{"TASHIYONGRUANJIAN",L"他使用软件"}}){
        t.type(sample.first);CHECK(position(sample.second)==0);
    }
    puts("SEGMENT_ALTERNATIVES_OK three valid forms retained before and after learning");

    rank("NIJIEHE",L"你结合",L"你接和");
    auto part=t.key('1'+position(L"你接"));
    CHECK(part.eaten&&!part.end&&t.partial&&t.words.count&&Text(t.words.cn[0])==L"和");
    submit(VK_SPACE,L"你接和");t.key(VK_BACK);
    rank("NIJIEHE",L"你结合",L"你接和");
    submit('1'+position(L"你接和"),L"你接和");t.key(VK_BACK);
    // Neither the canceled partial nor the canceled whole word earns a vote.
    CHECK(t.personal.rules.repeat==3);
    for(int n=0;n<3;n++){
        rank("NIJIEHE",L"你结合",L"你接和");
        submit('1'+position(L"你接和"),L"你接和");
    }
    rank("NIJIEHE",L"你接和",L"你结合");
    auto learned=std::find_if(t.personal.learned.begin(),t.personal.learned.end(),[](const auto& e){
        return e.word==L"你接和"&&e.full==L"nijiehe";
    });
    CHECK(learned!=t.personal.learned.end()&&learned->votes==3&&learned->streak==3);
    t.clearComposition();t.personal.reset();
    puts("SENTENCE_RESTORE_OK nijiehe and 3 neighbors, both choices, paging, partial, undo and three confirmed votes");
}
static void checkCoverage(Fixture& t){
    t.options.local=t.options.translate=t.options.predict=false;
    t.options.learning=true;t.pref.columns=5;
    checkUndoAndLiteral(t);
    checkMixed(t);
    auto start=[&](const char* code){
        t.personal.reset();t.type(code);
        CHECK(t.words.count&&t.index==0&&!t.partial);
    };
    auto complete=[&](const char* code,const wchar_t* expected){
        start(code);
        if(Text(t.words.cn[0])!=expected)
            printf("First for %s: expected=%s actual=%s\n",code,utf8(expected).c_str(),utf8(t.words.cn[0]).c_str());
        CHECK(Text(t.words.cn[0])==expected);
        auto answer=t.key(VK_SPACE);
        CHECK(answer.end&&answer.eaten&&Text(answer.text)==expected&&!t.partial&&!t.active());
    };
    for(auto entry:{"WANGZHERY","WZRY"})complete(entry,L"王者荣耀");
    for(auto entry:{"CHUANYUEHX","CYHX"})complete(entry,L"穿越火线");
    complete("HEIYEJL",L"黑夜君临");
    complete("L",L"了");complete("LE",L"了");complete("LAI",L"来");
    for(int n=1;n<=3;n++){
        start("L");CHECK(t.pick(L"来")==L"来");
        start("L");CHECK(Text(t.words.cn[0])==(n==3?L"来":L"了"));
    }
    for(auto& e:t.personal.learned)e.until=time(nullptr)-1;
    complete("L",L"了");
    t.personal.manual.push_back({L"里",L"l",L"l",L"l",L"",1});
    complete("L",L"里");t.personal.manual.clear();
    t.personal.manual.push_back({L"了",L"l",L"l",L"l",L"",-1});
    start("L");CHECK(Text(t.words.cn[0])!=L"了");t.personal.manual.clear();
    puts("INITIAL_OK l, le, lai, repeated votes, expiry, manual pin and demotion");

    // In v1.10.1 erasing the result even once caused prefixes to win.
    struct Example{const char* code;const wchar_t* word;};
    const Example cases[]={{"NIHAO",L"你好"},{"HEIYEJUNLIN",L"黑夜君临"},{"NIHAOSHIJIE",L"你好世界"},
        {"MINGTIANJIAN",L"明天见"},{"HUIJIACHIFAN",L"回家吃饭"},{"WOXIANGQUBEIJING",L"我想去北京"},
        {"JINTIANTIANQIHENHAO",L"今天天气很好"},{"HUOQUGENGDUO",L"获取更多"},{"ZHONGGUO",L"中国"}};
    for(auto& example:cases){
        for(int i=0;i<3;i++){
            complete(example.code,example.word);t.key(VK_BACK);
        }
        printf("WHOLE_OK %s %s\n",example.code,utf8(example.word).c_str());
    }
    // The preceding Backspaces deliberately did not teach the engine.
    // Explicitly confirm the whole phrase before testing the mixed spelling.
    complete("HEIYEJUNLIN",L"黑夜君临");t.settleLearning(true);
    // Built-in entries also work on a fresh profile. Force the historic
    // live/stock discrepancy by replacing only the reference head below.
    for(int n=4;n<=8;++n){
        t.pref.columns=n;start("HEIYEJL");
        CHECK(Text(t.words.cn[0])==L"黑夜君临"&&t.stockCount>1);
        wcscpy(t.stock[0],L"黑夜建立");t.merged=true;t.rerank();
        CHECK(Text(t.words.cn[0])==L"黑夜君临");
        CHECK(t.rime.unconverted(t.sourceIndex[0],t.words.cn[0])==0);
        CHECK(t.rime.unconverted(t.sourceIndex[1],t.words.cn[1])>0);
        t.rime.api->highlight_candidate(t.rime.id,0);
        auto a=t.key(VK_SPACE);CHECK(a.end&&Text(a.text)==L"黑夜君临");
    }
    t.pref.columns=5;
    // Force a score conflict even with an explicit negative score on
    // every complete candidate. The short character remains selectable.
    for(auto word:{L"你好",L"拟好"})
        t.personal.manual.push_back({word,L"ni hao",L"nihao",L"nh",L"",-1});
    start("NIHAO");CHECK(t.merged&&Text(t.words.cn[0])==L"你好");
    int prefix=0;while(prefix<t.words.count&&Text(t.words.cn[prefix])!=L"你")++prefix;
    CHECK(prefix>0&&prefix<t.words.count);
    auto a=t.key('1'+prefix);CHECK(!a.end&&t.partial);
    a=t.key(VK_SPACE);CHECK(a.end&&Text(a.text)==L"你好");
    t.personal.manual.clear();
    start("NIHAO");t.key('M');t.key('A');
    CHECK(Text(t.key(VK_SPACE).text)==L"你好吗");
    puts("COVERAGE_OK full, mixed, all column counts, explicit partial, next keystroke");
}
static void checkPaging(Fixture& t){
    t.clearComposition();t.personal.reset();t.options.learning=false;t.options.local=false;
    t.options.schema=0;CHECK(t.rime.schema(0));
    auto comparePage=[&](const std::vector<Text>& order){
        CHECK(t.pageStart()+t.words.count<=int(order.size()));
        for(int i=0;i<t.words.count;i++)CHECK(Text(t.words.cn[i])==order[t.pageStart()+i]);
    };
    // Switching page sizes must not affect order, including when a manual
    // hit changes Rime's first page and is removed from the source stream.
    for(bool pinned:{false,true}){
        if(pinned)t.personal.manual.push_back({L"时",L"shi",L"shi",L"s",L"",1});
        t.pref.columns=5;t.type("SHI");
        if(pinned)CHECK(t.merged&&Text(t.words.cn[0])==L"时");
        std::vector<Text> order;
        while(order.size()<50){
            CHECK(t.words.count==5&&t.more);
            for(int i=0;i<t.words.count;i++)order.emplace_back(t.words.cn[i]);
            t.key(VK_OEM_PLUS);
        }
        for(int cols=4;cols<=MaxColumns;cols++){
            t.pref.columns=cols;t.type("SHI");
            CHECK(!t.expanded&&!t.page&&t.words.count==cols);comparePage(order);
            t.key(VK_OEM_PLUS);CHECK(t.page==1);comparePage(order);
            t.choose(0,cols-1);
            CHECK(t.key(VK_DOWN,256,Probe).eaten&&!t.expanded);
            CHECK(t.key(VK_DOWN,256).eaten&&t.expanded);
            CHECK(t.page==0&&t.index==2*cols-1&&t.words.count==3*cols);comparePage(order);
            CHECK(!t.key(VK_ESCAPE).end&&t.active()&&!t.expanded);
            CHECK(t.page==1&&t.index==cols-1);comparePage(order);
            t.toggleExpanded();t.key(VK_DOWN);CHECK(t.index==3*cols-1);
            t.key(VK_DOWN);CHECK(t.page==1&&t.index==cols-1);comparePage(order);
            t.key(VK_UP);CHECK(t.page==0&&t.index==3*cols-1);comparePage(order);
            t.toggleExpanded();CHECK(t.page==2&&t.index==cols-1);comparePage(order);
            CHECK(t.key(VK_ESCAPE).end&&!t.active());
        }
    }
    t.personal.manual.clear();t.pref.columns=5;t.pref.expandable=false;
    t.type("SHI");t.toggleExpanded();CHECK(!t.expanded&&!t.key(VK_DOWN,256,Probe).eaten);
    for(int digit='6';digit<='8';digit++){
        t.type("SHI");CHECK(!t.key(digit,0,Probe).eaten&&!t.key(digit,512,Probe).eaten);
        CHECK(!t.key(digit).eaten);
    }
    t.pref.expandable=true;t.pref.columns=8;
    for(int i=5;i<8;i++){
        t.type("SHI");Text chosen=t.words.cn[i];
        CHECK(Text(t.key('1'+i).text)==chosen);
        t.type("SHI");chosen=t.words.cn[i];
        CHECK(Text(t.key(VK_NUMPAD1+i).text)==chosen);
        t.type("SHI");wchar_t expected[256]{};
        if(!t.traditional.convert(expected,t.words.cn[i],1))toTraditional(expected,t.words.cn[i]);
        int alias[]={VK_RIGHT,VK_HOME,VK_UP};
        CHECK(Text(t.key(alias[i-5],512|4096).text)==expected);
    }
    t.type("SHI");t.toggleExpanded();t.key(VK_DOWN);t.key(VK_DOWN);
    CHECK(t.index==16);Text chosen=t.words.cn[23];CHECK(Text(t.key('8').text)==chosen);
    t.type("SHI");t.toggleExpanded();chosen=t.words.cn[23];t.pending=23;t.pendingAt=GetTickCount64();
    CHECK(Text(t.key(0,0,MousePick).text)==chosen);
    t.type("SHI");t.toggleExpanded();t.key(VK_OEM_PLUS);
    chosen=t.words.cn[1];CHECK(Text(t.key('2').text)==chosen);
    t.type("NIHAO");t.toggleExpanded();
    int i=0;while(i<t.words.count&&Text(t.words.cn[i])!=L"你")++i;
    CHECK(i<t.words.count);t.choose(0,i);
    CHECK(!t.key(VK_SPACE).end&&t.partial&&t.words.count);
    CHECK(Text(t.key(VK_SPACE).text)==L"你好");
    t.type("EMJ");t.toggleExpanded();CHECK(t.words.count==24&&t.more);
    t.key(VK_OEM_PLUS);CHECK(t.page==1&&t.words.count==4&&!t.more);
    chosen=t.words.cn[3];CHECK(Text(t.key('4').text)==chosen);
    t.pref.columns=5;
    puts("PAGING_OK 4-8 columns, pinning, expand, selection, keypad, partial, emoji and mouse");
}
static void checkReadings(Fixture& t){
    int items=0,alternatives=0,senses=0;
    for(const auto& e:lexicon){
        ++items;t.words={};t.index=0;t.words.count=1;
        wcscpy(t.words.cn[0],e.key);CHECK(t.translations()==e.fixedTranslation);
        if(e.fixedTranslation){
            CHECK(t.words.english==1&&t.words.japanese==1&&t.words.senseCount==3);
            CHECK(Text(t.words.en[0])==t.words.senses[0].text);
        }
        CHECK(t.words.japanese>0&&t.words.japanese==t.words.kana);
        CHECK(wcslen(e.meaning)>15&&t.words.senseCount>=2);
        senses+=t.words.senseCount;
        for(int i=0;i<t.words.kana;i++){
            CHECK(t.words.hira[i][0]&&t.words.kata[i][0]);
            CHECK(wcslen(t.words.hira[i])==wcslen(t.words.kata[i]));
            ++alternatives;
        }
    }
    t.clearComposition();t.personal.reset();
    t.type("ZHONGGUO");CHECK(t.key(VK_OEM_5).eaten&&t.drawer);
    CHECK(Text(t.words.jp[0])==L"中国"&&Text(t.words.hira[0])==L"ちゅうごく"&&Text(t.words.kata[0])==L"チュウゴク");
    t.key(VK_TAB);t.key(VK_TAB);CHECK(t.row==JapaneseRow&&Text(t.key('1').text)==L"中国");
    t.clearComposition();
    for(auto tail:{Tail::Hints,Tail::Library,Tail::Hidden}){
        t.pref.tail=tail;
        CHECK(t.key('E',768,Probe).eaten&&!t.picker.open);
        auto open=t.key('E',768);CHECK(open.eaten&&!open.end&&!*open.text&&t.picker.open&&t.panelVisible());
        CHECK(t.key('E',768).eaten&&!t.active()&&!t.panelVisible());
        t.key('E',768);CHECK(Text(t.key(VK_RETURN).text)==L"😀"&&!t.active());
        t.type("NI");t.key('E',768);CHECK(t.picker.open);
        CHECK(t.key(VK_ESCAPE).eaten&&!t.picker.open&&t.active());
        for(int old:{'V','I','P'})CHECK(!t.key(old,768).eaten&&!t.prefs&&!t.stats);
        t.key('H');t.key('A');t.key('O');CHECK(Text(t.key(VK_SPACE).text)==L"你好");
    }
    t.pref.tail=Tail::Hints;t.pref.keys[OpenEmoji]=256|VK_F8;
    CHECK(!t.key('E',768).eaten&&!t.picker.open);
    CHECK(t.key(VK_F8,256).eaten&&t.picker.open);
    t.key(VK_ESCAPE);CHECK(!t.active());t.pref.resetSection(2);
    puts("EMOJI_HOTKEY_OK hidden, hints, icon, standalone, toggle, commit, Esc, remap, old shortcuts pass through");
    CHECK(!t.options.naturalJapanese);
    for(bool natural:{false,true}){
        t.options.naturalJapanese=natural;
        for(int pick=0;pick<3;pick++){
            t.type("WOZHIDAOLE");t.key(VK_OEM_5);
            const wchar_t* expected[]={natural?L"わかりました。":L"分かりました。",L"わかりました。",L"ワカリマシタ。"};
            CHECK(t.drawer&&t.words.japanese==2&&Text(t.item(JapaneseRow,0))==expected[0]);
            CHECK(Text(t.item(JapaneseRow,1))==(natural?L"分かりました。":L"わかりました。"));
            t.activateHit(JapaneseRow*MaxChoices);
            CHECK(t.variants.count==3&&t.variants.selected==0);
            CHECK(Text(t.key('1'+pick).text)==expected[pick]);
        }
        auto openWork=[&](){
            t.type("GONGZUO");t.key(VK_OEM_5);
            CHECK(t.words.english==2&&t.words.japanese==2&&t.words.kana==2);
            CHECK(Text(t.item(JapaneseRow,0))==(natural?L"しごと":L"仕事"));
            CHECK(Text(t.item(JapaneseRow,1))==(natural?L"仕事":L"しごと"));
            CHECK(t.cell(EnglishRow,1).x==t.cell(JapaneseRow,1).x);
        };
        openWork();t.key(VK_UP);CHECK(Text(t.key('2').text)==(natural?L"仕事":L"しごと"));
        openWork();t.activateHit(JapaneseRow*MaxChoices+1);
        CHECK(t.variants.count==3&&Text(t.key(VK_SPACE).text)==(natural?L"仕事":L"しごと"));
        openWork();t.activateHit(JapaneseRow*MaxChoices+1);
        CHECK(Text(t.key('3').text)==L"シゴト");
        t.type("NIHAO");t.key(VK_OEM_5);
        CHECK(t.words.kana==2&&Text(t.words.kata[0])==L"コンニチハ");
        t.activateHit(JapaneseRow*MaxChoices+1);CHECK(Text(t.key('3').text)==L"ドウモ");
        t.type("RIBENREN");t.key(VK_OEM_5);t.key(VK_UP);
        CHECK(t.row==JapaneseRow&&Text(t.key('1').text)==L"日本人");
    }
    t.options.naturalJapanese=false;
    puts("JP_STYLE_OK two writing modes, all 3 insertions and stable kanji");
    auto work=[&](){
        t.type("GONGZUO");t.key(VK_OEM_5);CHECK(t.words.senseCount==3&&t.words.english==2);
        CHECK(Text(t.item(EnglishRow,0))==L"work"&&Text(t.item(EnglishRow,1))==L"job");
    };
    work();t.key(VK_TAB);CHECK(t.row==EnglishRow&&Text(t.key('2').text)==L"job");
    work();t.activateHit(EnglishRow*MaxChoices+1);
    CHECK(t.variants.selected==1&&Text(t.key(VK_SPACE).text)==L"job");
    work();t.activateHit(EnglishRow*MaxChoices);
    CHECK(Text(t.key('3').text)==L"career");
    puts("EN_TWO_OK work and job directly numbered, second click and third menu option");
    work();
    t.activateHit(EnglishRow*MaxChoices);CHECK(t.variants.open());
    CHECK(t.key(VK_ESCAPE,0,Probe).eaten&&t.variants.open());
    CHECK(!t.key(VK_ESCAPE).end&&!t.variants.open()&&t.drawer);
    t.activateHit(EnglishRow*MaxChoices);CHECK(Text(t.key('2').text)==L"job");
    t.type("MINGTIAN");t.key(VK_OEM_5);t.activateHit(JapaneseRow*MaxChoices+1);
    CHECK(t.variants.open()&&t.variants.col==1);
    t.key(VK_DOWN);CHECK(Text(t.key(VK_RETURN).text)==L"あした");
    printf("SENSES_OK %d English options, 3-row layout, Esc, keyboard, per-word kana\n",senses);
    t.words={};t.addJapanese(L"日本語",L"にほんご");
    CHECK(t.words.kana==1&&Text(t.words.kata[0])==L"ニホンゴ");
    t.addJapanese(L"中国人",L"ちゅうごくじん");
    CHECK(t.words.kana==2&&Text(t.words.kata[1])==L"チュウゴクジン");
    t.words={};t.addJapanese(L"未知",L"not a kana");
    CHECK(t.words.kana==0&&t.words.japanese==1);
    t.words={};
    t.addJapanese(L"未登録",L"み!x");t.addJapanese(L"仕事");
    CHECK(Text(t.words.text(JapaneseRow,0))==L"未登録"&&Text(t.words.text(JapaneseRow,1))==L"仕事"&&Text(t.words.form(1,Katakana))==L"シゴト");
    t.variants.show(t.words,JapaneseRow,0);
    CHECK(t.variants.enabled(0)&&!t.variants.enabled(1)&&!t.variants.enabled(2));
    t.clearComposition();t.personal.reset();
    printf("KANA_OK %d built-in entries, %d Japanese translations, keyboard and validated AI readings\n",items,alternatives);
}
int wmain(int argc,wchar_t** argv){
    if(!isolatedTest())return 2;
    if(argc==2&&!wcscmp(argv[1],L"--worker"))return spellingWorker();
    if(argc!=4)return 2;
    SetConsoleOutputCP(65001);
    Text folder=argv[1],root=Text(argv[2])+L"\\";
    Fixture t;t.init(true);
    t.hwnd=CreateWindowExW(0,L"STATIC",L"",0,0,0,0,0,HWND_MESSAGE,nullptr,nullptr,nullptr);
    t.traditional.folder=folder+L"\\data\\build\\";
    t.helper=folder+L"\\FluentExtras.exe";
    CHECK(t.rime.start((folder+L"\\rime.dll").c_str(),(folder+L"\\data").c_str(),argv[2]));
    t.app=L"test.exe";t.options.read(root);t.personal.load(root,t.options.rules);
    if(!wcscmp(argv[3],L"inline")){checkInline(t);return 0;}
    if(!wcscmp(argv[3],L"word-completion")){checkWordCompletion(t,root);return 0;}
    if(!wcscmp(argv[3],L"cloud-schedule")){checkSpellingSchedule(t);return 0;}
    if(!wcscmp(argv[3],L"train"))checkSentenceRestoration(t);
    if(!wcscmp(argv[3],L"coverage")){checkCoverage(t);return 0;}
    if(!wcscmp(argv[3],L"shortcuts")){
        CHECK(t.personal.learned.empty()&&t.personal.manual.empty());
        t.personal.bump(L"清空测试",L"qing kong ce shi",L"",false,time(nullptr));
        CHECK(t.personal.dirty);
        auto rev=t.personal.revision+1;
        auto resetFile=_wfopen((root+L"personal.rev").c_str(),L"wb");
        CHECK(resetFile&&fwrite(&rev,sizeof(rev),1,resetFile)==1&&fclose(resetFile)==0);
        CHECK(t.personal.save()&&!t.personal.dirty&&t.personal.learned.empty());
        t.personal.load(root,t.options.rules);CHECK(t.personal.learned.empty());
        t.personal.bump(L"重新学习",L"chong xin xue xi",L"",false,time(nullptr));CHECK(t.personal.save());
        t.personal.load(root,t.options.rules);
        CHECK(t.personal.learned.size()==1&&t.personal.learned[0].word==L"重新学习");
        puts("DICTIONARY_SYNC_OK no resurrection on delayed save, learning restarts");
        t.dictionaries.load(root);CHECK(t.dictionaries.index.size()==4);
        auto schema=t.options.schema;t.options.schema=0;CHECK(t.rime.schema(0));
        for(auto spelling:{"HEIYEJUNLIN","HYJL","HEIYEJL","HEIYJL"}){
            t.type(spelling);CHECK(Text(t.words.cn[0])==L"黑夜君临"&&t.sourceIndex[0]==-1);
            CHECK(Text(t.key(VK_SPACE).text)==L"黑夜君临");
        }
        CHECK(t.personal.learned.size()==1);
        t.type("XLJS");CHECK(std::none_of(t.matches.begin(),t.matches.end(),[](auto& m){return m.word==L"向量检索";}));
        t.type("LGHJ");CHECK(Text(t.words.cn[0])==L"流光幻境");
        t.personal.manual.push_back({L"另一个词",L"lghj",L"lghj",L"l",L"",1});
        t.type("LGHJ");CHECK(Text(t.words.cn[0])==L"另一个词");t.personal.manual.clear();
        t.clearComposition();t.personal.reset();t.stopSchedule();t.options.schema=schema;CHECK(t.rime.schema(schema));
        puts("PACK_ENGINE_OK full + initials, explicit override, disabled, no learning copy");
        auto& rules=t.personal.rules;
        CHECK(rules.repeat==5&&rules.minutes==12&&rules.habitThreshold()==5);
        CHECK(t.options.pauseMs==100&&t.options.minChars==6&&t.options.intervalSeconds==10&&t.options.skipWhenLocal);
        CHECK(t.options.naturalJapanese);
        puts("SETTINGS_ROUNDTRIP_OK Japanese form, learning and AI timing from editor to engine");
        CHECK(!t.key(VK_OEM_2).eaten);
        CHECK(t.shortcuts.load(root)&&t.shortcuts.items.size()==3);
        t.options.explain=t.options.translate=t.options.predict=true;
        t.cn=false;CHECK(!t.key(VK_OEM_2).eaten);t.cn=true;
        t.blocked=true;CHECK(!t.key(VK_OEM_2).eaten);t.blocked=false;
        CHECK(!t.key(VK_OEM_2,256).eaten&&!t.key(VK_OEM_2,2048).eaten);
        CHECK(t.key(VK_OEM_2,512).text[0]==L'？');
        auto start=[&](){
            CHECK(t.key(VK_OEM_2,0,Probe).eaten&&!t.active());
            CHECK(Text(t.key(VK_OEM_2).text)==L"/");
            CHECK(t.key('H',0,Probe).eaten&&Text(t.raw)==L"/");
            t.key('H');t.key('F');CHECK(t.shortcutMode&&t.words.count>=2);
        };
        start();CHECK(Text(t.words.cn[0])==L"收到，我稍后回复。");
        t.aiRequest(2,t.words.cn[0]);CHECK(!t.job);
        t.key(VK_RIGHT);CHECK(Text(t.key(VK_SPACE).text)==L"已收到，谢谢你的提醒！");
        CHECK(!t.key(VK_RETURN).eaten&&!t.personal.dirty&&!t.scheduling);
        start();t.pending=0;t.pendingAt=GetTickCount64();
        CHECK(Text(t.key(0,0,MousePick).text)==L"收到，我稍后回复。");
        start();CHECK(Text(t.key(VK_BACK).text)==L"/h");CHECK(t.key(VK_ESCAPE).end&&!t.active());
        start();CHECK(Text(t.key(VK_RETURN).text)==L"/hf"&&!t.active());
        t.key(VK_OEM_2);CHECK(Text(t.key(VK_OEM_2).text)==L"//");
        t.key(VK_OEM_2);CHECK(Text(t.key('Q').text)==L"/q"&&!t.active());
        t.key(VK_OEM_2);t.key('D');t.key('Z');
        CHECK(Text(t.key('1').text)==L"单元 A\r\n办公室 3");
        t.shortcuts.items.insert(t.shortcuts.items.begin(),{L"hfx",L"longer"});
        for(int i=0;i<5;i++)t.shortcuts.items.push_back({L"hf",Text(255,L'甲'+i)});
        start();CHECK(t.more&&Text(t.words.cn[0])==L"收到，我稍后回复。");
        t.key(VK_OEM_PLUS);CHECK(t.page==1&&t.words.count==3);
        CHECK(Text(t.key('1').text)==Text(255,L'甲'+3));
        t.shortcuts.items.push_back({L"xh9",L"带数字的缩写"});
        t.key(VK_OEM_2);t.key('X');t.key('H');t.key('9');
        CHECK(Text(t.key(VK_SPACE).text)==L"带数字的缩写");
        t.pref.columns=8;
        for(int i=0;i<25;i++)t.shortcuts.items.push_back({L"mx",Text(255,L'甲'+i)});
        auto many=[&](){t.key(VK_OEM_2);t.key('M');t.key('X');t.key(VK_DOWN,256);CHECK(t.words.count==24&&t.more);};
        many();t.key(VK_DOWN);t.key(VK_DOWN);CHECK(Text(t.key('8').text)==Text(255,L'甲'+23));
        many();t.key(VK_OEM_PLUS);CHECK(t.words.count==1&&!t.more);
        CHECK(!t.key(VK_ESCAPE).end&&t.page==3&&!t.expanded);CHECK(Text(t.key('1').text)==Text(255,L'甲'+24));
        t.shortcuts.enabled=false;CHECK(!t.key(VK_OEM_2).eaten);
        puts("SHORTCUT_ENGINE_OK probe, space, number, mouse, raw, Escape, paging, private, multiline and 255 characters");
        return 0;
    }
    if(!wcscmp(argv[3],L"ai")){
        CHECK(t.options.translate&&t.options.explain&&t.options.predict);
        t.options.composeWords=false;
        // Repeated lookups with different preceding context and no context
        // must have exactly the same first choice before any network I/O.
        for(bool ja:{true,false,true,false}){
            t.personal.reset();
            if(!ja)t.personal.record(L"介绍",L"jieshao",false);
            t.type(ja?"RIBENREN":"ZHONGGUOREN");
            CHECK(Text(t.words.cn[0])==(ja?L"日本人":L"中国人"));
            t.key(VK_OEM_5);CHECK(!t.job&&t.drawer&&t.cache.empty());
            CHECK(t.words.english==1&&t.words.japanese==1&&t.words.senseCount==3);
            CHECK(Text(t.words.en[0])==(ja?L"Japanese":L"Chinese"));
            CHECK(Text(t.item(JapaneseRow,0))==(ja?L"日本人":L"中国人"));
            CHECK(Text(t.words.hira[0])==(ja?L"にほんじん":L"ちゅうごくじん"));
            CHECK(Text(t.words.kata[0])==(ja?L"ニホンジン":L"チュウゴクジン"));
            t.activateHit(EnglishRow*MaxChoices);
            CHECK(Text(t.variants.options[1].text)==(ja?L"a Japanese person":L"a Chinese person"));
            CHECK(Text(t.variants.options[2].text)==(ja?L"Japanese people":L"Chinese people"));
            CHECK(Text(t.key(VK_SPACE).text)==(ja?L"Japanese":L"Chinese"));
        }
        t.type("RIBENREN");t.key(VK_OEM_5);t.activateHit(JapaneseRow*MaxChoices);
        CHECK(Text(t.key('1').text)==L"日本人");
        t.type("ZHONGGUOREN");t.key(VK_OEM_5);t.activateHit(EnglishRow*MaxChoices);
        CHECK(Text(t.key('2').text)==L"a Chinese person");
        CHECK(!lookup(L"我遇到了一个日本人"));
        puts("NATIONALITY_OK Japanese and Chinese, exact standalone labels, original script, kana, alternatives, no AI call");
        t.type("KEAI");t.key(VK_OEM_5);t.wait();
        printf("translate %s %s\n",utf8(t.words.en[0]).c_str(),utf8(t.message).c_str());
        CHECK(t.drawer&&Text(t.words.en[0])==L"cute"&&Text(t.words.jp[0])==L"可愛い"&&Text(t.words.jp[1])==L"かわいい");
        t.key(VK_TAB);CHECK(Text(t.key('1').text)==L"cute");
        t.options.naturalJapanese=true;
        t.type("KEAI");t.key(VK_OEM_5);CHECK(!t.job&&t.drawer); // memory cache
        CHECK(Text(t.words.jp[0])==L"かわいい"&&Text(t.words.jp[1])==L"可愛い");
        t.options.naturalJapanese=false;
        CHECK(t.words.english==2&&Text(t.item(EnglishRow,1))==L"adorable");
        CHECK(t.words.senseCount==3&&Text(t.words.hira[0])==L"かわいい"&&Text(t.words.kata[0])==L"カワイイ");
        t.activateHit(EnglishRow*MaxChoices);CHECK(!t.job&&t.variants.open());
        CHECK(Text(t.variants.options[1].usage)==L"讨人喜欢"&&Text(t.key('2').text)==L"adorable");
        puts("AI_CHOICES_OK one request, cached English alternatives and both kana");
        t.type("SHIJIE");t.hoverId=0;t.aiRequest(2,t.words.cn[0]);t.wait();
        CHECK(t.words.def[0]&&Text(t.words.def[0])==L"测试解释");
        t.clearComposition();t.personal.reset();
        CHECK(t.options.pauseMs==350&&t.options.minChars==4&&t.options.intervalSeconds==5);
        // Six one-character commits at 200 ms intervals must start only
        // one worker, after the user has actually paused.
        for(wchar_t c:Text(L"我们约好明天")){
            t.interruptPrediction();t.personal.record(Text(1,c),L"abc",false);
            t.committed();t.elapsed(200);CHECK(!t.job);
            if(t.predicting)t.clearComposition();
        }
        t.elapsed(149);CHECK(!t.job);
        t.elapsed(1);CHECK(t.job&&t.personal.fresh==0);t.wait();
        CHECK(t.predicting&&Text(t.key(VK_TAB).text)==L"出发");
        t.personal.reset();t.personal.record(L"再次尝试",L"abc",false);
        t.committed();t.elapsed(1200);CHECK(!t.job&&!t.scheduling); // cooldown, no retry
        t.elapsed(5000);CHECK(!t.job);
        t.personal.reset();t.personal.record(L"新",L"xin",false);
        t.committed();t.elapsed(1600);CHECK(!t.job&&!t.scheduling);
        t.personal.record(L"的输入法",L"abc",false);t.committed();t.elapsed(300);
        t.key('N',0,Probe);t.elapsed(1800);CHECK(!t.job&&!t.scheduling);
        t.personal.reset();t.personal.record(L"明天",L"mingtian",false);
        t.committed();t.elapsed(79);CHECK(!t.predicting&&!t.job);t.elapsed(1);CHECK(t.predicting&&!t.job);t.key(VK_ESCAPE);
        t.options.skipWhenLocal=true;
        t.personal.reset();t.personal.record(L"今天学习人工",L"abc",false);
        t.committed();t.elapsed(250);CHECK(t.predicting&&!t.job);
        t.elapsed(1100);CHECK(!t.job&&!t.scheduling);t.key(VK_ESCAPE);t.options.skipWhenLocal=false;
        puts("PAUSE_OK 6 commits at 200ms -> one request after 350ms, local at 80ms, cooldown, too short, probe, local only");
        t.personal.manual.push_back({L"研究",L"yan jiu",L"yanjiu",L"yj",L"",1});
        t.options.pauseMs=100;
        for(bool share:{false,true}){
            t.options.shareSuggestions=share;
            t.elapsed(5000);t.personal.reset();
            t.personal.record(L"今天学习",L"abc",false);t.personal.record(L"人工",L"rengong",false);
            t.committed();t.elapsed(80);
            CHECK(!t.job&&t.predicting&&t.words.count==1);t.elapsed(19);CHECK(!t.job);t.elapsed(1);
            CHECK(t.job&&t.predicting&&t.words.count==1&&Text(t.words.cn[0])==L"智能");
            t.wait();
            CHECK(t.predicting&&t.words.count==3&&Text(t.words.cn[0])==L"智能");
            CHECK(Text(t.words.cn[1])==L"研究"&&Text(t.words.cn[2])==L"课程");
            CHECK(Text(t.key('2').text)==L"研究"&&t.personal.context==L"今天学习人工研究");
        }
        puts("HYBRID_OK context + offline rank, sharing off/on, stable positions, deduplication");
        t.type("NIHAO");t.key(VK_OEM_5);t.key('M');t.wait();CHECK(!t.drawer&&!t.job);
        t.blocked=true;t.type("KEAI");t.key(VK_OEM_5);CHECK(!t.job);
        t.options.composeWords=true;t.options.composeHints=true;t.options.pauseMs=350;t.options.composeSearch=true;
        t.type("HYJL");CHECK(!t.wordDue&&!t.job);
        t.blocked=false;t.personal.reset();t.elapsed(5500);
        t.type("HYJ");t.elapsed(900);CHECK(!t.wordDue&&!t.job);
        t.personal.record(L"这款游戏",L"",false);
        t.key('L');CHECK(t.wordDue);t.elapsed(349);CHECK(!t.job);
        std::vector<Text> initial;
        for(int n=0;n<t.words.count;++n)initial.push_back(t.words.cn[n]);
        CHECK(int(initial.size())==t.pref.columns);
        t.elapsed(1);CHECK(t.job&&t.job->kind==5);t.wait();
        CHECK(t.hasSuggestion()&&t.cloudWord==L"荒野精灵"&&!t.fromSearch);
        CHECK(t.cloudSlot==t.pref.columns-1&&Text(t.words.cn[t.cloudSlot])==L"荒野精灵");
        CHECK(t.words.count==t.pref.columns);
        for(int n=0;n<t.cloudSlot;++n)CHECK(initial[n]==t.words.cn[n]);
        t.key(VK_OEM_PLUS);CHECK(t.page==1&&Text(t.words.cn[0])==initial.back());
        t.key(VK_OEM_MINUS);CHECK(!t.page&&Text(t.words.cn[t.cloudSlot])==L"荒野精灵");
        CHECK(t.key('1'+t.cloudSlot,0,Probe).eaten&&Text(t.key('1'+t.cloudSlot).text)==L"荒野精灵");
        t.key(VK_BACK);
        t.personal.reset();t.type("HEIYE");t.elapsed(500);CHECK(!t.job&&!t.hasSuggestion());
        t.personal.record(L"这款游戏",L"",false);t.type("HYJL");t.elapsed(355);
        CHECK(t.hasSuggestion()&&!t.job);t.key('N');CHECK(!t.hasSuggestion());t.key(VK_ESCAPE);
        t.personal.reset();t.personal.record(L"这款游戏",L"",false);t.type("HYJL");t.elapsed(355);
        CHECK(t.hasSuggestion());t.pending=t.cloudSlot;t.pendingAt=GetTickCount64();
        CHECK(Text(t.key(0,0,MousePick).text)==L"荒野精灵");
        t.key(VK_BACK);
        t.personal.reset();t.personal.record(L"这款游戏",L"",false);t.type("HYJL");t.elapsed(355);
        CHECK(t.hasSuggestion()&&Text(t.key(VK_SPACE).text)==initial.front());
        t.key(VK_BACK);
        t.personal.reset();t.type("NIHAO");t.elapsed(100);t.key('M');t.elapsed(140);CHECK(!t.job);
        t.key(VK_ESCAPE);t.elapsed(6000);CHECK(!t.job&&!t.hasSuggestion());
        puts("COMPOSE_WORD_OK pause, shared budget, stable local slots, paging, cancel, privacy, number, Space and mouse");
        checkVerifiedCloud(t);
        t.options.composeWords=t.options.predict=t.options.local=false;
        t.options.translate=true;t.options.naturalJapanese=false;
        t.personal.reset();t.type("FENG");
        int peak=-1;
        for(int p=0;p<12&&peak<0;++p){
            for(int n=0;n<t.words.count;++n)if(Text(t.words.cn[n])==L"峰"){peak=n;break;}
            if(peak<0&&t.more)t.key(VK_OEM_PLUS);else break;
        }
        CHECK(peak>=0);t.choose(0,peak);t.key(VK_OEM_5);
        CHECK(t.job&&t.drawer&&t.words.english==2&&Text(t.words.en[0])==L"peak"&&Text(t.words.en[1])==L"summit");
        t.wait();CHECK(Text(t.words.en[0])==L"peak"&&Text(t.words.en[1])==L"summit");
        CHECK(Text(t.words.jp[0])==L"峰"&&Text(t.words.hira[0])==L"みね"&&Text(t.words.kata[0])==L"ミネ");
        for(int n=0;n<t.words.senseCount;++n)CHECK(!Text(t.words.senses[n].text).starts_with(L"mine"));
        t.key(VK_TAB);CHECK(Text(t.key('2').text)==L"summit");
        t.personal.reset();t.type("XIPAN");wcscpy(t.words.cn[0],L"溪畔");CHECK(!lookup(t.words.cn[0]));
        auto cached=t.cache.size();t.key(VK_OEM_5);CHECK(t.job);t.wait();
        CHECK(t.drawer&&t.words.english==0&&t.words.japanese==1&&t.cache.size()==cached);
        CHECK(!t.candidateHit(EnglishRow*MaxChoices));
        t.key(VK_TAB);CHECK(t.row==JapaneseRow);t.key(VK_TAB);CHECK(t.row==ChineseRow);
        t.key(VK_OEM_5);t.key(VK_OEM_5);CHECK(t.job);t.wait();
        CHECK(t.words.english==2&&Text(t.words.en[0])==L"riverside"&&Text(t.words.en[1])==L"riverbank");
        t.key(VK_TAB);CHECK(Text(t.key(VK_SPACE).text)==L"riverside");
        t.personal.reset();t.type("RICHU");wcscpy(t.words.cn[0],L"日出");CHECK(!lookup(t.words.cn[0]));
        t.key(VK_OEM_5);t.wait();CHECK(t.drawer&&t.words.english==1&&!t.words.japanese);
        t.key(VK_UP);CHECK(t.row==EnglishRow&&Text(t.key(VK_SPACE).text)==L"sunrise");
        puts("TRANSLATION_IPC_OK peak, summit, kana, partial rows, explicit retry, alternatives and commit");
        puts("EXTRAS_IPC_OK");return 0;
    }
    if(!wcscmp(argv[3],L"ranks")){checkDecay();checkLearningMigration(t);checkRanks(t);CHECK(t.personal.save());return 0;}
    if(!wcscmp(argv[3],L"rank-restart")){
        t.type("D");CHECK(Text(t.words.cn[0])==L"的");
        t.type("SHIJIE");CHECK(Text(t.words.cn[0])==L"世界");
        puts("RANKS_RESTART_OK");checkReadings(t);checkPaging(t);return 0;
    }
    if(!wcscmp(argv[3],L"again")){
        t.type("LINXINGLAN");CHECK(Text(t.words.cn[0])==L"林星澜");
        t.type("LXL");CHECK(Text(t.words.cn[0])==L"林星澜");
        puts("PERSONAL_RESTART_OK");return 0;
    }
    t.type("SHIJIE");CHECK(Text(t.words.cn[0])==L"世界");
    for(int i=0;i<3;i++){
        t.type("LIN");CHECK(t.pick(L"林")==L"林");
        t.type("XING");CHECK(t.pick(L"星")==L"星");
        t.type("LAN");CHECK(t.pick(L"澜")==L"澜");
    }
    t.type("LXL");CHECK(Text(t.words.cn[0])==L"林星澜");
    CHECK(t.personal.save());
    t.personal.reset();
    t.personal.manual.push_back({L"世界观",L"shi jie",L"shijie",L"sj",L"",1});
    t.type("SHIJIE");
    CHECK(Text(t.words.cn[0])==L"世界观"&&Text(t.words.cn[1])==L"世界");
    auto expected=Text(t.words.cn[2]);CHECK(Text(t.key('3').text)==expected);
    t.type("SHIJIE");t.key(VK_OEM_PLUS);CHECK(t.page==1&&t.words.count>0);
    expected=t.words.cn[0];CHECK(Text(t.key('1').text)==expected);
    t.type("SJ");CHECK(Text(t.key('1').text)==L"世界观");
    t.personal.manual[0].priority=-1;t.type("SHIJIE");CHECK(Text(t.words.cn[0])!=L"世界观");
    t.personal.reset();t.type("LIUMING");Text initialMing=t.words.cn[0];CHECK(t.pick(L"刘明")==L"刘明");
    t.key(VK_BACK);t.type("LIUMING");CHECK(Text(t.words.cn[0])==initialMing);
    puts("PERSONAL_MATCH_OK");
    t.personal.reset();t.type("RENGONG");CHECK(t.pick(L"人工")==L"人工");
    t.elapsed(250);CHECK(t.predicting&&Text(t.key(VK_TAB).text)==L"智能");
    t.displayPredictions({L"智能"});CHECK(!t.key(VK_OEM_PLUS).eaten);
    t.displayPredictions({L"智能"});CHECK(t.key('N').eaten&&!t.predicting&&t.active());t.clearComposition();
    CHECK(t.options.denied(L"KeePassXC.exe")&&!t.options.denied(L"notepad.exe"));
    t.app=L"alpha.exe";t.cn=false;t.remember();CHECK(!t.language[L"alpha.exe"]);
    t.cn=true;puts("LOCAL_PREDICTION_OK");
    wchar_t result[256]{};
    CHECK(t.traditional.convert(result,L"软件和鼠标",1));printf("Taiwan=%s\n",utf8(result).c_str());CHECK(Text(result)==L"軟體和滑鼠");
    CHECK(t.traditional.convert(result,L"软件和鼠标",0)&&Text(result)==L"軟件和鼠標");
    CHECK(t.traditional.convert(result,L"软件",2)&&Text(result)==L"軟件");
    puts("OPENCC_OK");
    for(int i=0;i<10;i++){
        t.clearComposition();t.options.schema=i;CHECK(t.rime.schema(i));t.type(i%5==0?"NIHAO":i%5==1?"NIHC":"NIHK");
        printf("scheme %d: %s\n",i,utf8(t.words.cn[0]).c_str());CHECK(Text(t.words.cn[0])==L"你好");
        if(i==5){t.type("ZONGGUO");CHECK(t.pick(L"中国")==L"中国");}
    }
    DestroyWindow(t.hwnd);t.hwnd=nullptr;puts("FEATURES_OK");return 0;
}
