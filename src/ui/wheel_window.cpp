#include "ui/sakura.h"
#include "ui/wheel_window.h"
#include <objidl.h>
#include <gdiplus.h>
#include <cmath>
#include <algorithm>

namespace galpad {
namespace {
using namespace Gdiplus;
constexpr float pi = 3.14159265f;
constexpr const wchar_t* labels[] = {
    L"快速存档", L"快速读档", L"音量加", L"静音", L"自动播放", L"框选截图", L"音量减", L"语音重播"
};
void Icon(Graphics& g, int i, Color ink) {
    Pen p(ink, 1.62f);
    p.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
    p.SetLineJoin(LineJoinRound);
    auto line = [&](int x, int y, int a, int b){ g.DrawLine(&p,x,y,a,b); };
    if (i == 0 || i == 1) {
        int d = i == 0 ? 1 : -1;
        line(-14,6,-14,13); line(-14,13,14,13); line(14,13,14,6);
        line(0,-15,0,6);
        int y = i == 0 ? 6 : -15;
        line(-7,y-7*d,0,y); line(7,y-7*d,0,y);
    } else if (i == 2 || i == 3 || i == 6) {
        Point pts[] = {{-15,-5},{-9,-5},{-2,-12},{-2,12},{-9,5},{-15,5}};
        g.DrawPolygon(&p,pts,6);
        if (i == 3) { line(6,-5,16,5); line(6,5,16,-5); }
        else { line(5,0,17,0); if(i==2) line(11,-6,11,6); }
    } else if (i == 4) {
        Point pts[] = {{-6,-7},{6,0},{-6,7}};
        g.DrawPolygon(&p,pts,3);
        g.DrawArc(&p,-15,-15,30,30,-50.f,290.f);
        line(-8,-13,-9,-20); line(-8,-13,-15,-10);
    } else if (i == 5) {
        for(int x : {-1,1}) for(int y : {-1,1}) {
            line(15*x,12*y,15*x,5*y); line(15*x,12*y,8*x,12*y);
        }
        g.DrawEllipse(&p,-6,-6,12,12);
    } else {
        int heights[] = {4,9,15,7,12,6,3};
        for(int k=0;k<7;k++) line(5*k-15,-heights[k],5*k-15,heights[k]);
    }
}
// The artwork lives entirely on the alpha layer. Only the text needs a local shade.
const Color ivory(255,255,248,236), ink(255,63,43,41), rose(255,156,65,78);

void Begin(Graphics& g, int size) {
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    g.Clear(Color(0,0,0,0));
    g.TranslateTransform(size*.5f,size*.5f);
    g.ScaleTransform(size/600.f,size/600.f);
}

void Text(Graphics& g, const std::wstring& s, float x, float y, float width, float px,
          Color col, bool serif=false, bool shadow=false) {
    FontFamily song(L"STSong"), sim(L"SimSun"), ui(L"Microsoft YaHei UI");
    auto* face = !serif ? &ui : song.IsAvailable() ? &song : sim.IsAvailable() ? &sim : &ui;
    Font font(face,px,FontStyleRegular,UnitPixel);
    StringFormat fmt;
    fmt.SetAlignment(StringAlignmentCenter);
    fmt.SetLineAlignment(StringAlignmentCenter);
    fmt.SetFormatFlags(StringFormatFlagsNoWrap);
    fmt.SetTrimming(StringTrimmingEllipsisCharacter);
    RectF bounds(x-width/2,y-px,width,px*2);
    if (shadow) {
        SolidBrush shade(Color(112,32,14,23));
        for (float dx : {-1.f,0.f,1.f}) {
            RectF offset = bounds;
            offset.X += dx;
            offset.Y += dx == 0 ? 1.8f : .8f;
            g.DrawString(s.c_str(),-1,&font,offset,&fmt,&shade);
        }
    }
    SolidBrush brush(col);
    g.DrawString(s.c_str(),-1,&font,bounds,&fmt,&brush);
}

using sakura::Petal;
using sakura::Blossom;

void Disc(Graphics& g,float r,bool active) {
    for (int k=1;k<=5;++k) {
        float d=r+2*k;
        SolidBrush shadow(Color(BYTE(26-4*k),40,17,19));
        g.FillEllipse(&shadow,-d,4-d,2*d,2*d);
    }
    LinearGradientBrush porcelain(PointF(-r,-r),PointF(r,r),
        active ? Color(255,205,119,128) : Color(245,255,250,239),
        active ? Color(255,157,64,81) : Color(223,236,215,200));
    g.FillEllipse(&porcelain,-r,-r,2*r,2*r);
    Pen rim(Color(237,255,248,234),active ? 1.6f : 1.1f);
    g.DrawEllipse(&rim,-r,-r,2*r,2*r);
}

void PaintCard(Graphics& g, int size, const PresetCard& c, float intro, float turn=1.f) {
    Begin(g,size);
    g.TranslateTransform(0,12*(1-intro));
    GraphicsPath paper;
    paper.AddArc(-264,-176,44,44,180,90);
    paper.AddArc(220,-176,44,44,270,90);
    paper.AddArc(220,132,44,44,0,90);
    paper.AddArc(-264,132,44,44,90,90);
    paper.CloseFigure();
    for (int i=1;i<=6;i++) {
        auto state=g.Save();
        g.TranslateTransform(0,6);
        g.ScaleTransform(1+i*.009f,1+i*.014f);
        SolidBrush shadow(Color(BYTE(24-i*3),40,16,21));
        g.FillPath(&shadow,&paper);
        g.Restore(state);
    }
    LinearGradientBrush fill(Point(0,-180),Point(0,180),Color(249,255,250,241),Color(246,248,233,222));
    g.FillPath(&fill,&paper);
    Pen edge(ivory,1.5f);
    g.DrawPath(&edge,&paper);
    Blossom(g,0,-176,1.04f);
    Petal(g,21,-170,62,.55f);
    Text(g,c.scope,0,-141,438,15,rose);
    for(int sign : {-1,1}) {
        auto state=g.Save();
        bool active = c.direction==sign && turn<.95f;
        g.TranslateTransform(sign*(257.f+6*(1-turn)), -100.f);
        Disc(g,24.f,active);
        Pen p(active?ivory:rose,2.1f);
        p.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
        g.DrawLine(&p,-3*sign,-7,4*sign,0);
        g.DrawLine(&p,4*sign,0,-3*sign,7);
        g.Restore(state);
    }
    Text(g,c.title,14*c.direction*(1-turn),-99,430,34,ink,true);
    Text(g,c.hint,0,-56,490,15.5f,ink);
    Pen rule(Color(95,161,102,90),1.f);
    g.DrawLine(&rule,-236,-27,236,-27);
    g.DrawLine(&rule,-236,116,236,116);
    constexpr const wchar_t* buttons[]={L"A",L"Y",L"B",L"Start",L"X",L"R3"};
    constexpr const wchar_t* actions[]={L"推进",L"隐藏",L"返回",L"菜单",L"快进",L"自动"};
    for(int i=0;i<6;i++) {
        float x=(i%3-1)*159.f, y= i<3 ? 8.f : 75.f;
        Text(g,buttons[i],x-24,y-9,53,15,rose);
        Text(g,actions[i],x+17,y-9,54,14,Color(255,118,90,83));
        Text(g,c.keys[i],x,y+16,150,19,ink);
    }
    Text(g,c.footer,0,145,490,16,rose);
}

void Paint(Graphics& g, int size, const WheelFrame& f, bool learned, float intro, float pop) {
    Begin(g,size);
    GraphicsPath ellipse;
    ellipse.AddEllipse(-191,-131,382,262);
    PathGradientBrush shade(&ellipse);
    Color clear(0,31,18,26);
    int n=1;
    shade.SetCenterColor(Color(136,38,23,32));
    shade.SetSurroundColors(&clear,&n);
    shade.SetFocusScales(.40f,.38f);
    g.FillPath(&shade,&ellipse);
    for(int i=0;i<8;i++) {
        bool hot=i==int(f.slot);
        float angle=(i-2)*pi/4;
        float dist=200*(.52f+.48f*intro)+(hot?5*pop:0);
        float radius=(42+(hot?9*pop:0))*(.82f+.18f*intro);
        auto state=g.Save();
        g.TranslateTransform(dist*std::cos(angle),dist*std::sin(angle));
        Disc(g,radius,hot);
        auto icon=g.Save();
        float zoom=radius/33.f;
        g.ScaleTransform(zoom,zoom);
        Icon(g,i,hot ? ivory : ink);
        g.Restore(icon);
        if(hot && i<2) {
            float r=radius+5;
            Pen track(Color(155,75,38,39),4.f),timer(ivory,3.f);
            g.DrawEllipse(&track,-r,-r,2*r,2*r);
            timer.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
            g.DrawArc(&timer,-r,-r,2*r,2*r,-90.f,360*f.progress);
        }
        if(hot) {
            Petal(g,radius*.52f,radius*.73f,74+16*pop,.98f*pop+.01f);
            Petal(g,radius*.97f,12+10*pop,38+18*pop,.63f*pop+.01f);
        }
        g.Restore(state);
    }
    bool idle=f.slot==Slot::None;
    Blossom(g,-3,-62,.74f);
    Petal(g,15,-60,64,.56f);
    Text(g,idle ? L"快捷操作" : labels[int(f.slot)],0,-12,252,38,ivory,true,true);
    bool canBind=CanLearn(f.slot);
    auto hint=idle?L"摇杆选择   ·   回中取消":
        canBind && !f.bound && !learned ? L"请设置快捷键" :
        f.progress<1 ? L"保持方向以确认" : L"松开 LB 执行";
    Text(g,hint,0,32,244,18,ivory,false,true);
    if(idle || canBind) {
        auto sub=idle?L"十字键 ← → 换预设":learned?L"已记忆位置   ·   Y 清除":L"X 记忆位置";
        Text(g,sub,0,65,225,14,Color(255,255,223,219),false,true);
    }
}
}
void WheelWindow::FreeSurface() {
    if (surface_ && original_) SelectObject(surface_,original_);
    if (dib_) DeleteObject(dib_);
    if (surface_) DeleteDC(surface_);
    original_=nullptr;
    surface_=nullptr;
    dib_=nullptr;
    pixels_=nullptr;
    surface_size_=0;
}

bool WheelWindow::ResizeSurface(int size) {
    if (surface_size_ == size) return true;
    FreeSurface();
    BITMAPINFO info{};
    info.bmiHeader={sizeof(BITMAPINFOHEADER),size,-size,1,32,BI_RGB};
    surface_=CreateCompatibleDC(nullptr);
    if (!surface_) return false;
    dib_=CreateDIBSection(surface_,&info,DIB_RGB_COLORS,&pixels_,nullptr,0);
    if (dib_) original_=SelectObject(surface_,dib_);
    if (!original_) {
        FreeSurface();
        return false;
    }
    surface_size_=size;
    return true;
}

WheelWindow::~WheelWindow() {
    FreeSurface();
    if(window_) DestroyWindow(window_);
    if(token_) GdiplusShutdown(token_);
}
void WheelWindow::Hide() {
    if(opened_) ShowWindow(window_,SW_HIDE);
    opened_=0;
    previous_=Slot::None;
    card_index_=-1;
    frame_=-1;
}
void WheelWindow::Draw(HWND target, const WheelFrame& f, bool learned, uint64_t now, const PresetCard* card) {
    if (!window_) {
        GdiplusStartupInput options;
        if(!token_ && GdiplusStartup(&token_, &options, nullptr)!=Ok) return;
        window_=CreateWindowExW(WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_TOPMOST,
            L"STATIC",L"Shiori Wheel",WS_POPUP,0,0,0,0,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
        if(!window_) return;
    }
    if(!opened_) opened_=now;
    if(previous_!=f.slot) { previous_=f.slot; changed_=now; frame_=-1; }
    int idx = card ? card->index : -1;
    if (idx != card_index_) {
        changed_=now;
        card_index_=idx;
        frame_=-1;
    }
    auto ease = [](uint64_t ms) { float x=1-std::min(1.f,ms/140.f); return 1-x*x*x; };
    float intro=ease(now-opened_), pop=ease(now-changed_);
    int frame=int(f.progress*60)*10000+int(intro*50)*100+int(pop*50);
    if(card) frame = -2-card->index*100-int(pop*50);
    if(frame==frame_ || (frame_!=-1 && now-last_<15)) return;
    last_=now;
    MONITORINFO mi{sizeof(mi)};
    GetMonitorInfoW(MonitorFromWindow(target,MONITOR_DEFAULTTONEAREST),&mi);
    RECT area=mi.rcMonitor, client{};
    if(GetClientRect(target,&client) && client.right>380 && client.bottom>380) {
        MapWindowPoints(target,nullptr,reinterpret_cast<POINT*>(&client),2);
        IntersectRect(&area,&mi.rcMonitor,&client);
    }
    int size=std::clamp(int(.83f*std::min(area.right-area.left,area.bottom-area.top)),420,
                        MulDiv(630,GetDpiForWindow(target),96));
    POINT dst{(area.left+area.right-size)/2,(area.top+area.bottom-size)/2},src{};
    SIZE dims{size,size};
    if (!ResizeSurface(size)) return;
    {
        Bitmap bmp(size,size,size*4,PixelFormat32bppPARGB,static_cast<BYTE*>(pixels_));
        Graphics g(&bmp);
        if(card) PaintCard(g,size,*card,intro,pop);
        else Paint(g,size,f,learned,intro,pop);
    }
    BLENDFUNCTION blend{AC_SRC_OVER,0,BYTE(255*intro),AC_SRC_ALPHA};
    if (UpdateLayeredWindow(window_,nullptr,&dst,&dims,surface_,&src,0,&blend,ULW_ALPHA)) {
        frame_=frame;
        if (!IsWindowVisible(window_)) ShowWindow(window_,SW_SHOWNOACTIVATE);
    }
}
} // namespace galpad
