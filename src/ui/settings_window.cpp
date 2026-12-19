#include "brand/brand.h"
#include "ui/settings_window.h"
#include "config/presets.h"
#include "ui/sakura.h"

#include <commctrl.h>
#include <shobjidl.h>
#include <algorithm>
#include <cstdio>
#include <sstream>

namespace galpad {
namespace {
constexpr wchar_t kSettingsClass[] = L"GalPadMainGuiClass";

enum CtrlId : WORD {
    IDC_BTN_MODE_AUTO = 2001,
    IDC_BTN_MODE_ON = 2002,
    IDC_BTN_MODE_OFF = 2003,

    IDC_EDIT_SHOT_DIR = 2010,
    IDC_BTN_BROWSE_SHOT = 2011,
    IDC_BTN_OPEN_SHOT_DIR = 2012,
    IDC_COMBO_SHOT = 2013,
    IDC_BTN_TEST_SHOT = 2014,

    IDC_EDIT_DIRS = 2020,
    IDC_EDIT_EXES = 2021,
    IDC_BTN_ADD_LAST_EXE = 2022,
    IDC_BTN_ADD_LAST_DIR = 2023,

    IDC_COMBO_PRESET = 2030,
    IDC_EDIT_SENS = 2031,
    IDC_EDIT_DZ = 2032,
    IDC_EDIT_SLOW = 2033,
    IDC_EDIT_TURBO = 2034,
    IDC_EDIT_LONGPRESS = 2035,
    IDC_CHK_RUMBLE = 2036,
    IDC_CLEAN = 2042, IDC_DELAY = 2043,
    IDC_REPLAY = 2044, IDC_AUTO_KEY = 2045,
    IDC_CHK_OSD = 2037,
    IDC_CHK_ADVANCE = 2040,
    IDC_TEST_RUMBLE = 2041,
    IDC_EDIT_SAVE = 2038,
    IDC_EDIT_LOAD = 2039,

