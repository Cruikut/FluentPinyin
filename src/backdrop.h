#pragma once
// Two window-sized DIBs, not a monitor capture session. The previous pixels
// serve only for change detection. Pixels never go to disk or to a network.
struct LocalBackdrop {
    HDC mem=nullptr;
    HBITMAP bitmap[2]{};
    HGDIOBJ old=nullptr;
    unsigned* ptr[2]{};
    int width=0,height=0,active=-1;
    unsigned reads=0,updates=0;
    bool dark=false,classified=false;
    int sourceX=0,sourceY=0,luma=0;
    float contrast=0;
    ~LocalBackdrop(){reset();}
    void reset(){
        if(mem&&old)SelectObject(mem,old);
        for(int i=0;i<2;i++){
            if(bitmap[i])DeleteObject(bitmap[i]);
            bitmap[i]=nullptr;ptr[i]=nullptr;
        }
        if(mem)DeleteDC(mem);
        mem=nullptr;old=nullptr;width=height=0;active=-1;classified=false;contrast=0;
    }
    bool allocate(int w,int h){
        if(w==width&&h==height)return true;
        reset();
        if(w<=0||h<=0||w>3200||h>1024)return false;
        BITMAPINFO desc{};
        desc.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
        desc.bmiHeader.biWidth=w;desc.bmiHeader.biHeight=-h;
        desc.bmiHeader.biPlanes=1;desc.bmiHeader.biBitCount=32;
        desc.bmiHeader.biCompression=BI_RGB;
        mem=CreateCompatibleDC(nullptr);
        if(!mem)return false;
        for(int i=0;i<2;i++){
            bitmap[i]=CreateDIBSection(mem,&desc,DIB_RGB_COLORS,(void**)&ptr[i],nullptr,0);
            if(!bitmap[i]||!ptr[i]){reset();return false;}
        }
        width=w;height=h;return true;
    }
    unsigned* pixels()const{return active>=0?ptr[active]:nullptr;}
    // -1 = unavailable, 0 = no material changes, 1 = refresh.
    int read(int x,int y,int w,int h){
        if(!allocate(w,h))return -1;
        int i=active==0?1:0;
        HGDIOBJ previous=SelectObject(mem,bitmap[i]);
        if(!previous)return -1;
        if(!old)old=previous;
        HDC desktop=GetDC(nullptr);
        if(!desktop)return -1;
        BOOL ok=BitBlt(mem,0,0,w,h,desktop,x,y,SRCCOPY);
        GdiFlush();ReleaseDC(nullptr,desktop);++reads;
        if(!ok)return -1;
        if(x!=sourceX||y!=sourceY){classified=false;sourceX=x;sourceY=y;}
        if(active!=-1&&classified&&!memcmp(ptr[i],ptr[active],size_t(w)*h*4))return 0;
        active=i;updates++;
        return 1;
    }
    static double interval(int unchanged,bool automatic){
        if(unchanged<3)return .033;
        if(automatic)return .050;
        return unchanged<7?.125:unchanged<11?.25:.50;
    }
    void analyze(int textMode,int visibleRows=0) {
        analyzeArea(pixels(),width,height,width,textMode,visibleRows);
    }
    void analyzeArea(const unsigned* src,int areaW,int areaH,int stride,int textMode,int visibleRows=0){
        if(!src)return;
        unsigned total=0,count=0,low=0,high=0;
        // A few bright strokes or a taskbar icon shouldn't turn a dark
        // editor into a light surface. Give the median most of the weight.
        unsigned histogram[256]{};
        int rows=visibleRows>0?clipi(visibleRows,areaH):areaH;
        for(int y=2;y<rows;y+=5)for(int x=2;x<areaW;x+=5){
            unsigned p=src[y*stride+x];
            unsigned value=((p&255)*19+((p>>8)&255)*183+((p>>16)&255)*54)>>8;
            ++histogram[value];total+=value;count++;if(value<93)low++;if(value>182)high++;
        }
        if(!count)return;
        float avg=total/(255.f*count);
        unsigned median=0,sum=0;
        while(median<255 && (sum+=histogram[median])<=(count-1)/2)++median;
        int tone=luma=int((3*median+(total+count/2)/count+2)/4);
        if(textMode)dark=textMode==2;
        else if(!classified)dark=tone<123;
        else if(tone<=119||tone>=127)dark=tone<123;
        classified=true;
        float approx=dark?limit((avg-.19f)*.72f,0,.54f):limit((.79f-avg)*.75f,0,.51f);
        contrast=limit(approx+.32f*(dark?high:low)/float(count),0,.65f);
    }
};
