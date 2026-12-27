#pragma once
#include <dwrite_2.h>

// Inspect the face DirectWrite actually selected, including any fallback runs.
// OpenType tables are big endian and may be absent or truncated.
struct CandidateRaster {
    struct Table {
        IDWriteFontFace* face;
        const void* bytes=nullptr;
        void* context=nullptr;
        UINT32 size=0;
        bool exists=false;
        Table(IDWriteFontFace* f,UINT32 tag):face(f){
            BOOL found=FALSE;
            exists=SUCCEEDED(face->TryGetFontTable(tag,&bytes,&size,&context,&found))&&found;
            if(!exists||!bytes)size=0;
        }
        ~Table(){if(exists)face->ReleaseFontTable(context);}
        unsigned word(unsigned at)const{
            const BYTE* p=(const BYTE*)bytes;
            return unsigned(p[at])*256+p[at+1];
        }
    };
    struct Policy {
        int samples=3;
        bool symmetric=true;
    };
    static Policy inspect(IDWriteFontFace* face,int ppem){
        Table maxp(face,DWRITE_MAKE_OPENTYPE_TAG('m','a','x','p'));
        if(maxp.size<32||maxp.word(0)!=1||maxp.word(2)!=0||maxp.word(26)==0)return {};
        Table gasp(face,DWRITE_MAKE_OPENTYPE_TAG('g','a','s','p'));
        if(gasp.size<4||gasp.word(0)>1||gasp.word(2)>(gasp.size-4)/4)return {};
        // Text uses the same 3x grayscale grid for all faces. The font may
        // still request symmetric smoothing; the user can also force it.
        for(unsigned i=0;i<gasp.word(2);i++){
            unsigned off=4+i*4;
            if(unsigned(ppem)>gasp.word(off))continue;
            unsigned flags=gasp.word(off+2);
            if(flags&1)return {3,gasp.word(0)==1&&(flags&8)!=0};
            break;
        }
        return {};
    }
    struct Surface {BYTE* pixels;int w,h;unsigned* color=nullptr;bool smooth=false,settings=false;};
    IDWriteFactory2* factory=nullptr;
    IDWriteFontFace* last=nullptr;
    int previousSize=0;
    Policy policy{};
    // One reusable grayscale tile. The cache only ever sees final-size masks.
    static constexpr int capacity=32768;
    BYTE tile[capacity];
    int supersampled=0,hinted=0,tiles=0,failures=0;
    ~CandidateRaster(){
        if(last)last->Release();
        if(factory)factory->Release();
    }
    Policy match(IDWriteFontFace* face,int size){
        if(last!=face||previousSize!=size){
            face->AddRef();
            if(last)last->Release();
            last=face;previousSize=size;
            policy=inspect(face,size);
        }
        return policy;
    }
    HRESULT draw(Surface& dst,FLOAT x,FLOAT y,DWRITE_MEASURING_MODE mode,const DWRITE_GLYPH_RUN* run){
        auto p=dst.color?Policy{1,true}:dst.settings?Policy{3,true}:match(run->fontFace,nearest(run->fontEmSize));
        if(dst.smooth)p.symmetric=true;
        int q=p.samples;
        DWRITE_MATRIX scale={float(q),0,0,float(q),0,0};
        IDWriteGlyphRunAnalysis* analysis=nullptr;
        HRESULT hr=factory->CreateGlyphRunAnalysis(run,&scale,
            p.symmetric?DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC:DWRITE_RENDERING_MODE_NATURAL,
            mode,q==3?DWRITE_GRID_FIT_MODE_DISABLED:DWRITE_GRID_FIT_MODE_ENABLED,
            DWRITE_TEXT_ANTIALIAS_MODE_GRAYSCALE,x,roundf(y*q)/q,&analysis);
        if(FAILED(hr))return hr;
        hr=resolve(dst,analysis,q);
        analysis->Release();
        if(SUCCEEDED(hr)){if(q==3)++supersampled;else ++hinted;}
        return hr;
    }
    HRESULT resolve(Surface& dst,IDWriteGlyphRunAnalysis* analysis,int q){
        // With GRAYSCALE DirectWrite provides a single coverage byte per pixel.
        constexpr auto texture=DWRITE_TEXTURE_ALIASED_1x1;
        RECT ink{};
        HRESULT hr=analysis->GetAlphaTextureBounds(texture,&ink);
        if(FAILED(hr)||IsRectEmpty(&ink))return hr;
        int left=clipi(ink.left/q,dst.w),right=clipi((ink.right+q-1)/q,dst.w);
        int top=clipi(ink.top/q,dst.h),bottom=clipi((ink.bottom+q-1)/q,dst.h);
        if(top>=bottom||left>=right)return S_OK;
        int step=capacity/((bottom-top)*q*q);
        if(step<1)return E_FAIL;
        for(int col=left;col<right;col+=step){
            int end=col+step<right?col+step:right;
            RECT box{col*q,top*q,end*q,bottom*q};
            int pitch=(end-col)*q;
            hr=analysis->CreateAlphaTexture(texture,&box,tile,pitch*(bottom-top)*q);
            if(FAILED(hr))return hr;
            ++tiles;
            for(int yy=top;yy<bottom;yy++){
                const BYTE* s=tile+(yy-top)*pitch*q;
                BYTE* out=dst.pixels+yy*dst.w;
                for(int xx=col;xx<end;xx++,s+=q){
                    unsigned a=s[0];
                    if(q==3){
                        const BYTE* b=s+pitch;const BYTE* c=b+pitch;
                        a=(a+s[1]+s[2]+b[0]+b[1]+b[2]+c[0]+c[1]+c[2]+4)/9;
                    }
                    // Combining marks and fallback runs can overlap.
                    out[xx]=BYTE(a+(out[xx]*(255-a)+127)/255);
                }
            }
        }
        return S_OK;
    }
};
