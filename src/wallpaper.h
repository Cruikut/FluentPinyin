#pragma once
#include <wincodec.h>
#include <string>
#include <vector>

// Local settings preview only. Keep one bounded, decoded thumbnail while the
// page is visible. A drag changes just the crop, never decodes the file again.
struct Wallpaper{
    int w=0,h=0;
    std::vector<unsigned> data;
    std::wstring name;
    struct Decode {
        HRESULT init=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
        IWICImagingFactory* factory=nullptr;
        IWICBitmapDecoder* file=nullptr;
        IWICBitmapFrameDecode* frame=nullptr;
        IWICBitmapScaler* scale=nullptr;
        IWICBitmapFlipRotator* rotate=nullptr;
        IWICFormatConverter* convert=nullptr;
        ~Decode(){
            if(convert)convert->Release();
            if(rotate)rotate->Release();
            if(scale)scale->Release();
            if(frame)frame->Release();
            if(file)file->Release();
            if(factory)factory->Release();
            if(SUCCEEDED(init))CoUninitialize();
        }
        WICBitmapTransformOptions orientation(){
            IWICMetadataQueryReader* tags=nullptr;
            if(FAILED(frame->GetMetadataQueryReader(&tags)))return WICBitmapTransformRotate0;
            PROPVARIANT value{};
            HRESULT hr=tags->GetMetadataByName(L"/app1/ifd/{ushort=274}",&value);
            int tag=SUCCEEDED(hr)&&value.vt==VT_UI2?value.uiVal:1;
            PropVariantClear(&value);tags->Release();
            switch(tag){
                case 2:return WICBitmapTransformFlipHorizontal;
                case 3:return WICBitmapTransformRotate180;
                case 4:return WICBitmapTransformFlipVertical;
                case 5:return WICBitmapTransformOptions(WICBitmapTransformRotate90|WICBitmapTransformFlipHorizontal);
                case 6:return WICBitmapTransformRotate90;
                case 7:return WICBitmapTransformOptions(WICBitmapTransformRotate270|WICBitmapTransformFlipHorizontal);
                case 8:return WICBitmapTransformRotate270;
            }
            return WICBitmapTransformRotate0;
        }
    };
    bool load(const wchar_t* filename){
        name=filename;w=h=0;data.clear();
        if(name.size()<4||name[1]!=L':'||name[2]!=L'\\')return false;
        wchar_t volume[]={name[0],L':',L'\\',0};
        if(GetDriveTypeW(volume)==DRIVE_REMOTE)return false;
        const wchar_t* ext=wcsrchr(filename,L'.');
        if(!ext||(_wcsicmp(ext,L".png")&&_wcsicmp(ext,L".jpg")&&_wcsicmp(ext,L".jpeg")&&
                  _wcsicmp(ext,L".bmp")&&_wcsicmp(ext,L".webp")))return false;
        Decode ctx;
        if(FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,
                                    IID_IWICImagingFactory,(void**)&ctx.factory)))return false;
        if(FAILED(ctx.factory->CreateDecoderFromFilename(filename,nullptr,GENERIC_READ,
            WICDecodeMetadataCacheOnDemand,&ctx.file))||FAILED(ctx.file->GetFrame(0,&ctx.frame)))return false;
        UINT sx=0,sy=0;
        if(FAILED(ctx.frame->GetSize(&sx,&sy))||!sx||!sy||sx>32768||sy>32768||uint64_t(sx)*sy>80000000)return false;
        // Decode at most 1.1 megapixels. Very tall images can still be panned.
        float f=fminf(1.f,fminf(1800.f/fmaxf(float(sx),float(sy)),sqrtf(1100000.f/(float(sx)*sy))));
        UINT dx=(std::max)(1,nearest(sx*f)),dy=(std::max)(1,nearest(sy*f));
        IWICBitmapSource* src=ctx.frame;
        if(sx!=dx||sy!=dy){
            if(FAILED(ctx.factory->CreateBitmapScaler(&ctx.scale))||
               FAILED(ctx.scale->Initialize(src,dx,dy,WICBitmapInterpolationModeFant)))return false;
            src=ctx.scale;
        }
        auto op=ctx.orientation();
        if(op!=WICBitmapTransformRotate0){
            if(FAILED(ctx.factory->CreateBitmapFlipRotator(&ctx.rotate))||
               FAILED(ctx.rotate->Initialize(src,op))||FAILED(ctx.rotate->GetSize(&dx,&dy)))return false;
            src=ctx.rotate;
        }
        if(FAILED(ctx.factory->CreateFormatConverter(&ctx.convert))||
           FAILED(ctx.convert->Initialize(src,GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,
                 nullptr,0,WICBitmapPaletteTypeCustom)))return false;
        data.resize(size_t(dx)*dy);
        if(FAILED(ctx.convert->CopyPixels(nullptr,dx*4,dx*dy*4,(BYTE*)data.data()))){data.clear();return false;}
        w=dx;h=dy;return true;
    }
    float fit(int width,int height)const{return fmaxf(float(width)/w,float(height)/h);}
    void paint(unsigned* dest,int width,int height,int cx,int cy,bool dark)const{
        float ratio=fit(width,height);
        float left=fmaxf(0,ratio*w-width)*cx*.001f;
        float top=fmaxf(0,ratio*h-height)*cy*.001f;
        for(int y=0;y<height;++y){
            float v=limit((top+y+.5f)/ratio-.5f,0,float(h-1));
            int j=int(v),k=(std::min)(j+1,h-1);
            int fy=nearest((v-j)*256);
            for(int x=0;x<width;++x){
                float u=limit((left+x+.5f)/ratio-.5f,0,float(w-1));
                int a=int(u),b=(std::min)(a+1,w-1),fx=nearest((u-a)*256);
                auto color=[&](int i){
                    unsigned c=data[i],t=c>>24;
                    if(t==255)return c&0xffffffu;
                    unsigned base=((dark?36:248)*(255-t)+127)/255;
                    return (c&0xffffffu)+base*0x10101u;
                };
                *dest++=0xff000000|lerpRGB(lerpRGB(color(j*w+a),color(j*w+b),fx),
                                          lerpRGB(color(k*w+a),color(k*w+b),fx),fy);
            }
        }
    }
};
