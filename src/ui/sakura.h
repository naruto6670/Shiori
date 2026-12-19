#pragma once
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>

namespace galpad::sakura {
using namespace Gdiplus;
inline void Petal(Graphics& g, float x, float y, float angle, float scale) {
    auto state=g.Save();
    g.TranslateTransform(x,y);
    g.RotateTransform(angle);
    g.ScaleTransform(scale,scale);
    GraphicsPath shape;
    shape.AddBezier(0,0,-4,-2,-13,-13,-4,-20);
    shape.AddLine(-4,-20,0,-17);
    shape.AddLine(0,-17,3,-21);
    shape.AddBezier(3,-21,12,-16,7,-4,0,0);
    LinearGradientBrush tint(Point(0,-22),Point(0,1),Color(255,255,233,227),Color(255,224,134,149));
    g.FillPath(&tint,&shape);
    Pen outline(Color(165,187,93,108),.8f);
    g.DrawPath(&outline,&shape);
    g.Restore(state);
}

inline void Blossom(Graphics& g, float x, float y, float scale) {
    auto state=g.Save();
    g.TranslateTransform(x,y);
    g.ScaleTransform(scale,scale);
    for(int i=0;i<5;i++) Petal(g,0,0,12.f+72*i,1.f);
    SolidBrush pollen(Color(255,158,88,56));
    for(int i=0;i<5;i++) {
        g.FillEllipse(&pollen,-1.f,-6.f,2.f,2.f);
        g.RotateTransform(72.f);
    }
    g.Restore(state);
}

} // namespace galpad::sakura
