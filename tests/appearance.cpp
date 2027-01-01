#include "../src/renderer.h"
#include "../src/desktop.h"
#include "../src/indicator.h"
#include "../src/widget.h"
#include <wincodec.h>
// This binary is built with optimization, including on Zig targets that set
// NDEBUG. Keep validation active independently of the CRT's assert settings.
#define REQUIRE(expr) do { if(!(expr)){fprintf(stderr,"FAIL %d: %s\n",__LINE__,#expr);exit(9);} }while(0)

// Exercise the production layout, glyph rasterizer and hit regions off screen.
// The light neutral surface here stands in for the OS-composited Mica backdrop.
struct Fixture : Desktop {
    int clicked=-1;
    void commandFromMouse(int action)override{clicked=action;}
    void toggleExpanded()override{expanded=!expanded;layoutStrip(true);}
    void closeSettings()override{}
};
static void save(IWICImagingFactory* factory, Fixture& v, const wchar_t* path){
    IWICStream* stream=nullptr;
    IWICBitmapEncoder* encoder=nullptr;
    IWICBitmapFrameEncode* frame=nullptr;
    auto& image=v.g.surface;
    int w=image.w,h=v.g.used,rad=v.physical(16);
    HRGN mask=CreateRoundRectRgn(0,0,w+1,h+1,rad,rad);
    for(int y=0;y<h;y++)for(int x=0;x<w;x++)
        if(!PtInRegion(mask,x,y))image.bits[y*w+x]=0;
    DeleteObject(mask);
    auto ok=[](HRESULT hr){if(FAILED(hr)){printf("WIC failed %lx\n",hr);exit(1);}};
    ok(factory->CreateStream(&stream));
    ok(stream->InitializeFromFilename(path,GENERIC_WRITE));
    ok(factory->CreateEncoder(GUID_ContainerFormatPng,nullptr,&encoder));
    ok(encoder->Initialize(stream,WICBitmapEncoderNoCache));
    ok(encoder->CreateNewFrame(&frame,nullptr));
    ok(frame->Initialize(nullptr));
    ok(frame->SetSize(w,h));
    WICPixelFormatGUID fmt=GUID_WICPixelFormat32bppBGRA;
    ok(frame->SetPixelFormat(&fmt));
    ok(frame->WritePixels(h,w*4,w*h*4,(BYTE*)image.bits));
    ok(frame->Commit());ok(encoder->Commit());
    frame->Release();encoder->Release();stream->Release();
}
// Check the actual cached alpha values, not a separate copy of the sampler.
// Effective bar thickness is the integrated coverage along the center column.
static void checkStrokes(Fixture& v){
    auto& g=v.g;auto& r=g.type.candidates;
    auto face=v.pref.defaultFamily;
    auto m=g.mask(L"三",16,400,false,face,true);
    REQUIRE(m&&m->alpha&&m->w==v.physical(16)+2);
    float stroke[3]{};int count=0;bool inside=false;
    for(int y=0;y<m->h;y++){
        BYTE a=m->alpha[y*m->w+m->w/2];
        if(!a){inside=false;continue;}
        if(!inside){++count;inside=true;}
        REQUIRE(count<=3);
        stroke[count-1]+=a/255.f;
    }
    REQUIRE(count==3);
    auto q=r.policy.samples;
    if(v.pref.hasNoto()){
        REQUIRE(q==3);
        float lo=fminf(stroke[0],fminf(stroke[1],stroke[2]));
        float hi=fmaxf(stroke[0],fmaxf(stroke[1],stroke[2]));
        REQUIRE(hi-lo<.25f);
    }
    printf("STROKES_OK dpi=%d sampling=%dx thickness=%.3f/%.3f/%.3f\n",
           v.dpi,q,stroke[0],stroke[1],stroke[2]);
    const int tiles=r.tiles;
    REQUIRE(g.mask(L"三",16,400,false,face,true)==m&&r.tiles==tiles);
    REQUIRE(g.mask(L"三",16,400,false,face)!=m);
    if(!v.pref.hasNoto()||v.dpi!=120)return;
    wchar_t phrase[41]{};
    for(int i=0;i<40;i++)phrase[i]=L'三';
    auto longRun=g.mask(phrase,16,400,false,face,true);
    REQUIRE(longRun&&r.tiles>tiles+1&&longRun->h==m->h&&longRun->w==802);
    for(int i=0;i<40;i++)for(int y=0;y<m->h;++y){
        const BYTE* row=longRun->alpha+y*longRun->w+1+i*20;
        REQUIRE(!memcmp(row,m->alpha+y*m->w+1,20));
    }
    auto before=r.supersampled;
    REQUIRE(g.mask(L"输入法",16,400,false,L"Microsoft YaHei UI",true));
    REQUIRE(r.supersampled>before&&r.policy.samples==3);
    auto emoji=g.mask(L"🌸",16,400,false,face,true);
    REQUIRE(emoji&&emoji->alpha);
    int ink=0;for(int i=0;i<emoji->w*emoji->h;++i)ink+=emoji->alpha[i]>0;
    REQUIRE(ink>10);
    printf("FONT_MATCH_OK Noto=3x YaHeiUI=1x tile_bytes=%d fallback_emoji_ink=%d\n",r.capacity,ink);
}
static void checkPunctuationKeys(){
    static_assert(Punctuation==19);
    constexpr int chord=256|VK_OEM_3;
    Options p;p.init(true);
    REQUIRE(p.keys[Punctuation]==chord);
    wchar_t title[64]{};keyText(chord,title);
    REQUIRE(!wcscmp(title,L"Ctrl+`"));
    wchar_t folder[MAX_PATH]{};DWORD n=GetTempPathW(MAX_PATH,folder);
    REQUIRE(n&&n<MAX_PATH-14&&GetTempFileNameW(folder,L"key",0,p.path));
    auto version5=[&](){REQUIRE(WritePrivateProfileStringW(L"Glass",L"Version",L"5",p.path));};
    auto assign=[&](int action,int code){
        wchar_t key[30],value[24];
        swprintf(key,30,L"Action%d",action);swprintf(value,24,L"%d",code);
        REQUIRE(WritePrivateProfileStringW(L"Keys",key,value,p.path));
    };
    auto reload=[&](){p.reset(true);p.dirty=false;p.readProfile();};
    version5();assign(Punctuation,VK_OEM_3);reload();
    REQUIRE(p.keys[Punctuation]==chord&&p.dirty);
    p.save();REQUIRE(GetPrivateProfileIntW(L"Glass",L"Version",0,p.path)==6);
    p.keys[Punctuation]=VK_OEM_3;p.dirty=true;p.save();reload();
    REQUIRE(p.keys[Punctuation]==VK_OEM_3);
    version5();assign(Punctuation,256|VK_F8);reload();
    REQUIRE(p.keys[Punctuation]==(256|VK_F8));
    version5();assign(Punctuation,VK_OEM_3);assign(OpenEmoji,chord);reload();
    REQUIRE(p.keys[Punctuation]==VK_OEM_3&&p.keys[OpenEmoji]==chord);
    REQUIRE(WritePrivateProfileStringW(L"Keys",L"Action19",nullptr,p.path));
    reload();REQUIRE(p.keys[Punctuation]==VK_OEM_3&&p.keys[OpenEmoji]==chord);
    assign(Translate,VK_OEM_3);reload();
    REQUIRE(!p.keys[Punctuation]&&p.keys[OpenEmoji]==chord&&p.keys[Translate]==VK_OEM_3);
    p.save();reload();REQUIRE(!p.keys[Punctuation]);
    p.resetSection(2);REQUIRE(p.keys[Punctuation]==chord);
    REQUIRE(DeleteFileW(p.path));
    puts("PUNCTUATION_PREFS_OK Ctrl+grave default, migration, collision, explicit rebind, reset");
}
static void checkMarkerPersistence(){
    checkPunctuationKeys();
    wchar_t dir[MAX_PATH]{};DWORD n=GetTempPathW(MAX_PATH,dir);
    REQUIRE(n&&n<MAX_PATH-14);
    Options a;a.init(true);
    REQUIRE(GetTempFileNameW(dir,L"flt",0,a.path));
    REQUIRE(a.values[SelectionTransparency]==86);
    REQUIRE(a.markerColor(false)==0x303030&&a.markerColor(true)==0xF0F0F0);
    REQUIRE(Desktop::swapRedBlue(0x12ABEF)==RGB(0x12,0xAB,0xEF));
    for(unsigned color:{0x12ABEFu,0u,0xFFFFFFu,AutoMarker}){
        a.values[SelectionTransparency]=color==0?0:color==AutoMarker?100:63;
        a.dirty=false;a.setMarker(color);REQUIRE(a.dirty);a.save();
        Options b;b.init(true);wcscpy(b.path,a.path);b.readProfile();
        REQUIRE(b.values[SelectionTransparency]==a.values[SelectionTransparency]);
        REQUIRE(b.marker==color);
        if(color!=AutoMarker)REQUIRE(b.markerColor(false)==color&&b.markerColor(true)==color);
    }
    REQUIRE(WritePrivateProfileStringW(L"Glass",L"Value10",nullptr,a.path));
    Options previous;previous.init(true);wcscpy(previous.path,a.path);previous.readProfile();
    REQUIRE(previous.values[SelectionTransparency]==86);
    for(auto bad:{L"#11223344",L"#BBB",L"#zzfffe",L""}){
        REQUIRE(WritePrivateProfileStringW(L"Glass",L"MarkerColor",bad,a.path));
        a.marker=0;a.loadMarker();REQUIRE(a.marker==AutoMarker);
    }
    REQUIRE(previous.keys[Language]==VK_SHIFT&&previous.modeCorner==3);
    REQUIRE(WritePrivateProfileStringW(L"Glass",L"Version",L"4",a.path));
    REQUIRE(WritePrivateProfileStringW(L"Keys",L"Action18",L"17",a.path));
    REQUIRE(WritePrivateProfileStringW(L"Keys",L"Action14",L"854",a.path));
    REQUIRE(WritePrivateProfileStringW(L"Keys",L"Action15",L"841",a.path));
    REQUIRE(WritePrivateProfileStringW(L"Keys",L"Action16",L"848",a.path));
    previous.readProfile();REQUIRE(previous.keys[Language]==VK_SHIFT);
    REQUIRE(!previous.keys[Switch]&&!previous.keys[Background]&&!previous.keys[Settings]);
    REQUIRE(previous.keys[OpenEmoji]==(768|'E'));
    previous.keys[OpenEmoji]=256|VK_F8;
    previous.keys[Language]=VK_CONTROL;previous.modeCorner=0;previous.dirty=true;previous.save();
    Options latest;latest.init(true);wcscpy(latest.path,a.path);latest.readProfile();
    REQUIRE(latest.keys[Language]==VK_CONTROL&&latest.modeCorner==0);
    REQUIRE(latest.keys[OpenEmoji]==(256|VK_F8));
    REQUIRE(!latest.widget&&latest.barLayout==1&&latest.barTheme==0);
    REQUIRE(latest.values[BarTransparency]==0);
    REQUIRE(!latest.smoothText&&latest.columns==5&&latest.expandable);
    latest.smoothText=true;latest.columns=8;latest.expandable=false;
    latest.centerMode(true);latest.centerColor=0x265BE7;
    latest.values[CenterTransparency]=83;latest.values[CenterBlur]=27;
    wcscpy(latest.wallpaper,L"C:\\Pictures\\测试 かな 背景.png");latest.cropX=134;latest.cropY=808;
    latest.values[BarTransparency]=37;latest.dirty=true;latest.save();
    latest.barLayout=2;latest.barTheme=1;
    latest.widget=true;latest.barX=-960;latest.barY=321;latest.saveLauncher();
    Options restored;restored.init(true);wcscpy(restored.path,a.path);restored.readProfile();
    REQUIRE(restored.barLayout==2&&restored.barTheme==1);
    REQUIRE(restored.values[BarTransparency]==37);
    REQUIRE(restored.centerIndependent&&restored.centerColor==0x265BE7);
    REQUIRE(restored.values[CenterBlur]==27&&restored.values[CenterTransparency]==83);
    REQUIRE(!wcscmp(latest.wallpaper,restored.wallpaper)&&restored.cropX==134&&restored.cropY==808);
    restored.centerMode(false);restored.centerMode(true);REQUIRE(restored.values[CenterBlur]==27);
    restored.resetSection(3);REQUIRE(!restored.centerIndependent&&restored.centerColor==AutoMarker);
    REQUIRE(restored.smoothText&&restored.columns==8&&!restored.expandable);
    restored.resetSection(0);REQUIRE(restored.values[BarTransparency]==37);
    REQUIRE(!restored.smoothText&&restored.columns==5&&restored.expandable);
    restored.resetSection(1);REQUIRE(restored.values[BarTransparency]==0);
    REQUIRE(restored.widget&&restored.barX==-960&&restored.barY==321);
    auto point=QuickBar::clamp({-1920,-100,0,980},300,50,{400,1200});
    REQUIRE(point.x==-300&&point.y==930);
    for(auto tail:{Tail::Hints,Tail::Hidden,Tail::Library}){
        a.tail=tail;a.dirty=true;a.save();latest.readProfile();REQUIRE(latest.tail==tail);
    }
    REQUIRE(WritePrivateProfileStringW(L"Glass",L"Tail",nullptr,a.path));
    REQUIRE(WritePrivateProfileStringW(L"Glass",L"KeyTips",L"0",a.path));
    latest.readProfile();REQUIRE(latest.tail==Tail::Hidden);
    Picker first;first.show(a.path);REQUIRE(first.favorite(3,a.path));first.used(3,a.path);
    first.switchTo(1,1);int arrow=first.idAt(1);REQUIRE(first.favorite(1,a.path));
    first.used(arrow,a.path);first.close();
    Picker second;second.show(a.path);second.switchTo(2);
    REQUIRE(second.visible()==2&&second.idAt(0)==arrow&&second.idAt(1)==3);
    REQUIRE(second.favorite(0,a.path)&&second.visible()==1);
    second.switchTo(3);REQUIRE(second.visible()==2&&second.idAt(0)==arrow);
    for(auto bad:{L"3",L"9",L"999",L"-1",L""}){
        REQUIRE(WritePrivateProfileStringW(L"Glass",L"Columns",bad,a.path));
        restored.readProfile();REQUIRE(restored.columns==5);
    }
    REQUIRE(DeleteFileW(a.path));
}
static void checkExpanded(IWICImagingFactory* factory){
    Fixture v;v.init(true);
    const wchar_t* text[]={
        L"是",L"时",L"事",L"试",L"十",L"市",L"师",L"使",
        L"世",L"诗",L"式",L"石",L"实",L"识",L"室",L"史",
        L"视",L"士",L"食",L"始",L"示",L"失",L"适",L"拾"
    };
    auto display=[&](const wchar_t* path=nullptr){
        v.layoutStrip(true);
        REQUIRE(v.g.resize(v.physical(v.width()),v.physical(v.extent()),float(v.dpi)));
        REQUIRE(v.compose()&&v.g.used==v.physical(v.extent()));
        if(path)save(factory,v,path);
    };
    for(int i=0;i<MaxChoices;i++)wcscpy(v.words.cn[i],text[i]);
    v.more=true;v.pref.tail=Tail::Library;
    for(int dpi:{96,120,144,192})for(int columns=4;columns<=MaxColumns;columns++){
        v.dpi=dpi;v.g.setDpi(float(dpi));v.pref.columns=columns;
        v.pref.values[BoxWidth]=524;v.pref.values[TypeSize]=16;
        v.words.count=columns;v.expanded=false;v.row=v.index=0;
        display();REQUIRE(v.strip.foldable&&!v.strip.unfolded&&v.strip.lines==1);
        v.mx=v.width()-14;v.my=18;
        REQUIRE(v.hit()==Preview::FoldHit);v.activateHit(v.hit());REQUIRE(v.expanded);
        v.words.count=v.capacity();
        REQUIRE(v.words.count==3*columns);
        display(dpi==120&&columns==8?L"artifacts/test/expanded-8.png":nullptr);
        REQUIRE(v.strip.unfolded&&v.strip.lines==3&&v.barH()==100&&v.bufferHeight()==v.physical(100));
        REQUIRE(v.strip.library&&v.strip.tip==Preview::libraryZone);
        auto center=[&](Box area){v.mx=area.x+area.w/2;v.my=area.mid();return v.hit();};
        REQUIRE(center(v.strip.foldBox())==Preview::FoldHit);
        REQUIRE(center(v.strip.tipBox())==Picker::Toggle);
        REQUIRE(center(v.strip.pageBox(0))==Preview::PrevHit);
        REQUIRE(center(v.strip.pageBox(1))==Preview::NextHit);
        v.mx=24;v.my=82;REQUIRE(v.hit()==columns*2);
        for(int tight=0;tight<2;tight++){
            if(tight){v.pref.values[BoxWidth]=300;v.pref.values[TypeSize]=21;display(dpi==120&&columns==8?L"artifacts/test/expanded-tight.png":nullptr);}
            REQUIRE(v.width()<=v.pref.values[BoxWidth]);
            for(float y=.5f;y<v.strip.baseHeight();y+=1)for(float x=v.strip.controlsStart()+.5f;x<v.width();x+=1){
                int hits=v.strip.foldBox().has(x,y)+v.strip.pageBox(0).has(x,y)+
                         v.strip.pageBox(1).has(x,y)+(v.strip.tip>0&&v.strip.tipBox().has(x,y));
                REQUIRE(hits<=1);
            }
            for(int i=0;i<v.words.count;i++){
                auto b=v.cell(0,i);
                REQUIRE(b.w>=28&&b.x>=4&&b.x+b.w<=v.strip.controlsStart());
                REQUIRE(b.y==4+32*(i/columns)&&b.y+b.h<=v.barH());
                if(i%columns)REQUIRE(v.cell(0,i-1).x+v.cell(0,i-1).w<=b.x);
                v.mx=b.x+b.w/2;v.my=b.mid();
                REQUIRE(v.hit()==i);v.clicked=-1;v.activateHit(v.hit());
                REQUIRE(v.clicked==Confirm&&v.index==i&&v.row==0);
            }
        }
        v.words.count=columns+1;v.index=0;
        display();REQUIRE(v.strip.lines==2&&v.barH()==68);
        REQUIRE(center(v.strip.foldBox())==Preview::FoldHit);
        REQUIRE(center(v.strip.pageBox(0))==Preview::PrevHit);
        REQUIRE(center(v.strip.pageBox(1))==Preview::NextHit);
        if(v.strip.library)REQUIRE(center(v.strip.tipBox())==Picker::Toggle);
        auto b=v.cell(0,1);v.mx=b.x+b.w/2;v.my=50;REQUIRE(v.hit()==-1);
        v.pref.expandable=false;v.expanded=false;v.words.count=columns;
        display();REQUIRE(!v.strip.foldable&&v.barH()==36);
        v.pref.expandable=true;
    }
    v.dpi=120;v.g.setDpi(120);v.pref.resetSection(0);v.expanded=true;
    v.words.count=15;v.words.english=v.words.japanese=1;
    wcscpy(v.words.en[0],L"yes");wcscpy(v.words.jp[0],L"はい");
    v.drawer=true;v.expand.set(1,true);display(L"artifacts/test/expanded-translation.png");
    REQUIRE(v.barH()==168&&v.bufferHeight()==v.physical(168));
    for(int r=1;r<=2;r++){
        auto b=v.cell(r,0);v.mx=b.x+b.w/2;v.my=b.mid();
        REQUIRE(b.y>=v.strip.baseHeight()&&v.hit()==r*MaxChoices);
        v.activateHit(v.hit());REQUIRE(v.row==r&&v.index==0&&v.variants.open());v.cancelHint();
    }
    v.drawer=false;v.row=0;v.expand.set(0,true);
    v.displayed=14;v.words.def[14]=L"释义";
    display();REQUIRE(v.extent()==100&&v.bufferHeight()==v.physical(100));
    v.displayed=-1;
    for(int i=0;i<15;i++)wcscpy(v.words.cn[i],i==0?L"时间":i==1?L"世界":text[i]);
    v.index=7;display(L"artifacts/test/expanded-5.png");
    for(int mode=1;mode<=2;++mode){
        v.mica=false;v.liquid=mode==2;v.dirtySource=true;
        REQUIRE(v.background.allocate(v.physical(v.width()),v.physical(v.maxBarH())));
        v.background.active=0;
        for(int i=0;i<v.background.width*v.background.height;i++)v.background.pixels()[i]=0xffe4e4e4;
        REQUIRE(v.compose()&&v.g.used==v.physical(100));
        auto before=v.g.composites;
        v.choose(0,14);v.tick(v.lastTime+.016);REQUIRE(v.compose()&&v.g.composites==before);
    }
    puts("EXPANDED_LAYOUT_OK 4-8 columns, 4 DPIs, 300-DIP cap, mouse, paging, hover, translations and glass");
}
static void checkLivePreview(IWICImagingFactory* factory){
    Fixture v;v.init(true);v.dpi=120;v.prefs=true;v.mouseIn=true;
    auto render=[&](const wchar_t* fn){
        int d=v.dpi;
        REQUIRE(v.g.resize(MulDiv(774,d,96),MulDiv(480,d,96),d));
        REQUIRE(v.compose());
        if(fn)save(factory,v,fn);
    };
    auto click=[&](Box b){v.mx=b.x+b.w/2.f;v.my=b.mid();v.click();};
    render(L"artifacts/test/ui-main.png");
    auto initialShapes=v.g.shapes;
    REQUIRE(v.g.type.candidates.supersampled>0);
    render(nullptr);REQUIRE(v.g.shapes==initialShapes&&!v.g.type.candidates.failures);
    printf("SETTINGS_RASTER_OK stable frame shapes=%d new_masks=0\n",initialShapes);
    click(v.ui.columnChoice(4));REQUIRE(v.pref.columns==8);
    click(v.ui.expandToggle());REQUIRE(!v.pref.expandable);
    click(v.ui.expandToggle());REQUIRE(v.pref.expandable);
    click(v.ui.choice(2));click(v.ui.smoothToggle());v.pref.values[TypeSize]=15;
    wcscpy(v.pref.family,L"Microsoft YaHei UI");
    render(L"artifacts/test/ui-main8.png");
    REQUIRE(v.pref.smoothText);
    auto yes=v.g.mask(L"微软",15,400,false,v.pref.family,true);
    REQUIRE(yes&&yes->alpha&&yes->smooth);
    std::vector<BYTE> prior(yes->alpha,yes->alpha+yes->w*yes->h);
    click(v.ui.smoothToggle());render(nullptr);
    auto no=v.g.mask(L"微软",15,400,false,v.pref.family,true);
    REQUIRE(no&&!no->smooth&&no->alpha&&int(prior.size())==no->w*no->h);
    REQUIRE(memcmp(prior.data(),no->alpha,prior.size())!=0);
    click(v.ui.smoothToggle());render(nullptr);
    auto again=v.g.mask(L"微软",15,400,false,v.pref.family,true);
    REQUIRE(again&&again->smooth&&!memcmp(prior.data(),again->alpha,prior.size()));
    puts("FONT_TOGGLE_OK off, on and cached strokes of Microsoft YaHei UI");
    click(v.ui.columnChoice(1));click(v.ui.section(1));click(v.ui.glassStyle(2));
    render(L"artifacts/test/ui-liquid.png");
    click(v.ui.centerSettings());REQUIRE(v.section==3);
    click(v.ui.prefSlide(CenterBlur));v.releaseMouse();
    REQUIRE(v.pref.centerIndependent&&v.pref.values[CenterBlur]==60);
    click(v.ui.centerPalette(3));v.pref.values[CenterTransparency]=73;
    REQUIRE(v.pref.centerColor==v.centerColors[3]);
    render(L"artifacts/test/ui-center.png");
    REQUIRE(v.g.glass.center!=nullptr);
    click(v.ui.centerToggle());render(nullptr);REQUIRE(!v.g.glass.center&&!v.pref.centerIndependent);
    click(v.ui.centerBack());REQUIRE(v.section==1);
    render(nullptr);
    int p=v.g.glass.passes;
    for(int i=0;i<5;i++)render(nullptr);
    REQUIRE(v.g.glass.passes==p&&!v.background.reads);
    click(v.ui.prefSlide(Blur));render(nullptr);REQUIRE(v.g.glass.passes>p);v.releaseMouse();
    click(v.ui.glassStyle(1));render(L"artifacts/test/ui-matte.png");
    click(v.ui.glassStyle(0));render(L"artifacts/test/ui-mica.png");
    auto checksum=[&](){
        uint64_t hash=0;
        auto p=v.ui.samplePanel();
        for(int y=v.physical(p.y)+2;y<v.physical(p.y+p.h)-2;y++)
            for(int x=v.physical(p.x)+2;x<v.physical(p.x+p.w)-2;x++)
                hash=hash*1099511628211ULL+v.g.surface.bits[y*v.g.surface.w+x];
        return hash;
    };
    auto original=checksum();
    click(v.ui.prefSlide(Power));render(nullptr);
    REQUIRE(v.pref.material==0&&v.sampleMaterial()==2);
    REQUIRE(checksum()!=original);v.repaint=false;
    v.releaseMouse();REQUIRE(v.sampleMaterial()==0&&v.repaint);render(nullptr);
    REQUIRE(checksum()==original);
    click(v.ui.prefSlide(MatteBlur));render(nullptr);
    REQUIRE(v.pref.material==0&&v.sampleMaterial()==1&&checksum()!=original);
    v.repaint=false;v.dispatch(WM_CAPTURECHANGED,0,0);
    REQUIRE(v.repaint&&v.sampleMaterial()==0);render(nullptr);
    REQUIRE(checksum()==original);
    puts("MOUSE_UP_OK restored identical preview pixels after mouse-up or capture loss");
    for(int dpi:{96,120,144,192}){
        v.dpi=dpi;
        for(int material:{0,1,2}){
          v.pref.material=material;
          for(int columns:{4,5,6,7,8}){
            v.pref.columns=columns;
            for(int mode:{1,2}){v.pref.textMode=mode;render(nullptr);}
          }
        }
    }
    v.dpi=120;v.pref.values[BoxWidth]=300;v.pref.values[TypeSize]=21;
    render(L"artifacts/test/ui-mini.png");
    click(v.ui.section(2));render(L"artifacts/test/ui-keys.png");
    REQUIRE(v.scene.pixels.empty()&&!v.g.glass.image&&!v.background.reads);
    puts("PREVIEW_OK: full DPI matrix, dynamic slider, switch, reuse, zero desktop reads, release");
}

