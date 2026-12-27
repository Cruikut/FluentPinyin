#pragma once
// A CPU port of the optical sampling in optics.hlsl and vendor/LiquidGlass.hlsl
// (JamesLinYJ, MIT). Work on the bar rectangle only, never the entire display.
#include <stdint.h>
#include <math.h>

static inline int nearest(float x){return (int)(x+.5f);}
static inline int clipi(int x,int n){return x<0?0:x>n?n:x;}
static inline unsigned lerpRGB(unsigned a,unsigned b,unsigned t){
    constexpr unsigned rb=0xff00ff, green=0x00ff00;
    unsigned u=256-t;
    return ((((a&rb)*u+(b&rb)*t+0x800080)>>8)&rb) |
           ((((a&green)*u+(b&green)*t+0x8000)>>8)&green);
}
static inline uint64_t unpack(unsigned p){
    return (p&255u)|(uint64_t(p&0xff00)<<8)|(uint64_t(p&0xff0000)<<16);
}
static inline unsigned pack(uint64_t c){
    return (c&255u)|((c>>8)&0xff00u)|((c>>16)&0xff0000u);
}
static inline float unit(float x){return x<0?0:x>1?1:x;}
static inline float smooth(float t){t=unit(t);return t*t*(3-2*t);}

// Horizontal + vertical passes. Three sliding boxes approximate a large
// Gaussian without a variable cost per tap. For fine blur use real Gaussian weights.
static void boxPass(const unsigned* src,unsigned* dst,int w,int h,int r,bool vertical){
    const int len=vertical?h:w,lines=vertical?w:h,step=vertical?w:1;
    const int n=2*r+1;
    unsigned reciprocal=(65536u+n/2)/n;
    for(int j=0;j<lines;j++){
        int start=vertical?j:j*w;
        const auto* a=src+start;
        uint64_t sum=unpack(a[0])*(r+1);
        for(int x=1;x<=r;x++)sum+=unpack(a[clipi(x,len-1)*step]);
        for(int x=0;x<len;x++){
            unsigned b=((sum&65535)*reciprocal+32768)>>16;
            unsigned g=(((sum>>16)&65535)*reciprocal+32768)>>16;
            unsigned red=((sum>>32)*reciprocal+32768)>>16;
            dst[start+x*step]=b|(g<<8)|(red<<16);
            sum+=unpack(a[clipi(x+1+r,len-1)*step])-unpack(a[clipi(x-r,len-1)*step]);
        }
    }
}
static void convolve(const unsigned* src,unsigned* dst,int w,int h,int r,const int* kernel,bool vertical){
    const int len=vertical?h:w,lines=vertical?w:h,step=vertical?w:1;
    for(int line=0;line<lines;line++){
        int offset=vertical?line:line*w;
        const auto* a=src+offset;
        for(int i=0;i<len;i++){
            uint64_t sum=0x8000800080ull+unpack(a[i*step])*kernel[0];
            for(int k=1;k<=r;k++){
                sum+=(unpack(a[clipi(i-k,len-1)*step])+unpack(a[clipi(i+k,len-1)*step]))*kernel[k];
            }
            dst[offset+i*step]=pack(sum>>8);
        }
    }
}
static void blurRegion(const unsigned* pixels,unsigned* work,unsigned* output,int w,int h,float sigma){
    if(sigma<.22f){memcpy(output,pixels,w*h*4);return;}
    if(sigma<=2.5f){
        int r=1;
        float weights[9]={1.f},sum=1;
        for(int i=1;i<=8;i++){weights[i]=expf(-.5f*i*i/(sigma*sigma));sum+=2*weights[i];}
        int kernel[9]={256};
        for(int i=1;i<=8;i++){
            kernel[i]=nearest(weights[i]*256/sum);
            kernel[0]-=2*kernel[i];if(kernel[i])r=i;
        }
        convolve(pixels,work,w,h,r,kernel,false);
        convolve(work,output,w,h,r,kernel,true);
        return;
    }
    float width=sqrtf(4*sigma*sigma+1);
    int small=(int(width)-1)/2;
    float largeCount=(3*sigma*sigma-small*(small+1))/(2*(small+1)/3.f);
    // The HLSL filter limits its support to 32 px; cap the wide tails here too.
    int count=clipi(nearest(largeCount),3);
    for(int n=0;n<3;n++){
        int r=clipi(small+(n<count),32);
        boxPass(n?output:pixels,work,w,h,r,false);
        boxPass(work,output,w,h,r,true);
    }
}