    IDC_BTN_OPEN_JSON = 2090,
    IDC_BTN_HIDE_TRAY = 2091,
    IDC_BTN_SAVE = 2092,
    IDC_BTN_EXIT = 2093
};

std::wstring GetWndText(HWND h) {
    if (!h) return {};
    int len = GetWindowTextLengthW(h);
    if (len <= 0) return {};
    std::wstring buf(static_cast<size_t>(len + 1), L'\0');
    GetWindowTextW(h, buf.data(), len + 1);
    buf.resize(static_cast<size_t>(len));
    return buf;
}

std::vector<std::string> SplitLinesUtf8(const std::wstring& text) {
    std::vector<std::string> out;
    std::wistringstream iss(text);
    std::wstring line;
    while (std::getline(iss, line)) {
        while (!line.empty() && (line.back() == L'\r' || line.back() == L' ' || line.back() == L'\t')) line.pop_back();
        size_t start = 0;
        while (start < line.size() && (line[start] == L' ' || line[start] == L'\t')) ++start;
        if (start < line.size()) out.push_back(WideToUtf8(line.substr(start)));
    }
    return out;
}

std::wstring JoinLinesWide(const std::vector<std::string>& items) {
    std::wstring out;
    for (size_t i = 0; i < items.size(); ++i) {
        out += Utf8ToWide(items[i]);
        if (i + 1 < items.size()) out += L"\r\n";
    }
    return out;
}

std::wstring FormatNum(double v, int decimals = 2) {
    wchar_t buf[64]{};
    if (decimals == 0) std::swprintf(buf, 64, L"%d", static_cast<int>(v));
    else std::swprintf(buf, 64, L"%.*f", decimals, v);
    return buf;
}

std::string ParentDirUtf8(const std::string& path) {
    size_t pos = path.find_last_of("\\/");
    if (pos == std::string::npos) return {};
    return path.substr(0, pos);
}

ScreenshotMode ComboIndexToShotMode(int idx) {
    switch (idx) {
    case 0: return ScreenshotMode::ActiveMonitor;
    case 1: return ScreenshotMode::ActiveWindow;
    case 2: return ScreenshotMode::SnippingTool;
    case 3: return ScreenshotMode::SilentFullscreen;
    default: return ScreenshotMode::ActiveMonitor;
    }
}

int ShotModeToComboIndex(ScreenshotMode mode) {
    switch (mode) {
    case ScreenshotMode::ActiveMonitor: return 0;
    case ScreenshotMode::ActiveWindow: return 1;
    case ScreenshotMode::SnippingTool: return 2;
    case ScreenshotMode::SilentFullscreen: return 3;
    }
    return 0;
}
constexpr int IDC_NAV=2100;
constexpr const wchar_t* pages[]={L"手柄概览",L"按键预设",L"操作手感",L"截图设置",L"游戏白名单"};
constexpr COLORREF bg=RGB(255,251,245), side=RGB(249,238,231), ink=RGB(62,45,43),
                   muted=RGB(119,93,88), rose=RGB(158,64,78), hair=RGB(231,211,201);
using namespace Gdiplus;
Color C(COLORREF rgb) { return Color(GetRValue(rgb),GetGValue(rgb),GetBValue(rgb)); }

struct Canvas {
    Graphics g;
    FontFamily ui{L"Microsoft YaHei UI"}, song{L"STSong"}, sim{L"SimSun"};
    Canvas(HDC dc,float scale):g(dc) {
        g.ScaleTransform(scale,scale);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
    }
    void text(const std::wstring& s,float x,float y,float w,float size=15,COLORREF color=ink,
              bool center=false,bool serif=false,bool bold=false) {
        auto* face=serif && song.IsAvailable()?&song:serif && sim.IsAvailable()?&sim:&ui;
        Font font(face,size,bold?FontStyleBold:FontStyleRegular,UnitPixel);
        StringFormat fmt;
        fmt.SetFormatFlags(StringFormatFlagsNoWrap);
        fmt.SetTrimming(StringTrimmingEllipsisCharacter);
        fmt.SetLineAlignment(StringAlignmentCenter);
        fmt.SetAlignment(center?StringAlignmentCenter:StringAlignmentNear);
        SolidBrush b(C(color));
        g.DrawString(s.c_str(),-1,&font,RectF(x,y-size,w,2*size),&fmt,&b);
    }
    void box(float x,float y,float w,float h,float r,COLORREF fill,COLORREF stroke=CLR_INVALID) {
        GraphicsPath path;
        float d=r*2;
        path.AddArc(x,y,d,d,180,90);
        path.AddArc(x+w-d,y,d,d,270,90);
        path.AddArc(x+w-d,y+h-d,d,d,0,90);
        path.AddArc(x,y+h-d,d,d,90,90);
        path.CloseFigure();
        SolidBrush brush(C(fill));
        g.FillPath(&brush,&path);
        if(stroke!=CLR_INVALID) { Pen pen(C(stroke)); g.DrawPath(&pen,&path); }
    }
    void dot(float x,float y,float r,COLORREF fill) {
        SolidBrush b(C(fill));
        g.FillEllipse(&b,x-r,y-r,2*r,2*r);
    }
    void line(int x,int y,int a,int b,COLORREF color=hair) {
        Pen p(C(color));
        g.DrawLine(&p,x,y,a,b);
    }
    void navIcon(int i,COLORREF color) {
        Pen pen(C(color),1.55f);
        pen.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
        pen.SetLineJoin(LineJoinRound);
        auto l=[&](int x,int y,int a,int b){g.DrawLine(&pen,x,y,a,b);};
        switch(i) {
        case 0: {
            GraphicsPath pad;
            pad.AddBezier(-10,5,-10,-1,-8,-8,-4,-6);
            pad.AddLine(-4,-6,4,-6);
            pad.AddBezier(4,-6,8,-8,10,-1,10,5);
            pad.AddBezier(10,5,10,10,5,5,4,4);
            pad.AddLine(4,4,-4,4);
            pad.AddBezier(-4,4,-5,5,-10,10,-10,5);
            g.DrawPath(&pen,&pad);
            l(-6,-1,-2,-1); l(-4,-3,-4,1);
            dot(3,0,1,color); dot(6,-2,1,color);
            break;
        }
        case 1:
            for(int x:{-8,2}) for(int y:{-8,2}) g.DrawRectangle(&pen,x,y,6,6);
            break;
        case 2:
            for(int y:{-6,0,6}) {
                int a=y==0?4:-3;
                l(-9,y,a-2,y);l(a+2,y,9,y);g.DrawEllipse(&pen,a-2,y-2,4,4);
            }
            break;
        case 3:
            for(int x:{-1,1}) for(int y:{-1,1}) {l(9*x,7*y,4*x,7*y);l(9*x,7*y,9*x,2*y);}
            g.DrawEllipse(&pen,-3,-3,6,6);
            break;
        case 4:
            l(-9,-7,-3,-7);l(-3,-7,0,-4);l(0,-4,9,-4);
            l(-9,-7,-9,7);l(-9,7,9,7);l(9,-4,9,7);l(-9,-1,9,-1);
            break;
        case 5:
            l(-6,-8,1,-8);l(1,-8,6,-3);l(6,-3,6,8);l(6,8,-6,8);l(-6,8,-6,-8);
            l(-3,0,3,0);l(-3,4,2,4);
            break;
        default:
            g.DrawArc(&pen,-8,-8,16,16,-55.f,290.f);
            l(0,-9,0,0);
        }
    }
    void branch() {
        Pen twig(Color(125,153,100,91),1.5f);
        g.DrawBezier(&twig,-14,481,19,437,86,456,133,389);
        g.DrawBezier(&twig,41,449,62,440,57,417,82,400);
        g.DrawBezier(&twig,91,430,109,431,123,432,145,417);
        for(auto pt : {Point(24,458),Point(66,418),Point(113,411),Point(137,422)})
            sakura::Blossom(g,float(pt.X),float(pt.Y),.61f);
        sakura::Blossom(g,51,442,.97f);
        sakura::Blossom(g,88,431,.91f);
        sakura::Petal(g,119,460,64,.72f);
        sakura::Petal(g,147,447,32,.42f);
        sakura::Petal(g,77,481,-75,.55f);
        sakura::Petal(g,131,390,33,.48f);
    }
    void controller() {
        auto state=g.Save();
        g.TranslateTransform(542,319);
        const auto outline=RGB(152,102,94), shell=RGB(255,247,238), pink=RGB(230,171,166);
        for(int sign:{-1,1}) {
            box(sign*83.f-28,-79,56,25,11,pink,outline);
            box(sign*83.f-35,-71,70,25,12,shell,outline);
        }
        GraphicsPath body;
        body.AddBezier(-54,-61,-82,-75,-108,-67,-118,-44);
        body.AddBezier(-118,-44,-133,-10,-149,67,-125,82);
        body.AddBezier(-125,82,-100,97,-85,49,-61,39);
        body.AddBezier(-61,39,-43,47,-31,45,-22,38);
        body.AddLine(-22,38,22,38);
        body.AddBezier(22,38,31,45,43,47,61,39);
        body.AddBezier(61,39,85,49,100,97,125,82);
        body.AddBezier(125,82,149,67,133,-10,118,-44);
        body.AddBezier(118,-44,108,-67,82,-75,54,-61);
        body.CloseFigure();
        LinearGradientBrush glaze(Point(0,-80),Point(0,90),Color(255,253,247),Color(243,218,205));
        Pen rim(C(outline),1.55f);
        g.FillPath(&glaze,&body);g.DrawPath(&rim,&body);
        for(auto pt:{Point(-84,-20),Point(46,15)}) {
            float x=float(pt.X),y=float(pt.Y);
            dot(x,y,21,outline);dot(x,y,19.5f,shell);dot(x,y,16,pink);dot(x,y,13,RGB(246,209,199));
        }
        dot(-46,15,23,RGB(238,212,201));
        box(-63,9,34,12,3,outline); box(-52,-2,12,34,3,outline);
        box(-62,10,32,10,2,shell);box(-51,-1,10,32,2,shell);
        for(int i=0;i<4;i++){
            constexpr float x[]={85,105,85,65},y[]={0,-20,-40,-20};
            dot(x[i],y[i],10,rose);
            text(std::wstring(1,L"ABYX"[i]),x[i]-10,y[i]-1,20,12,bg,true);
        }
        for(int s:{-1,1}) box(s*28.f-7,-24,14,8,4,shell,outline);
        sakura::Blossom(g,0,-32,.63f);
        g.Restore(state);
        auto note=[&](int x,int y,const wchar_t* key,const wchar_t* action) {
            text(key,float(x),float(y),146,14,rose,false,false,true);
            text(action,float(x),float(y+23),155,14,ink);
        };
        note(232,210,L"LB  /  LT",L"重播、轮盘  /  减速");
        note(232,286,L"左摇杆  /  L3",L"移动鼠标  /  单击");
        note(232,362,L"十字键",L"方向选择");
        note(713,210,L"RB  /  RT",L"截图  /  左键连点");
        for(int i=0;i<4;i++) {
            float x=713+(i%2)*72.f,y=286+(i/2)*23.f;
            const wchar_t* actions[]={L"推进",L"返回",L"快进",L"隐藏"};
            text(std::wstring(1,L"ABXY"[i]),x,y,21,14,rose,false,false,true);
            text(actions[i],x+20,y,49,14);
        }
        note(713,362,L"右摇杆  /  R3",L"滚动历史  /  自动");
        for(int s:{-1,1}) {
            auto lead=[&](int x,int y,int target,int end) {
                line(542+s*157,y,542+s*x,y,outline);
                line(542+s*x,y,542+s*target,end,outline);
                dot(float(542+s*target),float(end),2.8f,rose);
            };
            lead(119,223,94,241);
            lead(138,298,117,298);
            lead(146,371,73,340);
        }
    }
};
} // namespace

SettingsWindow::~SettingsWindow() {
    Close();
}

void SettingsWindow::Show(HINSTANCE hinst,
                          const AppConfig& config,
                          const GuiLiveStatus& live,
                          const std::string& last_exe_path_utf8,
                          GuiCallbacks callbacks) {
    if (!hwnd_ || !changed_) editing_config_ = config;
    live_ = live;
    last_exe_path_ = last_exe_path_utf8;
    cb_ = std::move(callbacks);

    if (hwnd_) {
        if (!changed_) saved_=false;
        if (!changed_) PopulateFromConfig(editing_config_);
        RefreshStatusLabels();
        ShowWindow(hwnd_, SW_SHOW);
        SetForegroundWindow(hwnd_);
        return;
    }

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = &SettingsWindow::WndProc;
    wc.hInstance = hinst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = brand::Icon(GetSystemMetrics(SM_CXICON));
    wc.hIconSm = brand::Icon(GetSystemMetrics(SM_CXSMICON));
    wc.hbrBackground = nullptr;
    wc.lpszClassName = kSettingsClass;
    RegisterClassExW(&wc);

    GdiplusStartupInput options;
    if (!gdip_ && GdiplusStartup(&gdip_,&options,nullptr)!=Ok) return;

    hwnd_ = CreateWindowExW(
        0, kSettingsClass, brand::title,
        WS_CLIPCHILDREN | WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT, 888, 604,
        nullptr, nullptr, hinst, this
    );
    if (!hwnd_) return;

    BuildControls();
    MONITORINFO monitor{sizeof(monitor)};
    GetMonitorInfoW(MonitorFromWindow(hwnd_,MONITOR_DEFAULTTONEAREST),&monitor);
    Layout(GetDpiForWindow(hwnd_),monitor.rcWork);
    RECT window{};
    GetWindowRect(hwnd_,&window);
    const RECT& area=monitor.rcWork;
    SetWindowPos(hwnd_,nullptr,(area.left+area.right-window.right+window.left)/2,
                 (area.top+area.bottom-window.bottom+window.top)/2,0,0,SWP_NOSIZE|SWP_NOZORDER);
    SetPage(page_);
    PopulateFromConfig(editing_config_);
    RefreshStatusLabels();
    ShowWindow(hwnd_, SW_SHOW);
    SetForegroundWindow(hwnd_);
}

void SettingsWindow::UpdateLiveStatus(const GuiLiveStatus& live, const std::string& last_exe_path_utf8) {
    live_ = live;
    last_exe_path_ = last_exe_path_utf8;
    if (hwnd_) RefreshStatusLabels();
}

void SettingsWindow::Hide() {
    if (hwnd_) ShowWindow(hwnd_, SW_HIDE);
}

void SettingsWindow::Close() {
    if (hwnd_) {
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
    }
    if (font_) {
        DeleteObject(font_);
        font_ = nullptr;
    }
    controls_.clear();
    if (gdip_) { GdiplusShutdown(gdip_); gdip_=0; }
}

void SettingsWindow::BuildControls() {
    Page page=Page::All;
    auto add = [&](const wchar_t* cls, const wchar_t* title, WORD id,
                   int x,int y,int w,int h,DWORD style,bool edit=false) {
        HWND c=CreateWindowExW(0,cls,title,WS_CHILD|WS_TABSTOP|style,0,0,1,1,hwnd_,
            reinterpret_cast<HMENU>(static_cast<UINT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
        controls_.push_back({c,page,x,y,w,h,edit});
        SetWindowSubclass(c,ChildProc,1,reinterpret_cast<DWORD_PTR>(this));
        return c;
    };
    auto button=[&](WORD id,const wchar_t* title,int x,int y,int w,int h=36) {
        return add(L"BUTTON",title,id,x,y,w,h,BS_OWNERDRAW);
    };
    auto edit=[&](WORD id,int x,int y,int w,int h=36) {
        DWORD style=h>40 ? ES_MULTILINE|ES_AUTOVSCROLL|ES_WANTRETURN|WS_VSCROLL : ES_AUTOHSCROLL;
        return add(L"EDIT",L"",id,x,y,w,h,style,true);
    };
    auto combo=[&](WORD id,int x,int y,int w) {
        return add(L"COMBOBOX",L"",id,x,y,w,36,CBS_DROPDOWNLIST|WS_VSCROLL);
    };
    for(int i=0;i<5;i++) button(WORD(IDC_NAV+i),pages[i],16,113+53*i,162,44);
    button(IDC_BTN_OPEN_JSON,L"配置文件",16,492,162);
    button(IDC_BTN_EXIT,L"退出程序",16,539,162);
    button(IDC_BTN_HIDE_TRAY,L"收起到托盘",593,545,117,39);
    button(IDC_BTN_SAVE,L"保存并生效",722,545,130,39);

    page=Page::Overview;
    button(IDC_BTN_MODE_ON,L"全程开启",232,104,198,40);
    button(IDC_BTN_MODE_AUTO,L"自动避让",442,104,198,40);
    button(IDC_BTN_MODE_OFF,L"暂停映射",652,104,200,40);

    page=Page::Presets;
    combo_preset_=combo(IDC_COMBO_PRESET,566,94,286);
    edit_replay_=edit(IDC_REPLAY,390,383,131);
    edit_auto_=edit(IDC_AUTO_KEY,721,383,131);
    edit_save_=edit(IDC_EDIT_SAVE,390,434,131);
    edit_load_=edit(IDC_EDIT_LOAD,721,434,131);

    page=Page::Feel;
    edit_sens_=edit(IDC_EDIT_SENS,728,97,124);
    edit_dz_=edit(IDC_EDIT_DZ,728,153,124);
    edit_slow_=edit(IDC_EDIT_SLOW,728,209,124);
    edit_turbo_=edit(IDC_EDIT_TURBO,728,265,124);
    chk_rumble_=button(IDC_CHK_RUMBLE,L"手柄震动",232,355,620,43);
    chk_advance_=button(IDC_CHK_ADVANCE,L"A 键推进时震动",232,411,620,43);
    chk_osd_=button(IDC_CHK_OSD,L"显示屏幕角标提示",232,467,620,43);
    button(IDC_TEST_RUMBLE,L"测试震动",739,315,113,31);

    page=Page::Capture;
    combo_shot_=combo(IDC_COMBO_SHOT,420,98,311);
    for (auto title : {L"游戏所在屏幕", L"当前游戏窗口", L"框选区域  ·  Win + Shift + S", L"全部屏幕  ·  Win + PrtScn"})
        SendMessageW(combo_shot_,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(title));
    button(IDC_BTN_TEST_SHOT,L"测试截图",742,98,110);
    edit_shot_dir_=edit(IDC_EDIT_SHOT_DIR,232,193,424);
    button(IDC_BTN_BROWSE_SHOT,L"浏览…",666,193,88);
    button(IDC_BTN_OPEN_SHOT_DIR,L"打开",764,193,88);
    chk_clean_=button(IDC_CLEAN,L"长按 RB 隐藏对话框并截图",232,302,620,40);
    edit_longpress_=edit(IDC_EDIT_LONGPRESS,728,392,124);
    edit_delay_=edit(IDC_DELAY,728,450,124);

    page=Page::Games;
    button(IDC_BTN_ADD_LAST_DIR,L"添加上个窗口的目录",677,151,175,32);
    edit_dirs_=edit(IDC_EDIT_DIRS,232,195,620,110);
    button(IDC_BTN_ADD_LAST_EXE,L"添加上个窗口的程序",677,331,175,32);
    edit_exes_=edit(IDC_EDIT_EXES,232,375,620,115);
}

void SettingsWindow::Layout(UINT dpi,RECT work) {
    scale_=std::min({dpi/96.f,(work.right-work.left-24)/888.f,(work.bottom-work.top-72)/604.f});
    auto px=[&](int n){return int(n*scale_+.5f);};
    RECT rc{0,0,px(888),px(604)};
    AdjustWindowRectExForDpi(&rc,static_cast<DWORD>(GetWindowLongPtrW(hwnd_,GWL_STYLE)),FALSE,0,dpi);
    SetWindowPos(hwnd_,nullptr,0,0,rc.right-rc.left,rc.bottom-rc.top,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
    HFONT old=font_;
    font_=CreateFontW(-px(15),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
                      CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Microsoft YaHei UI");
    for(const auto& c:controls_) {
        bool dropdown=GetDlgCtrlID(c.handle)==IDC_COMBO_PRESET || GetDlgCtrlID(c.handle)==IDC_COMBO_SHOT;
        int pad=c.edit?9:0;
        SendMessageW(c.handle,WM_SETFONT,reinterpret_cast<WPARAM>(font_),FALSE);
        if(dropdown) {
            SendMessageW(c.handle,CB_SETITEMHEIGHT,0,px(29));
            SendMessageW(c.handle,CB_SETITEMHEIGHT,WPARAM(-1),px(36)-6);
        }
        MoveWindow(c.handle,px(c.x+pad),px(c.y+(c.edit?7:0)),px(c.w-2*pad),
                   px(dropdown?235:c.h-(c.edit?14:0)),FALSE);
        if(dropdown) {
            RECT actual{};
            GetClientRect(c.handle,&actual);
            SetWindowPos(c.handle,nullptr,px(c.x),px(c.y)+(px(c.h)-actual.bottom)/2,
                         0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
        }
    }
    if(old) DeleteObject(old);
    InvalidateRect(hwnd_,nullptr,TRUE);
}

bool SettingsWindow::HandleKey(MSG& msg) {
    if(!IsOpen() || msg.message!=WM_KEYDOWN || !IsChild(hwnd_,msg.hwnd)) return false;
    if(msg.wParam==VK_TAB) {
        SendMessageW(hwnd_,WM_CHANGEUISTATE,MAKEWPARAM(UIS_CLEAR,UISF_HIDEFOCUS),0);
        auto next=GetNextDlgTabItem(hwnd_,msg.hwnd,GetKeyState(VK_SHIFT)<0);
        if(next) SetFocus(next);
        return true;
    }
    if(msg.wParam==VK_RETURN && GetKeyState(VK_CONTROL)<0) {
        OnCommand(IDC_BTN_SAVE,BN_CLICKED);
        return true;
    }
    if(msg.wParam==VK_RETURN && (GetWindowLongPtrW(msg.hwnd,GWL_STYLE)&BS_TYPEMASK)==BS_OWNERDRAW) {
        SendMessageW(msg.hwnd,BM_CLICK,0,0);
        return true;
    }
    return false;
}

void SettingsWindow::SetPage(Page page) {
    page_=page;
    hover_=-1;
    SendMessageW(hwnd_,WM_SETREDRAW,FALSE,0);
    for (const auto& c:controls_)
        ShowWindow(c.handle,c.page==page || c.page==Page::All ? SW_SHOWNA:SW_HIDE);
    SendMessageW(hwnd_,WM_SETREDRAW,TRUE,0);
    RedrawWindow(hwnd_,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_ERASE);
}

void SettingsWindow::RefreshStatusLabels() {
    InvalidateRect(hwnd_,nullptr,FALSE);
    for(int id : {IDC_BTN_MODE_ON,IDC_BTN_MODE_AUTO,IDC_BTN_MODE_OFF})
        InvalidateRect(GetDlgItem(hwnd_,id),nullptr,FALSE);
}
void SettingsWindow::Paint(HDC dc) {
    RECT r{};
    GetClientRect(hwnd_,&r);
    HDC mem=CreateCompatibleDC(dc);
    HBITMAP surface=CreateCompatibleBitmap(dc,r.right,r.bottom);
    auto old=SelectObject(mem,surface);
    {
        Canvas c(mem,scale_);
        c.g.Clear(C(bg));
        SolidBrush paper(C(side));
        c.g.FillRectangle(&paper,0,0,194,604);
        c.line(194,0,194,604);
        c.text(L"栞",70,54,39,32,rose,true,true);
        c.text(L"Shiori",107,54,78,26,ink,false,true);
        c.branch();
        c.line(24,485,168,485);
        c.text(pages[int(page_)],230,45,240,30,ink,false,true);
        c.text(Utf8ToWide(live_.device_utf8+(live_.is_elevated?"  ·  管理员":"")),604,45,250,14,muted,true);
        c.line(232,78,852,78);
        c.line(232,528,852,528);
        c.text(changed_?L"有未保存的修改":saved_?L"已保存":L"长按 Back + Start 可暂停或恢复映射",
               232,564,354,14,changed_||saved_?rose:muted);
        for(const auto& field:controls_) {
            if(!field.edit || field.page!=page_) continue;
            c.box(float(field.x),float(field.y),float(field.w),float(field.h),8,
                  RGB(255,255,255),GetFocus()==field.handle?rose:hair);
        }
        auto row=[&](float y,const wchar_t* title,const wchar_t* hint) {
            c.text(title,232,y-9,455,15);
            c.text(hint,232,y+12,471,13,muted);
        };
        switch(page_) {
        case Page::Overview:
            c.text(Utf8ToWide(live_.state_utf8),232,167,295,15,rose);
            c.text(live_.run_mode==RunMode::Auto?L"仅在白名单游戏中启用":live_.run_mode==RunMode::ForceOn?
                   L"所有前台窗口均可接收映射":L"已停止发送键鼠输入",551,167,301,14,muted,true);
            c.controller();
            c.line(232,432,852,432);
            c.text(L"按住 LB",232,459,144,14,rose,false,false,true);
            c.text(L"用摇杆选择轮盘操作，松开 LB 执行。",410,459,437);
            c.text(L"LB + 十字键 ← →",232,495,174,14,rose,false,false,true);
            c.text(L"切换当前游戏预设，按 B 取消。",410,495,437);
            break;
        case Page::Presets: {
            c.text(L"默认预设",232,112,267,17);
            if(editing_index_<0 || editing_index_>=int(preset_ids_.size())) break;
            const auto& id=preset_ids_[editing_index_];
            const auto& p=editing_config_.presets.at(id);
            c.text(Utf8ToWide(Describe(id,p).hint),232,157,620,14,muted);
            c.box(232,182,620,132,14,side);
            constexpr const wchar_t* labels[]={L"A   推进",L"Y   隐藏",L"B   返回",L"Start   菜单",L"X   快进",L"R3   自动"};
            const ActionBinding keys[]={p.advance,p.hide_ui,p.back,p.menu,p.skip_key,p.auto_mode};
            for(int i=0;i<6;i++) {
                float x=233+(i%3)*206.f,y=203+(i/3)*61.f;
                c.text(labels[i],x,y,204,14,rose,true);
                auto value=Utf8ToWide(KeyLabel(keys[i]));
                if(i==5) {
                    auto raw=WideToUtf8(GetWndText(edit_auto_));
                    value=raw=="左键"||raw=="中键"||raw=="右键"?Utf8ToWide(raw):Utf8ToWide(KeyLabel(ParseActionBinding(raw)));
                }
                c.text(value,x,y+24,204,17,ink,true);
            }
            c.text(L"游戏快捷键",232,351,154,17);
            c.text(L"填写单键，如 F5、A。留空则不发送按键。",425,351,430,14,muted);
            c.text(L"LB  重播语音",232,401,156);
            c.text(L"R3  自动播放",554,401,154);
            c.text(L"Back + Y  快存",232,452,156);
            c.text(L"Back + B  快读",554,452,161);
            c.text(L"游戏内单独选择的预设优先。编辑多套预设后，请切回想作为默认值的那一套。",232,498,620,14,muted);
            break;
        }
        case Page::Feel:
            row(115,L"鼠标灵敏度",L"左摇杆移动速度，数值越大越快");
            row(171,L"摇杆死区",L"摇杆静止时光标漂移，可适当增大。0.18 表示 18%");
            row(227,L"慢速倍率",L"按住 LT 时生效。0.25 表示原速度的四分之一");
            row(283,L"RT 连点间隔（毫秒）",L"间隔越短，按住 RT 时点击越快");
            c.line(232,331,719,331);
            break;
        case Page::Capture: {
            c.text(L"短按 RB",232,116,186,17);
            c.text(L"PNG 保存目录",232,168,158);
            c.text(L"框选和 Windows 全屏截图由系统处理",410,168,440,14,muted);
            c.line(232,252,852,252);
            if(editing_index_>=0 && editing_index_<int(preset_ids_.size())) {
                const auto& id=preset_ids_[editing_index_];
                c.text(L"长按截图宏   ·   "+Utf8ToWide(Describe(id,editing_config_.presets.at(id)).title),232,280,620,17,rose);
            }
            c.text(L"先确认 Y 能隐藏并恢复对话框。截图宏只对当前编辑的预设生效。",232,360,622,14,muted);
            row(410,L"长按判定（毫秒）",L"所有预设共用，范围 250 至 2000");
            row(468,L"隐藏后等待（毫秒）",L"等对话框动画结束再截取，范围 80 至 2000");
            break;
        }
        case Page::Games:
            c.text(L"选择「自动避让」时，只有以下游戏会启用映射。每行填一项。",232,106,620);
            c.text(L"上个窗口   "+Utf8ToWide(live_.window_utf8.empty()?"暂无":live_.window_utf8),232,132,620,13,muted);
            c.text(L"游戏目录",232,169,315,17);
            c.text(L"游戏程序",232,349,120,17);
            c.text(L"文件名或完整路径",358,349,300,14,muted);
            break;
        default: break;
        }
    }
    BitBlt(dc,0,0,r.right,r.bottom,mem,0,0,SRCCOPY);
    SelectObject(mem,old);
    const int logoSize=int(53*scale_+.5f);
    DrawIconEx(dc,int(19*scale_),int(26*scale_),brand::Icon(logoSize),
               logoSize,logoSize,0,nullptr,DI_NORMAL);
    DeleteObject(surface);
    DeleteDC(mem);
}

void SettingsWindow::PaintButton(const DRAWITEMSTRUCT& item) {
    Canvas c(item.hDC,scale_);
    int id=int(item.CtlID);
    float w=item.rcItem.right/scale_,h=item.rcItem.bottom/scale_;
    bool nav=id>=IDC_NAV && id<IDC_NAV+5;
    bool link=id==IDC_BTN_EXIT || id==IDC_BTN_OPEN_JSON;
    bool toggle=id==IDC_CHK_RUMBLE || id==IDC_CHK_OSD || id==IDC_CHK_ADVANCE || id==IDC_CLEAN;
    bool selected=(nav && int(page_)==id-IDC_NAV) || (id==IDC_BTN_MODE_AUTO && live_.run_mode==RunMode::Auto)
        || (id==IDC_BTN_MODE_OFF && live_.run_mode==RunMode::ForceOff)
        || (id==IDC_BTN_MODE_ON && live_.run_mode==RunMode::ForceOn) || id==IDC_BTN_SAVE;
    bool hover=hover_==id;
    bool down=(item.itemState&ODS_SELECTED)!=0;
    auto title=GetWndText(item.hwndItem);
    c.g.Clear(C(nav||link?side:bg));
    if(toggle) {
        bool on=GetWindowLongPtrW(item.hwndItem,GWLP_USERDATA)!=0;
        c.text(title,0,h/2,w-68,15,hover?rose:ink);
        c.box(w-46,h/2-12,45,24,12,on?rose:RGB(198,184,176));
        c.dot(w-(on?13.5f:33.5f),h/2,9,RGB(255,253,248));
    } else {
        if(selected||hover||(!nav&&!link)) {
            COLORREF fill=selected?(down?RGB(125,43,58):hover?RGB(174,73,89):rose):
                          hover?RGB(247,224,218):bg;
            c.box(1,1,w-2,h-2,9,fill,selected||link||nav?fill:hair);
        }
        COLORREF color=selected?bg:(hover?rose:ink);
        if(nav||link) {
            auto state=c.g.Save();
            c.g.TranslateTransform(25,h/2);
            c.navIcon(nav?id-IDC_NAV:id==IDC_BTN_OPEN_JSON?5:6,color);
            c.g.Restore(state);
            c.text(title,46,h/2,w-48,15,color);
        } else c.text(title,0,h/2,w,15,color,true);
    }
    if((item.itemState&ODS_FOCUS) && !(item.itemState&ODS_NOFOCUSRECT)) {
        if (nav || link) c.dot(w-13,h/2,2.6f,selected?bg:rose);
        else c.line(12,int(h)-5,int(w)-12,int(h)-5,selected?bg:rose);
    }
}

LRESULT CALLBACK SettingsWindow::ChildProc(HWND h,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR data) {
    auto* self=reinterpret_cast<SettingsWindow*>(data);
    int cid=GetDlgCtrlID(h);
    if(msg==WM_MOUSEMOVE && self->hover_!=cid) {
        self->hover_=cid;
        TRACKMOUSEEVENT t{sizeof(t),TME_LEAVE,h,0};
        TrackMouseEvent(&t);
        InvalidateRect(h,nullptr,FALSE);
    } else if(msg==WM_MOUSELEAVE) {
        if(self->hover_==cid) self->hover_=-1;
        InvalidateRect(h,nullptr,FALSE);
    } else if(msg==WM_SETFOCUS || msg==WM_KILLFOCUS) {
        InvalidateRect(self->hwnd_,nullptr,FALSE);
        InvalidateRect(h,nullptr,FALSE);
    } else if(msg==WM_NCDESTROY) RemoveWindowSubclass(h,ChildProc,id);
    if((cid==IDC_COMBO_SHOT || cid==IDC_COMBO_PRESET) && (msg==WM_PAINT || msg==WM_PRINTCLIENT)) {
        PAINTSTRUCT ps{};
        HDC dc=msg==WM_PAINT?BeginPaint(h,&ps):reinterpret_cast<HDC>(wp);
        RECT r{}; GetClientRect(h,&r);
        {
            Canvas c(dc,self->scale_);
            c.g.Clear(C(bg));
            float w=r.right/self->scale_,height=r.bottom/self->scale_;
            c.box(1,1,w-2,height-2,8,RGB(255,255,255),GetFocus()==h || self->hover_==cid?rose:hair);
            c.text(GetWndText(h),11,height/2,w-43);
            Pen arrow(C(rose),1.6f);
            c.g.DrawLine(&arrow,w-25,height/2-2,w-20,height/2+3);
            c.g.DrawLine(&arrow,w-20,height/2+3,w-15,height/2-2);
        }
        if(msg==WM_PAINT) EndPaint(h,&ps);
        return 0;
    }
    return DefSubclassProc(h,msg,wp,lp);
}

void SettingsWindow::PopulateFromConfig(const AppConfig& config) {
    populating_=true;
    SetWindowTextW(edit_shot_dir_, Utf8ToWide(config.screenshot_dir).c_str());
    SendMessageW(combo_shot_, CB_SETCURSEL, ShotModeToComboIndex(config.screenshot_mode), 0);

    SetWindowTextW(edit_dirs_, JoinLinesWide(config.whitelist_dirs).c_str());
    SetWindowTextW(edit_exes_, JoinLinesWide(config.whitelist_exes).c_str());

    SendMessageW(combo_preset_, CB_RESETCONTENT, 0, 0);
    preset_ids_ = PresetIds(config);
    int sel_preset = 0;
    for (size_t i = 0; i < preset_ids_.size(); ++i) {
        const auto& id = preset_ids_[i];
        auto label = Utf8ToWide(Describe(id,config.presets.at(id)).title);
        SendMessageW(combo_preset_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label.c_str()));
        if (id == config.default_preset) sel_preset = static_cast<int>(i);
    }
    editing_index_ = sel_preset;
    SendMessageW(combo_preset_, CB_SETCURSEL, sel_preset, 0);

    if (auto it = config.presets.find(config.default_preset); it != config.presets.end())
        ShowQuickKeys(it->second);
    SetWindowTextW(edit_sens_, FormatNum(config.mouse_sensitivity, 1).c_str());
    SetWindowTextW(edit_dz_, FormatNum(config.stick_deadzone, 2).c_str());
    SetWindowTextW(edit_slow_, FormatNum(config.slow_multiplier, 2).c_str());
    SetWindowTextW(edit_turbo_, FormatNum(config.turbo_interval_ms, 0).c_str());
    SetWindowTextW(edit_longpress_, FormatNum(config.long_press_ms, 0).c_str());

    SetWindowLongPtrW(chk_advance_,GWLP_USERDATA,config.rumble_advance);
    InvalidateRect(chk_advance_,nullptr,FALSE);
    SetWindowLongPtrW(chk_rumble_,GWLP_USERDATA,config.rumble_enabled);
    InvalidateRect(chk_rumble_,nullptr,FALSE);
    SetWindowLongPtrW(chk_osd_,GWLP_USERDATA,config.osd_enabled);
    InvalidateRect(chk_osd_,nullptr,FALSE);
    populating_=false;
    changed_=false;
    saved_=false;
}

void SettingsWindow::ShowQuickKeys(const ProfilePreset& preset) {
    InvalidateRect(hwnd_,nullptr,FALSE);
    auto show = [](HWND edit, const ActionBinding& key) {
        auto label = key.kind == BindingKind::None ? L"" :
                     key.kind == BindingKind::Key ? Utf8ToWide(ActionBindingToString(key)) : Utf8ToWide(KeyLabel(key));
        SetWindowTextW(edit,label.c_str());
    };
    SetWindowLongPtrW(chk_clean_,GWLP_USERDATA,preset.clean_shot);
    InvalidateRect(chk_clean_,nullptr,FALSE);
    SetWindowTextW(edit_delay_, std::to_wstring(preset.hide_delay_ms).c_str());
    show(edit_replay_,preset.replay);
    show(edit_auto_,preset.auto_mode);
    show(edit_save_, preset.quick_save);
    show(edit_load_, preset.quick_load);
}

bool SettingsWindow::ReadPreset(ProfilePreset& preset) {
    auto read_key = [](HWND edit, ActionBinding& key) {
        auto raw = WideToUtf8(GetWndText(edit));
        key = ParseActionBinding(raw);
        return raw.empty() || key.kind == BindingKind::Key;
    };
    auto read_action = [](HWND edit, ActionBinding& key) {
        auto raw = WideToUtf8(GetWndText(edit));
        if (raw == "左键") raw = "lmb";
        if (raw == "中键") raw = "mmb";
        if (raw == "右键") raw = "rmb";
        key = ParseActionBinding(raw);
        return raw.empty() || key.kind != BindingKind::None;
    };
    if (!read_action(edit_replay_,preset.replay) || !read_action(edit_auto_,preset.auto_mode)) {
        MessageBoxW(hwnd_,L"请输入游戏使用的单键，如 A、F3、左键、中键、右键，或留空。",L"重播与自动播放",MB_ICONWARNING);
        return false;
    }
    preset.clean_shot = GetWindowLongPtrW(chk_clean_,GWLP_USERDATA)!=0;
    preset.hide_delay_ms = std::clamp(_wtoi(GetWndText(edit_delay_).c_str()), 80, 2000);
    if (!read_key(edit_save_, preset.quick_save) || !read_key(edit_load_, preset.quick_load) ||
        (preset.quick_save.kind != BindingKind::None && preset.quick_save == preset.quick_load)) {
        MessageBoxW(hwnd_, L"请填写不同的单键（如 F5、F9），或留空禁用。", L"存读档设置", MB_ICONWARNING);
        return false;
    }
    return true;
}

bool SettingsWindow::ReadToConfig(AppConfig& out) {
    out = editing_config_;
    std::string shot_dir = WideToUtf8(GetWndText(edit_shot_dir_));
    if (!shot_dir.empty()) out.screenshot_dir = shot_dir;
    out.screenshot_mode = ComboIndexToShotMode(static_cast<int>(SendMessageW(combo_shot_, CB_GETCURSEL, 0, 0)));

    out.whitelist_dirs = SplitLinesUtf8(GetWndText(edit_dirs_));
    out.whitelist_exes = SplitLinesUtf8(GetWndText(edit_exes_));

    int psel = static_cast<int>(SendMessageW(combo_preset_, CB_GETCURSEL, 0, 0));
    if (psel >= 0 && psel < static_cast<int>(preset_ids_.size())) out.default_preset = preset_ids_[psel];

    if (!ReadPreset(out.presets.at(out.default_preset))) { SetPage(Page::Presets); return false; }
    out.default_run_mode = live_.run_mode;
    out.mouse_sensitivity = std::clamp(_wtof(GetWndText(edit_sens_).c_str()), 0.5, 40.0);
    out.stick_deadzone = std::clamp(_wtof(GetWndText(edit_dz_).c_str()), 0.02, 0.45);
    out.slow_multiplier = std::clamp(_wtof(GetWndText(edit_slow_).c_str()), 0.08, 1.0);
    out.turbo_interval_ms = std::clamp(_wtoi(GetWndText(edit_turbo_).c_str()), 30, 1000);
    out.long_press_ms = std::clamp(_wtoi(GetWndText(edit_longpress_).c_str()), 250, 2000);
    out.rumble_advance = GetWindowLongPtrW(chk_advance_,GWLP_USERDATA)!=0;
    out.rumble_enabled = GetWindowLongPtrW(chk_rumble_,GWLP_USERDATA)!=0;
    out.osd_enabled = GetWindowLongPtrW(chk_osd_,GWLP_USERDATA)!=0;
    return true;
}

void SettingsWindow::BrowseScreenshotDir() {
    IFileOpenDialog* dlg = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dlg))) || !dlg) {
        return;
    }
    DWORD opts = 0;
    dlg->GetOptions(&opts);
    dlg->SetOptions(opts | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
    dlg->SetTitle(L"选择截图保存目录");
    if (SUCCEEDED(dlg->Show(hwnd_))) {
        IShellItem* item = nullptr;
        if (SUCCEEDED(dlg->GetResult(&item)) && item) {
            PWSTR path = nullptr;
            if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)) && path) {
                SetWindowTextW(edit_shot_dir_, path);
                CoTaskMemFree(path);
            }
            item->Release();
        }
    }
    dlg->Release();
}

