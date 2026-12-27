#pragma once
#include <algorithm>
#include "../.cache/phosphor.inc"

// Nonzero winding fill at device resolution. Integrate eight scanlines per
// output row; no symbol font, device-size sprite or system color emoji.
template<size_t N>
static void paintIcon(Graphics& g,const short (&path)[N],Box rect,float size,unsigned color){
    const float scale=size*g.scale/4096.f;
    float cx=(rect.x+.5f*rect.w)*g.scale,cy=rect.mid()*g.scale;
    float x0=cx-2048.f*scale,y0=cy-2048.f*scale;
    struct Edge{float x;int sign;};
    int xBegin=(std::max)(int(floorf(x0)),int(g.clip.left));
    int xEnd=(std::min)(int(ceilf(x0+size*g.scale)),int(g.clip.right));
    int last=(std::min)(int(ceilf(y0+size*g.scale)),int(g.clip.bottom));
    if(xEnd<=xBegin||xEnd-xBegin>160)return;
    for(int row=(std::max)(int(floorf(y0)),int(g.clip.top));row<last;row++){
        float coverage[160]{};
        for(int sub=0;sub<8;++sub){
            float y=(row+(sub+.5f)/8-y0)/scale;
            Edge edges[128];int n=0;
            for(size_t k=0;k+3<N;k+=2){
                if(path[k]==-32768||path[k+2]==-32768)continue;
                float y1=path[k+1],y2=path[k+3];
                if((y1<=y)==(y2<=y))continue;
                float x=x0+scale*(path[k]+(y-y1)*(path[k+2]-path[k])/(y2-y1));
                if(n<128)edges[n++]={x,y2>y1?1:-1};
            }
            std::sort(edges,edges+n,[](Edge a,Edge b){return a.x<b.x;});
            int winding=0;
            for(int j=0;j+1<n;j++){
                winding+=edges[j].sign;if(!winding)continue;
                float a=edges[j].x,b=edges[j+1].x;
                for(int x=(std::max)(xBegin,int(floorf(a)));x<xEnd&&x<b;x++)
                    coverage[x-xBegin]+=unit(fminf(b,x+1.f)-fmaxf(a,float(x)));
            }
        }
        for(int x=xBegin;x<xEnd;x++)if(coverage[x-xBegin])
            Graphics::put(g.surface.bits[row*g.surface.w+x],color,nearest(coverage[x-xBegin]*255.f/8));
    }
}