// Deterministic samples. No images from the desktop are read for these proofs.
static void checkAdaptiveGlass(){
    Fixture v;v.init(true);v.dpi=120;v.mica=false;v.liquid=true;
    v.pref.values[Tint]=3;v.pref.values[Highlight]=0;
    REQUIRE(v.g.resize(540,45,120)&&v.background.allocate(540,45));
    v.background.active=0;
    auto solid=[&](int gray,int manual=0){
        std::fill_n(v.background.pixels(),540*45,0xff000000u|unsigned(gray)*0x10101);
        v.background.analyze(manual);v.dirtySource=true;
        REQUIRE(v.renderMaterial());
    };
    for(int gray:{240,112,80,40,128,115,150,192,220,249}){
        solid(gray);
        REQUIRE(v.dark()==(gray<123));
        int edge=(v.g.glass.image[270]>>8)&255,center=(v.g.glass.image[22*540+270]>>8)&255;
        REQUIRE(abs(edge-center)<=1&&abs(center-gray)<=5);
        if(gray==112||gray==128)printf("LIQUID_TONE bg=%d dark=%d edge=%d center=%d\n",gray,v.dark(),edge,center);
    }
    solid(12,1);REQUIRE(!v.dark());solid(247,2);REQUIRE(v.dark());
    solid(228);REQUIRE(!v.dark());
    solid(123);REQUIRE(!v.dark());solid(42);REQUIRE(v.dark());solid(123);REQUIRE(v.dark());
    v.pref.values[Tint]=0;solid(136);
    REQUIRE((v.g.glass.image[22*540+270]&0xffffff)==0x888888);
    for(int i=0;i<540*45;i++)v.background.pixels()[i]=i%540<142?0xffffffffu:0xff646464u;
    v.background.analyze(0);REQUIRE(v.dark());
    for(int i=0;i<540*45;i++)v.background.pixels()[i]=i%540<142?0xff000000u:0xffa0a0a0u;
    v.background.analyze(0);REQUIRE(!v.dark());
    REQUIRE(LocalBackdrop::interval(24,true)<=.050);
    puts("ADAPTIVE_GLASS_OK gray transitions, uniform tint, manual overrides, high contrast outliers");
}

