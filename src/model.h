#pragma once
#include <windowsx.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#include <stdint.h>

constexpr int MaxColumns=8,MaxChoices=3*MaxColumns;
enum Action {
    Previous, Next, PreviousPage, NextPage, Example, Translate, Up, Down, Confirm,
    Choice1, Choice2, Choice3, Choice4, Choice5, Switch, Background, Settings, Reset, Language, Punctuation, FirstChar, LastChar, Raw, Back,
    Choice6, Choice7, Choice8, ExpandCandidates, OpenEmoji, ActionCount
};
// Keep saved IDs stable. Switch, Background and Settings are menu-only now.
constexpr int keyActions[]={
    Previous,Next,PreviousPage,NextPage,ExpandCandidates,Up,Down,Confirm,Back,Reset,Example,Translate,OpenEmoji,
    Choice1,Choice2,Choice3,Choice4,Choice5,Choice6,Choice7,Choice8,Language,Punctuation,FirstChar,LastChar,Raw
};
static_assert(sizeof(keyActions)/sizeof(keyActions[0])==ActionCount-3);
constexpr int choiceIndex(int command){
    return command>=Choice1&&command<=Choice5?command-Choice1:
           command>=Choice6&&command<=Choice8?command-Choice6+5:-1;
}
constexpr int choiceAction(int index){
    return index<0||index>=MaxColumns?-1:index<5?Choice1+index:Choice6+index-5;
}
struct Binding { const wchar_t *name; int vk; };
constexpr Binding defaults[]={
    {L"前一个候选",VK_LEFT},{L"后一个候选",VK_RIGHT},{L"上一页",VK_OEM_MINUS},{L"下一页",VK_OEM_PLUS},
    {L"切换译文行",VK_TAB},{L"翻译面板",VK_OEM_5},{L"上一行",VK_UP},{L"下一行",VK_DOWN},{L"选中上屏",VK_SPACE},
    {L"选择第 1 项",'1'},{L"选择第 2 项",'2'},{L"选择第 3 项",'3'},{L"选择第 4 项",'4'},{L"选择第 5 项",'5'},
    {nullptr,0},{nullptr,0},{nullptr,0},{L"取消拼音",VK_ESCAPE},
    {L"切换中英文",VK_SHIFT},{L"中英标点",256|VK_OEM_3},{L"取首字",VK_OEM_4},{L"取尾字",VK_OEM_6},
    {L"原样上屏",VK_RETURN},{L"退格",VK_BACK},
    {L"选择第 6 项",'6'},{L"选择第 7 项",'7'},{L"选择第 8 项",'8'},{L"展开或收起候选",256|VK_DOWN},
    {L"表情与符号",256|512|'E'}
};
static_assert(sizeof(defaults)/sizeof(Binding)==ActionCount);
enum WordRow { ChineseRow, EnglishRow, JapaneseRow, WordRowCount };
// These three forms belong to the click menu only.
enum JapaneseForm { Written, Hiragana, Katakana };
constexpr int MaxSenses=5;
struct EnglishSense{wchar_t text[96]{},usage[40]{};};
struct Words{
    wchar_t code[128]{};
    wchar_t cn[MaxChoices][256]{},en[3][96]{},jp[3][96]{};
    const wchar_t* def[MaxChoices]{};
    wchar_t hira[3][96]{},kata[3][96]{};
    int count=0,english=0,japanese=0,kana=0,translatedIndex=0;
    int senseCount=0;
    int faceSlot=-1,faceId=-1; // Colour glyph in the normal numbered strip.
    bool faces=false;
    EnglishSense senses[MaxSenses]{};
    int rows()const{return WordRowCount;}
    int length(int r)const{
        return r==ChineseRow?count:r==EnglishRow?english:r==JapaneseRow?japanese:0;
    }
    const wchar_t* form(int i,int which)const{
        if(i<0||i>=japanese)return L"";
        if(which==Written)return jp[i];
        return which==Hiragana?hira[i]:kata[i];
    }
    const wchar_t* text(int r,int i)const{
        if(r==ChineseRow)return cn[i];
        if(r==EnglishRow)return en[i];
        return form(i,Written);
    }
    // Keep both numbered positions stable when the model returns later.
    // The popup retains all senses, including choices beyond the first two.
    void fillEnglishRow(){
        for(int j=0;j<senseCount&&english<2;++j){
            const auto* value=senses[j].text;
            if(!*value||(english&&!_wcsicmp(en[0],value)))continue;
            lstrcpynW(en[english++],value,96);
        }
    }
    void addSense(const wchar_t* text,const wchar_t* usage){
        if(!text||!*text||wcslen(text)>95)return;
        int i=0;while(i<senseCount&&wcscmp(senses[i].text,text))++i;
        if(i>=MaxSenses)return;
        if(i==senseCount){++senseCount;lstrcpynW(senses[i].text,text,96);senses[i].usage[0]=0;}
        if(usage&&*usage&&!*senses[i].usage)lstrcpynW(senses[i].usage,usage,40);
    }
};
// A click takes a snapshot of the visible translation so an asynchronous
// result cannot change what a click means while crossing the gap.
struct TranslationMenu{
    static constexpr int Commit=90;
    int row=-1,col=0,count=0,selected=0,hot=-1;
    EnglishSense options[MaxSenses]{};
    bool open()const{return row>=0;}
    bool enabled(int i)const{return i>=0&&i<count&&options[i].text[0];}
    int current()const{return enabled(hot)?hot:selected;}
    void close(){row=-1;count=0;hot=-1;}
    void show(const Words& w,int r,int i){
        close();selected=0;
        if(i<0||i>=w.length(r)||(r!=JapaneseRow&&r!=EnglishRow))return;
        row=r;col=i;
        if(r==JapaneseRow){
            const wchar_t* labels[]={L"日语原文",L"平假名",L"片假名"};
            count=3;
            for(int j=0;j<count;j++){
                lstrcpynW(options[j].text,w.form(i,j),96);
                lstrcpynW(options[j].usage,labels[j],40);
            }
        }else{
            count=w.senseCount;
            for(int j=0;j<count;j++){
                options[j]=w.senses[j];
                if(!*options[j].usage)lstrcpynW(options[j].usage,w.cn[w.translatedIndex],40);
                if(!wcscmp(options[j].text,w.en[i]))selected=j;
            }
            if(!count){
                count=1;lstrcpynW(options[0].text,w.en[i],96);lstrcpynW(options[0].usage,w.cn[w.translatedIndex],40);
            }
        }
    }
};
enum Param{Power,Tint,Tone,Blur,ColorShift,TypeSize,BoxWidth,Highlight,MatteBlur,Speed,SelectionTransparency,BarTransparency,CenterTransparency,CenterBlur,ParamCount};
struct Parameter{
    const wchar_t *name,*suffix;
    int low,high,initial;
};
constexpr Parameter param[]={
    {L"折射",L" px",0,34,14}, {L"底色",L"%",0,42,3}, {L"笔画浓度",L"%",0,100,50},
    {L"液态模糊",L" px",0,60,6}, {L"边缘色散",L"%",0,100,18},
    {L"候选字号",L" px",14,21,16}, {L"最大宽度",L" px",300,644,524},
    {L"镜面高光",L"%",0,100,35},{L"柔雾模糊",L" px",1,16,10},{L"候选栏动画",L" ms",1,300,146},
    {L"选中底色透明度",L"%",0,100,86}, {L"悬浮条透明度",L"%",0,80,0},
    {L"中心透明度",L"%",0,100,97}, {L"中心模糊",L" px",0,120,6}
};
// A separate sentinel keeps all 24-bit RGB values, including black, selectable.
constexpr unsigned AutoMarker=0x1000000;
constexpr unsigned MarkerSwatches[]={0x1267B0,0x7350CF,0xCC397C,0xD94144,0xD77A0B,0x08866B,0x475569};
constexpr int MarkerCount=sizeof(MarkerSwatches)/sizeof(MarkerSwatches[0]);
inline bool onCandidatePage(int i){return i==TypeSize||i==BoxWidth||i==SelectionTransparency;}
enum class Tail { Hidden, Hints, Library };
struct Options{
    unsigned marker=AutoMarker,centerColor=AutoMarker;
    bool centerIndependent=false,centerSaved=false;
    wchar_t wallpaper[MAX_PATH]{};
    int cropX=500,cropY=500;
    void centerMode(bool independent){
        if(independent&&!centerSaved){
            centerSaved=true;
            values[CenterBlur]=values[Blur];
            values[CenterTransparency]=100-values[Tint];
            centerColor=AutoMarker;
        }
        centerIndependent=independent;dirty=true;
    }
    // Store the UTF-16 path without losing filenames in legacy ANSI INI files.
    void loadAppearance(){
        centerIndependent=GetPrivateProfileIntW(L"Glass",L"CenterIndependent",0,path)==1;
        centerSaved=GetPrivateProfileIntW(L"Glass",L"CenterSaved",centerIndependent,path)==1;
        unsigned saved=GetPrivateProfileIntW(L"Glass",L"CenterColor",AutoMarker,path);
        centerColor=saved<=AutoMarker?saved:AutoMarker;
        cropX=clipi((int)GetPrivateProfileIntW(L"Preview",L"CropX",500,path),1000);
        cropY=clipi((int)GetPrivateProfileIntW(L"Preview",L"CropY",500,path),1000);
        wchar_t data[MAX_PATH*4+2]{};wallpaper[0]=0;
        DWORD n=GetPrivateProfileStringW(L"Preview",L"ImageUtf16",L"",data,MAX_PATH*4+2,path);
        if(!n||n%4||n>=MAX_PATH*4||wcsspn(data,L"0123456789ABCDEFabcdef")!=n)return;
        for(DWORD i=0;i<n;i+=4){
            wchar_t h[5]{};wcsncpy(h,data+i,4);
            wallpaper[i/4]=wchar_t(wcstoul(h,nullptr,16));
        }
        wallpaper[n/4]=0;
    }
    void saveAppearance()const{
        auto number=[&](const wchar_t* section,const wchar_t* name,unsigned value){
            wchar_t text[16];swprintf(text,16,L"%u",value);WritePrivateProfileStringW(section,name,text,path);
        };
        number(L"Glass",L"CenterIndependent",centerIndependent);
        number(L"Glass",L"CenterColor",centerColor);
        number(L"Glass",L"CenterSaved",centerSaved);
        number(L"Preview",L"CropX",cropX);number(L"Preview",L"CropY",cropY);
        wchar_t data[MAX_PATH*4+1]{};
        for(int i=0;i<MAX_PATH-1&&wallpaper[i];++i)swprintf(data+i*4,5,L"%04X",unsigned(wallpaper[i]));
        WritePrivateProfileStringW(L"Preview",L"ImageUtf16",data,path);
    }
    unsigned markerColor(bool night)const{
        return marker==AutoMarker?(night?0xF0F0F0u:0x303030u):marker;
    }
    void setMarker(unsigned color){
        if(marker!=color&&color<=AutoMarker){marker=color;dirty=true;}
    }
    void loadMarker(){
        wchar_t text[16]{};
        marker=AutoMarker;
        if(GetPrivateProfileStringW(L"Glass",L"MarkerColor",L"",text,16,path)==7&&text[0]==L'#'&&
           wcsspn(text+1,L"0123456789ABCDEFabcdef")==6)marker=wcstoul(text+1,nullptr,16);
    }
    int values[ParamCount],keys[ActionCount],textMode=0;
    wchar_t path[MAX_PATH]{},family[LF_FACESIZE]=L"Microsoft YaHei UI";
    const wchar_t* defaultFamily=L"Microsoft YaHei UI";
    Tail tail=Tail::Hints;
    bool dirty=false,smoothText=false,expandable=true,animations=true;
    int material=0,modeCorner=3,columns=5;
    static constexpr int unsetPosition=-100000;
    bool widget=false;
    int barTheme=0,barLayout=1;
    int barX=unsetPosition,barY=unsetPosition;
    void saveLauncher()const{
        if(!*path)return;
        WritePrivateProfileStringW(L"Desktop",L"Widget",widget?L"1":L"0",path);
        wchar_t n[32];
        swprintf(n,32,L"%d",barTheme);WritePrivateProfileStringW(L"Desktop",L"Theme",n,path);
        swprintf(n,32,L"%d",barLayout);WritePrivateProfileStringW(L"Desktop",L"Layout",n,path);
        swprintf(n,32,L"%d",barX);WritePrivateProfileStringW(L"Desktop",L"X",n,path);
        swprintf(n,32,L"%d",barY);WritePrivateProfileStringW(L"Desktop",L"Y",n,path);
    }
    bool hasNoto()const{return !wcscmp(defaultFamily,L"Noto Sans SC");}
    void reset(bool hotkeys){
        if(hotkeys){modeCorner=3;for(int i=0;i<ActionCount;++i)keys[i]=defaults[i].vk;}
        else{centerIndependent=centerSaved=false;centerColor=AutoMarker;for(int i=0;i<ParamCount;i++)values[i]=param[i].initial;textMode=material=0;marker=AutoMarker;columns=5;expandable=animations=true;smoothText=false;tail=Tail::Hints;wcscpy(family,defaultFamily);}
        dirty=true;
    }
    void resetSection(int section){
        if(section==2){reset(true);return;}
        if(section==3){
            centerIndependent=centerSaved=false;centerColor=AutoMarker;
            values[CenterTransparency]=param[CenterTransparency].initial;
            values[CenterBlur]=param[CenterBlur].initial;dirty=true;return;
        }
        for(int i=0;i<CenterTransparency;++i)
            if(onCandidatePage(i)==(section==0))values[i]=param[i].initial;
        if(section==0){material=0;marker=AutoMarker;columns=5;expandable=true;smoothText=false;tail=Tail::Hints;wcscpy(family,defaultFamily);}
        else{animations=true;textMode=0;}
        dirty=true;
    }
    void init(bool test){
        reset(false);reset(true);dirty=false;
        if(test)return;
        DWORD len=GetEnvironmentVariableW(L"LOCALAPPDATA",path,MAX_PATH);
        if(!len || len>MAX_PATH-36){path[0]=0;return;}
        wcscat(path,L"\\FluentPinyinLite.ini");
        readProfile();
    }
    void readProfile(){
        if(GetFileAttributesW(path)==INVALID_FILE_ATTRIBUTES)return;
        material=(int)limit(float(GetPrivateProfileIntW(L"Glass",L"Style",0,path)),0,2);
        widget=GetPrivateProfileIntW(L"Desktop",L"Widget",0,path)!=0;
        barTheme=clipi((int)GetPrivateProfileIntW(L"Desktop",L"Theme",0,path),2);
        barLayout=clipi((int)GetPrivateProfileIntW(L"Desktop",L"Layout",1,path),2);
        barX=(int)GetPrivateProfileIntW(L"Desktop",L"X",unsetPosition,path);
        barY=(int)GetPrivateProfileIntW(L"Desktop",L"Y",unsetPosition,path);
        loadMarker();loadAppearance();
        smoothText=GetPrivateProfileIntW(L"Glass",L"SmoothText",0,path)==1;
        int n=(int)GetPrivateProfileIntW(L"Glass",L"Columns",5,path);
        columns=n>=4&&n<=MaxColumns?n:5;
        expandable=GetPrivateProfileIntW(L"Glass",L"Expandable",1,path)!=0;
        animations=GetPrivateProfileIntW(L"Glass",L"CandidateAnimations",1,path)!=0;
        int legacy=GetPrivateProfileIntW(L"Glass",L"KeyTips",1,path)?1:0;
        int mode=(int)GetPrivateProfileIntW(L"Glass",L"Tail",legacy,path);
        tail=Tail(mode>=0&&mode<=2?mode:legacy);
        GetPrivateProfileStringW(L"Glass",L"CandidateFamily",defaultFamily,family,LF_FACESIZE,path);
        if(!*family)wcscpy(family,defaultFamily);
        int version=GetPrivateProfileIntW(L"Glass",L"Version",1,path);
        bool compact=version>=2;
        wchar_t key[30];
        for(int i=0;i<ParamCount;++i){
            swprintf(key,30,L"Value%d",i);
            if(compact || (i!=Blur && i!=Power && i!=Tone && i!=BoxWidth && i!=TypeSize)){
                int saved=(int)GetPrivateProfileIntW(L"Glass",key,values[i],path);
                // Legacy zero meant "off". Keep it off, with a useful duration for re-enabling.
                if(i==Speed&&saved==0){animations=false;saved=param[Speed].initial;}
                values[i]=(int)limit(float(saved),float(param[i].low),float(param[i].high));
            }
        }
        if(version<4)values[Tone]=param[Tone].initial;
        if(version<3){
            if(values[BoxWidth]==358)values[BoxWidth]=param[BoxWidth].initial;
            if(values[TypeSize]==17)values[TypeSize]=param[TypeSize].initial;
        }
        textMode=(int)limit(float(GetPrivateProfileIntW(L"Glass",L"Contrast",0,path)),0,2);
        for(int i:keyActions){
            swprintf(key,30,L"Action%d",i);
            int v=GetPrivateProfileIntW(L"Keys",key,keys[i],path);
            if((v>0&&v<2048)||((i==OpenEmoji||i==Punctuation)&&v==0))keys[i]=v;
        }
        // Version 5 saved the bare grave key even for untouched defaults.
        // In version 6 it can be an intentional choice and must round-trip.
        const int newPunctuation=defaults[Punctuation].vk;
        if(version<6&&(keys[Punctuation]==VK_OEM_3||keys[Punctuation]==newPunctuation)){
            auto taken=[&](int code){
                for(int i:keyActions)if(i!=Punctuation&&keys[i]==code)return true;
                return false;
            };
            // Respect a different command already assigned the new shortcut.
            // Fall back to the old key only if it too is free.
            keys[Punctuation]=!taken(newPunctuation)?newPunctuation:!taken(VK_OEM_3)?VK_OEM_3:0;
            dirty=true;
        }
        // A pre-existing custom shortcut has priority over a newly added default.
        for(int i:keyActions)if(i!=OpenEmoji&&keys[i]==keys[OpenEmoji])keys[OpenEmoji]=0;
        // Old versions wrote every binding, including the previous Ctrl default.
        if(version<5&&keys[Language]==VK_CONTROL)keys[Language]=VK_SHIFT;
        int pos=(int)GetPrivateProfileIntW(L"Keys",L"ModeCorner",3,path);
        modeCorner=(pos>=0&&pos<=4)?pos:3;
    }
    void save(){
        if(!dirty || !*path)return;
        saveAppearance();
        WritePrivateProfileStringW(L"Glass",L"Version",L"6",path);
        WritePrivateProfileStringW(L"Glass",L"Tail",tail==Tail::Library?L"2":tail==Tail::Hints?L"1":L"0",path);
        WritePrivateProfileStringW(L"Glass",L"KeyTips",tail==Tail::Hints?L"1":L"0",path);
        WritePrivateProfileStringW(L"Glass",L"CandidateFamily",family,path);
        WritePrivateProfileStringW(L"Glass",L"SmoothText",smoothText?L"1":L"0",path);
        WritePrivateProfileStringW(L"Glass",L"Expandable",expandable?L"1":L"0",path);
        WritePrivateProfileStringW(L"Glass",L"CandidateAnimations",animations?L"1":L"0",path);
        wchar_t key[30],value[24];
        swprintf(value,24,L"%d",columns);WritePrivateProfileStringW(L"Glass",L"Columns",value,path);
        swprintf(value,24,L"%d",modeCorner);
        WritePrivateProfileStringW(L"Keys",L"ModeCorner",value,path);
        if(marker==AutoMarker)wcscpy(value,L"auto");
        else swprintf(value,24,L"#%06X",marker);
        WritePrivateProfileStringW(L"Glass",L"MarkerColor",value,path);
        swprintf(value,24,L"%d",material);WritePrivateProfileStringW(L"Glass",L"Style",value,path);
        for(int i=0;i<ParamCount;i++){
            swprintf(key,30,L"Value%d",i);swprintf(value,24,L"%d",values[i]);WritePrivateProfileStringW(L"Glass",key,value,path);
        }
        swprintf(value,24,L"%d",textMode);WritePrivateProfileStringW(L"Glass",L"Contrast",value,path);
        for(int i:keyActions){
            swprintf(key,30,L"Action%d",i);swprintf(value,24,L"%d",keys[i]);WritePrivateProfileStringW(L"Keys",key,value,path);
        }
    }
};
static void keyText(int code,wchar_t* out){
    if(!code){wcscpy(out,L"未设置");return;}
    int k=code&255;
    *out=0;
    if(code&256)wcscat(out,L"Ctrl+");
    if(code&512)wcscat(out,L"Shift+");
    if(code&1024)wcscat(out,L"Alt+");
    const wchar_t* label=nullptr;
    switch(k){
        case VK_CONTROL:label=L"Ctrl";break;case VK_SHIFT:label=L"Shift";break;case VK_ESCAPE:label=L"Esc";break;case VK_LEFT:label=L"←";break;case VK_RIGHT:label=L"→";break;
        case VK_UP:label=L"↑";break;case VK_DOWN:label=L"↓";break;
        case VK_OEM_3:label=L"`";break;
        case VK_OEM_5:label=L"\\";break;case VK_SPACE:label=L"空格";break;
        case VK_OEM_MINUS:label=L"−";break;case VK_OEM_PLUS:label=L"=";break;
        case VK_RETURN:label=L"Enter";break;case VK_TAB:label=L"Tab";break;
        case VK_PRIOR:label=L"PgUp";break;case VK_NEXT:label=L"PgDn";break;
    }
    if(label){wcscat(out,label);return;}
    wchar_t name[36]{};
    if(!GetKeyNameTextW(MapVirtualKeyW(k,MAPVK_VK_TO_VSC)<<16,name,35))swprintf(name,36,L"VK %02X",k);
    wcscat(out,name);
}
struct Spring{
    float x=0,v=0,to=0;
    void set(float f,bool instant=false){to=f;if(instant){x=f;v=0;}}
    bool tick(float dt,float duration){
        if(!duration || (fabsf(to-x)<.022f && fabsf(v)<.28f)){x=to;v=0;return false;}
        float omega=6.3f/duration;
        float a=(x-to),b=v+omega*a;
        float fade=expf(-dt*omega);x=to+(a+b*dt)*fade;v=(v-b*omega*dt)*fade;
        return true;
    }
};
struct Layout{
    float W,H;int mode;

