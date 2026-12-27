// Text-only bridge for the WPF helper. Use the same DirectWrite renderer and
// coverage filter as the native strip. This DLL is never loaded into editors.
#include "renderer.h"

struct Highlight {int start,length;unsigned rgb;int strike;};
static void highlight(IDWriteTextLayout* layout,const Highlight& span,unsigned* pixels,int w,int h){
    DWRITE_HIT_TEST_METRICS local[12]{},*boxes=local;
    UINT32 count=0;
    auto hr=layout->HitTestTextRange(span.start,span.length,1,0,local,12,&count);
    if(FAILED(hr)&&count>12&&count<=8192){
        boxes=(DWRITE_HIT_TEST_METRICS*)HeapAlloc(GetProcessHeap(),0,count*sizeof(*boxes));
        if(!boxes)return;
        hr=layout->HitTestTextRange(span.start,span.length,1,0,boxes,count,&count);
    }
    if(SUCCEEDED(hr))for(UINT32 i=0;i<count;++i){
        auto& b=boxes[i];
        int x0=clipi(nearest(b.left),w),x1=clipi(nearest(b.left+b.width),w);
        int y0=clipi(nearest(b.top+1),h),y1=clipi(nearest(b.top+b.height-1),h);
        for(int y=y0;y<y1;++y){
            unsigned shade=span.strike&&y==(y0+y1)/2?0x909094:span.rgb;
            for(int x=x0;x<x1;++x)pixels[y*w+x]=0xff000000u|shade;
        }
    }
    if(boxes!=local)HeapFree(GetProcessHeap(),0,boxes);
}
extern "C" {
__declspec(dllexport) Typography* OpenText(){
    auto engine=new Typography();
    if(engine&&engine->start()&&engine->candidates.factory)return engine;
    delete engine;return nullptr;
}
__declspec(dllexport) void CloseText(Typography* engine){delete engine;}
__declspec(dllexport) void ReleaseText(unsigned* pixels){if(pixels)HeapFree(GetProcessHeap(),0,pixels);}

__declspec(dllexport) unsigned* RenderTextMask(Typography* engine,const wchar_t* text,int length,
            int size,int weight,int maxWidth,int flags,int spacing,unsigned fg,
            const Highlight* changes,int count,int* width,int* height){
    if(!engine||!text||length<1||length>8192||size<1||size>192||!width||!height||
       count<0||count>length||(count&&!changes))return nullptr;
    const bool wrap=flags&1,ellipsis=flags&2;
    IDWriteTextFormat* format=nullptr;
    if(FAILED(engine->factory->CreateTextFormat(L"Microsoft YaHei UI",nullptr,(DWRITE_FONT_WEIGHT)weight,
        DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,float(size),L"zh-CN",&format)))return nullptr;
    format->SetWordWrapping(wrap?DWRITE_WORD_WRAPPING_WRAP:DWRITE_WORD_WRAPPING_NO_WRAP);
    if(spacing>0)format->SetLineSpacing(DWRITE_LINE_SPACING_METHOD_UNIFORM,float(spacing),roundf(.5f*spacing+.365f*size));
    if(ellipsis){
        IDWriteInlineObject* mark=nullptr;
        if(SUCCEEDED(engine->factory->CreateEllipsisTrimmingSign(format,&mark))){
            DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_CHARACTER,0,0};
            format->SetTrimming(&trim,mark);mark->Release();
        }
    }
    IDWriteTextLayout* layout=nullptr;
    float bounds=wrap||ellipsis?float(maxWidth):32768.f;
    auto hr=engine->factory->CreateTextLayout(text,length,format,bounds,65536.f,&layout);
    format->Release();
    if(FAILED(hr))return nullptr;
    DWRITE_TEXT_METRICS info{};
    hr=layout->GetMetrics(&info);
    int w=clipi(int(ceilf(info.widthIncludingTrailingWhitespace)),maxWidth)+2,h=int(ceilf(info.height));
    if(FAILED(hr)||w<2||w>16386||h<1||h>32768||size_t(w)*h>4194304){
        layout->Release();return nullptr;
    }
    const size_t area=size_t(w)*h;
    auto buffer=(unsigned*)HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,area*5);
    if(!buffer){layout->Release();return nullptr;}
    auto alpha=(BYTE*)(buffer+area);
    CandidateRaster::Surface dest{alpha,w,h,nullptr,true,true};
    hr=layout->Draw(&dest,engine,1,0);
    for(int i=0;i<count&&SUCCEEDED(hr);++i){
        auto& change=changes[i];
        if(change.start>=0&&change.length>0&&change.start<=length-change.length)
            highlight(layout,change,buffer,w,h);
    }
    layout->Release();
    if(FAILED(hr)){ReleaseText(buffer);return nullptr;}
    for(size_t i=0;i<area;i++){
        int a=alpha[i];if(!a)continue;
        if(buffer[i])Graphics::put(buffer[i],fg,a);
        else buffer[i]=(unsigned(a)<<24)|((((fg>>16)&255)*a+127)/255<<16)|
            ((((fg>>8)&255)*a+127)/255<<8)|(((fg&255)*a+127)/255);
    }
    *width=w;*height=h;return buffer;
}
}