static void checkDetails(IWICImagingFactory* factory){
    Fixture bar,card,out;bar.init(true);card.init(true);out.init(true);
    bar.pref.values[Tint]=3;bar.pref.values[TypeSize]=15;bar.pref.values[SelectionTransparency]=100;
    bar.pref.marker=0x808080;bar.pref.tail=Tail::Library;
    wcscpy(bar.pref.family,L"Microsoft YaHei UI");
    const wchar_t* words[]={L"还以为",L"会因为",L"还有我",L"火药味",L"会以为"};
    for(int i=0;i<5;i++)wcscpy(bar.words.cn[i],words[i]);
    bar.words.count=5;bar.more=true;bar.index=4;bar.displayed=4;
    bar.words.def[4]=L"误以为，以为。";
    DetailLayout text;
    for(int dpi:{96,120,144,192}){
        float s=dpi/96.f;
        card.g.setDpi(dpi);
        text.arrange(card.g,bar.pref,words[4],L"释义",bar.words.def[4],300);
        REQUIRE(text.width>=112&&text.width<150&&text.height==64&&text.count==1);
        int w=nearest(text.width*s),h=nearest(text.height*s),gap=nearest(8*s);
        RECT work{-1920,-20,0,1000},nearEdge{-560,925,-4,970};
        auto top=DetailPopup::bounds(nearEdge,work,-20,w,h,gap);
        REQUIRE(top.right<=0&&top.left>=work.left&&top.bottom==nearEdge.top-gap);
        auto below=DetailPopup::bounds({-1920,10,-1360,80},work,-1912,w,h,gap);
        REQUIRE(below.left==work.left&&below.top==80+gap);
        text.arrange(card.g,bar.pref,L"候选词",L"释义",L"这是一条较长的释义，用来检查换行是否会撑满候选栏。第二行依旧留在自己的浮窗内。",300);
        REQUIRE(text.count>1&&text.width<=292);
    }
    constexpr float scale=1.25f;
    card.g.setDpi(120);bar.g.setDpi(120);bar.dpi=card.dpi=out.dpi=120;
    text.arrange(card.g,bar.pref,words[4],L"释义",bar.words.def[4],300);
    bar.layoutStrip(true);bar.choose(0,4,true);
    int bw=bar.physical(bar.width()),bh=bar.physical(bar.extent());
    int cw=card.physical(text.width),ch=card.physical(text.height);
    REQUIRE(cw<bw/2&&bh==45);
    int w=bw+76,h=bh+ch+86;
    REQUIRE(out.g.resize(w,h,120)&&card.g.resize(cw,ch,120)&&bar.g.resize(bw,bh,120));
    const int bx=38,by=34;
    auto slot=bar.cell(0,4);
    auto pos=DetailPopup::bounds({bx,by,bx+bw,by+bh},{0,0,w,h},
        bx+bar.physical(slot.x+slot.w/2),cw,ch,bar.physical(8));
    REQUIRE(pos.top==by+bh+10);
    for(bool night:{false,true})for(int style:{0,1,2}){
        bar.scene.prepare(w,h,scale,night);
        auto source=[&](LocalBackdrop& bg,int x,int y,int width,int height){
            REQUIRE(bg.allocate(width,height));bg.active=0;
            for(int j=0;j<height;j++)memcpy(bg.pixels()+j*width,
                bar.scene.pixels.data()+(y+j)*w+x,width*4);
            bg.analyze(0);REQUIRE(bg.dark==night);
        };
        source(bar.background,bx,by,bw,bh);
        source(card.background,pos.left,pos.top,cw,ch);
        bar.mica=!style;bar.liquid=style==2;
        bar.dirtyFilter=bar.dirtySource=bar.dirtyGlass=true;
        REQUIRE(bar.compose()&&bar.g.used==bh);
        REQUIRE(DetailPopup::compose(card.g,card.background,text,bar.pref,style,night,false));
        REQUIRE(card.g.used==ch);
        out.g.clear(0xffffffff,h/scale);
        memcpy(out.g.surface.bits,bar.scene.pixels.data(),4*w*h);
        auto place=[&](Fixture& window,int x,int y){
            auto& dib=window.g.surface;
            for(int k=8;k>0;k--){
                float a=.95f*k;
                out.g.fill({x/scale-a,y/scale+2-a,dib.w/scale+2*a,dib.h/scale+2*a},
                    8.f+a,0x131621,night?.045f:.025f);
            }
            bar.scene.blit(out.g,dib.bits,x,y,dib.w,dib.h,8.f*scale);
        };
        place(bar,bx,by);place(card,pos.left,pos.top);
        wchar_t file[128];swprintf(file,128,L"artifacts/test/detail-%ls-%ls.png",
            style==2?L"liquid":style?L"matte":L"mica",night?L"dark":L"light");
        save(factory,out,file);
    }
    printf("DETAIL_LAYOUT_OK bar=%dx%d card=%dx%d gap=%d 4 DPIs, edges, multi-line and 3 materials\n",
        bw,bh,cw,ch,int(pos.top-by-bh));
}


