#include "../src/renderer.h"
#include "../src/vector_icon.h"
#include "../src/picker.h"
#include <set>
#include <string>
#define REQUIRE(x) do{if(!(x)){printf("EMOJI_FAIL %d %s\n",__LINE__,#x);return 1;}}while(0)
int main(){
    wchar_t test[8]{};
    REQUIRE(GetEnvironmentVariableW(L"FLUENT_LITE_ISOLATED_TEST",test,8)==1&&test[0]==L'1');
    Picker p;
    p.show(nullptr);
    REQUIRE(p.faceCount==3972&&p.count()==p.faceCount&&p.pages()==111);
    REQUIRE(!wcscmp(p.value(0),L"😀")&&!wcscmp(p.value(179),L"🍻"));
    REQUIRE(!wcscmp(p.value(1000),L"，")&&!wcscmp(p.value(1179),L"¼"));
    REQUIRE(!p.value(-1)&&!p.value(180)&&!p.value(1180)&&!p.value(1999)&&!p.value(9999));
    REQUIRE(p.findByName(nullptr)==-1&&p.findByName(L"")==-1&&p.findByName(L"非表情词条")==-1);
    std::set<std::wstring> all;
    std::set<int> groups;
    int family=-1,flag=-1,skin=-1,maxUnits=0;
    for(int page=0;page<p.pages();page++){
        p.switchTo(0,page);
        for(int i=0;i<p.visible();i++){
            int id=p.idAt(i);auto v=p.value(id);
            REQUIRE(id>=0&&v&&*v&&all.insert(v).second&&*p.name(id));
            REQUIRE(p.faceIndex(id)==page*p.perPage+i);
            REQUIRE(!wcscmp(p.name(p.findByName(p.name(id))),p.name(id)));
            maxUnits=(std::max)(maxUnits,int(wcslen(v)));
            if(!wcscmp(v,L"👨‍👩‍👧‍👦"))family=id;
            if(!wcscmp(v,L"🇨🇳"))flag=id;
            if(!wcscmp(v,L"👍🏽"))skin=id;
        }
        REQUIRE(p.idAt(p.visible())<0);
    }
    REQUIRE(maxUnits==15&&family>=0&&flag>=0&&skin>=0);
    p.move(-p.page*p.perPage);REQUIRE(p.page==0&&p.selection==0);
    p.move(-1);REQUIRE(p.page==110&&p.selection==11);p.move(1);
    REQUIRE(p.page==0&&p.selection==0);
    for(int group=1;group<p.categoryCount;group++){
        p.categoryAction(Picker::Category);REQUIRE(p.categoryMenu&&p.idAt(0)<0);
        REQUIRE(!p.favorite(0,nullptr));
        auto b=p.box(Picker::Group+group,300);
        int code=p.hit(300,b.x+3,b.y+3);
        REQUIRE(code==Picker::Group+group);
        p.categoryAction(code);REQUIRE(!p.categoryMenu&&p.category==group&&p.count()>0);
        for(int page=0;page<p.pages();page++){
            p.switchTo(0,page);
            for(int i=0;i<p.visible();i++)REQUIRE(groups.insert(p.idAt(i)).second);
        }
    }
    REQUIRE(groups.size()==p.faceCount);
    p.cycleCategory(1);REQUIRE(!p.category);
    p.categoryAction(Picker::Category);p.move(p.cols);p.move(1);REQUIRE(p.confirmCategory()&&p.category==5);
    p.categoryAction(Picker::Category);p.move(-1);REQUIRE(p.dismissCategories()&&p.category==5);
    p.cycleCategory(-1);REQUIRE(p.category==4&&!p.page&&!p.selection);
    p.close();
    wchar_t tmp[MAX_PATH]{},path[MAX_PATH]{};
    DWORD n=GetTempPathW(MAX_PATH,tmp);
    REQUIRE(n&&n<MAX_PATH-14&&GetTempFileNameW(tmp,L"fle",0,path));
    REQUIRE(WritePrivateProfileStringW(L"Picker",L"Recent",L"0,1000,179,",path));
    REQUIRE(WritePrivateProfileStringW(L"Picker",L"Favorites",L"179,1000,",path));
    Picker stored;stored.used(family,path);stored.used(skin,path);stored.show(path);
    stored.switchTo(3);REQUIRE(stored.count()==5&&stored.idAt(1)==family&&stored.idAt(3)==1000);
    REQUIRE(stored.favorite(0,path)&&stored.favorite(1,path));
    stored.used(flag,path);stored.close();
    Picker fresh;fresh.show(path);fresh.switchTo(2);
    REQUIRE(fresh.count()==4&&fresh.idAt(0)==family&&fresh.idAt(1)==skin&&fresh.idAt(2)==179&&fresh.idAt(3)==1000);
    fresh.move(-Picker::cols);REQUIRE(fresh.selection>=0&&fresh.selection<fresh.visible());
    fresh.switchTo(3);REQUIRE(fresh.count()==6&&fresh.idAt(0)==flag);
    REQUIRE(DeleteFileW(path));
    REQUIRE(SUCCEEDED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)));
    Graphics g;
    REQUIRE(g.resize(340,228,96));g.clear(0xffffffff,228);
    p.drawFace(g,{4,4,36,36},0,0,0x222222);
    REQUIRE(!p.open&&p.tiles.size()==size_t(p.edge)*p.edge&&p.edge>0);
    g.clear(0xffffffff,228);g.clip.left=12;g.clip.right=24;
    p.drawFace(g,{13,4,12,28},0,0,0x222222);
    int narrow=0;
    for(int y=0;y<40;++y)for(int x=0;x<44;++x){
        if(g.surface.bits[y*g.surface.w+x]==0xffffffffu)continue;
        ++narrow;REQUIRE(x>=12&&x<24);
    }
    REQUIRE(narrow>0);g.fullClip();
    p.show(nullptr);p.draw(g,340,false);
    REQUIRE(p.tiles.size()==size_t(p.perPage)*p.edge*p.edge);
    p.close();
    for(int dpi:{96,120,144,192}){
        for(int width:{300,340}){
            REQUIRE(g.resize(MulDiv(width,dpi,96),MulDiv(p.height,dpi,96),float(dpi)));
            p.category=0;p.switchTo(0);p.show(nullptr);
            for(int group=1;group<p.categoryCount;++group){
                p.categoryAction(Picker::Category);p.draw(g,float(width),group%2);
                auto b=p.box(Picker::Category,float(width));
                REQUIRE(p.hit(float(width),b.x+10,b.y+10)==Picker::Category);
                p.categoryAction(Picker::Group+group);p.draw(g,float(width),group%2);
                for(int j=0;j<p.visible();j++)REQUIRE(p.cached[j]==p.idAt(j)||p.cached[j]==-p.idAt(j)-2);
                REQUIRE(p.tiles.size()==size_t(p.perPage)*p.edge*p.edge);
            }
            p.close();REQUIRE(!p.tiles.capacity()&&!p.layer.capacity());
        }
    }
    // Missing color-font coverage can be reported as a successful draw.
    // Exercise every physical tile so silent blank cells are not missed.
    int fallback=0;
    REQUIRE(g.resize(340,228,96));p.category=0;p.switchTo(0);p.show(nullptr);
    for(int pg=0;pg<p.pages();++pg){
        p.switchTo(0,pg);p.draw(g,340,false);
        for(int i=0;i<p.visible();++i){
            if(p.cached[i]<0)++fallback;
            Box b=p.box(p.Cell+i,340);int ink=0;
            auto ground=g.surface.bits[(int(b.y)+4)*g.surface.w+int(b.x)+5];
            for(int y=int(b.y)+4;y<int(b.y+b.h)-4;y++)
                for(int x=int(b.x)+4;x<int(b.x+b.w)-4;x++)
                    if(g.surface.bits[y*g.surface.w+x]!=ground)++ink;
            REQUIRE(ink>=4);
        }
    }
    printf("EMOJI_RENDER_OK %d visible, %d fallback labels\n",p.faceCount,fallback);
    p.close();
    CoUninitialize();
    puts("EMOJI_CATALOG_OK 3972 entries, 16 groups, legacy IDs, labels, category controls, UTF-16, recent + favorites, 4 DPIs");
    return 0;
}