    Box dialog()const{return {(W-754)*.5f,(H-460)*.5f,754,460};}
    Box section(int n)const{
        auto d=dialog();return {d.x+(n==0?18:n==1?120:242),d.y+18,n==1?118.f:98.f,34};
    }
    Box advanced(int i)const{auto d=dialog();return {d.x+346+i*108,d.y+18,104,32};}
    Box quitDialog()const{auto d=dialog();return {d.x+684,d.y+12,48,44};}
    Box wallpaperMenu()const{auto d=dialog();return {d.x+568,d.y+18,108,33};}
    Box centerSettings()const{auto d=dialog();return {d.x+474,d.y+399,109,34};}
    Box glassStyle(int i)const{auto d=dialog();return {d.x+156+102*i,d.y+399,95,34};}
    Box centerToggle()const{auto d=dialog();return {d.x+517,d.y+156,175,34};}
    Box centerPalette(int i)const{auto d=dialog();return {d.x+158+77*i,d.y+303,70,36};}
    Box centerPicker()const{auto d=dialog();return {d.x+558,d.y+303,134,36};}
    Box centerBack()const{auto d=dialog();return {d.x+36,d.y+399,120,36};}
    Box useLiquid()const{auto d=dialog();return {d.x+169,d.y+399,135,36};}
    Box samplePanel()const{auto d=dialog();return {d.x+24,d.y+73,d.w-48,68};}
    Box choice(int i)const{auto d=dialog();return {d.x+170+i*178,d.y+150,167,30};}
    Box fontPick(int i,bool noto)const{
        auto d=dialog();
        if(!noto)return i==0?Box{}:Box{d.x+170+(i-1)*136,d.y+187,129,30};
        return {d.x+170+i*102,d.y+187,95,30};
    }
    Box smoothToggle()const{auto d=dialog();return {d.x+579,d.y+187,115,30};}
    Box autoMarker()const{auto d=dialog();return {d.x+170,d.y+224,76,30};}
    Box markerSwatch(int i)const{auto d=dialog();return {d.x+258+i*40,d.y+224,34,30};}
    Box customMarker()const{auto d=dialog();return {d.x+550,d.y+224,144,30};}
    Box columnChoice(int i)const{auto d=dialog();return {d.x+170+i*68,d.y+355,61,32};}
    Box expandToggle()const{auto d=dialog();return {d.x+528,d.y+355,166,32};}
    Box animationToggle()const{auto b=prefSlide(Speed);return {b.x-120,b.y-4,112,30};}
    Box tailChoice(int index)const{
        auto d=dialog();return {d.x+170+index*126,d.y+399,118,34};
    }
    Box prefSlide(int i)const{
        auto d=dialog();
        if(i>=CenterTransparency)return {d.x+158,d.y+(i==CenterTransparency?205:252),452,26};
        if(onCandidatePage(i))return {d.x+170,d.y+(i==SelectionTransparency?257:i==TypeSize?289:321),454,24};
        if(i==BarTransparency)return {d.x+156,d.y+289,146,22};
        int n=i-(i>BoxWidth?2:0);
        return {d.x+156+(n%2)*365,d.y+153+(n/2)*34,146,22};
    }
    Box launcher(int i)const{auto d=dialog();return {d.x+521+i*104,d.y+343,97,32};}
    Box theme(int i)const{auto d=dialog();return {d.x+156+i*85,d.y+343,78,32};}
    Box corner(int i)const{auto d=dialog();return {d.x+128+i*88,d.y+400,80,34};}
    Box restore()const{auto d=dialog();return {d.x+600,d.y+399,124,36};}
    Box hotkey(int i)const{
        int ordinal=0;
        for(int action:keyActions){
            if(action==i){
                auto d=dialog();return {d.x+178+(ordinal/13)*365,d.y+69+(ordinal%13)*25,180,22};
            }
            ++ordinal;
        }
        return {};
    }
};