static void checkCenterAndWallpaper(IWICImagingFactory* factory){
    Fixture v;v.init(true);v.dpi=120;v.pref.material=2;
    auto& p=v.pref;v.liquid=true;v.mica=false;
    p.values[Highlight]=0;p.values[Blur]=0;
    REQUIRE(v.g.resize(540,45,120)&&v.background.allocate(540,45));v.background.active=0;
    auto image=v.background.pixels();
    for(int y=0;y<45;y++)for(int x=0;x<540;x++)
        image[y*540+x]=x%2==0?0xff202020u:0xfff0f0f0u;
    v.background.analyze(0);
    auto refresh=[&](){v.dirtySource=true;REQUIRE(v.renderMaterial());};
    refresh();REQUIRE(!v.g.glass.center);
    std::vector<unsigned> first(v.g.glass.image,v.g.glass.image+540*45);
    p.centerMode(true);refresh();REQUIRE(!v.g.glass.center);
    p.values[CenterBlur]=50;p.values[CenterTransparency]=100;
    refresh();REQUIRE(v.g.glass.center);
    int a=v.g.glass.image[540*22+270]&255,b=v.g.glass.image[540*22+271]&255;
    REQUIRE(abs(a-b)<20);
    for(int x=0;x<540;x++)REQUIRE(v.g.glass.image[x]==first[x]);
    p.values[CenterTransparency]=0;p.centerColor=0x143b60;refresh();
    REQUIRE(!v.g.glass.center&&v.dark()&&v.g.glass.image[540*22+270]==0xff143b60u);
    p.centerColor=0xffffff;refresh();REQUIRE(!v.dark());
    p.centerMode(false);refresh();
    REQUIRE(!memcmp(first.data(),v.g.glass.image,first.size()*sizeof(unsigned)));
    puts("CENTER_OK independent blur, transparency, tint, automatic ink, edge isolation and release");

    // Generate a test-only PNG with a dark upper area and light lower area.
    // Never open the real user's profile or wallpaper.
    Fixture wall;wall.init(true);
    const int w=1600,h=960;
    REQUIRE(wall.g.resize(w,h,96));wall.g.clear(0xffeeeef2,h);
    for(int x=0;x<w;x++)for(int y=0;y<h;y++){
        float u=float(x)/w,v=float(y)/h;
        float wave=sinf(6*u+.3f)*.06f+.22f*u;
        unsigned c=lerpRGB(0x202738,0xf5cdc6,nearest(smooth(v-wave+.16f)*256));
        for(int j=0;j<4;j++){
            float level=.41f+j*.084f+.065f*sinf(6.5f*u+j*.95f)+.12f*u;
            c=lerpRGB(c,j==0?0xf7dab9:j==1?0xb2c3df:j==2?0x7385aa:0x495572,
                      nearest(256*smooth((v-level)*240+.5f)));
        }
        if((u-.7f)*(u-.7f)*2.78f+(v-.451f)*(v-.451f)<.012f)c=0xfff5d9;
        if(v>.83f)c=lerpRGB(c,0xdbe5ef,nearest(256*smooth((v-.83f)*25)));
        wall.g.surface.bits[y*w+x]=0xff000000|c;
    }
    wchar_t path[MAX_PATH]{};REQUIRE(GetFullPathNameW(L"artifacts\\test\\壁纸 preview.png",MAX_PATH,path,nullptr));
    save(factory,wall,path);
    v.prefs=true;v.section=3;v.mouseIn=true;p.centerMode(true);p.values[CenterBlur]=24;
    p.centerColor=0xe2ebff;p.values[CenterTransparency]=75;p.values[Blur]=6;p.values[Highlight]=35;
    wcscpy(p.family,L"Microsoft YaHei UI");p.smoothText=true;p.values[TypeSize]=15;
    auto show=[&](const wchar_t* proof){
        REQUIRE(v.g.resize(v.physical(v.ui.W),v.physical(v.ui.H),120));
        REQUIRE(v.compose());
        if(proof)save(factory,v,proof);
    };
    REQUIRE(v.setWallpaper(path));show(L"artifacts/test/ui-wallpaper.png");
    REQUIRE(v.scene.photo.data.size()<=1120000);
    auto old=v.scene.pixels;auto data=v.scene.photo.data.data();
    auto panel=v.ui.samplePanel();v.mx=panel.x+80;v.my=panel.mid();v.click();REQUIRE(v.panning);
    v.pointer(v.mx,v.my+20);v.releaseMouse();show(nullptr);
    REQUIRE(v.scene.photo.data.data()==data&&p.cropY<500&&old!=v.scene.pixels);
    v.releasePreview();REQUIRE(v.scene.photo.data.empty());
    show(nullptr);REQUIRE(v.scene.photo.w&&v.scene.photo.h);
    REQUIRE(DeleteFileW(path));v.releasePreview();show(nullptr);
    REQUIRE(!v.scene.photo.w&&v.scene.pixels.size()&&v.g.glass.image);
    REQUIRE(!v.setWallpaper(L"Z:\\missing-file.xyz")&&!wcscmp(p.wallpaper,path));
    REQUIRE(v.setWallpaper(L"")&&!p.wallpaper[0]);v.releasePreview();
    REQUIRE(!v.g.glass.image&&!v.scene.photo.data.capacity());
    puts("WALLPAPER_OK PNG decode, Chinese path, crop, reuse, reopening, missing-file fallback and cleanup");
}

