#pragma once
#include "view.h"

struct Desktop : Preview{
    bool running=true,pendingMove=false,resizing=false,startedWindow=false;
    bool nativeCorners=false,animating=false,tracking=false,systemLocked=false;
    bool bench=false,fixtureOnly=false;
    int dpi=96,regionHeight=0,stale=0,recordModifier=0;
    DetailPopup detail;
    TranslationMenu variants;
    bool detailDirty=false,panning=false;
    float panX=0,panY=0;
    int fromX=0,fromY=0;
    POINT anchor{},grab{},desired{},beforePrefs{};
    double sampleAt=0,displayAt=0,statsSince=0,statsCpu=0,sampleMs=0;
    unsigned statsReads=0;
    int statsFrames=0;
    int physical(float dip)const{return (int)roundf(dip*dpi/96.f);}
    RECT workArea(POINT p)const{
        MONITORINFO m{sizeof(m)};GetMonitorInfoW(MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST),&m);return m.rcWork;
    }
    POINT center(float units,float h)const{
        POINT p{};GetCursorPos(&p);auto r=workArea(p);
        return {(r.left+r.right-physical(units))/2,(r.top+r.bottom-physical(h))/2};
    }
    float extent()const{
        if(prefs)return ui.H;
        if(picker.open)return Picker::height;
        return bottom()+((stats||notice)?33:0);
    }
    POINT clamp(POINT p)const{
        RECT r=workArea({p.x+physical(width()*.5f),p.y+physical(38)});
        int w=physical(prefs?ui.W:width()),h=physical(extent());
        p.x=LONG(limit(float(p.x),float(r.left),float(r.right-w)));
        p.y=LONG(limit(float(p.y),float(r.top),float(r.bottom-h)));
        return p;
    }
    bool transitionsDisabled=false;
    void applyWindowMotion(){
        BOOL disable=!prefs&&!animationMs();
        if(transitionsDisabled==bool(disable))return;
        if(SUCCEEDED(DwmSetWindowAttribute(hwnd,DWMWA_TRANSITIONS_FORCEDISABLED,&disable,sizeof(disable))))
            transitionsDisabled=disable!=FALSE;
    }
    void applyBackdrop(){
        applyWindowMotion();
        // Mica is composed by Windows. Never sample the screen in this mode.
        DWORD value=mica&&!prefs?2:1;
        MARGINS glass{value==2?-1:0,0,0,0};
        if(value==2)glass={-1,-1,-1,-1};
        DwmExtendFrameIntoClientArea(hwnd,&glass);
        DWORD current=0;
        HRESULT hr=DwmSetWindowAttribute(hwnd,38,&value,sizeof(value));
        systemMica=value==2 && SUCCEEDED(hr) && SUCCEEDED(DwmGetWindowAttribute(hwnd,38,&current,sizeof(current))) && current==2;
        DWORD round=2;
        nativeCorners=SUCCEEDED(DwmSetWindowAttribute(hwnd,33,&round,sizeof(round)));
        SetWindowRgn(hwnd,nullptr,FALSE);
        if(mica||prefs){
            DWORD light=1,cb=sizeof(light);
            RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",L"AppsUseLightTheme",RRF_RT_REG_DWORD,nullptr,&light,&cb);
            systemDark=light==0;
            BOOL isDark=!prefs&&(pref.textMode==2||(!pref.textMode&&light==0));
            background.dark=isDark!=FALSE;
            DwmSetWindowAttribute(hwnd,20,&isDark,sizeof(isDark));
            COLORREF edge=prefs?0xffffffffu:isDark?RGB(69,71,76):RGB(207,210,216);
            DwmSetWindowAttribute(hwnd,34,&edge,sizeof(edge));
            background.reset();g.glass.reset();
        }
        if(!SetWindowDisplayAffinity(hwnd,mica||prefs?0:0x11) && !mica&&!prefs){
            liquid=false;mica=true;applyBackdrop();notify(L"切回云母");
        }
    }
    void style(int n){
        cancelHint();mica=n==0;liquid=n==2;
        if(mica)SetWindowRgn(hwnd,nullptr,FALSE);
        pref.material=styleId();pref.dirty=true;
        applyBackdrop();
        dirtySource=dirtyFilter=dirtyGlass=regionDirty=repaint=true;sampleAt=0;
        if(!prefs)resizeWindow(anchor);
    }
    int styleId()const{return mica?0:liquid?2:1;}
    void shape(){
        if(!regionDirty&&regionHeight==physical(barH()))return;
        regionDirty=false;regionHeight=physical(barH());
        if(!prefs)SetWindowPos(hwnd,nullptr,0,0,physical(width()),physical(extent()),SWP_NOMOVE|SWP_NOACTIVATE|SWP_NOZORDER);
    }
    int bufferHeight()const{
        if(prefs||picker.open)return physical(extent());
        // Reserve expansion space only for components actually in use.
        return physical(maxBarH()+((stats||notice)?33:0));
    }
    bool resizeWindow(POINT pos){
        resizing=true;
        g.setDpi(float(dpi));
        if(!prefs&&words.count)layoutStrip(true);
        anchor=clamp(pos);
        int w=physical(prefs?ui.W:width()),h=bufferHeight();
        SetWindowPos(hwnd,HWND_TOPMOST,anchor.x,anchor.y,w,!prefs?physical(extent()):h,SWP_NOACTIVATE|SWP_NOOWNERZORDER);
        bool ok=g.resize(w,h,float(dpi));
        regionDirty=false;regionHeight=physical(barH());
        dirtySource=true;repaint=true;stale=0;sampleAt=0;displayAt=0;
        resizing=false;return ok;
    }
    void adjustLocation(){
        POINT next=clamp(anchor);
        if(next.x!=anchor.x||next.y!=anchor.y){desired=next;pendingMove=true;}
    }
    void cancelHint(){
        KillTimer(hwnd,2);hoverId=-1;variants.close();
        if(displayed>=0||detail.window){
            displayed=-1;detailDirty=false;detail.dismiss();repaint=true;
        }
    }
    void requestHint(int id){
        if(id==hoverId)return;
        if(strip.tip>0)repaint=true;
        cancelHint();
        if(candidateHit(id)){hoverId=id;SetTimer(hwnd,2,210,nullptr);}
    }
    void showHint(){
        KillTimer(hwnd,2);if(variants.open())return;
        if(candidateHit(hoverId)&&mouseIn&&!moving&&!prefs){
            // Only show a definition or the full version of a clipped label.
            if(hoverId<MaxChoices&&!words.def[hoverId]&&
               g.measure(words.cn[hoverId],float(pref.values[TypeSize]),400,pref.family,true)<=cell(0,hoverId).w-22)return;
            displayHint(hoverId);
        }
    }
    void displayHint(int id){
        if(!candidateHit(id)||hoverId!=id||!mouseIn||moving||prefs||picker.open)return;
        displayed=id;detailDirty=repaint=true;
    }
    float hintCenter(int r,int i){
        auto b=cell(r,i);
        if(!r)return b.x+b.w*.5f;
        float width=g.measure(item(r,i),r==JapaneseRow?JapaneseSize:14.f,400,r==JapaneseRow?JapaneseFace:EnglishFace,true);
        return b.x+fminf(b.w*.5f,25.f+width*.5f);
    }
    void updateHint(bool sample){
        if(displayed<0)return;
        if(!candidateHit(displayed)||(!variants.open()&&(displayed!=hoverId||!mouseIn))||prefs||picker.open||moving){
            cancelHint();return;
        }
        int r=displayed/MaxChoices,i=displayed%MaxChoices;
        int center=anchor.x+physical(hintCenter(r,i));
        const wchar_t* term=item(r,i);
        const wchar_t* tags[]={L"释义",L"英语",L"日语"};
        const wchar_t* tag=tags[r];
        const wchar_t* body=r?words.cn[words.translatedIndex]:words.def[i];
        wchar_t meaning[540]{};
        if(r&&!variants.open()){
            const wchar_t* note=words.def[words.translatedIndex];
            const wchar_t* usage=nullptr;
            if(r==EnglishRow){
                for(int j=0;j<words.senseCount;j++)
                    if(!wcscmp(words.en[i],words.senses[j].text)&&*words.senses[j].usage){
                        usage=words.senses[j].usage;break;
                    }
            }else if(wcscmp(term,words.jp[i]))usage=words.jp[i];
            if(usage||note){
                swprintf(meaning,540,L"%.255ls%ls%.95ls%ls%.150ls",body,
                         usage?L" · ":L"",usage?usage:L"",note?L"  ":L"",note?note:L"");
                body=meaning;
            }
        }
        wchar_t shortcut[36]{};
        if(!r&&shortcutMode&&body){
            swprintf(shortcut,36,L"/%ls",body);
            tag=L"短语";body=term;term=shortcut;
        }
        bool ok=detail.update(hwnd,workArea({center,anchor.y}),center,dpi,pref,styleId(),
                              dark(),term,tag,body,detailDirty,sample,variants.open()?&variants:nullptr);
        detailDirty=false;
        if(!ok)cancelHint();
    }
    void togglePrefs(){
        cancelHint();until=0;
        panning=false;
        prefs=!prefs;record=-1;dragParam=-1;
        if(prefs){beforePrefs=anchor;background.reset();g.glass.reset();}
        else{
            releasePreview();
            mica=pref.material==0;liquid=pref.material==2;
            pref.save();layoutStrip(true);
        }
        applyBackdrop();
        if(!resizeWindow(prefs?center(ui.W,ui.H):beforePrefs))running=false;
    }
    void updateStats(bool start){
        double t=now();
        if(!start&&t-statsSince<.999)return;
        if(!start){
            double period=t-statsSince;

            swprintf(telemetry,128,L"CPU %.2f%%   %.0f MiB   更新 %.0f/s   取样 %.0f/s",
                cpuPercent(processMs()-statsCpu,period),residentMiB(),(frames-statsFrames)/period,(background.reads-statsReads)/period);
            repaint=true;
        }
        statsSince=t;statsFrames=frames;statsCpu=processMs();statsReads=background.reads;
    }
    void invoke(int id){
        cancelHint();
        if(id==Settings){commandFromMouse(Settings);return;}
        if(id==Reset){pendingMove=true;desired=center(width(),80);}
        action(id);
        if(id==Switch)style((styleId()+1)%3);
        if(id==Translate){sampleAt=0;regionDirty=true;if(!animationMs())adjustLocation();}
        if(id==Background){regionDirty=true;updateStats(true);adjustLocation();}
    }
    int hit()const{
        if(picker.open)return picker.hit(width(),mx,my);
        if(my<top||my>=barH()||mx<0||mx>=width())return -1;
        if(my<strip.baseHeight()&&mx>=strip.controlsStart())return strip.controlHit(mx,my);
        for(int r=0;r<(drawer?words.rows():1);r++){
            int count=r==0?strip.count:words.length(r);
            for(int i=0;i<count;i++)if(*item(r,i)&&cell(r,i).has(mx,my-top))return r*MaxChoices+i;
        }
        return -1;
    }
    virtual void barTransparencyChanged(){}
    void sliderMove(){
        int i=dragParam;Box b=ui.prefSlide(i);auto s=param[i];
        int n=int(roundf(mix(float(s.low),float(s.high),limit((mx-b.x)/b.w,0,1))));
        if(pref.values[i]!=n){
            pref.values[i]=n;pref.dirty=true;repaint=true;
            if(i==BarTransparency)barTransparencyChanged();
        }
    }
    void pointer(float x,float y){
        if(!mouseIn){
            TRACKMOUSEEVENT event{sizeof(event),TME_LEAVE,hwnd,0};TrackMouseEvent(&event);
            mouseIn=true;
        }
        int oldHit=prefs?-1:hit();
        mx=x;my=y;
        if(panning&&prefs&&scene.photo.w){
            float z=scene.photo.fit(scene.w,scene.h);
            float dx=z*scene.photo.w-scene.w,dy=z*scene.photo.h-scene.h;
            if(dx>1)pref.cropX=clipi(int(roundf(fromX-(mx-panX)*g.scale*1000.f/dx)),1000);
            if(dy>1)pref.cropY=clipi(int(roundf(fromY-(my-panY)*g.scale*1000.f/dy)),1000);
            SetCursor(LoadCursorW(nullptr,IDC_SIZEALL));pref.dirty=repaint=true;return;
        }
        if(dragParam>=0){sliderMove();return;}
        if(moving){
            POINT p;GetCursorPos(&p);
            POINT loc{p.x-grab.x,p.y-grab.y};
            if(abs(loc.x-anchor.x)+abs(loc.y-anchor.y)>physical(3))wasMoved=true;
            if(wasMoved){desired=clamp(loc);pendingMove=(desired.x!=anchor.x || desired.y!=anchor.y);}
            return;
        }
        if(prefs){
            requestHint(-1);repaint=true;
            if(section!=2&&scene.photo.w&&over(ui.samplePanel()))SetCursor(LoadCursorW(nullptr,IDC_SIZEALL));
            return;
        }
        if(variants.open())return;
        int hitId=hit();
        if(picker.open){
            if(hitId!=picker.hot){picker.hot=hitId;repaint=true;}
            return;
        }
        if(hitId!=oldHit&&(hitId>=Picker::Toggle||oldHit>=Picker::Toggle))repaint=true;
        if(candidateHit(hitId)){
            selectionTouched=true;
            if(hitId!=row*MaxChoices+index)choose(hitId/MaxChoices,hitId%MaxChoices);
            requestHint(hitId);
        }else requestHint(-1);
        // Only edge lighting responds to the pointer. Keyboard motion reuses
        // the existing material and never requests a new capture on its own.
        if(liquid&&animationMs()&&pref.values[Highlight]&&(fabsf(mx-shineX.x)>12||fabsf(my-shineY.x)>8)){
            shineX.set(mx,true);shineY.set(my,true);dirtyGlass=true;repaint=true;
        }
    }
    // COLORREF stores red in the low byte. The renderer and INI use #RRGGBB.
    static unsigned swapRedBlue(unsigned c){
        return ((c&255u)<<16)|(c&0x00ff00u)|((c>>16)&255u);
    }
    void chooseMarker(bool tint=false){
        static COLORREF custom[16]={};
        static bool initialized=false;
        if(!initialized){
            for(int i=0;i<16;i++)custom[i]=i<MarkerCount?swapRedBlue(MarkerSwatches[i]):RGB(255,255,255);
            initialized=true;
        }
        CHOOSECOLORW picker{sizeof(picker)};
        picker.hwndOwner=hwnd;
        picker.lpCustColors=custom;
        picker.rgbResult=swapRedBlue(tint?(pref.centerColor==AutoMarker?0xf9fbff:pref.centerColor):pref.markerColor(false));
        picker.Flags=CC_RGBINIT|CC_FULLOPEN;
        if(ChooseColorW(&picker)){
            if(tint){pref.centerMode(true);pref.centerColor=swapRedBlue(picker.rgbResult);}
            else pref.setMarker(swapRedBlue(picker.rgbResult));
        }
        repaint=true;
    }
    bool setWallpaper(const wchar_t* file){
        Wallpaper photo;
        if(*file&&!photo.load(file))return false;
        scene.photo=std::move(photo);scene.w=0;scene.pass=-1;
        lstrcpynW(pref.wallpaper,file,MAX_PATH);
        pref.cropX=pref.cropY=500;pref.dirty=repaint=true;
        return true;
    }
    void wallpaperMenu(){
        auto menu=CreatePopupMenu();
        AppendMenuW(menu,MF_STRING,1,L"选择本机图片…");
        AppendMenuW(menu,MF_STRING|(scene.photo.w?0:MF_GRAYED),2,L"图片居中");
        AppendMenuW(menu,MF_STRING|(*pref.wallpaper?0:MF_CHECKED),3,L"恢复默认背景");
        POINT pt{};GetCursorPos(&pt);
        UINT cmd=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,pt.x,pt.y,0,hwnd,nullptr);
        DestroyMenu(menu);until=0;repaint=true;
        if(cmd==1){
            wchar_t file[MAX_PATH]{};
            OPENFILENAMEW f{sizeof(f)};f.hwndOwner=hwnd;f.lpstrFile=file;f.nMaxFile=MAX_PATH;
            f.lpstrTitle=L"选择预览壁纸";
            f.lpstrFilter=L"本地图片 (*.png;*.jpg;*.jpeg;*.bmp;*.webp)\0*.png;*.jpg;*.jpeg;*.bmp;*.webp\0\0";
            f.Flags=OFN_EXPLORER|OFN_NOCHANGEDIR|OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_DONTADDTORECENT;
            if(GetOpenFileNameW(&f)){
                if(setWallpaper(file))notify(L"已切换预览壁纸，拖动预览区可调整取景。");
                else notify(L"图片读取失败，请试用本地 PNG 或 JPEG 图片。");
            }
        }
        if(cmd==2){pref.cropX=pref.cropY=500;pref.dirty=true;}
        if(cmd==3)setWallpaper(L"");
    }
    void chooseFont(){
        LOGFONTW font{};
        font.lfHeight=-physical(float(pref.values[TypeSize]));
        font.lfCharSet=DEFAULT_CHARSET;
        lstrcpynW(font.lfFaceName,pref.family,LF_FACESIZE);
        CHOOSEFONTW cf{sizeof(cf)};
        cf.hwndOwner=hwnd;cf.lpLogFont=&font;
        cf.Flags=CF_SCREENFONTS|CF_FORCEFONTEXIST|CF_INITTOLOGFONTSTRUCT|CF_NOVERTFONTS|CF_NOSTYLESEL|CF_NOSIZESEL;
        if(ChooseFontW(&cf)&&font.lfFaceName[0]){
            lstrcpynW(pref.family,font.lfFaceName,LF_FACESIZE);
            pref.dirty=true;
        }
        repaint=true;
    }
    void click(){
        recordModifier=0;
        cancelHint();repaint=true;
        if(prefs){
            bool corners=section==2&&now()>=until&&record<0;
            record=-1;
            if(corners)for(int i=0;i<5;i++)if(over(ui.corner(i))){
                pref.modeCorner=i;pref.dirty=true;
                if(hwnd)PostMessageW(hwnd,WM_APP+74,0,0);
                return;
            }
            if(over(ui.quitDialog())){closeSettings();return;}
            if(section!=2&&over(ui.wallpaperMenu())){wallpaperMenu();return;}
            if(section!=2&&over(ui.samplePanel())&&scene.photo.w){
                panning=true;panX=mx;panY=my;fromX=pref.cropX;fromY=pref.cropY;
                if(hwnd)SetCapture(hwnd);return;
            }
            for(int i=0;i<2;i++)if(over(ui.advanced(i))){PostMessageW(hwnd,WM_APP+72,i,0);return;}
            for(int i=0;i<3;i++)if(over(ui.section(i))){section=i;until=0;return;}
            if(over(ui.restore())){
                pref.resetSection(section);
                if(section==1)barTransparencyChanged();
                notify(L"已恢复本页默认设置");return;
            }
            if(section==0){
                for(int i=0;i<5;i++)if(over(ui.columnChoice(i))){
                    pref.columns=i+4;pref.dirty=true;return;
                }
                if(over(ui.expandToggle())){pref.expandable=!pref.expandable;pref.dirty=true;return;}
                if(over(ui.smoothToggle())){pref.smoothText=!pref.smoothText;pref.dirty=true;return;}
                if(over(ui.autoMarker())){pref.setMarker(AutoMarker);return;}
                for(int i=0;i<MarkerCount;i++)if(over(ui.markerSwatch(i))){pref.setMarker(MarkerSwatches[i]);return;}
                if(over(ui.customMarker())){chooseMarker();return;}
                if(now()>=until)for(int i=0;i<3;++i)if(over(ui.tailChoice(i))){
                    pref.tail=i==0?Tail::Hints:i==1?Tail::Library:Tail::Hidden;pref.dirty=true;return;
                }
                for(int i=0;i<4;i++){
                    if(i<3&&over(ui.choice(i))){pref.material=i;pref.dirty=true;return;}
                    if(over(ui.fontPick(i,pref.hasNoto()))){
                        if(i==3)chooseFont();
                        else{wcscpy(pref.family,i==0?pref.defaultFamily:i==1?L"Microsoft YaHei UI":L"DengXian");pref.dirty=true;}
                        return;
                    }
                }
            }
            if(section==3){
                if(over(ui.centerToggle())){pref.centerMode(!pref.centerIndependent);return;}
                if(over(ui.centerBack())){section=1;until=0;return;}
                if(over(ui.useLiquid())){pref.material=2;pref.dirty=true;return;}
                for(int i=0;i<5;i++)if(over(ui.centerPalette(i))){
                    pref.centerMode(true);pref.centerColor=centerColors[i];return;
                }
                if(over(ui.centerPicker())){chooseMarker(true);return;}
                for(int i:{CenterTransparency,CenterBlur}){
                    Box r=ui.prefSlide(i);
                    if(over({r.x-7,r.y-4,r.w+14,r.h+8})){
                        pref.centerMode(true);dragParam=i;sliderMove();SetCapture(hwnd);return;
                    }
                }
                return;
            }
            if(section==1&&over(ui.animationToggle())){
                pref.animations=!pref.animations;pref.dirty=true;
                if(!pref.animations)motion.finish();
                return;
            }
            if(section==1&&now()>=until&&over(ui.centerSettings())){section=3;return;}
            if(section==1&&now()>=until)for(int i=0;i<3;i++)if(over(ui.glassStyle(i))){
                pref.material=i;pref.dirty=true;return;
            }
            if(section<2){
                for(int i=0;i<CenterTransparency;i++){
                    if((section==0)!=onCandidatePage(i))continue;
                    if(i==Speed&&!animationMs())continue;
                    Box r=ui.prefSlide(i);
                    if(over({r.x-7,r.y-4,r.w+14,r.h+8})){
                        dragParam=i;sliderMove();SetCapture(hwnd);return;
                    }
                }
                if(section==1)for(int i=0;i<2;++i)if(over(ui.launcher(i))){
                    if(hwnd)PostMessageW(hwnd,WM_APP+77,i,0);return;
                }
                if(section==1)for(int i=0;i<3;i++)if(over(ui.theme(i))){pref.textMode=i;pref.dirty=true;return;}
            }else for(int i:keyActions)if(over(ui.hotkey(i))){record=i;until=0;return;}
            return;
        }

        if(!picker.open&&stats&&over(meter())){invoke(Background);return;}
        POINT p;GetCursorPos(&p);grab={p.x-anchor.x,p.y-anchor.y};
        selectionTouched=true;
        moving=true;wasMoved=false;pressed=hit();SetCapture(hwnd);
    }
    void releaseMouse(){
        panning=false;
        if(dragParam>=0)repaint=true;
        bool clickOnly=moving&&!wasMoved;
        int code=pressed;
        moving=false;dragParam=pressed=-1;if(GetCapture()==hwnd)ReleaseCapture();
        if(clickOnly)activateHit(code);
    }
    void activateHit(int code){
        selectionTouched=true;
        if(picker.open){
            if(code!=hit())return;
            if(code==Picker::Close)commandFromMouse(Picker::Toggle);
            else if(code>=Picker::Tab&&code<Picker::Close)picker.switchTo(code-Picker::Tab);
            else if(code==Picker::Prev||code==Picker::Next)picker.switchTo(picker.tab,picker.page+(code==Picker::Next?1:-1));
            else if(code>=Picker::Category&&code<Picker::Cell)picker.categoryAction(code);
            else if(code>=Picker::Cell)commandFromMouse(code);
            repaint=true;return;
        }
        if(code==Picker::Toggle)commandFromMouse(Picker::Toggle);
        else if(code==FoldHit&&strip.foldable){toggleExpanded();adjustLocation();}
        else if(code==PrevHit)commandFromMouse(PreviousPage);else if(code==NextHit)commandFromMouse(NextPage);
        else if(candidateHit(code)){
            int target=code/MaxChoices,col=code%MaxChoices;
            choose(target,col,true);
            if(target>0&&!words.faces){
                cancelHint();variants.show(words,target,col);
                if(variants.open()){
                    displayed=code;detailDirty=repaint=true;
                    return;
                }
            }
            commandFromMouse(Confirm);
        }
    }
    bool key(int code){
        int vk=code&255;
        if(vk==VK_CONTROL||vk==VK_SHIFT||vk==VK_MENU){
            if(record==Language)recordModifier=vk;
            return true;
        }
        recordModifier=0;
        if(vk==VK_ESCAPE){
            if(record>=0)record=-1;
            else if(prefs)closeSettings();
            else if(drawer)invoke(Translate);
            else PostMessageW(hwnd,WM_CLOSE,0,0);
            repaint=true;return true;
        }
        if(record>=0){
            if(code==vk && ((vk>='A'&&vk<='Z') || (vk>='0'&&vk<='9'&&record!=choiceAction(vk-'1')))){
                notify(L"请避免与拼音或数字选词冲突");return true;
            }
            if(vk==VK_LWIN||vk==VK_RWIN||(code&1024&&(vk==VK_F4||vk==VK_TAB||vk==VK_SPACE))){
                notify(L"系统保留的组合键");return true;
            }
            for(int i:keyActions)if(i!=record&&pref.keys[i]==code){
                wchar_t msg[120];swprintf(msg,120,L"已用于「%ls」，请换一个组合键",defaults[i].name);notify(msg);return true;
            }
            pref.keys[record]=code;pref.dirty=true;record=-1;notify(L"已设置");return true;
        }
        for(int i:keyActions)if(code==pref.keys[i]){
            if(!prefs)invoke(i);
            return true;
        }
        return false;
    }
    virtual void commandFromMouse(int id)=0;
    virtual void closeSettings()=0;
    virtual LRESULT dispatch(UINT msg,WPARAM w,LPARAM l){
        switch(msg){
        case DetailPopup::MenuFocus:
            if(variants.open()&&detail.window&&(HWND)l==detail.window){
                int i=int(w)-1;variants.hot=variants.enabled(i)?i:-1;
                detailDirty=repaint=true;
            }
            return 0;
        case DetailPopup::MenuCommit:
            if(variants.open()&&detail.window&&(HWND)l==detail.window&&variants.enabled(int(w)))
                commandFromMouse(TranslationMenu::Commit+int(w));
            return 0;
        case WM_NCCALCSIZE:return 0;
        case WM_PAINT:{PAINTSTRUCT ps;BeginPaint(hwnd,&ps);EndPaint(hwnd,&ps);repaint=true;return 0;}
        case WM_ERASEBKGND:return 1;
        case WM_DPICHANGED:
            dpi=HIWORD(w);
            if(startedWindow&&!resizing){auto r=(RECT*)l;resizeWindow({r->left,r->top});}
            return 0;
        case WM_DISPLAYCHANGE:if(startedWindow)adjustLocation();sampleAt=0;return 0;
        case WM_SETTINGCHANGE:{
            bool previous=systemAnimations;refreshSystemAnimations();
            if(previous!=systemAnimations){
                applyWindowMotion();repaint=true;
                if(!animationMs()){motion.finish();if(dragParam==Speed)releaseMouse();}
            }
            break;
        }
        case WM_CLOSE:running=false;return 0;
        case WM_DESTROY:RemovePropW(hwnd,L"FluentGlassMatte");running=false;PostQuitMessage(0);return 0;
        case WM_TIMER:
            if(w==2)showHint();else if(w==1){KillTimer(hwnd,1);notice=false;regionDirty=repaint=true;}
            return 0;
        case WM_CAPTURECHANGED:
            panning=false;
            if(dragParam>=0)repaint=true;
            moving=false;pressed=-1;dragParam=-1;return 0;
        case WM_MOUSEMOVE:pointer(GET_X_LPARAM(l)/g.scale,GET_Y_LPARAM(l)/g.scale);return 0;
        case WM_MOUSELEAVE:mouseIn=false;picker.hot=-1;if(!variants.open())cancelHint();repaint=true;return 0;
        case WM_LBUTTONDOWN:mx=GET_X_LPARAM(l)/g.scale;my=GET_Y_LPARAM(l)/g.scale;mouseIn=true;click();return 0;
        case WM_LBUTTONUP:mx=GET_X_LPARAM(l)/g.scale;my=GET_Y_LPARAM(l)/g.scale;releaseMouse();return 0;
        case WM_RBUTTONUP:
            if(prefs&&section!=2&&ui.samplePanel().has(GET_X_LPARAM(l)/g.scale,GET_Y_LPARAM(l)/g.scale)){wallpaperMenu();return 0;}
            if(!prefs&&picker.open){
                int cell=picker.hit(width(),GET_X_LPARAM(l)/g.scale,GET_Y_LPARAM(l)/g.scale)-Picker::Cell;
                if(picker.favorite(cell,pref.path))repaint=true;
                return 0;
            }
            commandFromMouse(Settings);return 0;
        case WM_MOUSEWHEEL:
            if(picker.open){picker.switchTo(picker.tab,picker.page+(GET_WHEEL_DELTA_WPARAM(w)>0?-1:1));repaint=true;return 0;}
            if(!prefs)commandFromMouse(GET_WHEEL_DELTA_WPARAM(w)>0?PreviousPage:NextPage);return 0;
        case WM_KILLFOCUS:recordModifier=0;break;
        case WM_KEYUP:case WM_SYSKEYUP:
            if(record==Language&&recordModifier&&recordModifier==int(w)){
                pref.keys[Language]=recordModifier;recordModifier=0;record=-1;
                pref.dirty=true;notify(L"已设置");return 0;
            }
            break;
        case WM_KEYDOWN:case WM_SYSKEYDOWN:{
            if(w==VK_F4&&GetKeyState(VK_MENU)<0)break;
            int mods=(GetKeyState(VK_CONTROL)<0?256:0)|(GetKeyState(VK_SHIFT)<0?512:0)|(GetKeyState(VK_MENU)<0?1024:0);
            if(key(int(w)|mods))return 0;
            break;
        }
        }
        return DefWindowProcW(hwnd,msg,w,l);
    }
    static LRESULT CALLBACK proc(HWND window,UINT msg,WPARAM w,LPARAM l){
        auto app=(Desktop*)GetWindowLongPtrW(window,GWLP_USERDATA);
        if(msg==WM_NCCREATE){app=(Desktop*)((CREATESTRUCTW*)l)->lpCreateParams;app->hwnd=window;SetWindowLongPtrW(window,GWLP_USERDATA,(LONG_PTR)app);}
        return app?app->dispatch(msg,w,l):DefWindowProcW(window,msg,w,l);
    }
    bool pump(){
        MSG msg{};
        while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){
            if(msg.message==WM_QUIT){running=false;break;}
            TranslateMessage(&msg);DispatchMessageW(&msg);
        }
        return running;
    }
    bool frame(double t,bool force=false){
        bool relocated=pendingMove;
        if(relocated){
            anchor=desired;pendingMove=false;
            SetWindowPos(hwnd,nullptr,anchor.x,anchor.y,0,0,SWP_NOSIZE|SWP_NOACTIVATE|SWP_NOZORDER|SWP_NOCOPYBITS);
        }
        bool tickDue=(animating||repaint)&&t>=displayAt;
        if(tickDue || force){
            float prev=expand.x;
            animating=tick(t);
            if(expand.x!=prev){
                if(!drawer&&expand.x<=0)layoutStrip(true);
                adjustLocation();dirtyGlass=true;
            }
        }
        bool sampled=false;
        if(!prefs){
            if((g.surface.w!=physical(width())||g.surface.h!=bufferHeight())&&!resizeWindow(anchor))return false;
            int h=physical(maxBarH());
            bool need=!picker.open&&!mica&&(relocated||t>=sampleAt||background.height!=h||background.active<0);
            if(mica||picker.open)sampleAt=t+3600;
            if(need){
                sampled=true;
                double start=now();
                int change=background.read(anchor.x,anchor.y+physical(top),physical(width()),h);
                sampleMs+=(now()-start)*1000;
                if(change<0)return g.check(E_FAIL,L"无法取样窗口下方的局部背景");
                if(change>0){
                    bool first=!background.classified,oldDark=dark();
                    background.analyze(pref.textMode,physical(barH()));
                    if(hwnd&&(first||oldDark!=dark())){
                        BOOL darkFrame=dark();DWORD edge=0xfffffffeu;
                        DwmSetWindowAttribute(hwnd,20,&darkFrame,sizeof(darkFrame));
                        DwmSetWindowAttribute(hwnd,34,&edge,sizeof(edge));
                    }
                    dirtySource=repaint=true;stale=0;
                }else if(stale<24)++stale;
                sampleAt=t+LocalBackdrop::interval(stale,pref.textMode==0);
            }
            if(stats)updateStats(false);
        }
        if(tickDue||force||relocated||(!prefs&&!picker.open&&!mica&&dirtySource)){
            shape();
            if(!draw())return false;
            // SetWindowPos may invalidate client pixels. They were just
            // presented, so do not render the same frame a second time.
            ValidateRect(hwnd,nullptr);
            repaint=false;
            displayAt=t+(moving?.016:.0083);
        }
        if(displayed>=0)updateHint(sampled);
        return true;
    }

};
