#pragma once
#include <windows.h>
#include <dwmapi.h>
#include <stdio.h>
#include <math.h>
static inline float limit(float a,float low,float high){return a<low?low:a>high?high:a;}
static inline float mix(float a,float b,float t){return a+(b-a)*t;}
#include "software.h"

struct Box{
    float x,y,w,h;
    bool has(float px,float py)const{return px>=x && py>=y && px<x+w && py<y+h;}
    float mid()const{return y+h*.5f;}
};

struct Dib {
    HDC dc=nullptr;
    HBITMAP bitmap=nullptr;
    HGDIOBJ old=nullptr;
    int w=0,h=0;
    unsigned *bits=nullptr;
    void reset(){
        if(old&&dc)SelectObject(dc,old);
        if(bitmap)DeleteObject(bitmap);
        if(dc)DeleteDC(dc);
        bits=nullptr;dc=nullptr;old=nullptr;bitmap=nullptr;w=h=0;
    }
    bool alloc(int width,int height){
        if(width==w&&height==h&&bits)return true;
        reset();
        if(width<1||height<1||width>6000||height>4000)return false;
        BITMAPINFO info{};
        info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth=width;info.bmiHeader.biHeight=-height;
        info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;
        info.bmiHeader.biCompression=BI_RGB;
        dc=CreateCompatibleDC(nullptr);
        if(!dc)return false;
        bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,(void**)&bits,nullptr,0);
        if(!bitmap||!bits){reset();return false;}
        old=SelectObject(dc,bitmap);
        w=width;h=height;
        return true;
    }
    ~Dib(){reset();}
};

#include "typography.h"