void SettingsWindow::OnCommand(WORD id, WORD code) {
    if (populating_) return;
    if (id>=IDC_NAV && id<IDC_NAV+5) {
        SetPage(Page(id-IDC_NAV));
        return;
    }
    bool toggle=id==IDC_CHK_RUMBLE || id==IDC_CHK_ADVANCE || id==IDC_CHK_OSD || id==IDC_CLEAN;
    if(toggle && code==BN_CLICKED) {
        auto h=GetDlgItem(hwnd_,id);
        SetWindowLongPtrW(h,GWLP_USERDATA,!GetWindowLongPtrW(h,GWLP_USERDATA));
        InvalidateRect(h,nullptr,FALSE);
    }
    if(code==EN_CHANGE || (code==CBN_SELCHANGE && (id==IDC_COMBO_SHOT || id==IDC_COMBO_PRESET))
       || (code==BN_CLICKED && (toggle || (id>=IDC_BTN_MODE_AUTO && id<=IDC_BTN_MODE_OFF)))) {
        changed_=true;
        saved_=false;
        InvalidateRect(hwnd_,nullptr,FALSE);
        if(id==IDC_COMBO_SHOT || id==IDC_COMBO_PRESET) InvalidateRect(GetDlgItem(hwnd_,id),nullptr,FALSE);
    }
    switch (id) {
    case IDC_COMBO_PRESET:
        if (code == CBN_SELCHANGE) {
            int sel = static_cast<int>(SendMessageW(combo_preset_, CB_GETCURSEL, 0, 0));
            if (sel < 0 || sel >= static_cast<int>(preset_ids_.size())) break;
            if (editing_index_ >= 0 && editing_index_ != sel) {
                auto& previous = editing_config_.presets.at(preset_ids_[editing_index_]);
                auto draft = previous;
                if (!ReadPreset(draft)) {
                    SendMessageW(combo_preset_,CB_SETCURSEL,editing_index_,0);
                    break;
                }
                previous = std::move(draft);
            }
            editing_index_ = sel;
            auto it = editing_config_.presets.find(preset_ids_[sel]);
            if (it != editing_config_.presets.end()) ShowQuickKeys(it->second);
        }
        break;
    case IDC_TEST_RUMBLE:
        if (cb_.on_test_rumble) cb_.on_test_rumble();
        break;
    case IDC_BTN_MODE_AUTO:
        if (cb_.on_set_run_mode) cb_.on_set_run_mode(RunMode::Auto);
        break;
    case IDC_BTN_MODE_ON:
        if (cb_.on_set_run_mode) cb_.on_set_run_mode(RunMode::ForceOn);
        break;
    case IDC_BTN_MODE_OFF:
        if (cb_.on_set_run_mode) cb_.on_set_run_mode(RunMode::ForceOff);
        break;
    case IDC_BTN_BROWSE_SHOT:
        BrowseScreenshotDir();
        break;
    case IDC_BTN_OPEN_SHOT_DIR:
        if (cb_.on_open_screenshot_dir) cb_.on_open_screenshot_dir(WideToUtf8(GetWndText(edit_shot_dir_)));
        break;
    case IDC_BTN_TEST_SHOT:
        if (cb_.on_test_screenshot) {
            cb_.on_test_screenshot(
                WideToUtf8(GetWndText(edit_shot_dir_)),
                ComboIndexToShotMode(static_cast<int>(SendMessageW(combo_shot_, CB_GETCURSEL, 0, 0)))
            );
        }
        break;
    case IDC_BTN_ADD_LAST_EXE:
        if (!last_exe_path_.empty()) {
            std::wstring cur = GetWndText(edit_exes_);
            if (!cur.empty() && cur.back() != L'\n') cur += L"\r\n";
            cur += Utf8ToWide(last_exe_path_);
            SetWindowTextW(edit_exes_, cur.c_str());
        }
        break;
    case IDC_BTN_ADD_LAST_DIR:
        if (!last_exe_path_.empty()) {
            std::string dir = ParentDirUtf8(last_exe_path_);
            if (!dir.empty()) {
                std::wstring cur = GetWndText(edit_dirs_);
                if (!cur.empty() && cur.back() != L'\n') cur += L"\r\n";
                cur += Utf8ToWide(dir);
                SetWindowTextW(edit_dirs_, cur.c_str());
            }
        }
        break;
    case IDC_BTN_OPEN_JSON:
        if (cb_.on_open_config) cb_.on_open_config();
        break;
    case IDC_BTN_HIDE_TRAY:
        Hide();
        break;
    case IDC_BTN_SAVE: {
        AppConfig updated;
        if (ReadToConfig(updated)) {
            if (cb_.on_save && !cb_.on_save(updated)) return;
            editing_config_ = updated;
            PopulateFromConfig(editing_config_);
            saved_=true;
            InvalidateRect(hwnd_,nullptr,FALSE);
        }
        break;
    }
    case IDC_BTN_EXIT:
        if (cb_.on_exit_app) cb_.on_exit_app();
        break;
    }
}