struct GlassBuffer {
    int w=0,h=0,passes=0;
    unsigned *image=nullptr,*work=nullptr,*filtered=nullptr,*center=nullptr;
    void releaseCenter(){
        if(center)HeapFree(GetProcessHeap(),0,center);
        center=nullptr;
    }
    bool centerFilter(const unsigned* source,float sigma,float inner){
        if(inner<0||inner==sigma){releaseCenter();return true;}
        if(!center)center=(unsigned*)HeapAlloc(GetProcessHeap(),0,size_t(w)*h*4);
        if(!center)return false;
        blurRegion(source,work,center,w,h,inner);
        return true;
    }
    int *xx=nullptr,*yy=nullptr;
    void reset(){
        releaseCenter();
        if(image)HeapFree(GetProcessHeap(),0,image);
        image=filtered=work=nullptr;xx=yy=nullptr;w=h=0;
    }
    ~GlassBuffer(){reset();}
    bool ensure(int width,int height){
        if(width==w&&height==h&&image)return true;
        reset();
        size_t n=size_t(width)*height;
        image=(unsigned*)HeapAlloc(GetProcessHeap(),0,12*n+4*(width+height));
        if(!image)return false;
        work=image+n;filtered=work+n;xx=(int*)(filtered+n);yy=xx+width;
        w=width;h=height;return true;
    }
    unsigned sample(int x,int y,const unsigned* origin=nullptr)const{
        x=clipi(x,((w-1)<<8)-1);y=clipi(y,((h-1)<<8)-1);
        auto p=(origin?origin:filtered)+(y>>8)*w+(x>>8);
        return lerpRGB(lerpRGB(p[0],p[1],x&255),lerpRGB(p[w],p[w+1],x&255),y&255);
    }
    struct Edge{
        float amount,disp,glow,shade,tint;
    };
    float lastScale=0,lastStrength=-1,lastChroma=-1;
    Edge edge[81]{};
    void setup(float strength,float chroma,float scale){
        if(lastScale==scale&&lastStrength==strength&&lastChroma==chroma)return;
        lastScale=scale;lastStrength=strength;lastChroma=chroma;
        for(int i=0;i<=80;i++){
            float d=i*.125f,e=1-d*.1f,slope=e*.6f/sqrtf(1-.64f*e*e);
            edge[i]={slope*strength*(.48f+.52f*e)*256,
                slope*chroma*(.32f+strength*.035f)*.55f*256,
                expf(-fabsf(d-1)*1.47f),expf(-fabsf(d-3.3f)*.85f),smooth(.05f<e?(e-.05f)/.9f:0)};
        }
    }

