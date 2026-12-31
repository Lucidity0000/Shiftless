#pragma once
#include "mori.h"
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <algorithm>
#include <map>
#include <tuple>
#include <cmath>

namespace mori::play {
struct Box {
    int x=0,y=0,w=0,h=0;
    int end() const {return x+w;}
    int bottom() const {return y+h;}
    Box inset(int i,int j) const {return {x+i,y+j,w-i*2,h-j*2};}
    bool has(int a,int b) const {return x<=a && a<end() && y<=b && b<bottom();}
};
using Color=unsigned;
constexpr Color ink=0x182D2D, sub=0x526866, muted=0x627573, fine=0xDCE5E3, line=0xE7ECEB,
    teal=0x006C59, deep=0x005847, mint=0xDDF3EB, light=0xF0F8F5, white=0xffffff,
    canvas=0xF4F7F6, faint=0xF6F8F8, blue=0x345F98, paleBlue=0xEAF1FB,
    orange=0x99611E, red=0xB63A36, paleRed=0xFDECEA, violet=0x6C568D, none=0xffffffff;
inline COLORREF rgb(Color c) {return RGB((c>>16)&255,(c>>8)&255,c&255);}
enum class Icon {type, flask, speed, globe, chat, document, code, book, person, shield, layers,
    play, next, chevron, refresh, close, plus, trash, down, check, arrow, save, help, search, clock, pause, left, sliders,mic};
struct Fonts {
    int dpi=96;
    int px(int n) const {return MulDiv(n,dpi,96);}
    int logical(int n) const {return MulDiv(n,96,dpi);}
    RECT rect(Box b) const {return {px(b.x),px(b.y),px(b.end()),px(b.bottom())};}
    std::map<std::tuple<int,int,bool>,HFONT> handles;
    HFONT get(int size,int weight=400,bool mono=false) {
        auto& f=handles[{size,weight,mono}];
        if (!f) f=CreateFontW(-px(size),0,0,0,weight,0,0,0,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
            CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,mono ? L"Consolas":L"Segoe UI");
        return f;
    }
    void clear(){for (auto& [_,f]:handles) DeleteObject(f);handles.clear();}
    ~Fonts(){clear();}
};
class Canvas {
    HDC dc;
    Fonts& fonts;
    float factor;
    static Gdiplus::Color col(Color v) {return Gdiplus::Color(0xff000000|v);}
public:
    Canvas(HDC h,Fonts& f):dc(h),fonts(f),factor(f.dpi/96.f) {SetBkMode(dc,TRANSPARENT);}
    int clip(Box b) {
        const int n=SaveDC(dc);auto r=fonts.rect(b);
        IntersectClipRect(dc,r.left,r.top,r.right,r.bottom);return n;
    }
    void restore(int id) {RestoreDC(dc,id);}
    void fill(Box b, Color color) {
        if (b.w<=0 || b.h<=0) return;
        RECT r=fonts.rect(b);
        auto brush=CreateSolidBrush(rgb(color));FillRect(dc,&r,brush);DeleteObject(brush);
    }
    void rule(int x,int y,int w,Color color=line) {
        auto r=fonts.rect({x,y,w,1});r.bottom=r.top+1;
        auto brush=CreateSolidBrush(rgb(color));FillRect(dc,&r,brush);DeleteObject(brush);
    }
    void box(Box b,int radius,Color color,Color edge=none) {
        if (b.w<=0 || b.h<=0) return;
        if (!radius && edge==none) {fill(b,color);return;}
        Gdiplus::Graphics g(dc);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        auto r=fonts.rect(b);
        float x=float(r.left),y=float(r.top),w=float(r.right-r.left)-1,h=float(r.bottom-r.top)-1;
        float d=std::min({w,h,2*radius*factor});
        Gdiplus::GraphicsPath path;
        if (d>0) {
            path.AddArc(x,y,d,d,180,90);path.AddArc(x+w-d,y,d,d,270,90);
            path.AddArc(x+w-d,y+h-d,d,d,0,90);path.AddArc(x,y+h-d,d,d,90,90);path.CloseFigure();
        } else path.AddRectangle(Gdiplus::RectF(x,y,w,h));
        if (color!=none) {Gdiplus::SolidBrush bg(col(color));g.FillPath(&bg,&path);}
        if (edge!=none) {Gdiplus::Pen pen(col(edge),std::max(1.f,.84f*factor));g.DrawPath(&pen,&path);}
    }
    int width(View s,int size=14,int weight=400,bool mono=false) {
        auto prev=SelectObject(dc,fonts.get(size,weight,mono));SIZE extent{};
        GetTextExtentPoint32W(dc,s.data(),int(s.size()),&extent);
        SelectObject(dc,prev);return fonts.logical(extent.cx);
    }
    void label(Box b,View text,int size=14,Color color=ink,int weight=400,UINT align=0,bool mono=false) {
        if (text.empty() || b.w<=0 || b.h<=0) return;
        auto prev=SelectObject(dc,fonts.get(size,weight,mono));
        RECT r=fonts.rect(b);SetTextColor(dc,rgb(color));
        UINT style=DT_NOPREFIX|DT_END_ELLIPSIS|align;
        if (!(align&DT_WORDBREAK)) style|=DT_SINGLELINE|DT_VCENTER;
        DrawTextW(dc,text.data(),int(text.size()),&r,style);SelectObject(dc,prev);
    }
    void plot(Box b,const std::vector<double>& v,Color color) {
        if (v.size()<2 || b.w<8) return;
        double max=*std::max_element(v.begin(),v.end());if (!max) return;
        Gdiplus::Graphics g(dc);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        std::vector<Gdiplus::PointF> points;
        for (size_t i=0;i<v.size();++i) points.emplace_back(
            (b.x+b.w*float(i)/(v.size()-1))*factor,float(b.bottom()-v[i]/max*b.h)*factor);
        Gdiplus::Pen pen(col(color),1.5f*factor);pen.SetLineJoin(Gdiplus::LineJoinRound);
        g.DrawLines(&pen,points.data(),int(points.size()));
    }
    void icon(Icon what,int x,int y,int n,Color color=muted) {
        using namespace Gdiplus;
        Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.TranslateTransform(x*factor,y*factor);g.ScaleTransform(n*factor/24,n*factor/24);
        Pen p(col(color),1.85f);p.SetLineJoin(LineJoinRound);p.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
        auto stroke=[&](std::initializer_list<Point> pts) {g.DrawLines(&p,pts.begin(),int(pts.size()));};
        auto circle=[&](int a,int b,int d){g.DrawEllipse(&p,a,b,d,d);};
        SolidBrush brush(col(color));
        switch(what) {
        case Icon::globe:circle(2,2,20);g.DrawEllipse(&p,8,2,8,20);stroke({{3,12},{21,12}});break;
        case Icon::type:g.DrawRectangle(&p,2,5,20,14);
            for(int a:{6,10,14,18})for(int b:{9,12})g.FillEllipse(&brush,a-1,b-1,2,2);
            stroke({{8,15},{16,15}});break;
        case Icon::flask:stroke({{8,3},{16,3}});stroke({{10,3},{10,9},{4,20},{5,21},{19,21},{20,20},{14,9},{14,3}});
            stroke({{7,15},{17,15}});break;
        case Icon::speed:g.DrawArc(&p,2,4,20,20,152,236);stroke({{12,14},{17,9}});g.FillEllipse(&brush,10,12,4,4);break;
        case Icon::chat:stroke({{4,4},{20,4},{21,5},{21,16},{20,17},{10,17},{5,21},{5,17},{3,17},{3,5},{4,4}});
            stroke({{7,9},{17,9}});stroke({{7,12},{13,12}});break;
        case Icon::document:stroke({{14,2},{5,2},{5,22},{19,22},{19,7},{14,2},{14,7},{19,7}});
            stroke({{9,12},{15,12}});stroke({{9,16},{14,16}});break;
        case Icon::code:stroke({{7,7},{2,12},{7,17}});stroke({{17,7},{22,12},{17,17}});stroke({{14,4},{10,20}});break;
        case Icon::book:stroke({{12,6},{7,4},{2,4},{2,19},{7,19},{12,21},{17,19},{22,19},{22,4},{17,4},{12,6},{12,21}});break;
        case Icon::person:circle(8,3,8);g.DrawArc(&p,4,14,16,14,180,180);break;
        case Icon::shield:stroke({{12,2},{20,5},{20,12},{18,17},{12,22},{6,17},{4,12},{4,5},{12,2}});
            stroke({{9,12},{11,14},{15,10}});break;
        case Icon::layers:stroke({{2,8},{12,3},{22,8},{12,13},{2,8}});stroke({{2,12},{12,17},{22,12}});
            stroke({{2,16},{12,21},{22,16}});break;
        case Icon::play:{Point triangle[]={{6,3},{20,12},{6,21}};g.FillPolygon(&brush,triangle,3);break;}
        case Icon::pause:g.FillRectangle(&brush,5,4,5,16);g.FillRectangle(&brush,14,4,5,16);break;
        case Icon::mic:g.DrawArc(&p,8,2,8,8,180,180);g.DrawArc(&p,8,7,8,8,0,180);
            stroke({{8,6},{8,11}});stroke({{16,6},{16,11}});g.DrawArc(&p,4,3,16,16,0,180);
            stroke({{12,19},{12,22}});stroke({{9,22},{15,22}});break;
        case Icon::next:stroke({{5,4},{16,12},{5,20},{5,4}});stroke({{19,4},{19,20}});break;
        case Icon::refresh:g.DrawArc(&p,3,3,18,18,-142,278);stroke({{4,3},{4,8},{9,8}});break;
        case Icon::check:stroke({{4,12},{10,18},{20,6}});break;
        case Icon::left:stroke({{15,5},{8,12},{15,19}});break;
        case Icon::down:stroke({{6,9},{12,15},{18,9}});break;
        case Icon::chevron:stroke({{9,5},{16,12},{9,19}});break;
        case Icon::arrow:stroke({{4,12},{20,12}});stroke({{13,5},{20,12},{13,19}});break;
        case Icon::close:stroke({{5,5},{19,19}});stroke({{5,19},{19,5}});break;
        case Icon::plus:stroke({{4,12},{20,12}});stroke({{12,4},{12,20}});break;
        case Icon::trash:stroke({{3,6},{21,6}});stroke({{9,3},{15,3}});stroke({{6,6},{7,21},{17,21},{18,6}});
            stroke({{10,10},{10,17}});stroke({{14,10},{14,17}});break;
        case Icon::search:circle(3,3,13);stroke({{14,14},{21,21}});break;
        case Icon::save:stroke({{12,3},{12,15}});stroke({{7,10},{12,15},{17,10}});
            stroke({{4,15},{4,20},{20,20},{20,15}});break;
        case Icon::clock:circle(2,2,20);stroke({{12,6},{12,12},{16,14}});break;
        case Icon::sliders:stroke({{3,7},{6,7}});circle(6,4,6);stroke({{12,7},{21,7}});
             stroke({{3,17},{12,17}});circle(12,14,6);stroke({{18,17},{21,17}});break;
        case Icon::help:circle(2,2,20);g.DrawArc(&p,9,6,6,6,195,260);
            stroke({{12,12},{12,13}});g.FillEllipse(&brush,11,16,2,2);break;
        }
    }
};
} // namespace mori::play
