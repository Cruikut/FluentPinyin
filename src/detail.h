#pragma once
#include "link.h"
#include "backdrop.h"
#include "model.h"

// The bar, preview and definition window use the same filter and optics.
inline float glassBlur(const Options& p,float scale,bool lens){
    return (lens?p.values[Blur]*.1f:float(p.values[MatteBlur]))*scale;
}
inline float centerSigma(const Options& p,float scale,bool lens){
    if(!lens||!p.centerIndependent||p.values[CenterTransparency]==0)return -1;
    return p.values[CenterBlur]*.1f*scale;
}
inline bool filterGlass(Graphics& g,const Options& p,bool lens,const unsigned* source){
    auto& glass=g.glass;
    float sigma=glassBlur(p,g.scale,lens);
    blurRegion(source,glass.work,glass.filtered,glass.w,glass.h,sigma);
    return glass.centerFilter(source,sigma,centerSigma(p,g.scale,lens));
}
inline bool centerNight(const Options& p,bool lens,bool night,int luma){
    if(!lens||!p.centerIndependent||p.centerColor==AutoMarker||p.textMode)return night;
    auto c=p.centerColor;
    int tint=int(((c&255)*19+((c>>8)&255)*183+((c>>16)&255)*54)>>8);
    int amount=p.values[CenterTransparency];
    if(amount==100)return night;
    return (luma*amount+tint*(100-amount))<12300;
}
inline void finishGlass(Graphics& g,const Options& p,bool lens,bool night,float contrast,
                        float x,float y,float height){
    g.glass.shade(g.scale,8.f,float(p.values[Power]),p.values[ColorShift]*.035f,
        limit(p.values[Tint]*.01f+(lens?0:.25f),0,.52f),x,y,lens,night,
        p.values[Highlight]*.01f,contrast,height,
        lens&&p.centerIndependent?nearest((100-p.values[CenterTransparency])*2.56f):-1,
        p.centerColor==AutoMarker?(night?0x0c121du:0xf9fbffu):p.centerColor);
}
inline const wchar_t* detailClassName(){
    return isolatedTest()?L"FluentLiteDetailTest":L"FluentLiteDetail";
}
struct DetailLayout {
    static constexpr float pad=14,heading=15,body=13.5f;
    static constexpr int maxLines=6;
    static constexpr float itemHeight=34,padding=5;
    const TranslationMenu* menu=nullptr;
    bool japaneseTitle=false;
    static Box choiceBox(float width,int i){return {padding,padding+i*itemHeight,width-padding*2,itemHeight};}
    int hit(float x,float y)const{
        if(!menu||!menu->open())return -1;
        for(int i=0;i<menu->count;++i)if(menu->enabled(i)&&choiceBox(width,i).has(x,y))return i;
        return -1;
    }
    float width=0,height=0,labelWidth=0;
    wchar_t title[260]{},label[12]{},lines[maxLines][260]{};
    wchar_t usage[MaxSenses][40]{};
    int count=0;
    static int prefix(Graphics& g,const wchar_t* s,wchar_t* out,float font,TextFace face,float room,bool last){
        int n=lstrlenW(s);
        if(n<64&&g.measure(s,font,400,face,true)<=room){lstrcpynW(out,s,260);return n;}
        int bounds[65]{},units=0;
        while(units<64&&s[bounds[units]]){
            int at=bounds[units];
            int next=at+(IS_HIGH_SURROGATE(s[at])&&IS_LOW_SURROGATE(s[at+1])?2:1);
            if(s[next]==0xfe0f||s[next]==0xfe0e)++next;
            bounds[++units]=next;
        }
        auto take=[&](int num){
            int cut=bounds[num];lstrcpynW(out,s,cut+1);
            if(last&&cut<n){out[cut]=L'…';out[cut+1]=0;}
        };
        int lo=1,hi=units;
        while(lo<hi){
            int mid=(lo+hi+1)/2;take(mid);
            if(g.measure(out,font,400,face,true)<=room)lo=mid;else hi=mid-1;
        }
        take(lo);return bounds[lo];
    }
    void arrangeMenu(Graphics& g,const TranslationMenu& entries,float maxWidth){
        menu=&entries;
        bool jp=entries.row==JapaneseRow;
        float a=jp?55.f:62.f,b=jp?65.f:64.f;
        for(int i=0;i<entries.count;i++){
            auto& choice=entries.options[i];
            a=fmaxf(a,g.measure(choice.usage,12,400,L"Microsoft YaHei UI",true));
            b=fmaxf(b,g.measure(choice.text,jp?JapaneseSize:15.f,400,jp?JapaneseFace:EnglishFace,true));
        }
        width=fminf(maxWidth,fminf(360.f,ceilf(a+b+58.f)));
        height=padding*2+entries.count*itemHeight;
        labelWidth=fminf(ceilf(a)+2.f,(width-50.f)*.48f);
        for(int i=0;i<entries.count;i++){
            auto& choice=entries.options[i];
            wchar_t shortened[260]{};
            prefix(g,choice.usage,shortened,12,L"Microsoft YaHei UI",labelWidth,true);
            lstrcpynW(usage[i],shortened,40);
            prefix(g,choice.text[0]?choice.text:L"暂无读音",lines[i],jp?JapaneseSize:15.f,jp?JapaneseFace:EnglishFace,width-49-labelWidth,true);
        }
    }
    void paintMenu(Graphics& g,bool night)const{
        const unsigned fg=night?0xfafafa:0x171717;
        bool jp=menu->row==JapaneseRow;
        for(int i=0;i<menu->count;i++){
            Box b=choiceBox(width,i);
            bool current=i==menu->current();
            if(current){
                g.fill(b,6,fg,night?.14f:.080f);
                g.fill({b.x+3,b.y+9,2.2f,16},1.1f,fg,.76f);
            }
            float alpha=menu->enabled(i)?1.f:.47f;
            Box main{jp?33+labelWidth:18.f,b.y,width-labelWidth-49,b.h};
            Box meta{jp?18.f:width-labelWidth-17,b.y,labelWidth,b.h};
            g.text(lines[i],main,jp?JapaneseSize:15.f,fg,-1,400,alpha,false,jp?JapaneseFace:EnglishFace,true);
            g.text(usage[i],meta,12,fg,jp?-1:1,400,.79f*alpha,false,L"Microsoft YaHei UI",true);
        }
    }
    void arrange(Graphics& g,const Options& p,const wchar_t* term,const wchar_t* tag,
                 const wchar_t* description,float limitWidth){
        menu=nullptr;japaneseTitle=!wcscmp(tag,L"日语");
        float cap=fminf(292.f,limitWidth),room=cap-pad*2;
        lstrcpynW(label,tag,12);
        labelWidth=ceilf(g.measure(label,11,400,L"Microsoft YaHei UI",true));
        count=0;title[0]=0;
        bool haveBody=description&&*description;
        const wchar_t* text=haveBody?description:term;
        float widest=0;
        if(haveBody){
            TextFace face=japaneseTitle?JapaneseFace:TextFace(p.family);
            float size=japaneseTitle?JapaneseSize:heading;
            prefix(g,term,title,size,face,room-labelWidth-16,true);
            widest=ceilf(g.measure(title,size,400,face,true))+labelWidth+16;
        }
        while(text&&*text&&count<maxLines){
            auto line=lines[count];
            int used=prefix(g,text,line,body,L"Microsoft YaHei UI",room,count+1==maxLines);
            if(used<=0)break;
            widest=fmaxf(widest,ceilf(g.measure(line,body,400,L"Microsoft YaHei UI",true)));
            ++count;text+=used;while(*text==L' ')++text;
        }
        width=fminf(cap,fmaxf(112.f,widest+pad*2));
        height=(haveBody?44.f:18.f)+count*20.f;
    }
    void paint(Graphics& g,const Options& p,bool night)const{
        if(menu){paintMenu(g,night);return;}
        const unsigned fg=night?0xffffff:0x121212;
        const float inner=width-pad*2;
        float y=9;
        if(*title){
            g.text(title,{pad,y,inner-labelWidth-12,22},japaneseTitle?JapaneseSize:heading,fg,-1,400,1,false,japaneseTitle?JapaneseFace:TextFace(p.family),true);
            g.text(label,{pad+inner-labelWidth-1,y,labelWidth+1,22},11,fg,1,400,.75f,false,L"Microsoft YaHei UI",true);
            y+=26;
        }
        for(int i=0;i<count;i++)
            g.text(lines[i],{pad,y+i*20,inner,20},body,fg,-1,400,.95f,false,L"Microsoft YaHei UI",true);
    }
};

