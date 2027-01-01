#pragma once
#include <vector>

#include "../assets/unicode/emoji-data.inc"

// Persisted IDs 0..179 and 1000..1179 keep their original meanings.
// New emoji use a separate namespace, independent of category ordering.
struct Picker {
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
    static constexpr const wchar_t* categories[]={
        L"全部",L"笑脸情感",L"人物手势",L"动物自然",
        L"美食饮料",L"旅行地点",L"活动",L"物品",
        L"表情符号",L"旗帜",L"浅肤色",L"较浅肤色",
        L"中等肤色",L"较深肤色",L"深肤色",L"组合肤色"
    };
    static constexpr int categoryCount=sizeof(categories)/sizeof(*categories);
    static constexpr int faceCount=sizeof(FluentEmoji::order)/sizeof(*FluentEmoji::order);
    static constexpr int symbolCount=sizeof(symbols)/sizeof(*symbols);
    static constexpr int originalCount=180,symbolStart=1000,extraStart=2000;
    static constexpr int cols=9,perPage=36,height=228;
    static_assert(categoryCount==sizeof(FluentEmoji::groups)/sizeof(*FluentEmoji::groups));
    static_assert(symbolStart+symbolCount<=extraStart&&extraStart+faceCount-originalCount<10000);
    enum { Toggle=80,Tab=30,Close=34,Prev=35,Next=36,Category=40,Group=41,Cell=100 };
    int category=0,groupFocus=0;
    bool categoryMenu=false;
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
    static int faceIndex(int id){
        if(id>=0&&id<originalCount)return id;
        return id>=extraStart&&id<extraStart+faceCount-originalCount?id-extraStart+originalCount:-1;
    }
    static int faceId(int n){return n<originalCount?n:extraStart+n-originalCount;}
    static const wchar_t* value(int id){
        int n=faceIndex(id);
        if(n>=0)return FluentEmoji::glyphs+FluentEmoji::glyphsOffset[n];
        return id>=symbolStart&&id<symbolStart+symbolCount?symbols[id-symbolStart]:nullptr;
    }
    static const wchar_t* name(int id){
        int n=faceIndex(id);
        return n<0?L"":FluentEmoji::names+FluentEmoji::namesOffset[n];
    }
    static int findByName(const wchar_t* text){
        if(!text||!*text)return -1;
        int low=0,high=faceCount;
        while(low<high){
            int mid=low+(high-low)/2,id=faceId(FluentEmoji::byName[mid]);
            if(wcscmp(name(id),text)<0)low=mid+1;else high=mid;
        }
        if(low==faceCount)return -1;
        int id=faceId(FluentEmoji::byName[low]);
        return !wcscmp(name(id),text)?id:-1;
    }
    int count()const{
        if(!tab)return category?FluentEmoji::groups[category]-FluentEmoji::groups[category-1]:faceCount;
        return tab==1?symbolCount:tab==2?favorites.count:recent.count;
    }
    int pages()const{return (std::max)(1,(count()+perPage-1)/perPage);}
    int visible()const{return clipi(count()-page*perPage,perPage);}
    int idAt(int cell)const{
        if(categoryMenu||cell<0||cell>=visible())return -1;
        int i=page*perPage+cell;
        if(!tab)return faceId(category?FluentEmoji::order[FluentEmoji::groups[category-1]+i]:i);
        return tab==1?symbolStart+i:tab==2?favorites.ids[i]:recent.ids[i];
    }
    // The inline suggestion needs one tile. An open panel caches only its
    // visible page and drops that storage on close.
    std::vector<unsigned> tiles;
    std::vector<BYTE> layer;
    int cached[perPage]{},edge=0;
    void close(){
        open=categoryMenu=false;hot=-1;edge=0;
        std::vector<unsigned>().swap(tiles);std::vector<BYTE>().swap(layer);
    }
    void ensureLoaded(const wchar_t* path){
        if(!loaded&&path&&*path){
            favorites.load(path,L"Favorites");recent.load(path,L"Recent");loaded=true;
        }
    }
    void show(const wchar_t* path){
        ensureLoaded(path);
        open=true;hot=-1;selection=0;
        if(!count())tab=page=0;
    }
    void switchTo(int which,int number=0){
        categoryMenu=false;tab=clipi(which,3);page=clipi(number,pages()-1);selection=0;hot=-1;
    }
    void cycleCategory(int direction){
        category=(category+categoryCount+direction)%categoryCount;
        switchTo(0);
    }
    bool dismissCategories(){
        if(!categoryMenu)return false;
        categoryMenu=false;hot=-1;return true;
    }
    bool confirmCategory(){
        if(!categoryMenu)return false;
        category=groupFocus;switchTo(0);return true;
    }
    void categoryAction(int code){
        if(tab!=0)return;
        if(code==Category){categoryMenu=!categoryMenu;groupFocus=category;hot=-1;}
        else if(categoryMenu&&code>=Group&&code<Group+categoryCount){
            groupFocus=code-Group;confirmCategory();
        }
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
        if(!value(id))return;
        ensureLoaded(path);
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
        if(code==Prev||code==Next)return {w-(code==Prev?112.f:34.f),194,28,28};
        if(code==Category)return {9,195,84,26};
        if(code>=Group&&code<Group+categoryCount){
            int pos=code-Group;
            return {8+(w-16)/4*(pos%4),45.f+(pos/4)*36,(w-16)/4,36};
        }
        return {9+(code-Tab)*54.f,7,52,30};
    }
    int hit(float w,float x,float y)const{
        for(int i=Tab;i<=Close;i++)if(box(i,w).has(x,y))return i;
        if(!tab&&box(Category,w).has(x,y))return Category;
        if(categoryMenu){
            for(int i=Group;i<Group+categoryCount;i++)if(box(i,w).has(x,y))return i;
            return -1;
        }
        if(pages()>1)for(int i=Prev;i<=Next;i++)if(box(i,w).has(x,y))return i;
        for(int i=0;i<visible();i++)if(box(Cell+i,w).has(x,y))return Cell+i;
        return -1;
    }
    void move(int by){
        if(categoryMenu){
            int delta=by==-cols?-4:by==cols?4:by;
            groupFocus=(groupFocus+categoryCount+delta)%categoryCount;hot=-1;return;
        }
        if(count()==0)return;
        int target=(page*perPage+selection+by%count()+count())%count();
        page=target/perPage;selection=target%perPage;hot=-1;
    }
    void drawFace(Graphics& g,Box b,int i,int id,unsigned fg){
        if(i<0||i>=(open?perPage:1)||faceIndex(id)<0||b.w<1)return;
        float size=open?21.f:limit(floorf(b.w)-1,8,21);
        int n=nearest((size+9)*g.scale);
        size_t need=size_t(n)*n*(open?perPage:1);
        if(edge!=n||tiles.size()!=need){
            edge=n;tiles.resize(need);
            for(int& k:cached)k=-1;
        }
        unsigned* image=tiles.data()+size_t(n)*n*i;
        if(cached[i]!=id&&cached[i]!=-id-2){
            layer.resize(n*n);
            memset(image,0,n*n*sizeof(unsigned));
            auto text=value(id);
            // Segoe may silently reduce England, Scotland and Wales to the
            // same black flag by ignoring the Unicode tag characters.
            bool tagged=text[0]==0xd83c&&text[1]==0xdff4&&text[2]==0xdb40;
            cached[i]=!tagged&&g.type.emojiTile(text,nearest(size*g.scale),n,layer.data(),image)?id:-id-2;
        }
        if(cached[i]!=id){
            // Unsupported ZWJ sequences must not appear as clipped pieces. If
            // Windows lacks the flag, show its two regional indicator letters.
            auto glyph=value(id);wchar_t compact[5]{};
            if(wcslen(glyph)==4&&glyph[0]==0xd83c&&glyph[2]==0xd83c&&
               glyph[1]>=0xdde6&&glyph[1]<=0xddff&&glyph[3]>=0xdde6&&glyph[3]<=0xddff){
                compact[0]=wchar_t(L'A'+glyph[1]-0xdde6);compact[1]=wchar_t(L'A'+glyph[3]-0xdde6);
                g.text(compact,b,13,fg,0,500,1,false,L"Segoe UI");return;
            }
            auto title=name(id);
            if(!wcsncmp(title,L"旗: ",3))title+=3;
            for(int j=0;j<4&&title[j]&&title[j]!=L':';j++)compact[j]=title[j];
            if(wcslen(compact)<=2)g.text(compact,b,12,fg,0,400,1,false,L"Microsoft YaHei UI",true);
            else{
                wchar_t first[]={compact[0],compact[1],0};
                g.text(first,{b.x,b.y+4,b.w,14},10,fg,0,400,1,false,L"Microsoft YaHei UI",true);
                g.text(compact+2,{b.x,b.y+17,b.w,14},10,fg,0,400,1,false,L"Microsoft YaHei UI",true);
            }
            return;
        }
        int x0=nearest((b.x+b.w*.5f)*g.scale)-n/2,y0=nearest(b.mid()*g.scale)-n/2;
        // Inline slots can be narrower than the emoji tile during animation.
        int x1=clipi(g.clip.left-x0,n),x2=clipi((std::min)(int(g.clip.right),g.surface.w)-x0,n);
        int y1=clipi(g.clip.top-y0,n),y2=clipi((std::min)(int(g.clip.bottom),g.used)-y0,n);
        for(int y=y1;y<y2;y++){
            unsigned* line=g.surface.bits+(y0+y)*g.surface.w;
            for(int x=x1;x<x2;x++){
                unsigned src=image[y*n+x];int a=src>>24;
                if(a==255)line[x0+x]=src;
                else if(a){
                    unsigned dst=line[x0+x];
                    auto channel=[&](int shift){return (std::min)(255u,((src>>shift)&255)+(((dst>>shift)&255)*(255-a)+127)/255);};
                    line[x0+x]=0xff000000|(channel(16)<<16)|(channel(8)<<8)|channel(0);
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
        if(!tab){
            auto b=box(Category,w);
            g.fill(b,6,fg,categoryMenu||hot==Category?.10f:.055f);
            g.text(categoryMenu?L"返回":categories[category],{b.x+6,b.y,b.w-23,b.h},12,fg,0,500,1,false,L"Microsoft YaHei UI",true);
            paintIcon(g,Phosphor::caret_down,{b.x+b.w-21,b.y,17,b.h},12,fg);
        }
        g.stroke(12,191,w-12,191,fg,1,.09f);
        if(categoryMenu){
            int focused=hot>=Group&&hot<Group+categoryCount?hot-Group:groupFocus;
            for(int i=0;i<categoryCount;++i){
                auto b=box(Group+i,w);
                if(focused==i||category==i)g.fill({b.x+1,b.y+2,b.w-2,b.h-4},7,fg,focused==i?.11f:.05f);
                g.text(categories[i],b,13,fg,0,category==i?600:400,1,false,L"Microsoft YaHei UI",true);
            }
            g.text(L"方向键选分类 · 回车确认",{102,192,w-110,33},12,muted,-1);
            return;
        }
        int active=hot>=Cell?hot-Cell:selection;
        for(int i=0;i<visible();i++){
            auto b=box(Cell+i,w);int id=idAt(i);
            if(active==i)g.fill({b.x+1,b.y+1,b.w-2,b.h-2},7,fg,.09f);
            if(faceIndex(id)>=0)drawFace(g,b,i,id,fg);
            else g.text(value(id),b,18,fg,0,400,1,false,L"Segoe UI Symbol",true);
            if(tab!=2&&favorites.find(id)>=0)g.dot(b.x+b.w-4,b.y+5,1.7f,fg,.64f);
        }
        if(!count()){
            g.text(tab==2?L"还没有收藏":L"还没有使用记录",{0,83,w,30},15,fg,0,500);
            g.text(tab==2?L"右击任意表情或符号即可收藏":L"最近选过的表情和符号会显示在这里",{0,115,w,24},12,muted);
        }
        int id=idAt(active);
        const wchar_t* hint=id<0?L"Esc 返回候选栏":favorites.find(id)>=0?L"单击插入 · 右击取消收藏":
            favorites.count==perPage?L"收藏已满 · 请先取消一项":L"单击插入 · 右击收藏";
        float left=tab?14.f:102.f;
        if(!tab)hint=favorites.find(id)>=0?L"右击取消收藏":favorites.count==perPage?L"收藏已满":L"右击收藏";
        if(id>=0&&faceIndex(id)>=0&&(hot>=Cell||cached[active]==-id-2))hint=name(id);
        g.text(hint,{left,192,w-left-(pages()>1?113.f:12.f),33},12,muted,-1,400,1,false,L"Microsoft YaHei UI",true);
        if(pages()>1){
            wchar_t counter[20];swprintf(counter,20,L"%d / %d",page+1,pages());
            g.text(counter,{w-85,194,53,28},11,muted,0,400,1,false,L"Segoe UI");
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
