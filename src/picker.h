#pragma once
#include <vector>

// IDs are persisted in the user's profile. Append new entries within each
// group without reordering it. No text from the document is stored here.
struct Picker {
    static constexpr const wchar_t* faces[]={
        L"😀",L"😃",L"😄",L"😁",L"😆",L"😅",L"😂",L"🤣",L"🥲",
        L"😊",L"😇",L"🙂",L"🙃",L"😉",L"😌",L"😍",L"🥰",L"😘",
        L"😋",L"😜",L"🤪",L"🤗",L"🤭",L"🤫",L"🤔",L"🫡",L"😎",
        L"🥺",L"😭",L"😱",L"😤",L"😡",L"🤯",L"😴",L"🫠",L"🥳",
        L"😏",L"😒",L"😔",L"😞",L"😢",L"😥",L"😓",L"😰",L"😨",
        L"😳",L"😬",L"😶",L"🙄",L"🤥",L"🤤",L"🥱",L"🤧",L"😷",
        L"🤒",L"🤕",L"🤑",L"🤓",L"🧐",L"🤨",L"🤩",L"😵",L"🤮",
        L"🤡",L"👻",L"💀",L"👽",L"🤖",L"💩",L"😈",L"😹",L"😻",
        L"👍",L"👎",L"👌",L"✌️",L"🤞",L"🤟",L"🤙",L"👏",L"🙌",
        L"🤝",L"🙏",L"💪",L"👊",L"👋",L"🤦",L"🤷",L"💅",L"✍️",
        L"👀",L"👁️",L"👄",L"🧠",L"🫶",L"👇",L"👉",L"👈",L"☝️",
        L"❤️",L"🧡",L"💛",L"💚",L"💙",L"💜",L"🖤",L"🤍",L"💔",
        L"💕",L"💖",L"💗",L"💓",L"💞",L"💘",L"💋",L"🌹",L"🌸",
        L"🌷",L"🌻",L"🌼",L"🍀",L"🌱",L"🌈",L"☀️",L"🌙",L"⭐",
        L"✨",L"⚡",L"🔥",L"💥",L"💯",L"🎉",L"🎊",L"🎁",L"🎈",
        L"💤",L"💬",L"💡",L"✅",L"❌",L"❗",L"❓",L"🚀",L"🏆",
        L"🐱",L"🐶",L"🐭",L"🐹",L"🐰",L"🦊",L"🐻",L"🐼",L"🐨",
        L"🐯",L"🦁",L"🐷",L"🐸",L"🐵",L"🐔",L"🐧",L"🐥",L"🦆",
        L"🐝",L"🦋",L"🐢",L"🐳",L"🐟",L"🦄",L"🐾",L"🍎",L"🍊",
        L"🍉",L"🍓",L"🍒",L"🍰",L"🍔",L"🍕",L"🍜",L"☕",L"🍻",
    };
    static constexpr const wchar_t* symbols[]={
        L"，",L"。",L"、",L"；",L"：",L"？",L"！",L"…",L"～",
        L"“",L"”",L"‘",L"’",L"（",L"）",L"【",L"】",L"·",
        L"《",L"》",L"〈",L"〉",L"「",L"」",L"『",L"』",L"—",
        L"〔",L"〕",L"〖",L"〗",L"〝",L"〞",L"﹏",L"／",L"＼",
        L"←",L"↑",L"→",L"↓",L"↔",L"↕",L"↖",L"↗",L"↘",
        L"↙",L"⇒",L"⇔",L"⇧",L"⇩",L"↩",L"↪",L"⏎",L"⌘",
        L"★",L"☆",L"♡",L"♥",L"♣",L"♠",L"♦",L"♪",L"♫",
        L"●",L"○",L"◎",L"◇",L"◆",L"■",L"□",L"▲",L"△",
        L"＋",L"−",L"×",L"÷",L"＝",L"≠",L"≈",L"≤",L"≥",
        L"±",L"∓",L"∞",L"√",L"∑",L"∏",L"∫",L"π",L"∆",
        L"∈",L"∉",L"⊂",L"⊃",L"∩",L"∪",L"∅",L"∀",L"∃",
        L"∠",L"⊥",L"∥",L"∴",L"∵",L"∝",L"∂",L"∇",L"≡",
        L"￥",L"¥",L"$",L"€",L"£",L"¢",L"₩",L"₽",L"₹",
        L"°",L"℃",L"℉",L"％",L"‰",L"㎡",L"㎏",L"㎝",L"㎞",
        L"©",L"®",L"™",L"§",L"№",L"①",L"②",L"③",L"④",
        L"⑤",L"⑥",L"⑦",L"⑧",L"⑨",L"⑩",L"✓",L"✗",L"※",
        L"α",L"β",L"γ",L"δ",L"ε",L"ζ",L"η",L"θ",L"ι",
        L"κ",L"λ",L"μ",L"ν",L"ξ",L"ο",L"ρ",L"σ",L"τ",
        L"υ",L"φ",L"χ",L"ψ",L"ω",L"Γ",L"Δ",L"Θ",L"Λ",
        L"Ξ",L"Π",L"Σ",L"Φ",L"Ω",L"²",L"³",L"½",L"¼",
    };
    static constexpr int faceCount=sizeof(faces)/sizeof(*faces),symbolCount=sizeof(symbols)/sizeof(*symbols);
    static constexpr int symbolStart=1000, cols=9, perPage=36, height=228;
    enum { Toggle=80,Tab=30,Close=34,Prev=35,Next=36,Cell=100 };
    bool open=false,loaded=false;
    int tab=0,page=0,hot=-1,selection=0;
    struct List {
        int ids[perPage]{},count=0;
        int find(int id)const{
            for(int i=0;i<count;i++)if(ids[i]==id)return i;
            return -1;
        }
        void remove(int at){
            if(at<0||at>=count)return;
            --count;for(int i=at;i<count;i++)ids[i]=ids[i+1];
        }
        void front(int id){
            remove(find(id));
            if(count<perPage)count++;
            for(int i=count-1;i>0;--i)ids[i]=ids[i-1];
            ids[0]=id;
        }
        void load(const wchar_t* path,const wchar_t* key){
            wchar_t buf[256]{};
            GetPrivateProfileStringW(L"Picker",key,L"",buf,256,path);
            for(wchar_t* p=buf;*p&&count<perPage;){
                wchar_t* e=nullptr;long id=wcstol(p,&e,10);
                if(e==p||(*e&&*e!=L','))break;
                if(value(id)&&find(id)<0)ids[count++]=id;
                p=*e?e+1:e;
            }
        }
        void save(const wchar_t* path,const wchar_t* key)const{
            if(!path||!*path)return;
            wchar_t buf[256]{};int used=0;
            for(int i=0;i<count;i++)used+=swprintf(buf+used,256-used,L"%d,",ids[i]);
            WritePrivateProfileStringW(L"Picker",key,buf,path);
        }
    } favorites,recent;
    static const wchar_t* value(int id){
        if(id>=0&&id<faceCount)return faces[id];
        return id>=symbolStart&&id<symbolStart+symbolCount?symbols[id-symbolStart]:nullptr;
    }
    int count()const{return tab==0?faceCount:tab==1?symbolCount:tab==2?favorites.count:recent.count;}
    int pages()const{return (std::max)(1,(count()+perPage-1)/perPage);}
    int visible()const{return clipi(count()-page*perPage,perPage);}
    int idAt(int cell)const{
        if(cell<0||cell>=visible())return -1;
        int i=page*perPage+cell;
        return tab==0?i:tab==1?symbolStart+i:tab==2?favorites.ids[i]:recent.ids[i];
    }
    // Only the current page has color tiles. Drop all of them on close.
    std::vector<unsigned> tiles;
    std::vector<BYTE> layer;
    int cached[perPage]{},edge=0;
    void close(){
        open=false;hot=-1;edge=0;
        std::vector<unsigned>().swap(tiles);std::vector<BYTE>().swap(layer);
    }
    void show(const wchar_t* path){
        if(!loaded&&path&&*path){
            favorites.load(path,L"Favorites");recent.load(path,L"Recent");loaded=true;
        }
        open=true;hot=-1;selection=0;
        if(!count())tab=page=0;
    }
    void switchTo(int which,int number=0){
        tab=clipi(which,3);page=clipi(number,pages()-1);selection=0;hot=-1;
    }
    bool favorite(int cell,const wchar_t* path){
        int id=idAt(cell);if(id<0)return false;
        int pos=favorites.find(id);
        if(pos>=0)favorites.remove(pos);
        else if(favorites.count<perPage)favorites.front(id);
        else return false;
        favorites.save(path,L"Favorites");
        selection=clipi(selection,(std::max)(0,visible()-1));
        return true;
    }
    void used(int id,const wchar_t* path){
        if(recent.find(id)==0)return;
        recent.front(id);recent.save(path,L"Recent");
    }
    Box box(int code,float w)const{
        if(code>=Cell){
            float dx=(w-16)/cols;int i=code-Cell;
            float a=roundf(dx*(i%cols)),b=roundf(dx*(i%cols+1));
            return {8+a,45.f+(i/cols)*36,b-a,36};
        }
        if(code==Close)return {w-38,7,30,30};
        if(code==Prev||code==Next)return {w-(code==Prev?96.f:34.f),194,28,28};
        return {9+(code-Tab)*54.f,7,52,30};
    }
    int hit(float w,float x,float y)const{
        for(int i=Tab;i<=Next;i++)if(box(i,w).has(x,y))return i;
        for(int i=0;i<visible();i++)if(box(Cell+i,w).has(x,y))return Cell+i;
        return -1;
    }
    void move(int by){
        if(count()==0)return;
        int target=(page*perPage+selection+count()+by)%count();
        page=target/perPage;selection=target%perPage;hot=-1;
    }
    void drawFace(Graphics& g,Box b,int i,int id,unsigned fg){
        int n=nearest(30*g.scale);
        if(edge!=n){
            edge=n;tiles.resize(size_t(n)*n*perPage);
            for(int& k:cached)k=-1;
        }
        unsigned* image=tiles.data()+size_t(n)*n*i;
        if(cached[i]!=id&&cached[i]!=-id-2){
            layer.resize(n*n);
            memset(image,0,n*n*sizeof(unsigned));
            cached[i]=g.type.emojiTile(value(id),nearest(21*g.scale),n,layer.data(),image)?id:-id-2;
        }
        if(cached[i]!=id){
            g.text(value(id),b,20,fg,0,400,1,false,L"Segoe UI Emoji",true);return;
        }
        int x0=nearest((b.x+b.w*.5f)*g.scale)-n/2,y0=nearest(b.mid()*g.scale)-n/2;
        if(x0<0||y0<0||x0+n>g.surface.w||y0+n>g.used)return;
        for(int y=0;y<n;y++){
            unsigned* line=g.surface.bits+(y0+y)*g.surface.w+x0;
            for(int x=0;x<n;x++){
                unsigned src=image[y*n+x];int a=src>>24;
                if(a==255)line[x]=src;
                else if(a){
                    unsigned dst=line[x];
                    auto channel=[&](int shift){return (std::min)(255u,((src>>shift)&255)+(((dst>>shift)&255)*(255-a)+127)/255);};
                    line[x]=0xff000000|(channel(16)<<16)|(channel(8)<<8)|channel(0);
                }
            }
        }
    }
    void draw(Graphics& g,float w,bool dark){
        unsigned fg=dark?0xFAFAFA:0x202020,muted=dark?0xBABABA:0x646464;
        unsigned paper=dark?0x242424:0xFAFAFA;
        g.clear(0xff000000|paper,height);
        const wchar_t* labels[]={L"表情",L"符号",L"收藏",L"最近"};
        for(int i=0;i<4;i++){
            Box b=box(Tab+i,w);
            if(i==tab||hot==Tab+i)g.fill(b,8,fg,i==tab?.10f:.05f);
            g.text(labels[i],b,14,i==tab?fg:muted,0,i==tab?600:400,1,false,L"Microsoft YaHei UI",true);
        }
        Box cross=box(Close,w);
        if(hot==Close)g.fill(cross,7,fg,.07f);
        paintIcon(g,Phosphor::x,cross,15,muted);
        g.stroke(12,42,w-12,42,fg,1,.09f);
        int active=hot>=Cell?hot-Cell:selection;
        for(int i=0;i<visible();i++){
            auto b=box(Cell+i,w);int id=idAt(i);
            if(active==i)g.fill({b.x+1,b.y+1,b.w-2,b.h-2},7,fg,.09f);
            if(id<symbolStart)drawFace(g,b,i,id,fg);
            else g.text(value(id),b,18,fg,0,400,1,false,L"Segoe UI Symbol",true);
            if(tab!=2&&favorites.find(id)>=0)g.dot(b.x+b.w-4,b.y+5,1.7f,fg,.64f);
        }
        if(!count()){
            g.text(tab==2?L"还没有收藏":L"还没有使用记录",{0,83,w,30},15,fg,0,500);
            g.text(tab==2?L"右击任意表情或符号即可收藏":L"最近选过的表情和符号会显示在这里",{0,115,w,24},12,muted);
        }
        g.stroke(12,191,w-12,191,fg,1,.09f);
        int id=idAt(active);
        const wchar_t* hint=id<0?L"Esc 返回候选栏":favorites.find(id)>=0?L"单击插入 · 右击取消收藏":
            favorites.count==perPage?L"收藏已满 · 请先取消一项":L"单击插入 · 右击收藏";
        g.text(hint,{14,192,w-112,33},12,muted,-1);
        if(pages()>1){
            wchar_t counter[20];swprintf(counter,20,L"%d / %d",page+1,pages());
            g.text(counter,{w-69,194,36,28},12,muted,0,400,1,false,L"Segoe UI");
            for(int which:{Prev,Next}){
                auto b=box(which,w);
                bool enabled=which==Prev?page>0:page+1<pages();
                if(hot==which&&enabled)g.fill(b,6,fg,.08f);
                unsigned c=enabled?fg:dark?0x555555:0xC2C2C2;
                if(which==Prev)paintIcon(g,Phosphor::caret_left_fill,b,13.5f,c);
                else paintIcon(g,Phosphor::caret_right_fill,b,13.5f,c);
            }
        }
    }
};