    // Exposure and contrast are applied with three bounded tone curves, so a
    // new background does not need per-pixel power or exponential operations.
    unsigned red[256],green[256],blue[256];
    void tones(bool dark,float alpha,float contrast,bool liquid){
        auto curve=[&](float x,float tone){
            // Liquid glass uses the selected tint once, all the way across.
            // Frosted glass retains the heavier contrast and tone mapping.
            x=mix(x,tone,alpha);
            if(liquid)return clipi(nearest(255*x),255);
            x=mix(x,tone,contrast);
            float level=dark?x:1-x;
            float peak=level>.32f?level-.32f:0;
            float t=(peak-peak/(1+3.1f*peak))/(level+.0001f);
            return clipi(nearest(255*mix(x,tone,t)),255);
        };
        for(int v=0;v<256;v++){
            float t=v/255.f;
            red[v]=curve(t,dark?.045f:.975f)<<16;
            green[v]=curve(t,dark?.071f:.984f)<<8;
            blue[v]=curve(t,dark?.115f:1.f);
        }
    }
    unsigned tone(unsigned c)const{return red[(c>>16)&255]|green[(c>>8)&255]|blue[c&255];}
    void shade(float s,float radius,float power,float dispersion,float alpha,float mx,float my,
               bool liquid,bool dark,float light,float contrast,float height,int innerAlpha=-1,unsigned innerTint=0){
        ++passes;
        const bool custom=liquid&&innerAlpha>=0;
        auto inside=[&](int x,int y){
            if(innerAlpha==256)return innerTint;
            unsigned base=sample(xx[x],yy[y],center);
            return innerAlpha?lerpRGB(base,innerTint,unsigned(innerAlpha)):base;
        };
        int rows=clipi(nearest(height*s),h);
        float halfW=w*.5f,halfH=rows*.5f;
        float R=fminf(radius*s,halfH);
        float k=unit(power/21);
        tones(dark,alpha,contrast,liquid);
        setup(power*s,dispersion*s,s);
        for(int x=0;x<w;x++)xx[x]=nearest((x-(x+.5f-halfW)*.010f*k)*256);
        for(int y=0;y<rows;y++)yy[y]=nearest((y-(y+.5f-halfH)*.031f*k)*256);
        for(int y=0;y<rows;y++){
            float dy=y+.5f-halfH,ty=halfH-fabsf(dy);
            auto* row=image+y*w;
            for(int x=0;x<w;x++){
                float dx=x+.5f-halfW,tx=halfW-fabsf(dx);
                // Use a fast path on the flat centre. No normals, radial
                // functions, or RGB-separated reads are needed here.
                if(tx>=R && ty>10*s){
                    row[x]=0xff000000|(custom?inside(x,y):tone(liquid?sample(xx[x],yy[y]):filtered[y*w+x]));
                    continue;
                }
                float u=R-tx,v=R-ty;
                float d=(tx<ty?tx:ty);
                if(u>0&&v>0)d=R-sqrtf(u*u+v*v);
                float depth=fmaxf(0,d/s);
                unsigned color=filtered[y*w+x];
                float spec=0,shadeAmount=0;
                if(liquid){
                    if(depth>=10)color=sample(xx[x],yy[y]);
                    else{
                        const auto& e=edge[clipi(nearest(depth*8),80)];
                        float nr=fminf(1.35f*R,halfH);
                        float a=fmaxf(nr-tx,0),b=fmaxf(nr-ty,0);
                        float norm=sqrtf(a*a+b*b);
                        if(norm<.001f){a=tx<ty;b=!a;norm=1;}
                        float radial=.28f/sqrtf(fmaxf(dx*dx+dy*dy,.001f));
                        a=copysignf(.72f*a/norm,dx)+dx*radial;
                        b=copysignf(.72f*b/norm,dy)+dy*radial;
                        norm=1/sqrtf(a*a+b*b);
                        a*=norm;b*=norm;
                        float band=1-depth*.1f;
                        int sx=xx[x]-int(a*e.amount+((xx[x]-x*256)*.65f*band));
                        int sy=yy[y]-int(b*e.amount+((yy[y]-y*256)*.65f*band));
                        color=sample(sx,sy);
                        if(e.disp>1){
                            auto cr=sample(sx-int(a*e.disp*.78f),sy-int(b*e.disp*.78f));
                            auto cb=sample(sx+int(a*e.disp),sy+int(b*e.disp));
                            color=(cr&0xff0000)|(color&0xff00)|(cb&255);
                        }
                        float dot=-.62f*a-.7846f*b;
                        float q=dot*dot,xc=(x-mx*s)/s,yc=(y-my*s)/s;
                        float t=1+(xc*xc+yc*yc)/4200.f;
                        spec=light*((.055f+q*q*(dot>0?.27f*dot:.1f*q))*e.glow+
                            .09f*band/(t*t));
                        shadeAmount=(.020f+.036f*unit(-dot)+light*.05f*unit(-dot))*e.shade;
                    }
                }else spec=.07f*edge[clipi(nearest(depth*8),80)].glow;
                unsigned adjusted=tone(color);
                if(!liquid&&depth<9){
                    float mask=smooth((depth-2)/7);
                    adjusted=lerpRGB(lerpRGB(color,dark?0x0c1220:0xf9fbff,int(alpha*256)),adjusted,nearest(mask*256));
                }
                if(custom&&depth>2.f){
                    // Blend only after the outer rim. No hard seam around the glyphs.
                    int mixAmount=nearest(256*smooth((depth-2.f)/6.f));
                    adjusted=lerpRGB(adjusted,inside(x,y),mixAmount);
                }
                if(spec>.001f)adjusted=lerpRGB(adjusted,0xf6fbff,nearest(256*spec));
                if(shadeAmount>.001f)adjusted=lerpRGB(adjusted,0,nearest(256*shadeAmount));
                row[x]=0xff000000|adjusted;
            }
        }
    }
};