LRESULT CALLBACK SettingsWindow::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    SettingsWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = static_cast<SettingsWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = hwnd;
    } else {
        self = reinterpret_cast<SettingsWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }

    if (self) {
        switch (msg) {
        case WM_ERASEBKGND: return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC dc=BeginPaint(hwnd,&ps);
            self->Paint(dc);
            EndPaint(hwnd,&ps);
            return 0;
        }
        case WM_PRINTCLIENT:
            self->Paint(reinterpret_cast<HDC>(wp));
            return 0;
        case WM_DRAWITEM:
            self->PaintButton(*reinterpret_cast<const DRAWITEMSTRUCT*>(lp));
            return TRUE;
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX:
            SetTextColor(reinterpret_cast<HDC>(wp),ink);
            SetBkColor(reinterpret_cast<HDC>(wp),RGB(255,255,255));
            return reinterpret_cast<LRESULT>(GetStockObject(WHITE_BRUSH));
        case WM_DPICHANGED: {
            auto r=reinterpret_cast<RECT*>(lp);
            MONITORINFO mi{sizeof(mi)};
            GetMonitorInfoW(MonitorFromRect(r,MONITOR_DEFAULTTONEAREST),&mi);
            self->Layout(HIWORD(wp),mi.rcWork);
            SetWindowPos(hwnd,nullptr,r->left,r->top,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
            return 0;
        }
        }
    }
    switch (msg) {
    case WM_COMMAND:
        if (self) {
            self->OnCommand(LOWORD(wp), HIWORD(wp));
            return 0;
        }
        break;
    case WM_CLOSE:
        if (self) {
            // Clicking X minimizes to tray so gamepad mapping keeps running seamlessly
            self->Hide();
            return 0;
        }
        break;
    case WM_DESTROY:
        if (self) self->hwnd_ = nullptr;
        break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

} // namespace galpad
