#pragma once
#include "model.h"
#include "vector_icon.h"
#include "picker.h"
#include "widget.h"

constexpr unsigned Ink=0x202020,Muted=0x626262,Accent=0x202020,White=0xFFFFFF,Light=0xE7E7E7;
#include "backdrop.h"
#include "detail.h"
#include "wallpaper.h"
#include "meters.h"
struct Preview {
    Graphics g;
    HWND hwnd=nullptr;
    Layout ui{774,480,0};
    Options pref;
    Picker picker;
    LocalBackdrop background;
    bool mica=true,systemMica=false,systemDark=false;
    double materialMs=0;
    bool liquid=true,stats=false,autoTone=false;
    bool dirtyGlass=true,dirtySource=true,dirtyFilter=true;
    int example=0,page=0,index=0,row=0,record=-1,section=0,dragParam=-1;
    bool drawer=false,prefs=false,moving=false,wasMoved=false,mouseIn=false,repaint=true,verify=false;
    float mx=-1000,my=-1000;
    static constexpr float top=0,mainHeight=36,extraHeight=68,rowStep=32,pageZone=52,libraryZone=36,foldZone=28;
    enum { PrevHit=81,NextHit=82,FoldHit=83 };
    bool expanded=false;
    // Once a candidate was inspected, do not let late network results
    // change its number, even if the pointer has already left the strip.
    bool selectionTouched=false;
    int capacity()const{return pref.columns*(expanded&&pref.expandable?3:1);}
    virtual void toggleExpanded(){}
    wchar_t telemetry[128]=L"性能采样中…";
    int origin=0,pressed=-1;
    double until=0;
    int frames=0,presentInterval=1;
    wchar_t message[120]{};
    Spring px,py,sw,expand,tabX,shineX,shineY;
    // Only the new glyphs move. No old text layers or extra glass passes.
    struct WordMotion {
        double until[MaxChoices]{},duration=0;
        float remaining[MaxChoices]{};
        bool running=false;
        void finish(){if(running)*this={};}
        void update(const std::wstring* before,int count,const Words& next,int speed,double when){
            if(!count||!next.count||!speed){finish();return;}
            duration=fmin(.120,speed*.00068);
            for(int i=0;i<next.count;i++)
                if(i>=count||before[i]!=next.cn[i])until[i]=when+duration;
            for(int i=next.count;i<MaxChoices;++i)until[i]=0;
            advance(when);
        }
        bool advance(double when){
            running=false;
            for(int i=0;i<MaxChoices;i++){
                float r=until[i]>when?unit(float((until[i]-when)/duration)):0;
                remaining[i]=r*r;running|=r>0;
            }
            return running;
        }
    } motion;
    int hoverId=-1,displayed=-1;
    Words words{};
    bool shortcutMode=false,predicting=false,more=false,notice=false,regionDirty=true;
    struct Strip {
        float width=0,tip=0,pager=0,side=0;
        int lines=1,count=0;
        bool paging=false,library=false,foldable=false,unfolded=false;
        float baseHeight()const{return mainHeight+(lines-1)*rowStep;}
        bool stacked()const{return lines>1;}
        bool splitTop()const{return lines==2&&tip>0&&paging;}
        float foldStart()const{return width-(foldable?foldZone:0);}
        float pageEnd()const{return foldStart()-tip;}
        float controlsStart()const{return stacked()?width-side:pageEnd()-pager;}
        Box railBox(int line,float x,float span)const{
            float from=line?2+line*rowStep:0;
            float to=line==lines-1?baseHeight():2+(line+1)*rowStep;
            return {x,from,span,to-from};
        }
        Box tipBox()const{
            return stacked()?railBox(lines-1,width-side,side):railBox(0,pageEnd(),tip);
        }
        Box foldBox()const{
            if(stacked()&&!splitTop())return railBox(0,width-side,side);
            return railBox(0,foldStart(),foldZone);
        }
        Box pageBox(int next)const{
            if(!stacked())return railBox(0,pageEnd()-pager+next*pager*.5f,pager*.5f);
            if(splitTop()){
                float span=(side-foldZone)*.5f;
                return railBox(0,width-side+next*span,span);
            }
            if(lines==3&&!tip)return railBox(next+1,width-side,side);
            return railBox(1,width-side+next*side*.5f,side*.5f);
        }
        int controlHit(float x,float y)const{
            if(foldable&&foldBox().has(x,y))return FoldHit;
            if(paging){
                if(pageBox(0).has(x,y))return PrevHit;
                if(pageBox(1).has(x,y))return NextHit;
            }
            if(library&&tipBox().has(x,y))return Picker::Toggle;
            return -1;
        }
        Box slots[MaxChoices]{};
    } strip;
    float cachedHeight=-1;
    LARGE_INTEGER frequency{},started{};
    double lastTime=0;
    double now()const{LARGE_INTEGER t;QueryPerformanceCounter(&t);return double(t.QuadPart-started.QuadPart)/frequency.QuadPart;}
    bool systemAnimations=true;
    int animationMs()const{return pref.animations&&systemAnimations?pref.values[Speed]:0;}
    void refreshSystemAnimations(){
        BOOL enabled=TRUE;
        if(!verify&&SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&enabled,0))systemAnimations=enabled!=FALSE;
    }
    void init(bool automated){
        verify=automated;pref.defaultFamily=g.type.candidateFamily();pref.init(automated);
        QueryPerformanceFrequency(&frequency);QueryPerformanceCounter(&started);
        refreshSystemAnimations();
        tabX.set(0,true);expand.set(0,true);
        choose(0,0,true);
    }
    float width()const{return picker.open?(std::min)(340.f,float(pref.values[BoxWidth])):strip.width>0?strip.width:276.f;}
    float drawerHeight()const{return extraHeight;}
    float barH()const{return strip.baseHeight()+expand.x*drawerHeight();}
    float maxBarH()const{return strip.baseHeight()+((drawer||expand.x>0)?drawerHeight():0);}
    bool candidateHit(int code)const{
        if(code<0||code>=WordRowCount*MaxChoices)return false;
        int r=code/MaxChoices,i=code%MaxChoices;
        return r==0?i<strip.count&&i<words.count:drawer&&i<words.length(r);
    }
    bool dark()const{return centerNight(pref,liquid&&!mica,background.dark,background.luma);}
    const wchar_t* item(int r,int i)const{return words.text(r,i);}
    Box bar(int)const{return {0,0,width(),barH()};}

    // The bar, hit regions and slider share measured DirectWrite advances.
    Strip measureStrip(const Words& data,bool paging,bool translations=false,float available=0) {
        g.smoothFace=pref.smoothText?pref.family:nullptr;
        Strip result{};
        result.unfolded=expanded&&pref.expandable&&!prefs&&!predicting;
        const int n=result.count=clipi(data.count,pref.columns*(result.unfolded?3:1));
        if(!n)return result;
        const int cols=(std::min)(n,pref.columns);
        result.lines=(n+cols-1)/cols;
        result.foldable=pref.expandable&&(paging||result.unfolded)&&(prefs||!predicting);
        result.paging=paging;
        const float limitWidth=available>0?fminf(available,float(pref.values[BoxWidth])):float(pref.values[BoxWidth]);
        const float controls=8+(result.foldable?foldZone:0);
        // Preserve one full character and its shortcut even at 300 DIP / 8 columns.
        const float spare=limitWidth-controls-28*cols;
        result.pager=paging?limit(spare,40,pageZone):0;
        result.library=pref.tail==Tail::Library&&spare>=result.pager+libraryZone;
        float fixed=controls+result.pager+(result.library?libraryZone:0);
        const float size=float(pref.values[TypeSize]);
        float widths[MaxColumns]{},total=0;
        for(int i=0;i<n;++i){
            float advance=i==data.faceSlot?24.f:ceilf(g.measure(data.cn[i],size,400,pref.family,true));
            float& width=widths[i%cols];width=fmaxf(width,advance+36);
        }
        for(int i=0;i<cols;i++)total+=widths[i];
        // On a multi-line panel the controls move into a compact right-hand
        // rail. The arrows, hint and emoji affordances no longer waste a
        // whole toolbar's width on every subsequent row.
        float hintWidth=0;
        if(pref.tail==Tail::Hints){
            wchar_t key[64];keyText(pref.keys[Confirm],key);
            hintWidth=ceilf(fmaxf(tipWidth(key),tipWidth(L"Shift+8")));
            if(hintWidth>114)hintWidth=0;
        }
        if(result.stacked()){
            float minSide=32,sideWithTip=36,room=limitWidth-8-28*cols;
            if(paging){
                minSide=result.lines==3?32:pageZone;
                sideWithTip=result.lines==3?pageZone:pageZone+foldZone;
            }
            result.library=pref.tail==Tail::Library&&room>=sideWithTip;
            if(result.library)result.tip=libraryZone;
            else if(hintWidth&&total+8+fmaxf(sideWithTip,hintWidth)<=limitWidth)result.tip=hintWidth;
            result.side=result.tip?fmaxf(sideWithTip,result.tip):minSide;
            fixed=8+result.side;
        }
        float cap=limitWidth-fixed;
        if(total>cap){
            // Reduce gaps first. Redistribute unused width from narrow columns
            // to longer phrases, keeping all rows on the same column grid.
            float trim=fminf(11,ceilf((total-cap)/cols));
            for(int i=0;i<cols;i++)widths[i]=fmaxf(28,widths[i]-trim);
            float room=cap;
            int left=cols;
            while(left>0){
                float share=room/left;
                int kept=left;
                room=cap;left=cols;
                for(int i=0;i<cols;i++)if(widths[i]<=share){room-=widths[i];--left;}
                if(kept==left){
                    for(int i=0;i<cols;i++)widths[i]=fminf(share,widths[i]);
                    break;
                }
            }
        }
        float x=4;
        for(int i=0;i<cols;i++){
            float next=x+widths[i];
            for(int j=i;j<n;j+=cols)
                result.slots[j]={roundf(x),4+(j/cols)*rowStep,roundf(next)-roundf(x),28};
            x=next;
        }
        result.width=fmaxf(80,roundf(x)+fixed-4);
        if(!result.stacked()){
            if(result.library)result.tip=libraryZone;
            else if(hintWidth&&result.width+hintWidth<=limitWidth){
                result.tip=hintWidth;result.width+=hintWidth;
            }
        }
        if(translations)result.width=fmaxf(result.width,340);
        if(stats)result.width=fmaxf(result.width,300);
        result.width=fminf(result.width,limitWidth);
        return result;
    }
    void layoutStrip(bool snap=false){
        auto next=measureStrip(words,more||page>0,drawer||expand.x>0);
        if(next.width!=strip.width||next.lines!=strip.lines)regionDirty=dirtySource=true;
        strip=next;
        if(words.count)choose(row,index,snap);
    }
    Box cell(int r,int i)const{
        if(r>0){
            int n=words.length(r);
            float start=38.f;
            float span=(width()-start-5)/(n>0?n:1);
            return {start+i*span,strip.baseHeight()+1+(r-1)*rowStep,span,30};
        }
        return strip.slots[i];
    }
    void choose(int r,int i,bool snap=false){
        if(r<0||r>=words.rows()||(!drawer&&r)||i<0||i>=(r?3:MaxChoices))return;
        index=i;row=r;
        snap|=!animationMs();
        Box t=cell(r,i);if(t.w<=1)return;px.set(t.x,snap);py.set(t.y,snap);sw.set(t.w-1,snap);repaint=true;
    }

    void notify(const wchar_t* msg){
        wcsncpy(message,msg,119);message[119]=0;
        if(!prefs){notice=regionDirty=true;}
        until=now()+1.6;SetTimer(hwnd,1,1620,nullptr);repaint=true;
    }

    void action(int a){
        if(a==Translate){
            drawer=!drawer;expand.set(drawer?1.f:0.f,!animationMs());if(!drawer)choose(0,0);
        }else if(a==Background)stats=!stats;
        if(a==Translate||a==Background)layoutStrip();
        repaint=true;
    }
    bool tick(double when){
        float dt=limit(float(when-lastTime),.001f,.033f);lastTime=when;
        float duration=animationMs()*.001f;
        bool more=false;
        for(auto s:{&px,&py,&sw,&tabX,&expand,&shineX,&shineY}){
            float length=duration*(s==&expand?1.25f:s==&shineX||s==&shineY?.55f:1.f);
            more|=s->tick(dt,length);
        }
        if(!duration||prefs||picker.open||drawer)motion.finish();
        if(motion.running)more|=motion.advance(when);
        return more;
    }
    bool over(Box b)const{return mouseIn && b.has(mx,my);}

    float bottom()const{return top+barH();}
    Box meter()const{return {0,bottom()+6,width(),(stats||notice)?27.f:0.f};}
    void drawStats(){
        if(stats||notice)g.text(notice?message:telemetry,meter(),11.5f,dark()?White:Ink);
    }
    // Elide only for display. The commit path keeps the original full string.
    void drawLabel(const wchar_t* value,Box box,float size,unsigned fg,float opacity,TextFace face){
        const wchar_t* output=value;
        wchar_t tmp[260]{};
        if(g.measure(value,size,400,face,true)>box.w+1){
            int count=0;
            for(int i=0;value[i]&&i<254;){
                int end=i+(IS_HIGH_SURROGATE(value[i])&&IS_LOW_SURROGATE(value[i+1])?2:1);
                wcsncpy(tmp,value,end);tmp[end]=L'…';tmp[end+1]=0;
                if(g.measure(tmp,size,400,face,true)>box.w)break;
                count=end;i=end;
            }
            if(count){wcsncpy(tmp,value,count);tmp[count]=L'…';tmp[count+1]=0;}
            else{tmp[0]=value[0];if(IS_HIGH_SURROGATE(tmp[0])){tmp[1]=value[1];tmp[2]=0;}else tmp[1]=0;}
            output=tmp;
        }
        g.text(output,box,size,fg,-1,400,opacity,false,face,true);
    }
    static constexpr float tipSize=11.5f;
    float keyWidth(const wchar_t* key){
        return ceilf(g.measure(key,tipSize,400,L"Segoe UI"))+10;
    }
    float tipWidth(const wchar_t* key){return keyWidth(key)+43;}
    void drawTip(const Strip& geometry,float x,float y,bool night,bool sample){
        if(geometry.tip<=0)return;
        const auto area=geometry.tipBox();
        x+=area.x;y+=area.mid()-mainHeight*.5f;
        if(geometry.library){
            Box icon{x+(area.w-30)*.5f,y+3,30,30};
            unsigned fg=night?0xFAFAFA:0x202020;
            if(!geometry.stacked())g.stroke(x,y+5,x,y+31,fg,.8f,.10f);
            if(!sample&&over(icon))g.fill(icon,6,fg,.07f);
            paintIcon(g,Phosphor::smiley,icon,19,fg);
            return;
        }
        int action=Confirm;
        const wchar_t* label=L"选词";
        wchar_t key[64]{};
        if(!sample){
            if(predicting){action=Example;label=L"联想";}
            else if(geometry.paging&&mouseIn&&(geometry.pageBox(0).has(mx,my)||geometry.pageBox(1).has(mx,my))){
                bool next=geometry.pageBox(1).has(mx,my);
                if(next?more:page>0){
                    action=next?NextPage:PreviousPage;
                    label=next?L"下页":L"上页";
                }
            }else if(shortcutMode){label=L"插入";}
            else if(drawer){action=Example;label=L"切行";}
            else if((index>0||hoverId==index)&&row==0&&words.cn[index][0]>=0x3400&&
                    words.cn[index][0]<=0x9fff&&pref.keys[choiceAction(index%pref.columns)]=='1'+index%pref.columns){
                swprintf(key,64,L"Shift+%d",index%pref.columns+1);label=L"繁体";
            }
        }
        if(!key[0])keyText(pref.keys[action],key);
        if(tipWidth(key)>geometry.tip){keyText(pref.keys[Confirm],key);label=L"选词";}
        float w=keyWidth(key);
        float start=x+roundf((area.w-w-29)*.5f);
        unsigned fg=night?0xD2D6DE:0x5B626D;
        if(!geometry.stacked())g.stroke(x,y+10,x,y+26,fg,1,.20f);
        g.fill({start,y+8,w,20},4,fg,night?.25f:.19f);
        g.fill({start+.8f,y+8.8f,w-1.6f,17.8f},3.3f,night?0x42454C:0xFFFFFF,night?1.f:.94f);
        g.text(key,{start,y,w,35},tipSize,fg,0,400,1,false,L"Segoe UI");
        g.text(label,{start+w+5,y,25,36},tipSize,fg,0,400,1,false,L"Microsoft YaHei UI");
    }
    void drawCaret(Box b,bool right,bool enabled,bool night){
        unsigned c=night?(enabled?0xF5F5F5:0x777777):(enabled?0x1D1D1D:0xADADAD);
        b.x+=right?1.f:-1.f;
        if(right)paintIcon(g,Phosphor::caret_right_fill,b,13.5f,c);
        else paintIcon(g,Phosphor::caret_left_fill,b,13.5f,c);
    }
    void drawFold(Box b,bool up,unsigned color){
        // Distance to two joined, round-ended strokes in physical pixels.
        const float cx=(b.x+b.w*.5f)*g.scale,cy=b.mid()*g.scale;
        const float dx=5*g.scale,dy=4.5f*g.scale,radius=.69f*g.scale;
        const int l=(std::max)(int(g.clip.left),int(floorf(cx-dx-radius-1)));
        const int r=(std::min)(int(g.clip.right),int(ceilf(cx+dx+radius+1)));
        const int t=(std::max)(int(g.clip.top),int(floorf(cy-dy*.5f-radius-1)));
        const int bottom=(std::min)(int(g.clip.bottom),int(ceilf(cy+dy*.5f+radius+1)));
        for(int j=t;j<bottom;++j)for(int i=l;i<r;++i){
            float x=fabsf(i+.5f-cx),y=(j+.5f-cy)*(up?1.f:-1.f)+dy*.5f;
            float u=unit((x*dx+y*dy)/(dx*dx+dy*dy));x-=u*dx;y-=u*dy;
            float a=unit(radius+.5f-sqrtf(x*x+y*y));
            if(a>0)Graphics::put(g.surface.bits[j*g.surface.w+i],color,nearest(255*a));
        }
    }
    void drawStrip(const Words& data,const Strip& geometry,float left,float topY,bool night,
                   float focusX,float focusY,float focusWidth,bool sample=false){
        unsigned fg=night?0xFAFAFB:0x151515,secondary=night?0xD8DADF:0x535353;
        unsigned accent=pref.markerColor(night);
        float right=left+geometry.controlsStart();
        if(geometry.stacked()||geometry.paging)
            g.stroke(right,topY+5,right,topY+geometry.baseHeight()-5,fg,.8f,.10f);
        drawTip(geometry,left,topY,night,sample);
        auto control=[&](Box area,bool enabled){
            float w=fminf(30,area.w-3);
            Box button{left+area.x+(area.w-w)*.5f,topY+area.mid()-14,w,28};
            if(!sample&&enabled&&over(area))g.fill(button,6,fg,.07f);
            return button;
        };
        if(geometry.foldable)drawFold(control(geometry.foldBox(),true),geometry.unfolded,fg);
        if(geometry.paging)for(int n=0;n<2;n++){
            bool enabled=n?(sample||more):(!sample&&page>0);
            drawCaret(control(geometry.pageBox(n),enabled),n,enabled,night);
        }
        for(int line=1;line<geometry.lines;line++){
            float separator=topY+line*rowStep+2;
            g.stroke(left+10,separator,right-6,separator,fg,.65f,.09f);
        }
        const float height=focusY<geometry.baseHeight()-4?28:30;
        const float tint=(100-pref.values[SelectionTransparency])*.01f;
        if(tint>0)g.fill({left+focusX,topY+focusY,focusWidth,height},5.5f,accent,tint);
        // Estimate the composited selection lightness without reading the desktop.
        float luma=(54*((accent>>16)&255)+183*((accent>>8)&255)+19*(accent&255))/256.f;
        float fillLuma=mix(night?38.f:246.f,luma,tint);
        bool lightInk=fillLuma<141;
        unsigned selected=lightInk?0xFFFFFF:0x151515;
        unsigned numeral=fillLuma>196?0x535353:fillLuma<78?0xD8DADF:selected;
        float barX=left+focusX+2.5f,barY=topY+focusY+(height-16)*.5f;
        float outline=unit(1.f-fabsf(fillLuma-luma)/55.f);
        if(outline>0)g.fill({barX-.8f,barY-.8f,4,17.6f},2,selected,.64f*outline);
        g.fill({barX,barY,2.4f,16},1.2f,accent);
        int rows=sample?1:data.rows();
        for(int r=0;r<rows;r++){
            float opacity=r?expand.x:1.f;
            if(opacity<.02f)continue;
            if(r){
                auto first=cell(r,0);float y=topY+first.y;
                if(r==1)g.stroke(left+10,y-1,left+geometry.width-10,y-1,fg,.7f,.09f*opacity);
                g.text(r==1?L"EN":L"JP",{left+7,y,27,30},11,secondary,0,500,opacity,false,L"Segoe UI");
                if(!data.length(r)){
                    // This is only a label. Empty rows have no hit targets or shortcuts.
                    g.text(r==EnglishRow?L"英文译文暂缺":L"日语译文暂缺",
                           {left+45,y,geometry.width-50,30},12,secondary,-1,400,opacity);
                }
            }
            int count=r==0?geometry.count:data.length(r);
            for(int i=0;i<count;i++){
                auto b=r==0?geometry.slots[i]:cell(r,i);
                auto t=data.text(r,i);
                float size=r==JapaneseRow?JapaneseSize:r?14.f:fminf(float(pref.values[TypeSize]),b.w-14);
                TextFace face=r==EnglishRow?EnglishFace:r==JapaneseRow?JapaneseFace:TextFace(pref.family);
                wchar_t num[2]={(wchar_t)(L'1'+(r?i:i%pref.columns)),0};
                const float advance=r?17.f:limit(b.w-size-10,7,14);
                const float numberWidth=r?10.f:fminf(11,advance-1);
                const float numberSize=r?12.f:fminf(limit(size,14,17),numberWidth*1.66f);
                bool inlineFace=!r&&i==data.faceSlot&&data.faceId>=0;
                float content=inlineFace?24.f:g.measure(t,size,400,face,true);
                float inset=advance<14?6.f:7.f;
                float pad=fmaxf(inset,(b.w-advance-content)*.5f+.5f);
                float start=left+b.x+(r?8.f:geometry.stacked()?fminf(10.f,pad):pad);
                // Follow the moving focus, not the final keyboard target.
                bool focused=tint>0&&b.x+b.w*.5f>=focusX&&b.x+b.w*.5f<focusX+focusWidth&&
                    b.mid()>=focusY&&b.mid()<focusY+height;
                g.text(num,{start,topY+b.y,numberWidth,b.h},numberSize,focused?numeral:secondary,0,400,opacity,false,L"Segoe UI",true);
                float tx=start+advance;
                float room=left+b.x+b.w-tx-(advance<14?1.f:3.f);
                RECT clip=g.clip;
                g.clip.left=(std::max)(g.clip.left,LONG(nearest(tx*g.scale))-(advance>=14?1:0));
                g.clip.right=(std::min)(g.clip.right,LONG(nearest((left+b.x+b.w-1)*g.scale)));
                float rest=(!sample&&!r&&motion.running)?motion.remaining[i]:0;
                float shift=rest*fminf(3.f,(b.h-size)*.4f);
                if(inlineFace)picker.drawFace(g,{tx,topY+b.y+shift,(std::min)(room,24.f),b.h},0,data.faceId,fg);
                else drawLabel(t,{tx,topY+b.y+shift,room,b.h},size,focused?selected:fg,opacity*(1.f-.6f*rest),face);
                g.clip=clip;
            }
        }
    }
    void drawWords(){
        g.setClip({0,0,width(),barH()});
        drawStrip(words,strip,0,0,dark(),px.x,py.x,sw.x);
        g.fullClip();
        drawStats();
    }
    int displayedValue(int i)const{
        if(!pref.centerIndependent&&i==CenterTransparency)return 100-pref.values[Tint];
        if(!pref.centerIndependent&&i==CenterBlur)return pref.values[Blur];
        return pref.values[i];
    }
    float fraction(int i)const{return float(displayedValue(i)-param[i].low)/(param[i].high-param[i].low);}
    void slider(Box b,int i){
        const auto& p=param[i];float cy=b.mid();float f=fraction(i);
        if(i==Speed){
            checkButton(ui.animationToggle(),pref.animations,p.name,true);
            if(!systemAnimations||!pref.animations){
                wchar_t note[36];
                if(!systemAnimations)wcscpy(note,L"Windows 动画效果已关闭");
                else swprintf(note,36,L"已关闭 · 保留 %d ms",pref.values[Speed]);
                g.text(note,{b.x,b.y,b.w+60,b.h},13,Muted,-1);
                return;
            }
        }else g.text(p.name,{b.x-(section==0?136:120),b.y,117.f,b.h},14,Ink,-1,400);
        // Align both rail edges to device pixels even at 125% and 150%.
        const float scale=g.scale,thickness=fmaxf(2,roundf(3.f*scale))/scale;
        float y=roundf((cy-.5f*thickness)*scale)/scale;
        cy=y+thickness*.5f;
        float k=roundf((b.x+f*b.w)*scale)/scale;
        g.fill({b.x,y,b.w,thickness},thickness*.5f,0xE2E3E6);
        if(f>0)g.fill({b.x,y,k-b.x,thickness},thickness*.5f,0x28292C);
        bool held=i==dragParam;
        float r=held?9.f:over(b)?8.5f:8.f;
        for(int ring=4;ring>0;--ring)g.dot(k,cy+1.3f,r+.75f*ring,0x131722,.032f);
        g.dot(k,cy,r+.7f,held?0x78787C:0xC9CACD);
        g.dot(k,cy,r,White);
        wchar_t s[22];
        if(i==Blur||i==CenterBlur)swprintf(s,22,L"%.1f px",displayedValue(i)/10.);
        else swprintf(s,22,L"%d%ls",displayedValue(i),p.suffix);
        g.text(s,{b.x+b.w+7,b.y,section==0?62.f:53.f,b.h},13,Ink,1,500,1,false,L"Segoe UI");
    }

    // Settings use a deterministic local backdrop. Only the candidate-sized
    // patch is filtered, in the same workspace used by an actual composition.
    struct SampleScene {
        std::vector<unsigned> pixels;
        Wallpaper photo;
        int cropX=-1,cropY=-1;
        int w=0,h=0,pass=-1;
        float innerSigma=-2;
        int innerOpacity=-2;
        unsigned innerColor=0;
        bool currentNight=false;
        bool night=false;
        float scale=0,sigma=-1;
        int material=-1,power=-1,chroma=-1,tint=-1,light=-1;
        void prepare(int width,int height,float dpiScale,bool dark,const Options* p=nullptr){
            if(p&&photo.name!=p->wallpaper){
                photo=Wallpaper{};if(*p->wallpaper)photo.load(p->wallpaper);
                pass=-1;w=0;
            }
            if(width==w&&height==h&&night==dark&&scale==dpiScale&&
               (!p||(p->cropX==cropX&&p->cropY==cropY)))return;
            w=width;h=height;night=dark;scale=dpiScale;pass=-1;
            pixels.resize(size_t(w)*h);
            if(p){
                cropX=p->cropX;cropY=p->cropY;
                if(photo.w){photo.paint(pixels.data(),w,h,cropX,cropY,dark);return;}
            }
            // A few soft folds and crisp threads give refraction and blur
            // recognisable features even on a desktop with a plain wallpaper.
            for(int x=0;x<w;x++){
                const float u=(x+.5f)/w;
                const float ribbon=4.7f*u+.22f*sinf(8.3f*u+.4f)+.1f;
                const float bend=.36f+.18f*cosf(6.f*u+.5f);
                for(int y=0;y<h;y++){
                    const float v=(y+.5f)/h;
                    float t=1.55f*u+.4f*v+.28f*sinf(4.5f*u);
                    unsigned c=lerpRGB(dark?0x20222D:0xD6DDE9,dark?0x45425A:0xB2ADC8,
                                       nearest(256*smooth(.5f+.5f*cosf(t*4.5f))));
                    float f=ribbon+v*bend;
                    f-=floorf(f);
                    float shine=1.f-(1.f-smooth(f))*smooth(f*42.f);
                    c=lerpRGB(c,dark?0x080B15:0xFFFFFF,nearest(256*shine));
                    float line=unit(1-fabsf(f-.06f)*27)+.65f*unit(1-fabsf(f-.135f)*48);
                    line+=.46f*unit(1-fabsf(f-.81f)*57)+.28f*unit(1-fabsf(f-.86f)*70);
                    c=lerpRGB(c,dark?0x737A97:0x99A6BF,nearest(220*line));
                    pixels[y*w+x]=0xff000000|c;
                }
            }
        }
        // Clip both the sample background and the optical pass to rounded
        // rectangles. All coordinates are device pixels, no resampling.
        static void blit(Graphics& g,const unsigned* src,int left,int top,int w,int h,float r){
            if(left<0||top<0||left+w>g.surface.w||top+h>g.used)return;
            for(int y=0;y<h;y++){
                float dy=fmaxf(0,r-fminf(y+.5f,h-y-.5f));
                float inset=r-sqrtf(fmaxf(0,r*r-dy*dy));
                int x=int(ceilf(inset));
                unsigned* dst=g.surface.bits+(top+y)*g.surface.w+left;
                auto row=src+y*w;
                if(x*2>=w)continue;
                memcpy(dst+x,row+x,(w-2*x)*sizeof(unsigned));
                if(x){
                    int a=nearest((x-inset)*255);
                    Graphics::put(dst[x-1],row[x-1],a);
                    Graphics::put(dst[w-x],row[w-x],a);
                }
            }
        }
    } scene;
    void releasePreview(){
        if(scene.pixels.empty())return;
        scene=SampleScene{};
        g.glass.reset();
        dirtyGlass=dirtySource=dirtyFilter=true;
    }
    int sampleMaterial()const{
        if(section==3)return 2;
        // Audition a material while dragging a slider that affects only it.
        // The selected material is never changed by dragging another control.
        if(section==1){
            if(dragParam==MatteBlur)return 1;
            if(dragParam==Blur||dragParam==ColorShift||dragParam==Power||dragParam==Highlight)return 2;
            if(dragParam==Tint&&!pref.material)return 1;
        }
        return pref.material;
    }
    float glassSigma(bool lens)const{return glassBlur(pref,g.scale,lens);}
    void shadeGlass(bool lens,bool night,float contrast,float x,float y,float height){
        finishGlass(g,pref,lens,night,contrast,x,y,height);
    }
    bool drawSampleGlass(int material,int dx,int dy,int w,int h,bool night,float contrast){
        auto& glass=g.glass;
        bool fresh=scene.pass!=glass.passes||glass.w!=w||glass.h!=h||!glass.image;
        if(dx<0||dy<0||dx+w>scene.w||dy+h>scene.h||!glass.ensure(w,h))return false;
        bool lens=material==2;float sigma=glassSigma(lens);
        float center=centerSigma(pref,g.scale,lens);
        int opacity=lens&&pref.centerIndependent?pref.values[CenterTransparency]:-1;
        if(fresh||sigma!=scene.sigma||center!=scene.innerSigma){
            for(int y=0;y<h;y++)
                memcpy(glass.image+y*w,scene.pixels.data()+(dy+y)*scene.w+dx,w*sizeof(unsigned));
            if(!filterGlass(g,pref,lens,glass.image))return false;
            scene.sigma=sigma;scene.innerSigma=center;fresh=true;
        }
        if(fresh||material!=scene.material||scene.power!=pref.values[Power]||
           scene.chroma!=pref.values[ColorShift]||scene.tint!=pref.values[Tint]||
           scene.light!=pref.values[Highlight]||scene.innerOpacity!=opacity||
           scene.innerColor!=pref.centerColor||scene.currentNight!=night){
            shadeGlass(lens,night,contrast,w*.7f/g.scale,0,mainHeight);
            scene.innerOpacity=opacity;scene.innerColor=pref.centerColor;scene.currentNight=night;
            scene.pass=glass.passes;scene.material=material;
            scene.power=pref.values[Power];scene.chroma=pref.values[ColorShift];
            scene.tint=pref.values[Tint];scene.light=pref.values[Highlight];
        }
        return true;
    }
    void drawSample(){
        Box panel=ui.samplePanel();
        bool night=pref.textMode==2||(!pref.textMode&&systemDark);
        int left=nearest(panel.x*g.scale),topY=nearest(panel.y*g.scale);
        scene.prepare(nearest(panel.w*g.scale),nearest(panel.h*g.scale),g.scale,night,&pref);
        scene.blit(g,scene.pixels.data(),left,topY,scene.w,scene.h,12*g.scale);
        Words data{};data.count=pref.columns;
        const wchar_t* entries[]={L"微软",L"微风",L"软件",L"微信",L"轻松",L"微笑",L"微光",L"温柔"};
        for(int i=0;i<data.count;i++)wcscpy(data.cn[i],entries[i]);
        const auto* oldFace=g.settingsFace;g.settingsFace=nullptr;
        auto sample=measureStrip(data,true);
        float bx=roundf(panel.x+(panel.w-sample.width)*.5f);
        float by=roundf(panel.mid()-mainHeight*.5f);
        int x=nearest(bx*g.scale),y=nearest(by*g.scale);
        int w=nearest(sample.width*g.scale),h=nearest(mainHeight*g.scale);
        int material=sampleMaterial();
        LocalBackdrop tone;
        if(material&&x>=left&&y>=topY&&x-left+w<=scene.w&&y-topY+h<=scene.h){
            tone.analyzeArea(scene.pixels.data()+(y-topY)*scene.w+x-left,w,h,scene.w,pref.textMode);
            night=centerNight(pref,material==2,tone.dark,tone.luma);
        }
        for(int i=3;i>=1;--i)g.fill({bx-i,by+2-i*.5f,sample.width+i*2,mainHeight+i*1.5f},
                                     8.f+i,0x181B29,night?.065f:.030f);
        if(material&&drawSampleGlass(material,x-left,y-topY,w,h,tone.dark,tone.contrast))
            scene.blit(g,g.glass.image,x,y,w,h,8*g.scale);
        else g.fill({bx,by,sample.width,mainHeight},8.f,night?0x252525:0xFAFAFA);
        drawStrip(data,sample,bx,by,night,sample.slots[0].x,4,sample.slots[0].w-1,true);
        g.settingsFace=oldFace;
    }
    void checkButton(Box b,bool enabled,const wchar_t* label,bool rowLabel=false){
        float cx=b.x+b.w-20,cy=b.mid();
        g.fill({cx-16,cy-9.5f,32,19},9.5f,enabled?0x242426:over(b)?0xC2C3C7:0xD9DADD);
        g.dot(cx+(enabled?6.5f:-6.5f),cy+.6f,8,0x17171A,.13f);
        g.dot(cx+(enabled?6.5f:-6.5f),cy,7.6f,White);
        g.text(label,{b.x,b.y,b.w-41,b.h},rowLabel?14:13,Ink,rowLabel?-1:1);
    }
    void group(Box first,Box last){
        g.fill({first.x,first.y,last.x+last.w-first.x,first.h},8,0xF0F1F3);
    }
    void option(Box b,bool selected,const wchar_t* label){
        Box inner{b.x+2,b.y+2,b.w-4,b.h-4};
        if(selected){
            g.fill({inner.x-.5f,inner.y,inner.w+1,inner.h+1},6.5f,0x15151A,.10f);
            g.fill(inner,6,White);
        }else if(over(b))g.fill(inner,6,0xE6E7E9);
        g.text(label,b,13,selected?Ink:0x535458,0,400);
    }
    void segment(Box b,bool active,const wchar_t* label){
        g.fill(b,8,active?Accent:over(b)?0xEAEAEA:0xF5F5F5);
        g.text(label,b,13,active?White:Muted,0,active?600:400);
    }

    void drawMarkerControls(Box d){
        auto b=ui.autoMarker();
        g.text(L"竖杠颜色",{d.x+34,b.y,133,b.h},14,Ink,-1);
        bool automatic=pref.marker==AutoMarker,custom=!automatic;
        g.fill(b,8,automatic?0xE7E7E7:over(b)?0xECECEC:0xF5F5F5);
        g.text(L"自动",b,13,automatic?0x171717:Muted,0,automatic?600:400);
        for(int i=0;i<MarkerCount;i++){
            Box sw=ui.markerSwatch(i);
            float x=sw.x+sw.w/2,y=sw.mid();
            unsigned color=MarkerSwatches[i];
            if(pref.marker==color){
                custom=false;
                g.dot(x,y,14,color);g.dot(x,y,12,White);
            }else if(over(sw))g.dot(x,y,15,color,.14f);
            g.dot(x,y,9.5f,color);
        }
        b=ui.customMarker();
        g.fill(b,8,custom?0xE7E7E7:over(b)?0xECECEC:0xF5F5F5);
        g.dot(b.x+18,b.mid(),8,0xCCCCCC);
        g.dot(b.x+18,b.mid(),7,pref.markerColor(false));
        g.text(L"自选…",{b.x+33,b.y,46,b.h},13,custom?0x171717:Ink,-1);
        wchar_t hex[10];swprintf(hex,10,L"#%06X",pref.markerColor(false));
        g.text(hex,{b.x+77,b.y,61,b.h},12,Muted,0,400,1,false,L"Segoe UI");
    }
    void drawPreferences(Box d){
        g.text(L"候选窗材质",{d.x+34,ui.choice(0).y,133,30},14,Ink,-1);
        g.text(L"候选字体",{d.x+34,ui.fontPick(1,pref.hasNoto()).y,133,30},14,Ink,-1);
        const wchar_t* styles[]={L"云母",L"柔雾玻璃",L"液态玻璃"};
        int face=pref.hasNoto()&&!_wcsicmp(pref.family,L"Noto Sans SC")?0:
                 (!_wcsicmp(pref.family,L"DengXian")||!wcscmp(pref.family,L"等线"))?2:
                 (!_wcsicmp(pref.family,L"Microsoft YaHei UI")||!wcscmp(pref.family,L"微软雅黑 UI"))?1:3;
        group(ui.choice(0),ui.choice(2));
        group(ui.fontPick(pref.hasNoto()?0:1,pref.hasNoto()),ui.fontPick(3,pref.hasNoto()));
        for(int i=0;i<4;i++){
            if(i<3)option(ui.choice(i),pref.material==i,styles[i]);
            if(i||pref.hasNoto())option(ui.fontPick(i,pref.hasNoto()),face==i,
                i==0?L"Noto Sans SC":i==1?L"微软雅黑 UI":i==2?L"等线":face==3?pref.family:L"本机字体…");
        }
        checkButton(ui.smoothToggle(),pref.smoothText,L"双向抗锯齿");
        drawMarkerControls(d);
        g.text(L"每行候选数",{d.x+34,ui.columnChoice(0).y,133,32},14,Ink,-1);
        group(ui.columnChoice(0),ui.columnChoice(4));
        for(int i=0;i<5;++i){
            wchar_t num[]={wchar_t(L'4'+i),0};
            option(ui.columnChoice(i),pref.columns==i+4,num);
        }
        checkButton(ui.expandToggle(),pref.expandable,L"允许向下展开");
        if(now()>=until){
            g.text(L"候选栏尾部",{d.x+34,d.y+399,133,34},14,Ink,-1);
            const wchar_t* items[]={L"按键提示",L"表情与符号",L"隐藏"};
            group(ui.tailChoice(0),ui.tailChoice(2));
            for(int i=0;i<3;++i)option(ui.tailChoice(i),pref.tail==(i==0?Tail::Hints:i==1?Tail::Library:Tail::Hidden),items[i]);
        }
        slider(ui.prefSlide(SelectionTransparency),SelectionTransparency);
        slider(ui.prefSlide(TypeSize),TypeSize);
        slider(ui.prefSlide(BoxWidth),BoxWidth);
    }
    void drawBarPreview(Box d){
        Box r=ui.prefSlide(BarTransparency);
        g.text(L"悬浮条预览",{d.x+401,r.y,117,r.h},14,Ink,-1,400);
        bool night=pref.barTheme==1||(pref.barTheme==2&&systemDark);
        const float w=float(QuickBar::width(pref.barLayout));
        const float x=d.x+619-w*.5f,y=r.mid()-QuickBar::height*.5f;
        Box sample{x,y,w,float(QuickBar::height)};
        g.fill({x-1,y-1,w+2,sample.h+2},8,night?0x171717:0xDCDCDC);
        g.fill(sample,7,night?0x222222:0xFAFAFA);
        QuickBar::controls(g,true,night,-1,true,pref.barLayout,x,y);
        if(int t=pref.values[BarTransparency])
            g.fill({x-1,y-1,w+2,sample.h+2},8,White,t*.01f);
    }
    static constexpr unsigned centerColors[]={AutoMarker,0xffffff,0x15161a,0xd4e5ff,0xe7d9f5};
    void drawCenter(Box d){
        g.text(L"液态玻璃中心",{d.x+36,d.y+156,240,34},16,Ink,-1,600);
        checkButton(ui.centerToggle(),pref.centerIndependent,L"单独调节中心");
        slider(ui.prefSlide(CenterTransparency),CenterTransparency);
        slider(ui.prefSlide(CenterBlur),CenterBlur);
        g.text(L"中心底色",{d.x+38,d.y+303,117,36},14,Ink,-1,400);
        unsigned active=pref.centerIndependent?pref.centerColor:AutoMarker;
        const wchar_t* labels[]={L"自动",L"白",L"墨",L"冰蓝",L"淡紫"};
        bool custom=true;
        for(int i=0;i<5;i++){
            auto r=ui.centerPalette(i);bool selected=active==centerColors[i];
            if(selected)custom=false;
            g.fill(r,9,selected?0xE5E5E5:over(r)?0xECECEC:0xF5F5F5);
            if(i){
                g.dot(r.x+15,r.mid(),7.6f,0xC6C6C6);g.dot(r.x+15,r.mid(),6.8f,centerColors[i]);
                g.text(labels[i],{r.x+24,r.y,r.w-28,r.h},13,Ink);
            }else g.text(labels[i],r,13,Ink);
            if(selected)g.fill({r.x+r.w/2-10,r.y+r.h-3,20,2},1,Accent);
        }
        auto b=ui.centerPicker();
        g.fill(b,8,custom?0xE7E7E7:over(b)?0xECECEC:0xF5F5F5);
        unsigned chosen=active==AutoMarker?(systemDark?0x0c121d:0xf9fbff):active;
        g.dot(b.x+16,b.mid(),8,0xC5C5C5);g.dot(b.x+16,b.mid(),7,chosen);
        wchar_t hex[10];swprintf(hex,10,L"#%06X",chosen);
        g.text(L"自选",{b.x+28,b.y,36,b.h},13,Ink);
        g.text(hex,{b.x+63,b.y,67,b.h},12,Muted,0,400,1,false,L"Segoe UI");
        const wchar_t* help=!pref.centerIndependent?L"中心跟随玻璃边缘。拖动滑块或选色可开始独立调节。":
            pref.values[CenterTransparency]==100?L"中心完全透明时底色不可见，调低透明度即可看见所选颜色。":
            L"中心向边缘平滑过渡，保留边缘的折射和高光。关闭独立调节可恢复跟随。";
        g.text(help,{d.x+38,d.y+347,d.w-70,32},12.5f,Muted,-1);
        if(now()>=until){
            segment(ui.centerBack(),false,L"返回材质设置");
            segment(ui.useLiquid(),pref.material==2,pref.material==2?L"已用液态玻璃":L"使用液态玻璃");
        }
    }
    void drawSettings(){
        Box d=ui.dialog();
        g.fill({0,0,ui.W,ui.H},0,White);
        for(int i=0;i<3;i++){
            bool current=(section==3?1:section)==i;
            Box b=ui.section(i);if(current)g.fill(b,10,0xECECEC);
            auto ink=current?Accent:Muted;
            Box symbol{b.x+9,b.y,19,b.h};
            if(i==0)paintIcon(g,Phosphor::list,symbol,18,ink);
            else if(i==1)paintIcon(g,Phosphor::sliders_horizontal,symbol,18,ink);
            else paintIcon(g,Phosphor::keyboard,symbol,18,ink);
            g.text(i==0?L"候选栏":i==1?L"材质与动效":L"快捷键",{b.x+30,b.y,b.w-37,b.h},14,ink,0,current?600:400);
        }
        for(int i=0;i<2;i++){
            Box b=ui.advanced(i);if(over(b))g.fill(b,7,0xECECEC);
            g.text(i?L"AI 服务":L"输入与词库",{b.x,b.y,b.w-22,b.h},14,Muted);
            g.glyph(0xE8A7,{b.x+b.w-25,b.y,20,b.h},11,Muted);
        }
        g.glyph(0xE8BB,ui.quitDialog(),14,Ink);
        g.stroke(d.x+24,d.y+63,d.x+d.w-24,d.y+63,Light);
        if(section!=2){
            drawSample();
            Box b=ui.wallpaperMenu();
            if(over(b)||scene.photo.w)g.fill(b,8,0xEEEEEE);
            paintIcon(g,Phosphor::image,{b.x+2,b.y,20,b.h},17,Muted);
            g.text(*pref.wallpaper&&!scene.photo.w?L"图片失效":L"预览壁纸",{b.x+22,b.y,61,b.h},13,Ink);
            paintIcon(g,Phosphor::caret_down,{b.x+b.w-23,b.y,19,b.h},13,Muted);
        }else releasePreview();
        if(section==0){
            drawPreferences(d);
        }else if(section==1){
            for(int j=0;j<CenterTransparency;++j)if(!onCandidatePage(j))slider(ui.prefSlide(j),j);
            drawBarPreview(d);
            g.text(L"常驻入口",{d.x+435,d.y+341,83,36},14,Ink,-1,400);
            group(ui.launcher(0),ui.launcher(1));
            for(int i=0;i<2;i++)option(ui.launcher(i),i==int(pref.widget),i?L"桌面状态栏":L"系统托盘");
            g.text(L"文字配色",{d.x+36,d.y+341,100,36},14,Ink,-1,400);
            group(ui.theme(0),ui.theme(2));
            for(int i=0;i<3;i++)option(ui.theme(i),i==pref.textMode,i==0?L"跟随背景":i==1?L"深色字":L"浅色字");
            if(now()>=until){
                g.text(L"候选窗材质",{d.x+36,d.y+399,114,34},14,Ink,-1,400);
                const wchar_t* names[]={L"云母",L"柔雾玻璃",L"液态玻璃"};
                group(ui.glassStyle(0),ui.glassStyle(2));
                for(int i=0;i<3;i++)option(ui.glassStyle(i),sampleMaterial()==i,names[i]);
                segment(ui.centerSettings(),false,L"液态中心  ›");
            }
        }else if(section==3){
            drawCenter(d);
        } else {
            for(int i:keyActions){
                Box r=ui.hotkey(i);g.text(defaults[i].name,{r.x-140,r.y,139,r.h},13,Ink,-1);
                g.fill(r,8,record==i?Accent:over(r)?0xE7E7E7:0xF5F5F5);
                wchar_t key[64];keyText(pref.keys[i],key);
                g.text(record==i?L"请按键…":key,r,13,record==i?White:Accent,0,400);
            }
        }
        g.fill(ui.restore(),10,0xEEEEEE);g.text(L"恢复本页默认",ui.restore(),13,Accent,0,400);
        if(section==2&&now()>=until&&record<0){
            const wchar_t* labels[]={L"左上",L"右上",L"左下",L"右下",L"关闭"};
            g.text(L"中英提示",{d.x+37,d.y+399,88,36},13,Ink,-1);
            for(int i=0;i<5;i++){
                auto b=ui.corner(i);bool selected=pref.modeCorner==i;
                g.fill(b,7,selected?0xE3E3E3:over(b)?0xEBEBEB:0xF5F5F5);
                g.text(labels[i],b,13,selected?Accent:Muted,0,selected?600:400);
            }
            return;
        }
        if(section!=2&&now()>=until)return;
        const wchar_t* caption=now()<until?message:L"点击按键录制新组合，Esc 取消。";
        g.text(caption,{d.x+32,d.y+399,d.w-(section==0?298:194),36},12.5f,Muted,-1);
    }
    bool renderMaterial(){
        if(!background.pixels())return false;
        auto& glass=g.glass;
        if(!glass.ensure(background.width,background.height))return g.check(E_OUTOFMEMORY,L"玻璃材质缓冲");
        if(dirtyGlass||dirtySource||dirtyFilter||barH()!=cachedHeight){
            const double start=now();
            if(dirtySource||dirtyFilter){
                if(!filterGlass(g,pref,liquid,background.pixels()))return false;
                g.blurPasses+=glass.center?4:2;
            }
            shadeGlass(liquid,background.dark,background.contrast,shineX.x,shineY.x-top,barH());
            materialMs+=(now()-start)*1000;
            cachedHeight=barH();dirtySource=dirtyGlass=dirtyFilter=false;
            ++g.composites;
        }else ++g.cacheHits;
        g.cachedBar(top,barH());
        return true;
    }
    int shownHeight()const{
        if(prefs)return nearest(ui.H*g.scale);
        if(picker.open)return nearest(Picker::height*g.scale);
        float h=(stats||notice)?meter().y+27:bottom();
        return clipi(nearest(h*g.scale),g.surface.h);
    }
    bool compose(){
        g.smoothFace=pref.smoothText?pref.family:nullptr;
        g.tone=pref.values[Tone]-50;
        if(picker.open&&!prefs){picker.draw(g,width(),dark());return true;}
        unsigned base=dark()?0xff242529:0xfff8f8f9;
        if(mica&&systemMica)base=0;
        g.clear(prefs?0xFFF6F6F6:base,shownHeight()/g.scale);
        if(prefs){g.settingsFace=L"Microsoft YaHei UI";drawSettings();g.settingsFace=nullptr;}
        else{
            if(mica){
                // Avoid darkening the DWM surface with the desktop accent.
                // The thin light content layer also covers the inactive fallback.
                if(systemMica)g.fill({0,0,width(),float(g.used)/g.scale},0,
                                      dark()?0x24262A:White,dark()?.28f:.32f);
            }
            if(!mica&&!renderMaterial())return false;
            drawWords();
        }
        return true;
    }
    bool draw(){
        if(!compose())return false;
        ++frames;
        return g.present();
    }
};
