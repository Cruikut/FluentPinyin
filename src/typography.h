#pragma once
#include "candidate_raster.h"

// Use DirectWrite's shaping and system font fallback to rasterize only
// uncached runs. No presentation device or GPU context is needed.
struct Typography final : IDWriteTextRenderer {
    CandidateRaster candidates;
    IDWriteFactory* factory=nullptr;
    IDWriteBitmapRenderTarget* target=nullptr;
    IDWriteRenderingParams* params=nullptr;
    ULONG refs=1;
    int bitmapW=0,bitmapH=0;
    bool tried=false;
    ~Typography(){
        if(target)target->Release();
        if(params)params->Release();
        if(factory)factory->Release();
    }
    bool start(){
        if(tried)return target&&params;
        tried=true;
        if(FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),
                reinterpret_cast<IUnknown**>(&factory))))return false;
        factory->QueryInterface(IID_PPV_ARGS(&candidates.factory));
        // Keep horizontal strokes on pixel rows at small sizes. Grayscale masks
        // can be composited onto translucent Mica without RGB colour fringes.
        if(FAILED(factory->CreateCustomRenderingParams(1.32f,0.10f,0.0f,DWRITE_PIXEL_GEOMETRY_FLAT,
                DWRITE_RENDERING_MODE_NATURAL,&params)))return false;
        IDWriteGdiInterop* interop=nullptr;
        if(FAILED(factory->GetGdiInterop(&interop)))return false;
        HRESULT hr=interop->CreateBitmapRenderTarget(nullptr,bitmapW=256,bitmapH=56,&target);
        interop->Release();
        if(FAILED(hr))return false;
        target->SetPixelsPerDip(1.f);
        IDWriteBitmapRenderTarget1* modern=nullptr;
        if(SUCCEEDED(target->QueryInterface(__uuidof(IDWriteBitmapRenderTarget1),(void**)&modern))){
            modern->SetTextAntialiasMode(DWRITE_TEXT_ANTIALIAS_MODE_GRAYSCALE);
            modern->Release();
        }
        return true;
    }
    const wchar_t* candidateFamily(){
        IDWriteFontCollection* fonts=nullptr;
        BOOL found=FALSE;UINT32 index=0;
        if(start()&&SUCCEEDED(factory->GetSystemFontCollection(&fonts,FALSE))){
            fonts->FindFamilyName(L"Noto Sans SC",&index,&found);
            fonts->Release();
        }
        return found?L"Noto Sans SC":L"Microsoft YaHei UI";
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out)override{
        if(!out)return E_POINTER;
        *out=nullptr;
        if(id!=__uuidof(IUnknown)&&id!=__uuidof(IDWritePixelSnapping)&&id!=__uuidof(IDWriteTextRenderer))return E_NOINTERFACE;
        *out=static_cast<IDWriteTextRenderer*>(this);AddRef();return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef()override{return ++refs;}
    ULONG STDMETHODCALLTYPE Release()override{return --refs;}
    HRESULT STDMETHODCALLTYPE GetCurrentTransform(void*,DWRITE_MATRIX* m)override{return target->GetCurrentTransform(m);}
    HRESULT STDMETHODCALLTYPE GetPixelsPerDip(void*,FLOAT* f)override{*f=1;return S_OK;}
    HRESULT STDMETHODCALLTYPE IsPixelSnappingDisabled(void* ctx,BOOL* b)override{*b=ctx!=nullptr;return S_OK;}
    // The picker alone requests the system emoji font's COLR layers. Blend
    // those into one premultiplied tile and reuse it through pointer motion.
    HRESULT colorLayers(CandidateRaster::Surface& dst,FLOAT x,FLOAT y,DWRITE_MEASURING_MODE mode,
                        const DWRITE_GLYPH_RUN* run,const DWRITE_GLYPH_RUN_DESCRIPTION* desc){
        IDWriteColorGlyphRunEnumerator* layers=nullptr;
        HRESULT hr=candidates.factory->TranslateColorGlyphRun(x,y,run,desc,mode,nullptr,0,&layers);
        if(FAILED(hr))return hr;
        BOOL more=FALSE;
        while(SUCCEEDED(hr=layers->MoveNext(&more))&&more){
            const DWRITE_COLOR_GLYPH_RUN* layer=nullptr;
            if(FAILED(hr=layers->GetCurrentRun(&layer)))break;
            memset(dst.pixels,0,size_t(dst.w)*dst.h);
            hr=candidates.draw(dst,layer->baselineOriginX,layer->baselineOriginY,mode,&layer->glyphRun);
            if(FAILED(hr))break;
            auto c=layer->runColor;
            unsigned rgb=layer->paletteIndex==0xffff?0x242424u:
                (nearest(c.r*255)<<16)|(nearest(c.g*255)<<8)|nearest(c.b*255);
            for(int i=0;i<dst.w*dst.h;i++)if(dst.pixels[i]){
                unsigned a=layer->paletteIndex==0xffff?dst.pixels[i]:nearest(c.a*dst.pixels[i]);
                unsigned& d=dst.color[i];
                if(a==255)d=0xff000000|rgb;
                else d=lerpRGB(d,rgb,a)|((a+((d>>24)*(255-a)+127)/255)<<24);
            }
        }
        layers->Release();return hr;
    }
    bool emojiTile(const wchar_t* text,int size,int edge,BYTE* layer,unsigned* pixels){
        if(!start()||!candidates.factory)return false;
        IDWriteTextFormat* format=nullptr;
        if(FAILED(factory->CreateTextFormat(L"Segoe UI Emoji",nullptr,DWRITE_FONT_WEIGHT_NORMAL,
            DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,float(size),L"zh-CN",&format)))return false;
        format->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        format->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        format->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        IDWriteTextLayout* layout=nullptr;
        HRESULT hr=factory->CreateTextLayout(text,(UINT32)wcslen(text),format,float(edge),float(edge),&layout);
        format->Release();
        if(FAILED(hr))return false;
        // Do not crop unsupported flags or ZWJ sequences into the first
        // fragment. The caller can supply a legible alternative in that case.
        DWRITE_TEXT_METRICS metrics{};
        if(FAILED(layout->GetMetrics(&metrics))||metrics.width>edge||metrics.lineCount!=1){
            layout->Release();return false;
        }
        CandidateRaster::Surface out{layer,edge,edge,pixels};
        hr=layout->Draw(&out,this,0,0);
        layout->Release();
        // A missing COLR translation may leave the bitmap fully transparent
        // despite a successful layout draw (e.g. regional indicators).
        if(FAILED(hr))return false;
        for(size_t i=0;i<size_t(edge)*edge;++i)if(pixels[i]>>24)return true;
        return false;
    }
    HRESULT STDMETHODCALLTYPE DrawGlyphRun(void* ctx,FLOAT x,FLOAT y,DWRITE_MEASURING_MODE mode,
        const DWRITE_GLYPH_RUN* run,const DWRITE_GLYPH_RUN_DESCRIPTION* desc,IUnknown*)override{
        if(ctx&&static_cast<CandidateRaster::Surface*>(ctx)->color)
            return colorLayers(*static_cast<CandidateRaster::Surface*>(ctx),x,y,mode,run,desc);
        if(ctx)return candidates.draw(*static_cast<CandidateRaster::Surface*>(ctx),x,y,mode,run);
        return target->DrawGlyphRun(x,y,mode,run,params,RGB(255,255,255),nullptr);
    }
    HRESULT STDMETHODCALLTYPE DrawUnderline(void*,FLOAT,FLOAT,const DWRITE_UNDERLINE*,IUnknown*)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE DrawStrikethrough(void*,FLOAT,FLOAT,const DWRITE_STRIKETHROUGH*,IUnknown*)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE DrawInlineObject(void* context,FLOAT x,FLOAT y,IDWriteInlineObject* object,BOOL sideways,BOOL rtl,IUnknown* effect)override{
        return object?object->Draw(context,this,x,y,sideways,rtl,effect):E_INVALIDARG;
    }

    bool raster(const wchar_t* s,const wchar_t* family,float pixels,int weight,Dib& result,int& w,int& h,BYTE** coverage,bool smooth=false,bool japanese=false,bool settings=false){
        if(!start())return false;
        IDWriteTextFormat *fmt=nullptr;
        if(FAILED(factory->CreateTextFormat(family,nullptr,(DWRITE_FONT_WEIGHT)weight,
            DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,pixels,japanese?L"ja-JP":L"zh-CN",&fmt)))return false;
        fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        IDWriteTextLayout* run=nullptr;
        HRESULT hr=factory->CreateTextLayout(s,(UINT32)wcslen(s),fmt,4090.f,254.f,&run);
        fmt->Release();
        if(FAILED(hr))return false;
        if(japanese){
            // Shape the complete run first. Add modest tracking to clusters, not
            // UTF-16 units, so combining marks stay attached to their base.
            IDWriteTextLayout1* spaced=nullptr;
            if(SUCCEEDED(run->QueryInterface(IID_PPV_ARGS(&spaced)))){
                spaced->SetCharacterSpacing(0,pixels*.075f,0,{0,UINT32(wcslen(s))});
                spaced->Release();
            }
        }
        DWRITE_TEXT_METRICS metrics{};
        hr=run->GetMetrics(&metrics);
        w=(int)ceilf(metrics.widthIncludingTrailingWhitespace)+2;
        h=(int)ceilf(metrics.height);
        if(FAILED(hr)||w>4096||h>256||h<=0){run->Release();return false;}
        if(coverage&&candidates.factory){
            auto pixels=(BYTE*)HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,size_t(w)*h);
            if(!pixels){run->Release();return false;}
            CandidateRaster::Surface out{pixels,w,h,nullptr,smooth,settings};
            hr=run->Draw(&out,this,1.f,0.f);
            if(SUCCEEDED(hr)){*coverage=pixels;run->Release();return true;}
            HeapFree(GetProcessHeap(),0,pixels);
            ++candidates.failures;
        }
        if(w>bitmapW||h>bitmapH){
            int newW=w>bitmapW?w:bitmapW,newH=h>bitmapH?h:bitmapH;
            if(FAILED(target->Resize(newW,newH))){run->Release();return false;}
            bitmapW=newW;bitmapH=newH;
        }
        if((result.w<w||result.h<h)&&!result.alloc(bitmapW,bitmapH)){run->Release();return false;}
        HDC dc=target->GetMemoryDC();
        PatBlt(dc,0,0,w,h,BLACKNESS);
        hr=run->Draw(nullptr,this,1.f,0.f);
        run->Release();
        if(FAILED(hr)||!BitBlt(result.dc,0,0,w,h,dc,0,0,SRCCOPY))return false;
        GdiFlush();return true;
    }
};