// Cache only tight 8-bit coverage masks. A text colour or highlight change
// reuses the same glyphs, including when DWM supplies a translucent backdrop.
struct TextFace{
    const wchar_t* name;
    bool japanese;
    constexpr TextFace(const wchar_t* family=nullptr,bool ja=false):name(family),japanese(ja){}
};
inline constexpr TextFace JapaneseFace{L"Yu Gothic",true};
inline constexpr TextFace EnglishFace{L"Segoe UI"};
inline constexpr float JapaneseSize=16.f;
struct TextMask{
    wchar_t label[260]{};
    wchar_t face[LF_FACESIZE]{};
    int size=0,weight=0,w=0,h=0;
    bool icon=false,candidate=false,smooth=false,japanese=false,settings=false;
    BYTE* alpha=nullptr;
    void reset(){if(alpha)HeapFree(GetProcessHeap(),0,alpha);alpha=nullptr;}
    ~TextMask(){reset();}
};
struct Graphics {
    Typography type;
    HWND window{};
    Dib surface,scratch;
    GlassBuffer glass;
    TextMask cache[80];
    BYTE recent[256]{};
    int next=0,fallbackRuns=0,shapes=0,composites=0,cacheHits=0,blurPasses=0,used=0;
    const wchar_t* settingsFace=nullptr;
    const wchar_t* smoothFace=nullptr;
    int tone=0;
    float scale=1;
    RECT clip{};
    wchar_t error[300]{};
    bool init(HWND hwnd){window=hwnd;return true;}
    bool check(HRESULT hr,const wchar_t* msg){
        if(SUCCEEDED(hr))return true;
        swprintf(error,300,L"%ls (0x%08lx)",msg,(unsigned long)hr);return false;
    }
    void fullClip(){clip={0,0,surface.w,surface.h};}
    void setDpi(float dpi){
        if(scale!=dpi/96.f){
            for(auto& t:cache)t.reset();
            scratch.reset();
        }
        scale=dpi/96.f;
    }
    bool resize(int w,int h,float dpi){
        setDpi(dpi);
        if(!surface.alloc(w,h))return check(E_OUTOFMEMORY,L"窗口绘图缓冲");
        fullClip();return true;
    }
    void setClip(Box b){
        clip={clipi(nearest(b.x*scale),surface.w),clipi(nearest(b.y*scale),surface.h),
              clipi(nearest((b.x+b.w)*scale),surface.w),clipi(nearest((b.y+b.h)*scale),surface.h)};
    }
    void clear(unsigned c,float height){
        fullClip();used=clipi(nearest(height*scale),surface.h);
        auto end=surface.bits+used*surface.w;
        for(auto p=surface.bits;p<end;p++)*p=c;
    }
    void cachedBar(float y,float h){
        int shift=nearest(y*scale);
        int n=clipi(nearest(h*scale),glass.h);
        if(shift+n>surface.h)n=surface.h-shift;
        if(n>0&&glass.w==surface.w)
            memcpy(surface.bits+shift*surface.w,glass.image,size_t(n)*glass.w*4);
    }
    bool present(){
        HDC dc=GetDC(window);
        if(!dc)return check(E_FAIL,L"窗口设备上下文");
        BOOL ok=BitBlt(dc,0,0,surface.w,used,surface.dc,0,0,SRCCOPY);
        GdiFlush();ReleaseDC(window,dc);
        return ok!=FALSE||check(E_FAIL,L"显示缓冲");
    }
    static inline void put(unsigned& dst,unsigned rgb,int coverage){
        if(coverage>=255){dst=rgb|0xff000000;return;}
        if(coverage<=0)return;
        unsigned alpha=coverage+((dst>>24)*(255-coverage)+127)/255;
        dst=lerpRGB(dst,rgb,coverage)|(alpha<<24);
    }
    void fill(Box r,float radius,unsigned rgb,float alpha=1){
        float x=r.x*scale,y=r.y*scale;
        float x2=x+r.w*scale,y2=y+r.h*scale;
        int l=clip.left+clipi((int)floorf(x)-clip.left,clip.right-clip.left);
        int u=clip.top+clipi((int)floorf(y)-clip.top,clip.bottom-clip.top);
        int rr=clipi((int)ceilf(x2),clip.right),bb=clipi((int)ceilf(y2),clip.bottom);
        float rad=fminf(radius*scale,.5f*fminf(x2-x,y2-y));
        int a=nearest(255*alpha);
        for(int j=u;j<bb;j++){
            if(settingsFace&&rad>0&&(j<y+rad||j+1>y2-rad)){
                // Integrate horizontal coverage over eight subpixel rows. Only
                // rounded corners need this path; the flat center stays cheap.
                float inset[8],maxInset=0;int n=0;
                for(int k=0;k<8;k++){
                    float py=j+(k+.5f)/8.f;
                    if(py<y||py>=y2)continue;
                    float dy=fmaxf(0,rad-fminf(py-y,y2-py));
                    inset[n]=rad-sqrtf(fmaxf(0,rad*rad-dy*dy));
                    maxInset=fmaxf(maxInset,inset[n++]);
                }
                unsigned* line=surface.bits+j*surface.w;
                for(int i=l;i<rr;i++){
                    if(i>=x+maxInset&&i+1<=x2-maxInset){put(line[i],rgb,(a*n+4)/8);continue;}
                    float sum=0;
                    for(int k=0;k<n;k++)
                        sum+=fmaxf(0,fminf(i+1.f,x2-inset[k])-fmaxf(float(i),x+inset[k]));
                    put(line[i],rgb,nearest(a*sum*.125f));
                }
                continue;
            }
            float dy=fmaxf(0,rad-fminf(j+.5f-y,y2-j-.5f));
            float inset=rad>0?rad-sqrtf(fmaxf(0,rad*rad-dy*dy)):0;
            float from=x+inset,to=x2-inset;
            int opacity=nearest(a*unit(fminf(j+1-y,y2-j)));
            unsigned* line=surface.bits+j*surface.w;
            for(int i=l;i<rr;i++){
                int coverage=opacity;
                if(i<from||i+1>to)coverage=nearest(opacity*unit(fminf(i+1-from,to-i)));
                put(line[i],rgb,coverage);
            }
        }
    }
    void dot(float x,float y,float r,unsigned c,float a=1){fill({x-r,y-r,2*r,2*r},r,c,a);}
    void stroke(float x,float y,float x2,float y2,unsigned c,float width=1,float a=1){
        if(x==x2)fill({x-width/2,y,width,y2-y},0,c,a);
        else fill({x,y-width/2,x2-x,width},0,c,a);
    }
    TextMask* mask(const wchar_t* s,float size,int weight,bool icon,TextFace font=nullptr,bool candidate=false){
        // Only explicit candidate labels use this option, never UI controls or icons.
        bool smooth=candidate&&smoothFace&&font.name&&!wcscmp(font.name,smoothFace);
        const bool settings=settingsFace&&!icon;
        if(settings){candidate=true;if(!font.name)font=settingsFace;}
        const wchar_t* face=icon?L"Segoe Fluent Icons":font.name?font.name:L"Microsoft YaHei UI";
        if(font.japanese)weight=500;
        int height=nearest(size*scale);
        if(!s||!*s)return nullptr;
        // Most candidates are measured multiple times before presentation.
        // A hint is only a shortcut: always verify the complete key.
        BYTE& slot=recent[(s[0]*53u+s[1]*7u+height*29u+weight+face[0])&255];
        auto matches=[&](const TextMask& t){
            return t.alpha&&t.size==height&&t.weight==weight&&t.icon==icon&&t.candidate==candidate&&t.smooth==smooth&&t.japanese==font.japanese&&t.settings==settings&&
                t.label[0]==s[0]&&!wcscmp(t.label,s)&&!wcscmp(t.face,face);
        };
        if(matches(cache[slot]))return &cache[slot];
        for(auto& t:cache)if(matches(t)){slot=BYTE(&t-cache);return &t;}
        if(wcslen(s)>=260)return nullptr;
        slot=BYTE(next++%80);auto& t=cache[slot];t.reset();
        lstrcpynW(t.face,face,LF_FACESIZE);
        if(!type.raster(s,face,float(height),weight,scratch,t.w,t.h,!icon?&t.alpha:nullptr,smooth,font.japanese,settings||!candidate)){
            ++fallbackRuns;
            HFONT f=CreateFontW(-height,0,0,0,weight>=600?FW_BOLD:FW_NORMAL,FALSE,FALSE,FALSE,
                DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,
                DEFAULT_PITCH,face);
            if(!f)return nullptr;
            if(!scratch.dc&&!scratch.alloc(256,48)){DeleteObject(f);return nullptr;}
            auto old=SelectObject(scratch.dc,f);
            SIZE extent{};int len=(int)wcslen(s);
            GetTextExtentPoint32W(scratch.dc,s,len,&extent);
            t.w=extent.cx+2;t.h=extent.cy;
            if(t.w>scratch.w||t.h>scratch.h){
                SelectObject(scratch.dc,old);
                if(!scratch.alloc(clipi(t.w+40,4096),clipi(t.h+12,256))||t.w>scratch.w||t.h>scratch.h){
                    DeleteObject(f);return nullptr;
                }
                old=SelectObject(scratch.dc,f);
            }
            SetTextColor(scratch.dc,RGB(255,255,255));SetBkColor(scratch.dc,0);
            RECT area={0,0,t.w,t.h};
            ExtTextOutW(scratch.dc,1,0,ETO_OPAQUE|ETO_CLIPPED,&area,s,len,nullptr);
            GdiFlush();SelectObject(scratch.dc,old);DeleteObject(f);
        }
        if(!t.alpha){
            t.alpha=(BYTE*)HeapAlloc(GetProcessHeap(),0,size_t(t.w)*t.h);
            if(!t.alpha)return nullptr;
            for(int j=0;j<t.h;j++)for(int i=0;i<t.w;i++)
                t.alpha[j*t.w+i]=(BYTE)(scratch.bits[j*scratch.w+i]>>8);
        }
        t.candidate=candidate;t.smooth=smooth;t.japanese=font.japanese;t.settings=settings;
        t.weight=weight;t.icon=icon;t.size=height;wcscpy(t.label,s);++shapes;
        return &t;
    }
    float measure(const wchar_t* t,float size,int weight,TextFace font=nullptr,bool candidate=false){
        auto m=mask(t,size,weight,false,font,candidate);return m?(m->w-2)/scale:0;
    }
    void text(const wchar_t* s,Box b,float size,unsigned c,int align=0,int weight=400,float alpha=1,bool icon=false,TextFace font=nullptr,bool candidate=false){
        auto m=mask(s,size,weight,icon,font,candidate);if(!m)return;
        int x=nearest(b.x*scale),w=nearest(b.w*scale);
        int left=align<0?x-1:align>0?x+w-m->w+1:x+(w-m->w)/2;
        int top=nearest((b.y+b.h*.5f)*scale)-m->h/2;
        int i0=clipi(clip.left-left,m->w),i1=clipi(clip.right-left,m->w);
        int j0=clipi(clip.top-top,m->h),j1=clipi(clip.bottom-top,m->h);
        if(w<m->w-3 && !icon){
            i0=clipi(x-left,m->w);if(i0<clip.left-left)i0=clip.left-left;
            if(i1>x+w-left)i1=x+w-left;
        }
        int a=nearest(alpha*256);
        for(int j=j0;j<j1;j++){
            auto *p=surface.bits+(top+j)*surface.w;
            auto *row=m->alpha+j*m->w;
            for(int i=i0;i<i1;i++)if(row[i]){
                int ink=row[i];
                if(candidate&&!m->settings&&tone)ink+=tone*ink*(255-ink)/16384;
                put(p[left+i],c,(ink*a+128)>>8);
            }
        }
    }
    void glyph(wchar_t c,Box b,float size,unsigned rgb){wchar_t s[2]={c,0};text(s,b,size,rgb,0,400,1,true);}
};