// No independent timer, animation loop or captured desktop-sized surface.
// The owner drives both transient definitions and pinned translation choices.
struct DetailPopup {
    static constexpr UINT MenuFocus=WM_APP+85,MenuCommit=WM_APP+86;
    HWND window=nullptr;
    int pressed=-1,hot=-1;
    bool interactive=false;
    Graphics* canvas=nullptr;
    LocalBackdrop backdrop;
    DetailLayout layout;
    int material=-1;
    bool systemMica=false,appliedDark=false;
    RECT previous{};
    ~DetailPopup(){dismiss();}
    static RECT bounds(RECT bar,RECT work,int center,int w,int h,int gap){
        int x=center-w/2;
        if(x+w>work.right)x=work.right-w;
        if(x<work.left)x=work.left;
        int y=bar.bottom+gap;
        if(y+h>work.bottom)y=bar.top-gap-h;
        if(y<work.top)y=work.top;
        return {x,y,x+w,y+h};
    }
    static LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l){
        if(msg==WM_NCCREATE)SetWindowLongPtrW(h,GWLP_USERDATA,(LONG_PTR)((CREATESTRUCTW*)l)->lpCreateParams);
        auto self=(DetailPopup*)GetWindowLongPtrW(h,GWLP_USERDATA);
        if(msg==WM_NCHITTEST)return self&&self->interactive?HTCLIENT:HTTRANSPARENT;
        if(self&&self->interactive&&self->canvas){
            if(msg==WM_MOUSEMOVE||msg==WM_MOUSELEAVE||msg==WM_LBUTTONDOWN||msg==WM_LBUTTONUP){
                float s=self->canvas->scale;
                int i=msg==WM_MOUSELEAVE?-1:self->layout.hit(GET_X_LPARAM(l)/s,GET_Y_LPARAM(l)/s);
                if(msg==WM_MOUSEMOVE){
                    TRACKMOUSEEVENT track{sizeof(track),TME_LEAVE,h,0};TrackMouseEvent(&track);
                    SetCursor(LoadCursorW(nullptr,i>=0?IDC_HAND:IDC_ARROW));
                }
                if(i!=self->hot){
                    self->hot=i;PostMessageW(GetWindow(h,GW_OWNER),MenuFocus,i+1,(LPARAM)h);
                }
                if(msg==WM_LBUTTONDOWN){self->pressed=i;SetCapture(h);}
                if(msg==WM_LBUTTONUP){
                    bool choose=self->pressed==i&&i>=0;
                    self->pressed=-1;if(GetCapture()==h)ReleaseCapture();
                    if(choose)PostMessageW(GetWindow(h,GW_OWNER),MenuCommit,i,(LPARAM)h);
                }
                return 0;
            }
            if(msg==WM_CAPTURECHANGED)self->pressed=-1;
        }
        if(msg==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
        if(msg==WM_ERASEBKGND)return 1;
        if(msg==WM_PAINT){
            PAINTSTRUCT ps{};BeginPaint(h,&ps);
            if(self&&self->canvas&&self->canvas->surface.bits)self->canvas->present();
            EndPaint(h,&ps);return 0;
        }
        if(msg==WM_NCDESTROY&&self)self->window=nullptr;
        return DefWindowProcW(h,msg,w,l);
    }
    void dismiss(){
        if(window){ShowWindow(window,SW_HIDE);DestroyWindow(window);window=nullptr;}
        delete canvas;canvas=nullptr;backdrop.reset();
        material=-1;previous={};systemMica=false;
        pressed=hot=-1;interactive=false;layout.menu=nullptr;
    }
    bool create(HWND owner,int style,bool selectable=false){
        interactive=selectable;
        WNDCLASSW klass{};
        klass.hInstance=GetModuleHandleW(nullptr);klass.lpfnWndProc=proc;
        klass.hIcon=LoadIconW(klass.hInstance,MAKEINTRESOURCEW(101));
        klass.lpszClassName=detailClassName();
        if(!RegisterClassW(&klass)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return false;
        window=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_TOPMOST|(interactive?0:WS_EX_TRANSPARENT),
            klass.lpszClassName,L"",WS_POPUP,0,0,1,1,owner,nullptr,klass.hInstance,this);
        if(!window)return false;
        material=style;
        DWORD corner=2;
        DwmSetWindowAttribute(window,33,&corner,sizeof(corner));
        if(style&&!SetWindowDisplayAffinity(window,0x11))material=0;
        if(!material){
            MARGINS all{-1,-1,-1,-1};DwmExtendFrameIntoClientArea(window,&all);
            DWORD mica=2;systemMica=SUCCEEDED(DwmSetWindowAttribute(window,38,&mica,sizeof(mica)));
        }
        canvas=new Graphics;
        return canvas&&canvas->init(window);
    }
    static bool compose(Graphics& g,LocalBackdrop& bg,const DetailLayout& layout,
                        const Options& p,int style,bool night,bool mica){
        g.smoothFace=p.smoothText?p.family:nullptr;g.tone=p.values[Tone]-50;
        g.clear(!style&&mica?0:night?0xff242529:0xfff8f8f9,layout.height);
        if(style&&bg.pixels()){
            auto& glass=g.glass;
            if(!glass.ensure(bg.width,bg.height))return false;
            bool lens=style==2;
            if(!filterGlass(g,p,lens,bg.pixels()))return false;
            finishGlass(g,p,lens,bg.dark,bg.contrast,layout.width*.5f,0,layout.height);
            g.cachedBar(0,layout.height);
        }else if(!style&&mica){
            g.fill({0,0,layout.width,layout.height},0,night?0x24262A:0xffffff,night?.28f:.32f);
        }
        layout.paint(g,p,night);return true;
    }
    bool update(HWND owner,RECT work,int center,int dpi,const Options& p,int style,bool mainDark,
                const wchar_t* term,const wchar_t* tag,const wchar_t* body,bool changed,bool sample,const TranslationMenu* menu=nullptr){
        RECT bar{};
        if(!GetWindowRect(owner,&bar)||!IsWindowVisible(owner))return false;
        if(window&&interactive!=(menu!=nullptr))dismiss();
        if(!window&&!create(owner,style,menu!=nullptr))return false;
        auto& g=*canvas;
        changed=changed||g.scale!=dpi/96.f||!g.surface.bits;
        if(changed){
            g.setDpi(float(dpi));
            g.smoothFace=p.smoothText?p.family:nullptr;
            if(menu)layout.arrangeMenu(g,*menu,(work.right-work.left)/g.scale);
            else layout.arrange(g,p,term,tag,body,(work.right-work.left)/g.scale);
        }
        int w=nearest(layout.width*g.scale),h=nearest(layout.height*g.scale);
        RECT pos=bounds(bar,work,center,w,h,nearest(8*g.scale));
        bool moved=!EqualRect(&pos,&previous);
        if(!changed&&!moved&&(!sample||!material))return true;
        bool night=mainDark;
        if(material){
            int result=backdrop.read(pos.left,pos.top,w,h);
            if(!result&&!changed&&!moved)return true;
            if(result<0)backdrop.reset();
            else{
                backdrop.analyze(p.textMode);
                night=centerNight(p,material==2,backdrop.dark,backdrop.luma);
            }
        }
        if(!g.resize(w,h,float(dpi))||!compose(g,backdrop,layout,p,material,night,systemMica))return false;
        if(changed||appliedDark!=night){
            appliedDark=night;BOOL dark=night;
            COLORREF border=material?0xfffffffeu:(night?RGB(69,71,76):RGB(207,210,216));
            DwmSetWindowAttribute(window,20,&dark,sizeof(dark));
            DwmSetWindowAttribute(window,34,&border,sizeof(border));
        }
        if(moved||!IsWindowVisible(window)){
            if(!SetWindowPos(window,HWND_TOPMOST,pos.left,pos.top,w,h,SWP_NOACTIVATE|SWP_NOOWNERZORDER|SWP_SHOWWINDOW))return false;
            previous=pos;
        }
        if(!g.present())return false;
        ValidateRect(window,nullptr);return true;
    }
};