static void checkTranslationCards(IWICImagingFactory* factory){
    Fixture bar,card,out;bar.init(true);card.init(true);out.init(true);
    constexpr float scale=1.25f;
    bar.dpi=card.dpi=out.dpi=120;card.g.setDpi(120);bar.g.setDpi(120);
    bar.pref.values[TypeSize]=15;bar.pref.smoothText=true;bar.pref.marker=0x68686b;
    bar.pref.tail=Tail::Library;wcscpy(bar.pref.family,L"Microsoft YaHei UI");
    bar.more=true;bar.drawer=true;bar.expand.set(1,true);
    bar.mica=false;bar.liquid=true;bar.pref.material=2;
    auto& data=bar.words;
    for(int dpi:{96,120,144,192}){
        card.g.setDpi(float(dpi));
        auto label=L"にほんじん";
        auto oldWidth=card.g.measure(label,JapaneseSize,500,JapaneseFace.name,true);
        auto spaced=card.g.measure(label,JapaneseSize,500,JapaneseFace,true);
        REQUIRE(spaced>oldWidth+3.f);
        auto shapes=card.g.shapes;
        REQUIRE(card.g.measure(label,JapaneseSize,500,JapaneseFace,true)==spaced&&shapes==card.g.shapes);
        printf("JA_TRACKING_OK dpi=%d normal=%.1f spaced=%.1f cached\n",dpi,oldWidth,spaced);
    }
    card.g.setDpi(120);
    for(int mode:{2,1,0,-2,-1,12,-11,21}){
        bool originalFirst=mode==21;
        bool nationality=abs(mode)>10&&!originalFirst;
        int r=abs(mode)%10;bool night=mode<0;
        bar.pref.centerMode(night);
        if(night){
            bar.pref.centerColor=0x171822;bar.pref.values[CenterTransparency]=79;
            bar.pref.values[CenterBlur]=20;
        }
        bar.cancelHint();data={};data.count=5;data.english=data.japanese=data.kana=1;
        const wchar_t* job[]={L"工作",L"供作",L"共作",L"拱卒",L"共组"};
        const wchar_t* day[]={L"明天",L"明田",L"明",L"名",L"鸣"};
        bool jp=r==JapaneseRow;
        for(int i=0;i<5;i++)wcscpy(data.cn[i],jp?day[i]:job[i]);
        wcscpy(data.en[0],jp?L"tomorrow":L"work");wcscpy(data.jp[0],jp?L"明日":L"仕事");
        wcscpy(data.hira[0],jp?L"あした":L"しごと");wcscpy(data.kata[0],jp?L"アシタ":L"シゴト");
        if(jp){
            data.japanese=data.kana=2;wcscpy(data.jp[1],L"翌日");
            wcscpy(data.hira[1],L"よくじつ");wcscpy(data.kata[1],L"ヨクジツ");
        }else{
            data.addSense(L"work",L"工作内容");data.addSense(L"job",L"一份职位");data.addSense(L"career",L"职业生涯");
            data.fillEnglishRow();
            data.japanese=data.kana=2;
            wcscpy(data.jp[0],originalFirst?L"しごと":L"仕事");
            wcscpy(data.jp[1],originalFirst?L"仕事":L"しごと");
            wcscpy(data.hira[1],L"しごと");wcscpy(data.kata[1],L"シゴト");
            data.def[0]=L"可指职业、具体任务或从事劳动的过程。描述设备运行时也能说「机器正在工作」。";
        }
        if(nationality){
            data={};data.count=5;data.english=data.japanese=data.kana=1;
            const wchar_t* examples[]={L"日本人",L"日本",L"日",L"本",L"人"};
            for(int i=0;i<5;i++)wcscpy(data.cn[i],examples[i]);
            wcscpy(data.en[0],L"Japanese");wcscpy(data.jp[0],L"日本人");
            wcscpy(data.hira[0],L"にほんじん");wcscpy(data.kata[0],L"ニホンジン");
            data.addSense(L"Japanese",L"国籍");data.addSense(L"a Japanese person",L"一个人");
            data.addSense(L"Japanese people",L"多人");
        }
        bar.layoutStrip(true);bar.choose(r,0,true);
        if(!nationality&&r==EnglishRow){
            auto b=bar.cell(EnglishRow,1);bar.mx=b.x+25;bar.my=b.mid();
            REQUIRE(data.english==2&&!wcscmp(data.en[1],L"job"));
            REQUIRE(b.x==bar.cell(JapaneseRow,1).x&&bar.hit()==EnglishRow*MaxChoices+1);
        }
        int bw=bar.physical(bar.width()),bh=bar.physical(bar.extent());
        REQUIRE(bh==130&&bar.g.resize(bw,bh,120));
        DetailLayout text;
        if(r){
            auto box=bar.cell(r,0);bar.mx=box.x+22;bar.my=box.mid();
            REQUIRE(bar.hit()==r*MaxChoices);bar.activateHit(bar.hit());
            bar.dispatch(WM_MOUSELEAVE,0,0);
            REQUIRE(bar.variants.open()&&bar.variants.count==3&&bar.clicked<0);
            bar.variants.hot=1;
            text.arrangeMenu(card.g,bar.variants,360);
            REQUIRE(text.hit(25,56)==1&&text.hit(0,0)<0);
        }else{
            text.arrange(card.g,bar.pref,data.cn[0],L"释义",data.def[0],360);
            REQUIRE(!bar.variants.open()&&text.count>1);
        }
        int cw=card.physical(text.width),ch=card.physical(text.height);
        int bx=bar.physical(30),by=bar.physical(21),w=bw+2*bx,h=bh+ch+2*by+10;
        REQUIRE(out.g.resize(w,h,120)&&card.g.resize(cw,ch,120));
        auto pos=DetailPopup::bounds({bx,by,bx+bw,by+bh},{bx,0,w-bx,h},
            bx+bar.physical(bar.hintCenter(r,0)),cw,ch,bar.physical(8));
        REQUIRE(pos.top==by+bh+10);
        bar.scene.prepare(w,h,scale,night);
        auto source=[&](LocalBackdrop& bg,int x,int y,int width,int height){
            REQUIRE(bg.allocate(width,height));bg.active=0;
            for(int j=0;j<height;j++)memcpy(bg.pixels()+j*width,
                bar.scene.pixels.data()+(y+j)*w+x,width*4);
            bg.analyze(0);
        };
        source(bar.background,bx,by,bw,bh);source(card.background,pos.left,pos.top,cw,ch);
        bar.dirtyFilter=bar.dirtySource=bar.dirtyGlass=true;
        REQUIRE(bar.compose()&&bar.g.used==bh);
        REQUIRE(DetailPopup::compose(card.g,card.background,text,bar.pref,2,night,false));
        out.g.clear(0xffffffff,h/scale);
        memcpy(out.g.surface.bits,bar.scene.pixels.data(),4*w*h);
        auto place=[&](Fixture& window,int x,int y){
            auto& dib=window.g.surface;
            for(int k=8;k>0;k--){
                float a=.95f*k;
                out.g.fill({x/scale-a,y/scale+2-a,dib.w/scale+2*a,dib.h/scale+2*a},8.f+a,0x131621,.026f);
            }
            bar.scene.blit(out.g,dib.bits,x,y,dib.w,dib.h,8.f*scale);
        };
        place(bar,bx,by);place(card,pos.left,pos.top);
        wchar_t file[128];swprintf(file,128,L"artifacts/test/translation-%ls%ls.png",
            originalFirst?L"original-first":nationality?(jp?L"nihonjin":L"japanese"):jp?L"jp":r?L"en":L"hover",night?L"-dark":L"");
        save(factory,out,file);
    }
    puts("TRANSLATION_CARDS_OK independent menu and detailed hover, unchanged 104 DIP layout");
}

static void checkAnimationToggle(){
    Fixture v;v.init(true);v.prefs=true;v.section=1;v.mouseIn=true;
    auto& p=v.pref;
    REQUIRE(p.animations&&v.animationMs()==param[Speed].initial);
    wchar_t dir[MAX_PATH]{};DWORD n=GetTempPathW(MAX_PATH,dir);
    REQUIRE(n&&n<MAX_PATH-14&&GetTempFileNameW(dir,L"ani",0,p.path));
    wchar_t key[30];swprintf(key,30,L"Value%d",Speed);
    REQUIRE(WritePrivateProfileStringW(L"Glass",key,L"0",p.path));
    p.readProfile();REQUIRE(!p.animations&&!v.animationMs());
    auto click=[&](Box b){v.mx=b.x+b.w/2;v.my=b.mid();v.click();};
    auto toggle=v.ui.animationToggle(),rail=v.ui.prefSlide(Speed);
    REQUIRE(toggle.x+toggle.w<rail.x-7);
    click(rail);REQUIRE(v.dragParam==-1);
    click(toggle);REQUIRE(p.animations&&v.animationMs()==param[Speed].initial);
    click(rail);REQUIRE(v.dragParam==Speed&&v.animationMs()==151);
    v.mx=rail.x+rail.w*216.f/299.f;v.sliderMove();v.releaseMouse();
    REQUIRE(v.animationMs()==217);
    click(toggle);REQUIRE(!p.animations&&!v.animationMs()&&p.dirty);
    p.save();p.reset(false);p.readProfile();
    REQUIRE(!v.animationMs()&&p.values[Speed]==217);
    p.resetSection(0);p.resetSection(2);p.resetSection(3);REQUIRE(!v.animationMs());
    click(toggle);REQUIRE(v.animationMs()==217);
    v.systemAnimations=false;REQUIRE(!v.animationMs());
    click(rail);REQUIRE(v.dragParam==-1);
    p.dirty=true;p.save();p.reset(false);p.readProfile();
    REQUIRE(p.animations&&p.values[Speed]==217&&!v.animationMs());
    v.systemAnimations=true;REQUIRE(v.animationMs()==217);
    click(toggle);v.prefs=false;
    v.words.count=2;wcscpy(v.words.cn[0],L"你");wcscpy(v.words.cn[1],L"你好");
    v.layoutStrip(true);v.choose(0,1);
    REQUIRE(v.px.x==v.cell(0,1).x&&v.sw.x==v.cell(0,1).w-1);
    v.liquid=true;v.dirtyGlass=false;
    v.pointer(25,0);REQUIRE(!v.dirtyGlass);
    v.action(Translate);REQUIRE(v.expand.x==1&&!v.tick(1));
    v.action(Translate);REQUIRE(!v.expand.x&&!v.tick(1.1));
    REQUIRE(!v.px.v&&!v.py.v&&!v.sw.v&&!v.expand.v);
    std::wstring previous[]={L"拟",L"你"};
    v.motion.update(previous,2,v.words,v.animationMs(),2);
    REQUIRE(!v.motion.running&&!v.tick(2.01));
    p.resetSection(1);REQUIRE(p.animations&&v.animationMs()==param[Speed].initial);
    v.choose(0,1);v.motion.update(previous,2,v.words,v.animationMs(),3);
    REQUIRE(v.tick(3.01)&&v.motion.running);
    v.systemAnimations=false;
    REQUIRE(!v.tick(3.02)&&!v.motion.running&&v.px.x==v.cell(0,1).x);
    REQUIRE(DeleteFileW(p.path));
    puts("ANIMATION_SWITCH_OK default, legacy zero, persistent duration, instant highlight and drawer, system override");
}
static void checkWordMotion(IWICImagingFactory* factory){
    checkAnimationToggle();
    Fixture v;v.init(true);v.dpi=120;v.pref.values[Speed]=146;
    v.g.setDpi(120);v.words.count=5;v.more=true;v.mica=false;v.liquid=true;
    const wchar_t* items[]={L"你好",L"拟好",L"你",L"尼",L"泥"};
    std::wstring previous[]={L"女孩",L"你好",L"你",L"尼",L"泥"};
    for(int i=0;i<5;i++)wcscpy(v.words.cn[i],items[i]);
    v.layoutStrip(true);v.choose(0,0,true);
    int w=v.physical(v.width()),h=v.physical(v.extent());
    REQUIRE(v.g.resize(w,h,120)&&v.background.allocate(w,h));
    v.background.active=0;std::fill_n(v.background.pixels(),w*h,0xffe1e4eau);
    v.background.analyze(0);v.dirtySource=true;
    v.motion.update(previous,5,v.words,v.pref.values[Speed],1);
    REQUIRE(v.motion.running&&v.motion.remaining[0]>.99f&&!v.motion.remaining[2]);
    int passes=0,shapes=0;
    std::vector<unsigned> initial;
    for(int i=0;i<4;i++){
        v.tick(1+i*.036);REQUIRE(v.compose());
        if(i==0){
            initial.assign(v.g.surface.bits,v.g.surface.bits+w*h);
            passes=v.g.glass.passes;shapes=v.g.shapes;
        }else REQUIRE(v.g.glass.passes==passes&&v.g.shapes==shapes);
        auto b=v.cell(0,0);v.mx=b.x+10;v.my=b.mid();REQUIRE(v.hit()==0);
        if(i==3){
            REQUIRE(!v.motion.running);
            int changed=0;
            for(int y=0;y<h;++y)for(int x=0;x<w;++x)
                if(v.g.surface.bits[y*w+x]!=initial[y*w+x]){
                    REQUIRE(x<v.physical(v.cell(0,2).x));++changed;
                }
            REQUIRE(changed>20);
        }
        wchar_t file[96];swprintf(file,96,L"artifacts/test/change-%d.png",i);
        save(factory,v,file);
    }
    v.motion.update(previous,5,v.words,0,2);REQUIRE(!v.motion.running);
    v.motion.update(previous,5,v.words,146,3);v.tick(3.02);
    v.motion.update(previous,5,v.words,146,3.03);
    REQUIRE(v.motion.running&&v.motion.remaining[2]==0);
    v.motion.finish();REQUIRE(!v.motion.running);
    puts("WORD_MOTION_OK changed glyphs only, no extra blur or reshaping, current hit target, disabled and interrupted");
}
static void checkSharedText(){
    HMODULE dll=LoadLibraryW(L"artifacts\\app\\FluentText.dll");
    REQUIRE(dll);
    auto create=(void*(*)())GetProcAddress(dll,"OpenText");
    auto close=(void(*)(void*))GetProcAddress(dll,"CloseText");
    auto release=(void(*)(void*))GetProcAddress(dll,"ReleaseText");
    using Render=unsigned*(*)(void*,const wchar_t*,int,int,int,int,int,int,unsigned,const void*,int,int*,int*);
    auto render=(Render)GetProcAddress(dll,"RenderTextMask");
    REQUIRE(create&&close&&release&&render);
    auto backend=create();REQUIRE(backend);
    Graphics native;native.settingsFace=L"Microsoft YaHei UI";
    for(int dpi:{96,120,144,192}){
        native.setDpi(float(dpi));
        for(auto sample:{L"未发现需要修改的内容",L"流光拼音 · CloseAI",L"候选窗材质",L"微软"}){
            auto m=native.mask(sample,14,400,false);
            int w=0,h=0;
            auto pixels=render(backend,sample,int(wcslen(sample)),nearest(14*native.scale),400,4096,0,0,0,nullptr,0,&w,&h);
            REQUIRE(m&&pixels&&m->w==w&&m->h==h);
            for(int i=0;i<w*h;i++)REQUIRE(m->alpha[i]==(pixels[i]>>24));
            release(pixels);
        }
        printf("SHARED_TEXT_OK dpi=%d settings and helper pixel-identical, CJK, Latin and status\n",dpi);
    }
    close(backend);FreeLibrary(dll);
}
int main(){
    if(FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)))return 1;
    IWICImagingFactory* factory=nullptr;
    if(FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory))))return 1;
    checkWordMotion(factory);checkSharedText();checkTranslationCards(factory);checkCenterAndWallpaper(factory);
    checkAdaptiveGlass();checkDetails(factory);
    checkMarkerPersistence();checkExpanded(factory);checkLivePreview(factory);
    Fixture v;v.init(true);
    wcscpy(v.words.code,L"s");v.words.count=5;v.more=true;
    const wchar_t* entries[]={L"是",L"说",L"上",L"时",L"神"};
    for(int i=0;i<5;i++)wcscpy(v.words.cn[i],entries[i]);
    auto render=[&](const wchar_t* path){
        v.layoutStrip(true);
        if(!v.g.resize(v.physical(v.prefs?v.ui.W:v.width()),v.physical(v.prefs?v.ui.H:v.extent()),float(v.dpi)))exit(2);
        if(!v.compose())exit(3);
        if(path)save(factory,v,path);
    };
    for(int dpi:{96,120,144,192}){
        v.dpi=dpi;
        if(!v.g.resize(1,1,float(dpi)))return 1;
        checkStrokes(v);
        wchar_t path[120];swprintf(path,120,L"artifacts/test/s-%d.png",dpi*100/96);
        render(path);
        REQUIRE(v.width()<=416+v.foldZone && v.strip.tip>0 && v.barH()==36 && v.g.used==v.physical(36));
        for(int i=0;i<5;i++){
            Box b=v.cell(0,i);v.mx=b.x+b.w/2;v.my=b.mid();
            REQUIRE(v.hit()==i);
            auto m=v.g.mask(entries[i],16,400,false,v.pref.family,true);
            REQUIRE(m&&m->alpha);
            int ink=0,partial=0;
            for(int j=0;j<m->w*m->h;j++){int a=m->alpha[j];ink+=a>64;partial+=a>0&&a<255;}
            REQUIRE(ink>15&&partial>10);
        }
        v.mx=v.width()-10;REQUIRE(v.hit()==Preview::FoldHit);
        v.mx=v.strip.foldStart()-10;REQUIRE(v.hit()==-1);
        v.mx=v.strip.pageEnd()-10;REQUIRE(v.hit()==Preview::NextHit);
        v.mx=v.strip.pageEnd()-33;REQUIRE(v.hit()==Preview::PrevHit);
        v.choose(0,3);
        REQUIRE(v.compose()); // shape the new Shift+4 hint once
        int shapes=v.g.shapes,tiles=v.g.type.candidates.tiles;
        for(int i=0;i<60;i++){v.tick(v.lastTime+.016);if(!v.compose())return 2;}
        REQUIRE(v.px.x==v.cell(0,3).x&&v.g.shapes==shapes&&v.g.type.candidates.tiles==tiles);
        v.choose(0,0,true);
        printf("STRIP_OK dpi=%d size=%dx%d cached animation\n",dpi,v.g.surface.w,v.g.used);
    }
    v.dpi=120;if(!v.g.resize(1,1,120))return 2;
    render(nullptr);
    {
        auto saved=v.pref;
        const wchar_t* soda[]={L"苏打水",L"速达",L"苏大",L"苏打",L"诉"};
        for(int i=0;i<5;i++)wcscpy(v.words.cn[i],soda[i]);
        wcscpy(v.pref.family,L"Microsoft YaHei UI");v.pref.values[TypeSize]=15;
        v.pref.values[SelectionTransparency]=94;v.pref.marker=0x666666;
        render(L"artifacts/test/soda-ya.png");
        REQUIRE(v.bufferHeight()==45);
        v.pref.tail=Tail::Hidden;render(L"artifacts/test/soda-off.png");
        auto width=v.width();
        v.pref.tail=Tail::Library;render(L"artifacts/test/soda-icons.png");
        REQUIRE(v.width()==width+v.libraryZone&&v.strip.library);
        v.mx=v.strip.foldStart()-15;v.my=18;REQUIRE(v.hit()==Picker::Toggle);
        v.picker.show(nullptr);render(L"artifacts/test/picker.png");
        REQUIRE(v.picker.edge>0&&v.picker.cached[0]==0);
        auto tiles=v.g.type.candidates.tiles;REQUIRE(v.compose()&&v.g.type.candidates.tiles==tiles);
        for(int p=0;p<5;p++){
            v.picker.switchTo(0,p);render(nullptr);
            for(int i=0;i<Picker::perPage;i++){
                auto b=v.picker.box(Picker::Cell+i,v.width());
                REQUIRE(v.picker.hit(v.width(),b.x+b.w/2,b.mid())==Picker::Cell+i);
                REQUIRE(Picker::value(v.picker.idAt(i)));
            }
        }
        v.picker.switchTo(0);v.picker.favorite(1,nullptr);v.picker.favorite(9,nullptr);v.picker.favorite(16,nullptr);
        v.picker.switchTo(1,1);v.picker.favorite(12,nullptr);render(L"artifacts/test/symbols.png");
        v.background.dark=true;v.picker.switchTo(2);render(L"artifacts/test/favorites.png");
        v.picker.switchTo(0,1);render(L"artifacts/test/picker-dark.png");
        v.picker.close();REQUIRE(!v.picker.tiles.capacity()&&!v.picker.layer.capacity());
        v.pref=saved;v.background.dark=false;
        for(int i=0;i<5;i++)wcscpy(v.words.cn[i],entries[i]);
        render(nullptr);
        puts("PICKER_OK 3 tails, legacy preference, Unicode, 5 pages, favorites, recent, cache reuse and release");
    }
    const auto normalWidth=v.width();
    v.choose(0,2,true);render(L"artifacts/test/shift.png");
    REQUIRE(v.width()==normalWidth);
    v.choose(0,0,true);v.mouseIn=true;v.mx=v.strip.pageEnd()-10;v.my=18;
    render(L"artifacts/test/page.png");
    v.mouseIn=false;v.pref.keys[Confirm]=VK_F6;
    render(L"artifacts/test/rebound.png");
    v.pref.resetSection(2);v.pref.tail=Tail::Hidden;
    render(L"artifacts/test/no-tip.png");
    REQUIRE(v.width()<=324+v.foldZone&&v.strip.tip==0);
    v.pref.tail=Tail::Hints;
    v.prefs=true;render(L"artifacts/test/settings.png");
    v.mouseIn=true;
    auto press=[&](Box b){v.mx=b.x+b.w/2;v.my=b.mid();v.click();};
    for(int i=0;i<MarkerCount;i++){
        press(v.ui.markerSwatch(i));REQUIRE(v.pref.marker==MarkerSwatches[i]);
    }
    press(v.ui.markerSwatch(1));
    auto level=v.ui.prefSlide(SelectionTransparency);
    press(level);REQUIRE(v.dragParam==SelectionTransparency&&v.pref.values[SelectionTransparency]==50);
    v.mx=level.x+level.w*.74f;v.sliderMove();v.releaseMouse();
    REQUIRE(v.pref.values[SelectionTransparency]==74);
    v.mouseIn=false;render(L"artifacts/test/marker-settings.png");
    v.prefs=false;render(L"artifacts/test/marker-purple.png");
    v.pref.values[SelectionTransparency]=86;
    v.pref.setMarker(0xE33973);
    render(L"artifacts/test/marker-rose.png");
    v.background.dark=true;render(L"artifacts/test/marker-dark.png");v.background.dark=false;
    v.pref.values[SelectionTransparency]=0;
    v.pref.setMarker(0x402083);render(L"artifacts/test/selection-solid.png");
    v.pref.values[SelectionTransparency]=100;render(L"artifacts/test/selection-clear.png");
    v.mouseIn=true;v.prefs=true;press(v.ui.autoMarker());
    REQUIRE(v.pref.marker==AutoMarker&&v.pref.material==0);
    press(v.ui.markerSwatch(5));
    press(v.ui.tailChoice(2));REQUIRE(v.pref.tail==Tail::Hidden);
    press(v.ui.choice(2));press(v.ui.fontPick(1,v.pref.hasNoto()));
    REQUIRE(v.pref.material==2&&!wcscmp(v.pref.family,L"Microsoft YaHei UI"));
    press(v.ui.section(1));press(v.ui.restore());
    REQUIRE(v.pref.values[SelectionTransparency]==100);
    REQUIRE(v.pref.material==2&&v.section==1&&v.pref.marker==MarkerSwatches[5]);
    press(v.ui.section(0));press(v.ui.restore());
    REQUIRE(v.pref.values[SelectionTransparency]==86);
    REQUIRE(v.pref.marker==AutoMarker&&v.pref.tail==Tail::Hints&&v.pref.material==0&&!wcscmp(v.pref.family,v.pref.defaultFamily));
    v.mouseIn=false;v.until=0;
    v.section=1;render(L"artifacts/test/effects.png");
    v.mouseIn=true;
    press(v.ui.animationToggle());REQUIRE(!v.animationMs());
    v.mouseIn=false;render(L"artifacts/test/effects-motion-off.png");
    v.mouseIn=true;press(v.ui.animationToggle());REQUIRE(v.animationMs()==146);
    press(v.ui.prefSlide(BarTransparency));
    REQUIRE(v.pref.values[BarTransparency]==40&&v.dragParam==BarTransparency);
    v.releaseMouse();v.mouseIn=false;
    render(L"artifacts/test/effects-opacity.png");
    v.pref.values[BarTransparency]=0;
    puts("WIDGET_ALPHA_OK persistence, slider and per-section reset");
    v.section=2;render(L"artifacts/test/keys.png");
    v.mouseIn=true;
    for(int i=0;i<5;i++){
        press(v.ui.corner(i));REQUIRE(v.pref.modeCorner==i);
        if(i==4)continue;
        RECT work{-1920,-200,0,850};
        auto p=ModeIndicator::bounds(work,120,i);
        REQUIRE((i&1?p.right==work.right-28:p.left==work.left+28));
        REQUIRE((i&2?p.bottom==work.bottom-28:p.top==work.top+28));
    }
    REQUIRE(v.ui.hotkey(OpenEmoji).w>0&&v.ui.hotkey(Settings).w==0);
    press(v.ui.hotkey(OpenEmoji));v.key(256|VK_F8);
    REQUIRE(v.pref.keys[OpenEmoji]==(256|VK_F8));
    press(v.ui.hotkey(Language));v.key(VK_CONTROL|256);
    v.dispatch(WM_KEYUP,VK_CONTROL,0);REQUIRE(v.pref.keys[Language]==VK_CONTROL);
    press(v.ui.hotkey(Language));v.key(VK_CONTROL|256);v.key(256|VK_F7);
    REQUIRE(v.pref.keys[Language]==(256|VK_F7));
    v.pref.resetSection(2);v.mouseIn=false;v.until=0;
    REQUIRE(v.pref.keys[Language]==VK_SHIFT&&v.pref.modeCorner==3);
    REQUIRE(v.pref.keys[OpenEmoji]==(768|'E'));
    REQUIRE(v.pref.keys[Punctuation]==(256|VK_OEM_3));
    puts("MODE_PREFS_OK shift, migration, modifier, chord and four corners");
    v.prefs=false;
    wcscpy(v.pref.family,L"Microsoft YaHei UI");render(L"artifacts/test/yahei.png");
    v.pref.resetSection(0);
    const wchar_t* mixed[]={L"对方身上的",L"大幅上升",L"东方时尚",L"对分搜索",L"的方式"};
    for(int i=0;i<5;i++)wcscpy(v.words.cn[i],mixed[i]);
    v.choose(0,2,true);render(L"artifacts/test/phrase.png");

    REQUIRE(v.strip.tip==0);
    v.background.dark=true;render(L"artifacts/test/night.png");
    REQUIRE(v.width()<=v.pref.values[BoxWidth]);
    v.pref.values[BoxWidth]=300;v.pref.values[TypeSize]=21;
    render(L"artifacts/test/tight.png");
    REQUIRE(v.width()<=300&&!wcscmp(v.words.cn[0],mixed[0]));
    for(int i=0;i<5;++i)wcscpy(v.words.cn[i],entries[i]);
    v.words.count=1;v.more=false;v.pref.resetSection(0);
    render(nullptr);
    REQUIRE(!v.strip.paging&&v.strip.pageEnd()<110);
    v.words.count=5;v.more=true;
    v.choose(0,0,true);
    render(L"artifacts/test/night-tip.png");
    v.words.english=v.words.japanese=1;
    wcscpy(v.words.en[0],L"yes");wcscpy(v.words.jp[0],L"はい");
    v.drawer=true;v.expand.set(1,true);v.background.dark=false;
    render(L"artifacts/test/translation.png");
    REQUIRE(v.g.used==v.physical(104));
    v.row=v.index=0;
    v.drawer=false;v.expand.set(0,true);v.choose(0,1,true);v.displayed=1;v.words.def[1]=L"用话表达意思。";
    render(nullptr);REQUIRE(v.extent()==36&&v.bufferHeight()==v.physical(36));
    v.displayed=-1;
    v.choose(0,2,true);
    for(int material=0;material<3;++material){
        v.mica=material==0;v.liquid=material==2;v.dirtySource=true;
        if(!v.mica){
            REQUIRE(v.background.allocate(v.physical(v.width()),v.physical(36)));
            v.background.active=0;
            for(int i=0;i<v.background.width*v.background.height;i++)v.background.pixels()[i]=0xffd7e8fc;
        }
        v.pref.values[SelectionTransparency]=100;v.pref.setMarker(AutoMarker);render(nullptr);
        int count=v.g.used*v.g.surface.w;
        auto original=new unsigned[count];
        memcpy(original,v.g.surface.bits,count*sizeof(unsigned));
        auto shapes=v.g.shapes,composites=v.g.composites;
        v.pref.setMarker(0xE33973);render(nullptr);
        REQUIRE(v.g.shapes==shapes&&v.g.composites==composites);
        int changed=0,solid=0;
        for(int i=0;i<count;i++)if(v.g.surface.bits[i]!=original[i]){
            int x=i%v.g.surface.w,y=i/v.g.surface.w;
            REQUIRE(x>=v.physical(v.px.x+2)&&x<=v.physical(v.px.x+5));
            REQUIRE(y>=v.physical(10)-1&&y<=v.physical(26));
            ++changed;solid+=(v.g.surface.bits[i]&0xFFFFFF)==0xE33973;
        }
        REQUIRE(changed>0&&solid>0);
        memcpy(original,v.g.surface.bits,count*sizeof(unsigned));
        int probe=v.physical(v.py.x+2)*v.g.surface.w+v.physical(v.px.x+15);
        for(int value:{86,50,0}){
            v.pref.values[SelectionTransparency]=value;render(nullptr);
            REQUIRE(v.g.shapes==shapes&&v.g.composites==composites);
            unsigned expected=original[probe];
            Graphics::put(expected,0xE33973,nearest((100-value)*.01f*255));
            REQUIRE(v.g.surface.bits[probe]==expected);
            for(int i=0;i<count;i++)if(v.g.surface.bits[i]!=original[i]){
                int x=i%v.g.surface.w,y=i/v.g.surface.w;
                REQUIRE(x>=v.physical(v.px.x)-1&&x<=v.physical(v.px.x+v.sw.x));
                REQUIRE(y>=v.physical(v.py.x)-1&&y<=v.physical(v.py.x+28));
            }
        }
        delete[] original;
    }
    v.pref.values[SelectionTransparency]=86;
    puts("TINT_OK 0/50/86/100% transparency, preview, persistence, cache and material isolation");
    puts("MARKER_OK preset, custom, automatic, persistence, material pixel isolation");
    v.pref.setMarker(AutoMarker);
    for(int i=1;i<=2;i++){
        v.mica=false;v.liquid=i==2;v.dirtySource=true;
        if(!v.background.allocate(v.physical(v.width()),v.physical(36)))return 3;
        v.background.active=0;
        for(int j=0;j<v.background.width*v.background.height;j++)
            v.background.pixels()[j]=0xffd7e8fc;
        int passes=v.g.blurPasses;
        render(nullptr);
        REQUIRE(v.g.blurPasses==passes+2);
        int composites=v.g.composites;
        v.choose(0,1);v.tick(v.lastTime+.016);
        if(!v.compose())return 4;
        REQUIRE(v.g.composites==composites&&v.g.blurPasses==passes+2);
    }
    printf("GLASS_CACHE_OK matte and liquid\n");
    v.mica=true;v.liquid=false;v.more=false;v.shortcutMode=true;
    v.words={};v.words.count=2;
    wcscpy(v.words.cn[0],L"收到，我稍后回复。");wcscpy(v.words.cn[1],L"已收到，谢谢你的提醒！");
    v.choose(0,0,true);render(L"artifacts/test/shortcuts.png");
    v.shortcutMode=false;v.predicting=true;v.words.count=3;
    wcscpy(v.words.cn[0],L"智能");wcscpy(v.words.cn[1],L"研究");wcscpy(v.words.cn[2],L"课程");
    render(L"artifacts/test/predictions.png");
    for(int i=0;i<2;i++){
        REQUIRE(v.g.resize(v.physical(ModeIndicator::width),v.physical(ModeIndicator::height),120));
        ModeIndicator::draw(v.g,i==0,false,v.pref.markerColor(false));
        save(factory,v,i?L"artifacts/test/en-mode.png":L"artifacts/test/cn-mode.png");
    }
    {
        QuickBar bar;bar.canvas=new Graphics;
        for(int dpi:{96,120,144,192})for(int layout=0;layout<3;++layout){
            bar.canvas->scale=dpi/96.f;bar.style=layout;
            int visible=0;
            auto hit=[&](int x,int y){return bar.hit(MAKELPARAM(MulDiv(x,dpi,96),MulDiv(y,dpi,96)));};
            REQUIRE(hit(8,17)==-1&&hit(QuickBar::width(layout)-1,17)==-1);
            REQUIRE(hit(1,17)==-1&&hit(15,17)==-1&&hit(17,17)==0);
            for(int i=0;i<5;i++){
                Box b=QuickBar::button(i,layout);if(!b.w)continue;
                REQUIRE(b.w>=30&&b.h==34&&b.x+b.w<=QuickBar::width(layout));
                for(int y:{1,17,33})REQUIRE(hit(int(b.x+.5f*b.w),y)==i);
                visible++;
            }
            REQUIRE(visible==(layout==0?4:layout==1?5:3));
            if(layout==1)REQUIRE(hit(128,17)==3&&hit(160,17)==4);
        }
        puts("WIDGET_HIT_OK 3 layouts at 4 DPIs including drag handle, phrase and settings");
    }
    for(int layout=0;layout<3;++layout)for(int shade=0;shade<2;++shade){
        REQUIRE(v.g.resize(v.physical(QuickBar::width(layout)),v.physical(QuickBar::height),120));
        QuickBar::paint(v.g,!shade,shade,-1,!shade,layout);
        auto& image=v.g.surface;
        std::vector<unsigned> resting(image.bits,image.bits+image.w*v.g.used);
        QuickBar::paint(v.g,!shade,shade,QuickBar::gripHover,!shade,layout);
        int changed=0;
        for(int i=0;i<int(resting.size());i++)if(resting[i]!=image.bits[i]){
            REQUIRE(i%image.w<v.physical(QuickBar::grip));
            ++changed;
        }
        REQUIRE(changed>20);
        QuickBar::paint(v.g,!shade,shade,-1,!shade,layout);
        wchar_t file[100];swprintf(file,100,L"artifacts/test/bar-%d-%d.png",layout,shade);
        save(factory,v,file);
    }
    puts("WIDGET_PREFS_OK persisted position with negative monitor, clamped bounds");
    REQUIRE(v.g.type.target&&v.g.fallbackRuns==0);
    printf("DIRECTWRITE_OK shaped=%d fallback=%d\n",v.g.shapes,v.g.fallbackRuns);
    auto& aa=v.g.type.candidates;
    REQUIRE(aa.factory&&aa.failures==0&&aa.tiles>0);
    printf("Candidate masks 3x=%d hinted=%d tiles=%d failures=%d\n",aa.supersampled,aa.hinted,aa.tiles,aa.failures);
    factory->Release();CoUninitialize();return 0;
}
