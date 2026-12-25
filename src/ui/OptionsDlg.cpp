// OptionsDlg.cpp - 设置对话框（液态玻璃风格，GDI+ 自绘 + 原生 EDIT）
#include "pch.h"
#include "OptionsDlg.h"
#include "AutoThemePlugin.h"
#include "Solar.h"
#include "ThemeConfig.h"
#include "../net/Location.h"
#include <windowsx.h>
#include <objidl.h>
#include <gdiplus.h>
#include <algorithm>
#include <vector>
#include <cstring>
#include <cwchar>

namespace {

enum : UINT {
    IDC_BTN_OK = 1001,
    IDC_BTN_APPLY,
    IDC_BTN_CANCEL,
    IDC_TITLE_CLOSE,
    IDC_MODE_SEG,
    IDC_CLICK_SEG,
    IDC_UI_THEME_SEG,
    IDC_CHECK_AUTO,
    IDC_EDIT_LAT,
    IDC_EDIT_LON,
    IDC_START_HOUR_DEC,
    IDC_START_HOUR_INC,
    IDC_START_MIN_DEC,
    IDC_START_MIN_INC,
    IDC_END_HOUR_DEC,
    IDC_END_HOUR_INC,
    IDC_END_MIN_DEC,
    IDC_END_MIN_INC,
};

constexpr int kHourStep = 60;
constexpr int kMinuteStep = 5;
constexpr UINT_PTR kToggleTimer = 1;
constexpr UINT_PTR kApplyTimer = 2;
constexpr UINT kApplyFeedbackMs = 1600;
constexpr UINT_PTR kSegTimer = 1;
constexpr const wchar_t* kSegClass = L"AutoThemeGlassSeg";
constexpr wchar_t kPersonalizeKey[] =
    L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize";
constexpr DWORD kDlgStyle = WS_POPUP | WS_SYSMENU | WS_CLIPCHILDREN;

// ---- 颜色：浅色 / 深色液态玻璃调色板（沿用外设电量插件的同一套体系） ----
bool g_dark_ui = false;
inline COLORREF InkColor() { return g_dark_ui ? RGB(255, 255, 255) : RGB(15, 23, 42); }
inline COLORREF Ink2Color() { return g_dark_ui ? RGB(255, 255, 255) : RGB(51, 65, 85); }
inline COLORREF MutedColor() { return g_dark_ui ? RGB(203, 213, 225) : RGB(100, 116, 139); }
inline COLORREF FaintColor() { return RGB(148, 163, 184); }
inline COLORREF AccentColor() { return g_dark_ui ? RGB(96, 165, 250) : RGB(37, 99, 235); }
inline COLORREF AccentDarkColor() { return g_dark_ui ? RGB(255, 255, 255) : RGB(29, 78, 216); }
inline COLORREF InputBorderColor() { return g_dark_ui ? RGB(58, 75, 104) : RGB(221, 224, 241); }
inline COLORREF FieldFillColor() { return g_dark_ui ? RGB(36, 44, 64) : RGB(246, 248, 255); }
inline COLORREF DialogBgColor() { return g_dark_ui ? RGB(7, 11, 22) : RGB(243, 246, 251); }
inline COLORREF ErrorColor() { return g_dark_ui ? RGB(248, 113, 113) : RGB(185, 28, 28); }
inline COLORREF OkColor() { return g_dark_ui ? RGB(134, 239, 172) : RGB(21, 128, 61); }

// ---- 缩放与尺寸 ----
int g_dpi = 96;
int S(int v) { return MulDiv(v, g_dpi, 96); }
int Max2(int a, int b) { return a > b ? a : b; }
int Min2(int a, int b) { return a < b ? a : b; }

struct Layout {
    int w = 0, h = 0;
    int margin = 0;
    int title_h = 0;
    int close_x = 0, close_y = 0, close_w = 0, close_h = 0;

    int card_x = 0, card_y = 0, card_w = 0, card_h = 0;
    int content_x = 0, content_w = 0;

    int sec1_title_y = 0;
    int seg_pad = 0;
    int mode_track_x = 0, mode_track_y = 0, mode_track_w = 0, mode_track_h = 0;
    int click_track_x = 0, click_track_y = 0, click_track_w = 0, click_track_h = 0;

    int panel_x = 0, panel_y = 0, panel_w = 0, panel_h = 0;

    int row_top[2] = {};
    int row_h = 0;
    int field_inset = 0;      // 输入框上下内缩（EDIT 子窗口距胶囊边）
    int field_inset_x = 0;    // 输入框左右内缩：必须足够大，EDIT 的直角才会完全藏进胶囊圆角里
    int part_field_w = 0, part_field_h = 0;   // 「时」「分」小胶囊
    int stepper_w = 0, stepper_h = 0;
    int h_dec_x = 0, h_field_x = 0, h_inc_x = 0;   // 小时：− / 数值 / +
    int m_dec_x = 0, m_field_x = 0, m_inc_x = 0;   // 分钟：− / 数值 / +
    int fixed_hint_y = 0;
    int ui_seg_track_x = 0, ui_seg_track_y = 0, ui_seg_track_w = 0, ui_seg_track_h = 0;

    int toggle_x = 0, toggle_y = 0, toggle_w = 0, toggle_h = 0;
    int coord_y = 0, coord_h = 0, coord_w = 0;
    int lat_lbl_x = 0, lat_lbl_w = 0, lat_field_x = 0;
    int lon_lbl_x = 0, lon_lbl_w = 0, lon_field_x = 0;
    int info_x = 0, info_y = 0, info_w = 0;
    int info1_h = 0, info2_y = 0, info2_h = 0;

    int off_title_y = 0, off_body_y = 0;

    int sec2_title_y = 0;
    int status_x = 0, status_y = 0, status_w = 0, status_h = 0;

    int btn_y = 0, btn_h = 0;
    int ok_x = 0, ok_w = 0;
    int cancel_x = 0, cancel_w = 0;
    int apply_x = 0, apply_w = 0;
};
Layout g_lay;

HFONT g_font_base = nullptr;
HFONT g_font_small = nullptr;
HFONT g_font_section = nullptr;
HFONT g_font_title = nullptr;
HWND g_hover_btn = nullptr;
WNDPROC g_origBtnProc = nullptr;

struct DlgState;
DlgState* g_st = nullptr;

struct DlgState {
    HWND hDlg = nullptr;
    CAutoThemePlugin* plugin = nullptr;
    bool result = false;
    bool saved = false;
    bool uiReady = false;

    // 工作副本
    int mode = 2;
    int clickAction = 1;
    int darkStart = 19 * 60;
    int darkEnd = 7 * 60;
    bool autoLocate = true;
    int uiTheme = 0;      // 设置页外观：0 跟随系统，1 浅色，2 深色

    bool located = false;
    double locLat = 0, locLon = 0;
    std::wstring locCity;
    long long locTime = 0;

    bool locating = false;
    std::wstring solarLine1, solarLine2;
    std::wstring status;
    int statusKind = 0;   // 0 提示，1 错误，2 成功
    bool applyFeedback = false;

    HWND hSegMode = nullptr, hSegClick = nullptr, hSegUi = nullptr;
    HWND hBtnOk = nullptr, hBtnApply = nullptr, hBtnCancel = nullptr;
    HWND hClose = nullptr, hToggle = nullptr;
    HWND hEditLat = nullptr, hEditLon = nullptr;
    HWND hHourDec[2] = {}, hHourInc[2] = {}, hMinDec[2] = {}, hMinInc[2] = {};
};

// ---- 基础绘制辅助 ----

int MeasureText(HDC hdc, HFONT font, const wchar_t* s, int* out_h = nullptr) {
    HGDIOBJ old = SelectObject(hdc, font);
    SIZE sz{};
    GetTextExtentPoint32W(hdc, s, (int)wcslen(s), &sz);
    SelectObject(hdc, old);
    if (out_h) *out_h = sz.cy;
    return sz.cx;
}

void DrawTextIn(HDC dc, HFONT font, COLORREF color, int x, int y, int w, int h,
                const wchar_t* text, UINT flags) {
    if (!text || w <= 0 || h <= 0) return;
    HGDIOBJ old = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);
    RECT rc{ x, y, x + w, y + h };
    DrawTextW(dc, text, -1, &rc, flags | DT_NOPREFIX);
    SelectObject(dc, old);
}

ULONG_PTR GdiplusToken() {
    static ULONG_PTR token = 0;
    static bool ok = [] {
        Gdiplus::GdiplusStartupInput input;
        return Gdiplus::GdiplusStartup(&token, &input, nullptr) == Gdiplus::Ok;
    }();
    return ok ? token : 0;
}

Gdiplus::Color Gp(COLORREF c, BYTE a = 255) {
    return Gdiplus::Color(a, GetRValue(c), GetGValue(c), GetBValue(c));
}

void AddRoundRect(Gdiplus::GraphicsPath& path, const Gdiplus::RectF& r, float rad) {
    float d = rad * 2.0f;
    d = (std::min)(d, (std::min)(r.Width, r.Height));
    if (d <= 0.0f) {
        path.AddRectangle(r);
        return;
    }
    path.AddArc(r.X, r.Y, d, d, 180.0f, 90.0f);
    path.AddArc(r.X + r.Width - d, r.Y, d, d, 270.0f, 90.0f);
    path.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0.0f, 90.0f);
    path.AddArc(r.X, r.Y + r.Height - d, d, d, 90.0f, 90.0f);
    path.CloseFigure();
}

void FillRoundRect(Gdiplus::Graphics& g, float x, float y, float w, float h, float r,
                   const Gdiplus::Color& c) {
    Gdiplus::SolidBrush b(c);
    Gdiplus::GraphicsPath p;
    AddRoundRect(p, Gdiplus::RectF(x, y, w, h), r);
    g.FillPath(&b, &p);
}

void StrokeRoundRect(Gdiplus::Graphics& g, float x, float y, float w, float h, float r,
                     const Gdiplus::Pen& pen) {
    Gdiplus::GraphicsPath p;
    AddRoundRect(p, Gdiplus::RectF(x, y, w, h), r);
    g.DrawPath(&pen, &p);
}

// 液态玻璃背景上的柔和色团：中心有色、边缘完全透明，叠在渐变底上形成流动的
// 蓝/紫/青/粉折射感。坐标为对话框绝对坐标，控件铺底时平移同一份坐标保持连续。
void FillGlassBlob(Gdiplus::Graphics& g, float cx, float cy, float rx, float ry,
                   const Gdiplus::Color& c) {
    Gdiplus::GraphicsPath path;
    path.AddEllipse(cx - rx, cy - ry, rx * 2.0f, ry * 2.0f);
    Gdiplus::PathGradientBrush br(&path);
    br.SetCenterPoint(Gdiplus::PointF(cx, cy));
    br.SetCenterColor(c);
    Gdiplus::Color edge(0, c.GetR(), c.GetG(), c.GetB());
    int cnt = 1;
    br.SetSurroundColors(&edge, &cnt);
    g.FillPath(&br, &path);
}

// 玻璃卡片：半透明白渐变 + 柔和大投影 + 亮白高光边 + 底部厚度暗边。
void DrawCard(Gdiplus::Graphics& g, int x, int y, int w, int h, int radius, bool shadow) {
    Gdiplus::GraphicsPath path;
    AddRoundRect(path, Gdiplus::RectF((float)x, (float)y, (float)w, (float)h), (float)radius);
    const bool dk = g_dark_ui;
    if (shadow) {
        const Gdiplus::Color s1 = dk ? Gdiplus::Color(24, 0, 0, 0) : Gdiplus::Color(8, 26, 38, 78);
        const Gdiplus::Color s2 = dk ? Gdiplus::Color(32, 0, 0, 0) : Gdiplus::Color(12, 26, 38, 78);
        const Gdiplus::Color s3 = dk ? Gdiplus::Color(38, 0, 0, 0) : Gdiplus::Color(12, 26, 38, 78);
        FillRoundRect(g, (float)x - S(2), (float)y + S(8), (float)w + S(4), (float)h + S(2),
                      (float)radius + S(2), s1);
        FillRoundRect(g, (float)x - S(1), (float)y + S(4), (float)w + S(2), (float)h + S(1),
                      (float)radius + S(1), s2);
        FillRoundRect(g, (float)x, (float)y + S(2), (float)w, (float)h,
                      (float)radius, s3);
    }
    Gdiplus::LinearGradientBrush fill(
        Gdiplus::RectF((float)x, (float)y, (float)w, (float)h),
        dk ? Gdiplus::Color(150, 30, 40, 70) : Gdiplus::Color(132, 255, 255, 255),
        dk ? Gdiplus::Color(108, 18, 26, 48) : Gdiplus::Color(70, 255, 255, 255), 90.0f);
    g.FillPath(&fill, &path);

    g.SetClip(&path);
    Gdiplus::LinearGradientBrush gloss_br(
        Gdiplus::RectF((float)x, (float)y, (float)w, (float)h * 0.48f),
        dk ? Gdiplus::Color(34, 255, 255, 255) : Gdiplus::Color(88, 255, 255, 255),
        Gdiplus::Color(0, 255, 255, 255), 90.0f);
    g.FillRectangle(&gloss_br, (float)x, (float)y, (float)w, (float)h * 0.48f);
    const float shade_y = (float)y + (float)h * 0.72f;
    Gdiplus::LinearGradientBrush shade_br(
        Gdiplus::RectF((float)x, shade_y, (float)w, (float)h * 0.28f),
        Gdiplus::Color(0, 18, 34, 72),
        dk ? Gdiplus::Color(48, 0, 0, 0) : Gdiplus::Color(22, 18, 34, 72), 90.0f);
    g.FillRectangle(&shade_br, (float)x, shade_y, (float)w, (float)h * 0.28f);
    g.ResetClip();

    Gdiplus::Pen light(dk ? Gdiplus::Color(126, 255, 255, 255) : Gdiplus::Color(242, 255, 255, 255), 1.4f);
    StrokeRoundRect(g, (float)x + 0.7f, (float)y + 0.7f,
                    (float)w - 1.4f, (float)h - 1.4f, (float)radius, light);
    {
        Gdiplus::LinearGradientBrush fringe(
            Gdiplus::RectF((float)x, (float)y, (float)w, (float)h),
            dk ? Gdiplus::Color(76, 92, 198, 255) : Gdiplus::Color(44, 82, 196, 255),
            dk ? Gdiplus::Color(62, 255, 122, 198) : Gdiplus::Color(34, 255, 122, 198), 35.0f);
        Gdiplus::Pen fpen(&fringe, 1.8f);
        StrokeRoundRect(g, (float)x + 1.9f, (float)y + 1.9f,
                        (float)w - 3.8f, (float)h - 3.8f, (float)radius - 1.4f, fpen);
    }
    Gdiplus::Pen cool(dk ? Gdiplus::Color(30, 150, 190, 255) : Gdiplus::Color(30, 84, 120, 190), 1.0f);
    StrokeRoundRect(g, (float)x + 1.4f, (float)y + 1.4f,
                    (float)w - 2.8f, (float)h - 2.8f, (float)radius - 1.0f, cool);
}

// 玻璃子卡片：更通透的一层磨砂玻璃，带白色高光边、顶部反光和底部厚度暗边。
void DrawSubCard(Gdiplus::Graphics& g, int x, int y, int w, int h, int radius) {
    Gdiplus::GraphicsPath path;
    AddRoundRect(path, Gdiplus::RectF((float)x, (float)y, (float)w, (float)h), (float)radius);
    const bool dk = g_dark_ui;
    Gdiplus::LinearGradientBrush fill(
        Gdiplus::RectF((float)x, (float)y, (float)w, (float)h),
        dk ? Gdiplus::Color(42, 255, 255, 255) : Gdiplus::Color(68, 255, 255, 255),
        dk ? Gdiplus::Color(16, 255, 255, 255) : Gdiplus::Color(28, 255, 255, 255), 90.0f);
    g.FillPath(&fill, &path);

    g.SetClip(&path);
    Gdiplus::LinearGradientBrush gloss_br(
        Gdiplus::RectF((float)x, (float)y, (float)w, (float)h * 0.42f),
        dk ? Gdiplus::Color(22, 255, 255, 255) : Gdiplus::Color(44, 255, 255, 255),
        Gdiplus::Color(0, 255, 255, 255), 90.0f);
    g.FillRectangle(&gloss_br, (float)x, (float)y, (float)w, (float)h * 0.42f);
    const float shade_y = (float)y + (float)h * 0.74f;
    Gdiplus::LinearGradientBrush shade_br(
        Gdiplus::RectF((float)x, shade_y, (float)w, (float)h * 0.26f),
        Gdiplus::Color(0, 18, 34, 72),
        dk ? Gdiplus::Color(34, 0, 0, 0) : Gdiplus::Color(15, 18, 34, 72), 90.0f);
    g.FillRectangle(&shade_br, (float)x, shade_y, (float)w, (float)h * 0.26f);
    g.ResetClip();

    Gdiplus::Pen pen(dk ? Gdiplus::Color(84, 255, 255, 255) : Gdiplus::Color(198, 255, 255, 255), 1.1f);
    StrokeRoundRect(g, (float)x + 0.55f, (float)y + 0.55f, (float)w - 1.1f, (float)h - 1.1f,
                    (float)radius, pen);
    Gdiplus::Pen inner(dk ? Gdiplus::Color(42, 0, 0, 0) : Gdiplus::Color(25, 84, 120, 180), 1.0f);
    StrokeRoundRect(g, (float)x + 1.3f, (float)y + 1.3f, (float)w - 2.6f, (float)h - 2.6f,
                    (float)radius - 1.0f, inner);
}

// 对话框底层与子控件铺底（定义在后面，供分段导航等提前调用）
void PaintDialogChrome(HDC dc, int w, int h, int ox, int oy);
void PaintControlBackdrop(HDC hdc, const RECT& rc, HWND ctl);
void ApplyDwmTheme(HWND hDlg);
void ApplyDlgUiTheme(HWND hDlg);

// 静止滑块：干净的纯白 / 中性深灰胶囊 + 轻投影，不叠半透明分层渐变。
void DrawTabFlatPill(Gdiplus::Graphics& g, float x, float y, float w, float h, float r, bool dk) {
    FillRoundRect(g, x - 0.5f, y + 2.6f, w + 1.0f, h, r,
                  Gdiplus::Color(dk ? 26 : 12, 0, 0, 0));
    FillRoundRect(g, x, y + 1.2f, w, h, r,
                  Gdiplus::Color(dk ? 58 : 26, dk ? 0 : 15, dk ? 0 : 23, dk ? 0 : 42));

    Gdiplus::GraphicsPath pp;
    AddRoundRect(pp, Gdiplus::RectF(x, y, w, h), r);
    Gdiplus::SolidBrush body(dk ? Gdiplus::Color(252, 68, 72, 84)
                                : Gdiplus::Color(255, 255, 255, 255));
    g.FillPath(&body, &pp);

    Gdiplus::Pen inner(dk ? Gdiplus::Color(40, 0, 0, 0) : Gdiplus::Color(24, 76, 110, 165), 1.0f);
    Gdiplus::GraphicsPath ip;
    AddRoundRect(ip, Gdiplus::RectF(x + 1.2f, y + 1.2f, w - 2.4f, h - 2.4f),
                 (std::max)(0.0f, r - 1.2f));
    g.DrawPath(&inner, &ip);
}

// 截取当前 HDC 已绘制的像素（24bpp 自顶向下），供透镜做真实折射采样。
struct HdcSnapshot24 {
    int w = 0;
    int h = 0;
    int stride = 0;
    std::vector<BYTE> bits;
};

bool CaptureHdc24(HDC src, int x, int y, int w, int h, HdcSnapshot24& out) {
    if (!src || w <= 0 || h <= 0) return false;
    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = w;
    bmi.bmiHeader.biHeight = -h;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 24;
    bmi.bmiHeader.biCompression = BI_RGB;
    HDC mem = CreateCompatibleDC(src);
    if (!mem) return false;
    void* pbits = nullptr;
    HBITMAP bmp = CreateDIBSection(mem, &bmi, DIB_RGB_COLORS, &pbits, nullptr, 0);
    if (!bmp || !pbits) {
        if (bmp) DeleteObject(bmp);
        DeleteDC(mem);
        return false;
    }
    HGDIOBJ old = SelectObject(mem, bmp);
    BitBlt(mem, 0, 0, w, h, src, x, y, SRCCOPY);
    SelectObject(mem, old);
    out.w = w;
    out.h = h;
    out.stride = ((w * 3 + 3) / 4) * 4;
    out.bits.resize((size_t)out.stride * (size_t)h);
    const BYTE* px = (const BYTE*)pbits;
    for (int row = 0; row < h; ++row)
        memcpy(out.bits.data() + (size_t)row * out.stride,
               px + (size_t)row * out.stride, (size_t)out.stride);
    DeleteObject(bmp);
    DeleteDC(mem);
    return true;
}

// 活动透镜：把下方已绘制的内容（背景、轨道、文字）放大折射进透镜里，
// 再叠很轻的玻璃薄雾、指针光斑和柔和投影。
void DrawTabGlassLens(Gdiplus::Graphics& g, const HdcSnapshot24& snap,
                      float x, float y, float w, float h, float r,
                      float swell, float pointer_local_x, bool dk) {
    const float cx = x + w * 0.5f;
    const float cy = y + h * 0.5f;

    FillRoundRect(g, x + 1.0f, y + 5.0f, w - 2.0f, h, r,
                  Gdiplus::Color(dk ? 46 : 18, 0, 0, 0));
    FillRoundRect(g, x, y + 2.4f, w, h, r,
                  Gdiplus::Color(dk ? 74 : 30, 0, 0, 0));
    FillRoundRect(g, x, y + 1.0f, w, h, r,
                  Gdiplus::Color(dk ? 60 : 22, 15, 23, 42));

    Gdiplus::GraphicsPath lp;
    AddRoundRect(lp, Gdiplus::RectF(x, y, w, h), r);
    g.SetClip(&lp);

    if (snap.w > 0 && snap.h > 0) {
        Gdiplus::Bitmap shot(snap.w, snap.h, snap.stride, PixelFormat24bppRGB,
                             const_cast<BYTE*>(snap.bits.data()));
        const float grow = (std::max)(0.0f, (std::min)(1.10f, swell)) / 1.10f;
        const float mag = 1.07f + 0.08f * grow;
        const float sw = w / mag;
        const float sh = h / mag;
        float sx = cx - sw * 0.5f;
        float sy = cy - sh * 0.5f;
        if (sx < 0.0f) sx = 0.0f;
        if (sy < 0.0f) sy = 0.0f;
        if (sx + sw > (float)snap.w) sx = (float)snap.w - sw;
        if (sy + sh > (float)snap.h) sy = (float)snap.h - sh;
        if (sx < 0.0f) sx = 0.0f;
        if (sy < 0.0f) sy = 0.0f;
        g.DrawImage(&shot, Gdiplus::RectF(x, y, w, h), sx, sy, sw, sh, Gdiplus::UnitPixel);
    }

    {
        Gdiplus::SolidBrush mist(Gdiplus::Color(dk ? 22 : 14, 255, 255, 255));
        g.FillPath(&mist, &lp);
    }

    {
        const float radius = (std::max)(h * 0.72f, w * 0.14f);
        float px = pointer_local_x < 0.0f ? cx : pointer_local_x;
        if (px < x + w * 0.20f) px = x + w * 0.20f;
        if (px > x + w * 0.80f) px = x + w * 0.80f;
        Gdiplus::GraphicsPath halo;
        halo.AddEllipse(Gdiplus::RectF(px - radius, cy - radius * 0.62f,
                                       radius * 2.0f, radius * 1.24f));
        Gdiplus::PathGradientBrush pgb(&halo);
        pgb.SetCenterColor(Gdiplus::Color(dk ? 58 : 86, 255, 255, 255));
        Gdiplus::Color surround[1] = { Gdiplus::Color(0, 255, 255, 255) };
        INT surroundCount = 1;
        pgb.SetSurroundColors(surround, &surroundCount);
        g.FillPath(&pgb, &halo);
    }
    g.ResetClip();

    g.SetSmoothingMode(Gdiplus::SmoothingModeHighQuality);
    g.SetCompositingQuality(Gdiplus::CompositingQualityHighQuality);
    {
        Gdiplus::Pen outer_shadow(Gdiplus::Color(dk ? 64 : 26, 0, 0, 0), 1.0f);
        g.DrawPath(&outer_shadow, &lp);
    }
}

// ---- 分段导航：单个自绘子窗口，整条轨道 + 可拖拽的液态玻璃透镜 ----

struct SegControl {
    HWND hwnd = nullptr;
    int count = 3;
    const wchar_t* labels[3] = {};
    int* value = nullptr;
    int hover = -1;
    bool pressed = false;
    bool dragging = false;
    bool moved = false;
    bool keyboardFocus = false;
    int downX = 0;
    float pillPos = 0.0f;
    float lensSwell = 0.0f;
    float pointerX = 0.0f;
    bool lensActive = false;
    bool animActive = false;
    bool animSettle = true;
    bool animOvershoot = false;
    float animFromPos = 0.0f, animToPos = 0.0f;
    float animFromSwell = 0.0f, animToSwell = 0.0f, animPeak = 0.0f;
    ULONGLONG animStart = 0;
    int animMs = 260;
};

SegControl g_segMode;
SegControl g_segClick;
SegControl g_segUi;

int SegPad() { return S(6); }

void SegTrackMetrics(HWND hwnd, int& tx, int& ty, int& tw, int& th) {
    RECT cr{};
    GetClientRect(hwnd, &cr);
    const int pad = SegPad();
    tx = pad;
    ty = pad;
    tw = cr.right - pad * 2;
    th = cr.bottom - pad * 2;
}

int SegSlotAt(SegControl* sc, int x, int y) {
    int tx, ty, tw, th;
    SegTrackMetrics(sc->hwnd, tx, ty, tw, th);
    if (tw <= 0 || th <= 0 || x < tx || x >= tx + tw || y < ty || y >= ty + th)
        return -1;
    int slot = (int)std::floor((float)(x - tx) * (float)sc->count / (float)tw);
    if (slot < 0) slot = 0;
    if (slot > sc->count - 1) slot = sc->count - 1;
    return slot;
}

int SegSlotFromX(SegControl* sc, int x) {
    int tx, ty, tw, th;
    SegTrackMetrics(sc->hwnd, tx, ty, tw, th);
    if (tw <= 0) return 0;
    int slot = (int)std::floor((float)(x - tx) * (float)sc->count / (float)tw);
    if (slot < 0) slot = 0;
    if (slot > sc->count - 1) slot = sc->count - 1;
    return slot;
}

float SegDragPos(SegControl* sc, int x) {
    int tx, ty, tw, th;
    SegTrackMetrics(sc->hwnd, tx, ty, tw, th);
    if (tw <= 0) return 0.0f;
    const float slot_w = (float)tw / (float)sc->count;
    float pos = (float)(x - tx) / slot_w - 0.5f;
    if (pos < 0.0f) pos = 0.0f;
    if (pos > (float)(sc->count - 1)) pos = (float)(sc->count - 1);
    return pos;
}

void SegNotify(SegControl* sc) {
    if (HWND p = GetParent(sc->hwnd))
        SendMessageW(p, WM_COMMAND,
                     MAKEWPARAM(GetDlgCtrlID(sc->hwnd), BN_CLICKED), (LPARAM)sc->hwnd);
}

void SegStartAnim(SegControl* sc, float toPos, float toSwell, float swellPeak,
                  int ms, bool settle, bool overshoot) {
    if (!sc || !sc->hwnd) return;
    sc->animActive = true;
    sc->animFromPos = sc->pillPos;
    sc->animToPos = toPos;
    sc->animFromSwell = sc->lensSwell;
    sc->animToSwell = toSwell;
    sc->animPeak = swellPeak;
    sc->animSettle = settle;
    sc->animOvershoot = overshoot;
    sc->animMs = ms;
    sc->animStart = GetTickCount64();
    sc->lensActive = true;
    SetTimer(sc->hwnd, kSegTimer, 12, nullptr);
    InvalidateRect(sc->hwnd, nullptr, FALSE);
}

void SegSlideTo(SegControl* sc, int target) {
    if (!sc) return;
    if (target < 0) target = 0;
    if (target > sc->count - 1) target = sc->count - 1;
    const bool changed = (target != *sc->value);
    SegStartAnim(sc, (float)target, 0.0f, 1.0f, 320, true, true);
    if (changed) {
        *sc->value = target;
        SegNotify(sc);
    }
}

void SegFinishDrag(SegControl* sc, int localX, bool canceled) {
    sc->dragging = false;
    int target = canceled ? *sc->value : SegSlotFromX(sc, localX);
    if (target < 0) target = 0;
    if (target > sc->count - 1) target = sc->count - 1;
    sc->lensActive = true;
    if (target != *sc->value) {
        SegStartAnim(sc, (float)target, 0.0f, 0.0f, 240, true, false);
        *sc->value = target;
        SegNotify(sc);
    } else {
        SegStartAnim(sc, (float)target, 0.0f, 0.0f, 240, true, false);
    }
}

void PaintSeg(HDC hdc, SegControl* sc) {
    if (!sc || !sc->hwnd) return;
    RECT cr{};
    GetClientRect(sc->hwnd, &cr);
    PaintControlBackdrop(hdc, cr, sc->hwnd);
    const int W = cr.right - cr.left;
    const int H = cr.bottom - cr.top;
    if (W <= 0 || H <= 0) return;
    const int pad = SegPad();
    const int tx_i = pad, ty_i = pad;
    const int tw_i = W - pad * 2, th_i = H - pad * 2;
    if (tw_i <= 0 || th_i <= 0) return;

    const bool dk = g_dark_ui;
    int sel = *sc->value;
    if (sel < 0) sel = 0;
    if (sel > sc->count - 1) sel = sc->count - 1;
    const int inset = S(3);
    const float tx = (float)tx_i, ty = (float)ty_i, tw = (float)tw_i, th = (float)th_i;
    const float r = th * 0.5f;
    const float slot_w = tw / (float)sc->count;
    const float base_w = slot_w - (float)inset * 2.0f;
    const float base_h = th - (float)inset * 2.0f;
    const float pos = sc->pillPos;
    const float cx = tx + slot_w * (pos + 0.5f);
    const float cy = ty + th * 0.5f;
    const float swell = (std::max)(0.0f, (std::min)(1.10f, sc->lensSwell));
    float lens_w = base_w, lens_h = base_h;
    if (sc->lensActive) {
        lens_w = base_w * (1.0f + 0.12f * swell);
        lens_h = base_h * (1.0f + 0.35f * swell);
    }
    const float lens_x = cx - lens_w * 0.5f;
    const float lens_y = cy - lens_h * 0.5f;

    if (GdiplusToken()) {
        Gdiplus::Graphics g(hdc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
        g.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);

        // 轨道：半透明中性胶囊 + 细边
        {
            Gdiplus::GraphicsPath tp;
            AddRoundRect(tp, Gdiplus::RectF(tx, ty, tw, th), r);
            Gdiplus::SolidBrush tb(dk ? Gdiplus::Color(22, 255, 255, 255)
                                      : Gdiplus::Color(16, 15, 23, 42));
            g.FillPath(&tb, &tp);
            Gdiplus::Pen edge(dk ? Gdiplus::Color(34, 255, 255, 255)
                                 : Gdiplus::Color(26, 255, 255, 255), 1.0f);
            Gdiplus::GraphicsPath ep;
            AddRoundRect(ep, Gdiplus::RectF(tx + 0.6f, ty + 0.6f, tw - 1.2f, th - 1.2f),
                         (std::max)(0.0f, r - 0.6f));
            g.DrawPath(&edge, &ep);
        }

        // 静止时是瓷白 / 深灰胶囊；按压、拖动、切换时换成玻璃透镜。
        if (!sc->lensActive && base_w > 0.0f && base_h > 0.0f)
            DrawTabFlatPill(g, lens_x, lens_y, lens_w, lens_h, base_h * 0.5f, dk);

        const COLORREF ink = dk ? RGB(255, 255, 255) : RGB(23, 23, 23);
        const COLORREF muted = dk ? RGB(160, 160, 166) : RGB(115, 115, 115);
        for (int i = 0; i < sc->count; ++i) {
            const float slot_cx = tx + slot_w * ((float)i + 0.5f);
            const int text_w = MeasureText(hdc, g_font_section, sc->labels[i]);
            bool lit = false;
            if (sc->lensActive) {
                const float l0 = slot_cx - (float)text_w * 0.5f;
                const float l1 = slot_cx + (float)text_w * 0.5f;
                const float overlap = (std::min)(lens_x + lens_w, l1) -
                                      (std::max)(lens_x, l0);
                lit = overlap > (float)text_w * 0.45f;
            } else {
                lit = (i == sel) || (!sc->pressed && i == sc->hover);
            }
            DrawTextIn(hdc, g_font_section, lit ? ink : muted,
                       (int)(tx + slot_w * (float)i), (int)ty, (int)slot_w, (int)th,
                       sc->labels[i], DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }

        if (sc->lensActive) {
            g.Flush(Gdiplus::FlushIntentionSync);
            HdcSnapshot24 snap;
            if (CaptureHdc24(hdc, 0, 0, W, H, snap))
                DrawTabGlassLens(g, snap, lens_x, lens_y, lens_w, lens_h,
                                 lens_h * 0.5f, swell,
                                 sc->dragging ? sc->pointerX : -1.0f, dk);
        }

        if (sc->keyboardFocus && GetFocus() == sc->hwnd &&
            base_w > 0.0f && base_h > 0.0f) {
            const float fx = tx + (float)inset + (float)sel * slot_w;
            const float fy = ty + (float)inset;
            Gdiplus::Pen fp(Gdiplus::Color(dk ? 210 : 180, 50, 145, 255),
                            (Gdiplus::REAL)(std::max)(1.5f, (float)S(2)));
            Gdiplus::GraphicsPath fr;
            AddRoundRect(fr, Gdiplus::RectF(fx - 1.5f, fy - 1.5f,
                                            base_w + 3.0f, base_h + 3.0f),
                         base_h * 0.5f + 1.5f);
            g.DrawPath(&fp, &fr);
        }
    }
}

LRESULT CALLBACK SegWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    SegControl* sc = (SegControl*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    switch (msg) {
    case WM_CREATE: {
        CREATESTRUCTW* cs = (CREATESTRUCTW*)lp;
        sc = (SegControl*)cs->lpCreateParams;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)sc);
        if (sc) {
            sc->hwnd = hwnd;
            sc->pillPos = (float)(*sc->value);
        }
        return 0;
    }
    case WM_DESTROY:
        KillTimer(hwnd, kSegTimer);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps{};
        HDC dc = BeginPaint(hwnd, &ps);
        RECT cr{};
        GetClientRect(hwnd, &cr);
        const int w = cr.right - cr.left, h = cr.bottom - cr.top;
        if (w > 0 && h > 0) {
            HDC mem = CreateCompatibleDC(dc);
            HBITMAP bmp = CreateCompatibleBitmap(dc, w, h);
            HGDIOBJ old = SelectObject(mem, bmp);
            PaintSeg(mem, sc);
            BitBlt(dc, 0, 0, w, h, mem, 0, 0, SRCCOPY);
            SelectObject(mem, old);
            DeleteObject(bmp);
            DeleteDC(mem);
        }
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_GETDLGCODE:
        return DLGC_WANTARROWS;
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT) {
            SetCursor(LoadCursorW(nullptr, IDC_HAND));
            return TRUE;
        }
        break;
    case WM_TIMER:
        if (wp != kSegTimer) break;
        if (!sc || !sc->animActive) {
            KillTimer(hwnd, kSegTimer);
            return 0;
        }
        {
            const double a = (double)(GetTickCount64() - sc->animStart) /
                             (double)(std::max)(1, sc->animMs);
            const float t = (float)(a < 0.0 ? 0.0 : (a > 1.0 ? 1.0 : a));
            float e;
            if (sc->animOvershoot) {
                const float c1 = 0.85f;
                const float c3 = c1 + 1.0f;
                const float u = t - 1.0f;
                e = 1.0f + c3 * u * u * u + c1 * u * u;
            } else {
                const float inv = 1.0f - t;
                e = 1.0f - inv * inv * inv;
            }
            sc->pillPos = sc->animFromPos + (sc->animToPos - sc->animFromPos) * e;
            float sw = sc->animFromSwell +
                       (sc->animToSwell - sc->animFromSwell) * t +
                       sc->animPeak * sin(3.14159265f * t);
            if (sw < 0.0f) sw = 0.0f;
            if (sw > 1.10f) sw = 1.10f;
            sc->lensSwell = sw;
            if (t >= 1.0f) {
                sc->pillPos = sc->animToPos;
                sc->lensSwell = sc->animToSwell;
                sc->animActive = false;
                if (sc->animSettle) {
                    sc->lensActive = false;
                    sc->lensSwell = 0.0f;
                    int v = *sc->value;
                    if (v < 0) v = 0;
                    if (v > sc->count - 1) v = sc->count - 1;
                    sc->pillPos = (float)v;
                }
                KillTimer(hwnd, kSegTimer);
            }
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    case WM_MOUSEMOVE: {
        if (!sc) return 0;
        const int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        sc->pointerX = (float)x;
        if (sc->pressed) {
            if (!sc->moved && std::abs(x - sc->downX) >= S(4)) {
                sc->moved = true;
                sc->dragging = true;
                sc->lensActive = true;
                sc->animActive = false;
                KillTimer(hwnd, kSegTimer);
                sc->pillPos = SegDragPos(sc, x);
                sc->lensSwell = 1.0f;
                sc->hover = -1;
                InvalidateRect(hwnd, nullptr, FALSE);
            } else if (sc->dragging) {
                sc->pillPos = SegDragPos(sc, x);
                sc->lensSwell = 1.0f;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        TRACKMOUSEEVENT tme{ sizeof(tme), TME_LEAVE, hwnd, 0 };
        TrackMouseEvent(&tme);
        const int slot = SegSlotAt(sc, x, y);
        if (slot != sc->hover) {
            sc->hover = slot;
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        if (sc && !sc->pressed && sc->hover != -1) {
            sc->hover = -1;
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    case WM_LBUTTONDOWN: {
        if (!sc) return 0;
        const int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        const int slot = SegSlotAt(sc, x, y);
        if (slot < 0) return 0;
        SetFocus(hwnd);
        sc->keyboardFocus = false;
        SetCapture(hwnd);
        sc->pressed = true;
        sc->moved = false;
        sc->dragging = false;
        sc->downX = x;
        sc->pointerX = (float)x;
        sc->hover = slot;
        if (slot == *sc->value) {
            if (sc->animActive) KillTimer(hwnd, kSegTimer);
            sc->animActive = false;
            sc->lensActive = true;
            sc->pillPos = (float)(*sc->value);
            sc->lensSwell = 0.0f;
            SegStartAnim(sc, (float)(*sc->value), 1.0f, 0.0f, 130, false, false);
        }
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    case WM_LBUTTONUP: {
        if (!sc || !sc->pressed) return 0;
        const int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        const bool wasDragging = sc->dragging;
        sc->pressed = false;
        sc->dragging = false;
        if (GetCapture() == hwnd) ReleaseCapture();
        if (wasDragging) {
            SegFinishDrag(sc, x, false);
            return 0;
        }
        int target = SegSlotAt(sc, x, y);
        if (target < 0) target = *sc->value;
        if (target != *sc->value) {
            SegSlideTo(sc, target);
        } else {
            sc->lensActive = true;
            SegStartAnim(sc, (float)(*sc->value), 0.0f, 0.0f, 150, true, false);
        }
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    case WM_CAPTURECHANGED:
        if (sc && (HWND)lp != hwnd && (sc->pressed || sc->dragging)) {
            const bool wasDragging = sc->dragging;
            sc->pressed = false;
            sc->dragging = false;
            sc->hover = -1;
            if (wasDragging)
                SegFinishDrag(sc, (int)sc->pointerX, true);
            else if (sc->lensActive)
                SegStartAnim(sc, (float)(*sc->value), 0.0f, 0.0f, 150, true, false);
            else
                InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    case WM_KEYDOWN: {
        if (!sc) return 0;
        const int cur = (std::min)((std::max)(*sc->value, 0), sc->count - 1);
        int next = cur;
        if (wp == VK_LEFT) next = (std::max)(0, cur - 1);
        else if (wp == VK_RIGHT) next = (std::min)(sc->count - 1, cur + 1);
        else if (wp == VK_HOME) next = 0;
        else if (wp == VK_END) next = sc->count - 1;
        sc->keyboardFocus = true;
        if (next != cur) {
            sc->lensActive = true;
            SegSlideTo(sc, next);
        } else {
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// ---- 开关：干净的纯色胶囊轨道 + 纯白长胶囊滑钮（仅柔和投影） ----

void DrawSwitch(HDC dc, int x, int y, int w, int h, bool on, float pos = -1.0f,
                float press = 0.0f) {
    if (!GdiplusToken()) return;
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
    const bool dk = g_dark_ui;

    float t = (pos < 0.0f) ? (on ? 1.0f : 0.0f) : pos;
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    float pr = press;
    if (pr < 0.0f) pr = 0.0f;
    if (pr > 1.0f) pr = 1.0f;

    auto mix = [](const Gdiplus::Color& a, const Gdiplus::Color& b, float k) -> Gdiplus::Color {
        auto ch = [k](BYTE va, BYTE vb) -> BYTE {
            return (BYTE)((float)va + ((float)vb - (float)va) * k + 0.5f);
        };
        return Gdiplus::Color(ch(a.GetA(), b.GetA()), ch(a.GetR(), b.GetR()),
                              ch(a.GetG(), b.GetG()), ch(a.GetB(), b.GetB()));
    };

    const float fx = (float)x, fy = (float)y, fw = (float)w, fh = (float)h;
    const float tr = fh * 0.5f;

    const Gdiplus::Color off_col = dk ? Gdiplus::Color(255, 78, 84, 100)
                                      : Gdiplus::Color(255, 214, 217, 222);
    const Gdiplus::Color on_col(255, 52, 120, 246);
    FillRoundRect(g, fx, fy, fw, fh, tr, mix(off_col, on_col, t));

    const float kw0 = fw * 0.591f;
    const float kh0 = fh * 0.85f;
    const float inset = fw * 0.033f;
    const float travel = fw - inset * 2.0f - kw0;
    const float scale = 1.0f + 0.13f * pr;
    const float kw = kw0 * scale;
    const float kh = kh0 * scale;
    const float center_x = fx + inset + kw0 * 0.5f + t * travel;
    const float center_y = fy + fh * 0.5f;
    const float kx = center_x - kw * 0.5f;
    const float ky = center_y - kh * 0.5f;
    const float kr = kh * 0.5f;

    const int sh_a = (int)((dk ? 58.0f : 40.0f) + 22.0f * pr + 0.5f);
    FillRoundRect(g, kx - 0.7f, ky + 1.2f, kw + 1.4f, kh + 1.0f, kr + 0.7f,
                  Gdiplus::Color((BYTE)(sh_a * 0.45f + 0.5f), 24, 34, 55));
    FillRoundRect(g, kx, ky + 1.0f, kw, kh, kr, Gdiplus::Color((BYTE)sh_a, 24, 34, 55));

    FillRoundRect(g, kx, ky, kw, kh, kr, Gdiplus::Color(255, 255, 255, 255));
}

// 输入框：半高胶囊圆角，内填与原生 EDIT 背景画刷一致的实色底，再叠细边、内高光和聚焦蓝边。
void DrawFieldBox(HDC dc, int x, int y, int w, int h, bool focused) {
    if (!GdiplusToken()) return;
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
    const float radius = (float)h * 0.5f;
    {
        Gdiplus::GraphicsPath fillp;
        AddRoundRect(fillp, Gdiplus::RectF((float)x + 0.55f, (float)y + 0.55f,
                                           (float)w - 1.1f, (float)h - 1.1f),
                     radius - 0.55f);
        Gdiplus::SolidBrush fill(Gp(FieldFillColor()));
        g.FillPath(&fill, &fillp);
    }
    if (focused) {
        Gdiplus::Pen glow(g_dark_ui ? Gdiplus::Color(76, 96, 165, 250)
                                    : Gdiplus::Color(58, 59, 130, 246), 3.0f);
        StrokeRoundRect(g, (float)x + 1.2f, (float)y + 1.2f,
                        (float)w - 2.4f, (float)h - 2.4f, radius - 1.2f, glow);
    }
    Gdiplus::Pen pen(focused ? Gp(AccentColor()) : Gp(InputBorderColor()), focused ? 1.5f : 1.1f);
    StrokeRoundRect(g, (float)x + 0.55f, (float)y + 0.55f,
                    (float)w - 1.1f, (float)h - 1.1f, radius - 0.55f, pen);
    Gdiplus::Pen gloss(g_dark_ui ? Gdiplus::Color(46, 255, 255, 255)
                                 : Gdiplus::Color(168, 255, 255, 255), 1.0f);
    StrokeRoundRect(g, (float)x + 1.65f, (float)y + 1.65f,
                    (float)w - 3.3f, (float)h - 3.3f, radius - 1.65f, gloss);
}

// 时间数值胶囊：两位数字 + 小号单位（「时」「分」）整体居中。
void DrawPartField(HDC dc, int x, int y, int w, int h, int value, const wchar_t* unit) {
    DrawFieldBox(dc, x, y, w, h, false);
    wchar_t num[8] = {};
    swprintf_s(num, L"%02d", value);
    const int nw = MeasureText(dc, g_font_section, num);
    const int uw = MeasureText(dc, g_font_small, unit);
    const int gap = S(3);
    const int total = nw + gap + uw;
    int tx = x + (w - total) / 2;
    DrawTextIn(dc, g_font_section, InkColor(), tx, y, nw + S(3), h, num,
               DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    DrawTextIn(dc, g_font_small, MutedColor(), tx + nw + gap, y, uw + S(3), h, unit,
               DT_LEFT | DT_VCENTER | DT_SINGLELINE);
}

HBRUSH g_field_bg_brush = nullptr;
COLORREF g_field_bg_brush_color = 0;
HBRUSH FieldBgBrush() {
    const COLORREF c = FieldFillColor();
    if (!g_field_bg_brush || g_field_bg_brush_color != c) {
        if (g_field_bg_brush) DeleteObject(g_field_bg_brush);
        g_field_bg_brush = CreateSolidBrush(c);
        g_field_bg_brush_color = c;
    }
    return g_field_bg_brush;
}

HBRUSH WhiteBrush() {
    static HBRUSH brush = CreateSolidBrush(RGB(255, 255, 255));
    return brush;
}

// ---- 开关交互 / 弹簧动画 ----

struct ToggleAnim {
    float pos = 0.0f, vel = 0.0f, target = 0.0f;
    float press = 0.0f, pressTarget = 0.0f;
    bool pressed = false, dragging = false;
    int downX = 0;
    float downPos = 0.0f;
};
ToggleAnim g_toggle;
ULONGLONG g_toggleLast = 0;

float ToggleTravelPx() { return (float)S(36) * 0.343f; }

void EnsureToggleTimer() {
    if (g_st && g_st->hDlg) SetTimer(g_st->hDlg, kToggleTimer, 12, nullptr);
}

void GetToggleVisual(bool on, float& pos, float& press) {
    const float want = on ? 1.0f : 0.0f;
    if (!g_toggle.pressed && !g_toggle.dragging) {
        if (std::fabs(g_toggle.target - want) > 0.001f) {
            g_toggle.target = want;
            if (std::fabs(g_toggle.pos - want) > 0.001f || std::fabs(g_toggle.vel) > 0.001f)
                EnsureToggleTimer();
        }
    }
    pos = g_toggle.pos;
    press = g_toggle.press;
}

void SwitchPressBegin(bool on, int x) {
    const float want = on ? 1.0f : 0.0f;
    g_toggle.pressed = true;
    g_toggle.dragging = false;
    g_toggle.downX = x;
    g_toggle.downPos = g_toggle.pos;
    g_toggle.pressTarget = 1.0f;
    g_toggle.vel = 0.0f;
    g_toggle.target = want;
    EnsureToggleTimer();
    if (g_st && g_st->hToggle) InvalidateRect(g_st->hToggle, nullptr, FALSE);
}

void SwitchPressMove(int x) {
    if (!g_toggle.pressed) return;
    const int dx = x - g_toggle.downX;
    if (!g_toggle.dragging && std::abs(dx) >= S(3)) g_toggle.dragging = true;
    if (!g_toggle.dragging) return;
    float np = g_toggle.downPos + (float)dx / ToggleTravelPx();
    if (np < 0.0f) np = 0.0f;
    if (np > 1.0f) np = 1.0f;
    g_toggle.pos = np;
    g_toggle.target = np;
    g_toggle.vel = 0.0f;
    if (g_st && g_st->hToggle) InvalidateRect(g_st->hToggle, nullptr, FALSE);
}

// 结束按压/拖拽：返回状态是否改变；newOn 为最终开关态。
bool SwitchPressEnd(bool canceled, bool currentOn, bool& newOn) {
    if (!g_toggle.pressed) {
        newOn = currentOn;
        return false;
    }
    g_toggle.pressed = false;
    g_toggle.pressTarget = 0.0f;
    if (g_toggle.dragging) {
        g_toggle.dragging = false;
        newOn = !canceled && g_toggle.pos >= 0.5f;
    } else {
        newOn = canceled ? currentOn : !currentOn;
    }
    g_toggle.target = newOn ? 1.0f : 0.0f;
    g_toggle.vel = 0.0f;
    EnsureToggleTimer();
    if (g_st && g_st->hToggle) InvalidateRect(g_st->hToggle, nullptr, FALSE);
    return newOn != currentOn;
}

// Ownerdraw 按钮不会保存 BS_AUTOCHECKBOX 那样的勾选状态：BM_SETCHECK/BM_GETCHECK
// 对 BS_OWNERDRAW 不起作用（读回来永远是未选中），必须用窗口属性自己记，
// 否则开关点/拖完总被读成「关」，滑块会自己弹回左边。
constexpr const wchar_t* kToggleProp = L"AutoTheme.ToggleState";

bool ToggleState(HWND button) {
    return button && GetPropW(button, kToggleProp) != nullptr;
}
void SetToggleState(HWND button, bool on) {
    if (!button) return;
    if (on) SetPropW(button, kToggleProp, (HANDLE)1);
    else RemovePropW(button, kToggleProp);
}
void ToggleOwnerButton(HWND button) {
    SetToggleState(button, !ToggleState(button));
}
bool ToggleSwitchHit(HWND hwnd, LPARAM lp) {
    RECT rc{};
    GetClientRect(hwnd, &rc);
    const int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
    const int sw = S(36);
    return x >= rc.right - sw - S(6) && y >= 0 && y < rc.bottom;
}

// ---- 文案 / 坐标 / 时段计算 ----

std::wstring CoordText(double value) {
    wchar_t buf[64] = {};
    swprintf_s(buf, L"%.6f", value);
    std::wstring s = buf;
    if (s.find(L'.') != std::wstring::npos) {
        while (!s.empty() && s.back() == L'0') s.pop_back();
        if (!s.empty() && s.back() == L'.') s.pop_back();
    }
    return s;
}

// 按坐标计算今日深色时段（日落到日出）
std::wstring DarkWindowText(double lat, double lon) {
    if (lat == 0 && lon == 0) return {};
    time_t t = time(nullptr);
    struct tm lt{};
    localtime_s(&lt, &t);
    SunTimes sun = ComputeSunTimes(lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday, lat, lon);
    if (!sun.valid) return L"无法计算日出日落";
    if (sun.polarNight) return L"深色时段：全天（极夜）";
    if (sun.polarDay) return L"深色时段：无（极昼）";
    return L"深色时段 " + ThemeConfigStore::FormatEpochClock(sun.sunset)
         + L" – " + ThemeConfigStore::FormatEpochClock(sun.sunrise);
}

bool ParseCoord(HWND edit, double lo, double hi, double& out) {
    wchar_t buf[64] = {};
    GetWindowTextW(edit, buf, 64);
    wchar_t* end = nullptr;
    double value = wcstod(buf, &end);
    if (end == buf) return false;   // 不改写输入，让用户自己修正
    while (*end == L' ' || *end == L'\t') ++end;
    if (*end != 0 || value < lo || value > hi) return false;
    out = value;
    return true;
}

void ComputeSolarInfo(DlgState* st) {
    if (!st) return;
    if (st->locating) {
        st->solarLine1 = L"正在定位…";
        st->solarLine2.clear();
        return;
    }
    wchar_t lat[32] = {}, lon[32] = {};
    if (st->hEditLat) GetWindowTextW(st->hEditLat, lat, 32);
    if (st->hEditLon) GetWindowTextW(st->hEditLon, lon, 32);
    double la = wcstod(lat, nullptr);
    double lo = wcstod(lon, nullptr);
    const std::wstring dark = DarkWindowText(la, lo);
    if (st->autoLocate) {
        if (la == 0 && lo == 0) {
            st->solarLine1 = L"勾选后自动获取位置";
            st->solarLine2.clear();
        } else {
            ThemeConfig cfg = ThemeConfigStore::Instance().Get();
            const std::wstring& city = st->located ? st->locCity : cfg.city;
            std::wstring text = L"已定位：";
            if (!city.empty()) text += city + L" · ";
            text += lat;
            text += L", ";
            text += lon;
            st->solarLine1 = text;
            st->solarLine2 = dark;
        }
    } else {
        st->solarLine1 = dark.empty() ? L"填写所在经纬度，北纬/东经为正" : dark;
        st->solarLine2.clear();
    }
}

void RefreshStatusHint(DlgState* st) {
    if (!st) return;
    if (st->mode == 0) {
        st->status = L"深色时段 " + ThemeConfigStore::FormatTime(st->darkStart)
                   + L" – " + ThemeConfigStore::FormatTime(st->darkEnd);
    } else if (st->mode == 1) {
        st->status = L"日出后切换为浅色，日落时切换为深色";
    } else {
        if (st->clickAction == 1)      st->status = L"仅手动切换：单击任务栏主题项";
        else if (st->clickAction == 2) st->status = L"仅手动切换：双击任务栏主题项";
        else                           st->status = L"仅手动切换：右键菜单";
    }
    st->statusKind = 0;
}

void SetError(DlgState* st, const wchar_t* text) {
    if (!st) return;
    st->status = text ? text : L"";
    st->statusKind = 1;
    if (st->hDlg) InvalidateRect(st->hDlg, nullptr, FALSE);
}

void UpdateUiState(DlgState* st) {
    if (!st || !st->uiReady) return;
    const bool fixed = (st->mode == 0);
    const bool solar = (st->mode == 1);

    for (int i = 0; i < 2; ++i) {
        if (st->hHourDec[i]) ShowWindow(st->hHourDec[i], fixed ? SW_SHOW : SW_HIDE);
        if (st->hHourInc[i]) ShowWindow(st->hHourInc[i], fixed ? SW_SHOW : SW_HIDE);
        if (st->hMinDec[i]) ShowWindow(st->hMinDec[i], fixed ? SW_SHOW : SW_HIDE);
        if (st->hMinInc[i]) ShowWindow(st->hMinInc[i], fixed ? SW_SHOW : SW_HIDE);
    }
    if (st->hToggle) ShowWindow(st->hToggle, solar ? SW_SHOW : SW_HIDE);
    if (st->hEditLat) ShowWindow(st->hEditLat, solar ? SW_SHOW : SW_HIDE);
    if (st->hEditLon) ShowWindow(st->hEditLon, solar ? SW_SHOW : SW_HIDE);
    if (st->hEditLat) EnableWindow(st->hEditLat, solar && !st->autoLocate);
    if (st->hEditLon) EnableWindow(st->hEditLon, solar && !st->autoLocate);

    ComputeSolarInfo(st);
    RefreshStatusHint(st);
    if (st->hDlg) InvalidateRect(st->hDlg, nullptr, FALSE);
    if (st->hToggle) InvalidateRect(st->hToggle, nullptr, FALSE);
}

bool TryLocate(DlgState* st, HWND hWnd) {
    if (!st) return false;
    st->locating = true;
    st->status = L"正在定位…";
    st->statusKind = 0;
    ComputeSolarInfo(st);
    if (hWnd) {
        InvalidateRect(hWnd, nullptr, FALSE);
        UpdateWindow(hWnd);
    }
    HCURSOR oldCursor = SetCursor(LoadCursorW(NULL, IDC_WAIT));
    LocationResult loc = LocateByIp();
    SetCursor(oldCursor);
    st->locating = false;

    if (!loc.ok) {
        st->status = loc.error.empty() ? L"定位失败，可手动填写经纬度" : loc.error;
        st->statusKind = 1;
        ComputeSolarInfo(st);
        if (hWnd) {
            InvalidateRect(hWnd, nullptr, FALSE);
            UpdateWindow(hWnd);
        }
        return false;
    }

    st->located = true;
    st->locLat = loc.lat;
    st->locLon = loc.lon;
    st->locCity = loc.city;
    st->locTime = (long long)time(nullptr);
    SetWindowTextW(st->hEditLat, CoordText(loc.lat).c_str());
    SetWindowTextW(st->hEditLon, CoordText(loc.lon).c_str());
    UpdateUiState(st);
    if (hWnd) UpdateWindow(hWnd);
    return true;
}

bool SaveFromDialog(DlgState* st, HWND hWnd) {
    ThemeConfig old = ThemeConfigStore::Instance().Get();
    ThemeConfig cfg = old;

    int mode = st->mode;
    if (mode < 0 || mode > 2) mode = 0;
    cfg.mode = mode;
    cfg.uiTheme = (st->uiTheme < 0 || st->uiTheme > 2) ? 0 : st->uiTheme;

    if (mode == 0) {
        cfg.darkStartMin = st->darkStart;
        cfg.darkEndMin = st->darkEnd;
        if (cfg.darkStartMin == cfg.darkEndMin) {
            SetError(st, L"开始和结束时间不能相同");
            return false;
        }
    }

    cfg.autoLocate = st->autoLocate;
    int clickAction = st->clickAction;
    if (clickAction < 0 || clickAction > 2) clickAction = 1;
    cfg.clickAction = clickAction;

    if (mode == 1) {
        if (cfg.autoLocate) {
            if (!st->located && old.lat == 0 && old.lon == 0) {
                if (!TryLocate(st, hWnd)) return false;
            }
            if (st->located) {
                cfg.lat = st->locLat;
                cfg.lon = st->locLon;
                cfg.city = st->locCity;
                cfg.locateTime = st->locTime;
            } else if (!old.autoLocate) {
                cfg.locateTime = 0;   // 沿用手动坐标兜底，后台重新定位
                cfg.city.clear();
            }
        } else {
            double lat = 0, lon = 0;
            if (!ParseCoord(st->hEditLat, -90, 90, lat) ||
                !ParseCoord(st->hEditLon, -180, 180, lon)) {
                SetError(st, L"经纬度格式或范围不正确");
                return false;
            }
            if (lat == 0 && lon == 0) {
                SetError(st, L"请填写有效的经纬度");
                return false;
            }
            if (lat != old.lat || lon != old.lon || old.autoLocate) {
                cfg.city.clear();
                cfg.locateTime = 0;
            }
            cfg.lat = lat;
            cfg.lon = lon;
        }
    }

    ThemeConfigStore::Instance().Save(cfg);
    if (st->plugin) st->plugin->OnSettingsSaved();

    UpdateUiState(st);
    if (hWnd) InvalidateRect(hWnd, nullptr, FALSE);
    return true;
}

void ShowApplyFeedback(DlgState* st, HWND hDlg) {
    if (!st) return;
    st->applyFeedback = true;
    if (st->hBtnApply) {
        SetWindowTextW(st->hBtnApply, L"已应用");
        InvalidateRect(st->hBtnApply, nullptr, FALSE);
    }
    if (hDlg) SetTimer(hDlg, kApplyTimer, kApplyFeedbackMs, nullptr);
}

// ---- 对话框底层 / 整体绘制 ----

void PaintDialogChrome(HDC dc, int w, int h, int ox, int oy) {
    if (!GdiplusToken()) return;
    const Layout& L = g_lay;
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);

    const float dw = (float)L.w;
    const float dh = (float)L.h;
    if (dw <= 0.0f || dh <= 0.0f) {
        Gdiplus::SolidBrush bg(Gp(DialogBgColor()));
        g.FillRectangle(&bg, 0, 0, w, h);
    } else {
        const bool dk = g_dark_ui;
        Gdiplus::LinearGradientBrush bg(
            Gdiplus::PointF((float)ox, (float)oy),
            Gdiplus::PointF((float)ox + dw, (float)oy + dh),
            dk ? Gdiplus::Color(255, 8, 12, 24) : Gdiplus::Color(255, 216, 236, 255),
            dk ? Gdiplus::Color(255, 24, 16, 46) : Gdiplus::Color(255, 241, 229, 255));
        g.FillRectangle(&bg, 0, 0, w, h);

        if (dk) {
            FillGlassBlob(g, (float)ox + dw * 0.10f, (float)oy + dh * 0.06f,
                          dw * 0.50f, dh * 0.42f, Gdiplus::Color(172, 30, 92, 255));
            FillGlassBlob(g, (float)ox + dw * 0.94f, (float)oy + dh * 0.12f,
                          dw * 0.44f, dh * 0.38f, Gdiplus::Color(138, 128, 76, 255));
            FillGlassBlob(g, (float)ox + dw * 0.14f, (float)oy + dh * 0.96f,
                          dw * 0.54f, dh * 0.44f, Gdiplus::Color(122, 16, 186, 212));
            FillGlassBlob(g, (float)ox + dw * 0.90f, (float)oy + dh * 0.84f,
                          dw * 0.48f, dh * 0.42f, Gdiplus::Color(96, 236, 72, 142));
            FillGlassBlob(g, (float)ox + dw * 0.56f, (float)oy + dh * 0.02f,
                          dw * 0.34f, dh * 0.22f, Gdiplus::Color(48, 245, 176, 96));
            FillGlassBlob(g, (float)ox + dw * 0.50f, (float)oy + dh * 0.52f,
                          dw * 0.40f, dh * 0.34f, Gdiplus::Color(26, 120, 170, 255));
        } else {
            FillGlassBlob(g, (float)ox + dw * 0.10f, (float)oy + dh * 0.06f,
                          dw * 0.50f, dh * 0.42f, Gdiplus::Color(180, 68, 148, 255));
            FillGlassBlob(g, (float)ox + dw * 0.94f, (float)oy + dh * 0.12f,
                          dw * 0.44f, dh * 0.38f, Gdiplus::Color(148, 146, 122, 255));
            FillGlassBlob(g, (float)ox + dw * 0.14f, (float)oy + dh * 0.96f,
                          dw * 0.54f, dh * 0.44f, Gdiplus::Color(148, 42, 214, 214));
            FillGlassBlob(g, (float)ox + dw * 0.90f, (float)oy + dh * 0.84f,
                          dw * 0.48f, dh * 0.42f, Gdiplus::Color(112, 255, 126, 172));
            FillGlassBlob(g, (float)ox + dw * 0.56f, (float)oy + dh * 0.02f,
                          dw * 0.34f, dh * 0.22f, Gdiplus::Color(76, 255, 222, 160));
            FillGlassBlob(g, (float)ox + dw * 0.50f, (float)oy + dh * 0.52f,
                          dw * 0.40f, dh * 0.34f, Gdiplus::Color(42, 255, 255, 255));
        }
    }

    // 顶部液态玻璃标题栏：延续整窗极光渐变，只叠一层很淡的玻璃高光。
    if (L.title_h > 0 && dw > 0.0f && dh > 0.0f) {
        Gdiplus::RectF th_rc((float)ox, (float)oy, dw, (float)L.title_h);
        Gdiplus::LinearGradientBrush th_hl(
            th_rc,
            g_dark_ui ? Gdiplus::Color(34, 255, 255, 255) : Gdiplus::Color(96, 255, 255, 255),
            Gdiplus::Color(0, 255, 255, 255), 90.0f);
        g.FillRectangle(&th_hl, th_rc);
    }

    DrawCard(g, ox + L.card_x, oy + L.card_y, L.card_w, L.card_h, S(16), true);
    DrawSubCard(g, ox + L.panel_x, oy + L.panel_y, L.panel_w, L.panel_h, S(12));
}

// 自绘控件通用铺底：把控件矩形位置下方的真实底图（底色/卡片/子卡片）重画一遍。
void PaintControlBackdrop(HDC hdc, const RECT& rc, HWND ctl) {
    const int w = rc.right - rc.left;
    const int h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) return;
    if (g_lay.w <= 0) {
        FillRect(hdc, &rc, (HBRUSH)GetStockObject(WHITE_BRUSH));
        return;
    }
    int left = 0, top = 0;
    if (ctl) {
        RECT wr{};
        GetWindowRect(ctl, &wr);
        POINT pt{ wr.left, wr.top };
        MapWindowPoints(HWND_DESKTOP, GetParent(ctl), &pt, 1);
        left = pt.x;
        top = pt.y;
    }
    HDC mem = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
    HGDIOBJ old = SelectObject(mem, bmp);
    PaintDialogChrome(mem, w, h, -left, -top);
    BitBlt(hdc, rc.left, rc.top, w, h, mem, 0, 0, SRCCOPY);
    SelectObject(mem, old);
    DeleteObject(bmp);
    DeleteDC(mem);
}

void PaintAll(HWND hDlg, HDC dc, int w, int h) {
    DlgState* st = g_st;
    if (!st || !g_font_base) return;
    const Layout& L = g_lay;

    PaintDialogChrome(dc, w, h, 0, 0);

    // 自绘标题栏文字
    DrawTextIn(dc, g_font_title, InkColor(), L.margin, 0,
               L.close_x - L.margin - S(8), L.title_h, L"自动深浅色",
               DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    // 模式区
    DrawTextIn(dc, g_font_section, Ink2Color(), L.content_x, L.sec1_title_y,
               L.content_w, S(22), L"切换模式",
               DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    HWND focus = GetFocus();
    if (st->mode == 0) {
        const int hours[2] = { st->darkStart / 60, st->darkEnd / 60 };
        const int mins[2] = { st->darkStart % 60, st->darkEnd % 60 };
        const wchar_t* labels[2] = { L"深色开始", L"深色结束" };
        for (int i = 0; i < 2; ++i) {
            DrawTextIn(dc, g_font_base, Ink2Color(), L.panel_x + S(18), L.row_top[i],
                       S(90), L.row_h, labels[i],
                       DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            const int fy = L.row_top[i] + S(1);
            DrawPartField(dc, L.h_field_x, fy, L.part_field_w, L.part_field_h, hours[i], L"时");
            DrawPartField(dc, L.m_field_x, fy, L.part_field_w, L.part_field_h, mins[i], L"分");
        }
        DrawTextIn(dc, g_font_small, MutedColor(), L.panel_x + S(18), L.fixed_hint_y,
                   L.panel_w - S(36), S(18),
                   L"按 − / + 分别调整时与分：时 1 小时一档，分 5 分钟一档",
                   DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    } else if (st->mode == 1) {
        DrawTextIn(dc, g_font_base, Ink2Color(), L.lat_lbl_x, L.coord_y,
                   L.lat_lbl_w, L.coord_h, L"纬度",
                   DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        DrawFieldBox(dc, L.lat_field_x, L.coord_y, L.coord_w, L.coord_h,
                     focus == st->hEditLat);
        DrawTextIn(dc, g_font_base, Ink2Color(), L.lon_lbl_x, L.coord_y,
                   L.lon_lbl_w, L.coord_h, L"经度",
                   DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        DrawFieldBox(dc, L.lon_field_x, L.coord_y, L.coord_w, L.coord_h,
                     focus == st->hEditLon);
        if (!st->solarLine1.empty())
            DrawTextIn(dc, g_font_base, Ink2Color(), L.info_x, L.info_y,
                       L.info_w, L.info1_h, st->solarLine1.c_str(),
                       DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        if (!st->solarLine2.empty())
            DrawTextIn(dc, g_font_small, MutedColor(), L.info_x, L.info2_y,
                       L.info_w, L.info2_h, st->solarLine2.c_str(),
                       DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    } else {
        DrawTextIn(dc, g_font_section, Ink2Color(), L.panel_x, L.off_title_y,
                   L.panel_w, S(24), L"不会自动切换系统主题",
                   DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        DrawTextIn(dc, g_font_small, MutedColor(), L.panel_x, L.off_body_y,
                   L.panel_w, S(44),
                   L"仅保留任务栏主题项的手动切换，\r\n可在下方选择单击或双击切换。",
                   DT_CENTER | DT_TOP | DT_WORDBREAK);
    }

    // 任务栏交互区
    DrawTextIn(dc, g_font_section, Ink2Color(), L.content_x, L.sec2_title_y,
               L.content_w, S(22), L"任务栏交互",
               DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    // 状态 / 错误行
    COLORREF sc = MutedColor();
    if (st->statusKind == 1) sc = ErrorColor();
    else if (st->statusKind == 2) sc = OkColor();
    DrawTextIn(dc, g_font_small, sc, L.status_x, L.status_y, L.status_w, L.status_h,
               st->status.c_str(), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}

// ---- 按钮子类化（悬停 / 开关拖动） ----

LRESULT CALLBACK BtnProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_ERASEBKGND:
        return 1;
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
        InvalidateRect(hwnd, nullptr, FALSE);
        break;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
        if (GetDlgCtrlID(hwnd) == IDC_CHECK_AUTO) {
            if (ToggleSwitchHit(hwnd, lp)) {
                SetFocus(hwnd);
                SetCapture(hwnd);
                SwitchPressBegin(ToggleState(hwnd), GET_X_LPARAM(lp));
                return 0;
            }
        }
        break;
    case WM_MOUSEMOVE:
        if (g_toggle.pressed && GetCapture() == hwnd &&
            GetDlgCtrlID(hwnd) == IDC_CHECK_AUTO) {
            SwitchPressMove(GET_X_LPARAM(lp));
            return 0;
        }
        if (g_hover_btn != hwnd) {
            g_hover_btn = hwnd;
            InvalidateRect(hwnd, nullptr, FALSE);
            TRACKMOUSEEVENT tme{ sizeof(tme), TME_LEAVE, hwnd, 0 };
            TrackMouseEvent(&tme);
        }
        break;
    case WM_LBUTTONUP:
        if (g_toggle.pressed && GetCapture() == hwnd &&
            GetDlgCtrlID(hwnd) == IDC_CHECK_AUTO) {
            const bool cur = ToggleState(hwnd);
            bool newOn = cur;
            const bool changed = SwitchPressEnd(false, cur, newOn);
            if (GetCapture() == hwnd) ReleaseCapture();
            if (changed) {
                // 状态切换与定位统一走 WM_COMMAND，由对话框过程翻转勾选并处理副作用
                SendMessageW(GetParent(hwnd), WM_COMMAND,
                             MAKEWPARAM(GetDlgCtrlID(hwnd), BN_CLICKED), (LPARAM)hwnd);
            }
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        break;
    case WM_CAPTURECHANGED:
        if ((HWND)lp != hwnd && g_toggle.pressed && GetDlgCtrlID(hwnd) == IDC_CHECK_AUTO) {
            const bool cur = ToggleState(hwnd);
            bool newOn = cur;
            SwitchPressEnd(true, cur, newOn);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        break;
    case WM_MOUSELEAVE:
        if (g_hover_btn == hwnd) {
            g_hover_btn = nullptr;
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        break;
    }
    return g_origBtnProc ? CallWindowProcW(g_origBtnProc, hwnd, msg, wp, lp)
                         : DefWindowProcW(hwnd, msg, wp, lp);
}

// ---- 自绘按钮 / 开关 / 关闭按钮 ----

void PaintCloseButton(const DRAWITEMSTRUCT* dis) {
    HDC hdc = dis->hDC;
    RECT rc = dis->rcItem;
    PaintControlBackdrop(hdc, rc, dis->hwndItem);
    const bool hover = (g_hover_btn == dis->hwndItem);
    const bool pressed = (dis->itemState & ODS_SELECTED) != 0;
    if (GdiplusToken()) {
        Gdiplus::Graphics g(hdc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
        const float cw = (float)(rc.right - rc.left);
        const float ch = (float)(rc.bottom - rc.top);
        const float d = (float)Min2((int)cw, (int)ch) - (float)S(6);
        const float cx = (float)rc.left + cw * 0.5f;
        const float cy = (float)rc.top + ch * 0.5f;
        const Gdiplus::RectF circle(cx - d * 0.5f, cy - d * 0.5f, d, d);
        if (hover || pressed) {
            Gdiplus::Color top, bot, edge;
            if (g_dark_ui) {
                top = pressed ? Gdiplus::Color(242, 153, 27, 27)
                              : Gdiplus::Color(230, 220, 68, 68);
                bot = pressed ? Gdiplus::Color(238, 127, 29, 29)
                              : Gdiplus::Color(220, 180, 35, 35);
                edge = Gdiplus::Color(118, 255, 255, 255);
            } else {
                top = pressed ? Gdiplus::Color(242, 220, 38, 38)
                              : Gdiplus::Color(232, 246, 113, 113);
                bot = pressed ? Gdiplus::Color(238, 185, 28, 28)
                              : Gdiplus::Color(218, 234, 64, 64);
                edge = Gdiplus::Color(190, 255, 255, 255);
            }
            Gdiplus::GraphicsPath cp;
            AddRoundRect(cp, circle, d * 0.5f);
            Gdiplus::LinearGradientBrush fill(circle, top, bot, 90.0f);
            g.FillPath(&fill, &cp);
            g.SetClip(&cp);
            Gdiplus::LinearGradientBrush hl(
                Gdiplus::RectF(circle.X, circle.Y, d, d * 0.52f),
                Gdiplus::Color(g_dark_ui ? 56 : 96, 255, 255, 255),
                Gdiplus::Color(0, 255, 255, 255), 90.0f);
            g.FillRectangle(&hl, circle.X, circle.Y, d, d * 0.52f);
            g.ResetClip();
            Gdiplus::Pen ring(edge, 1.0f);
            g.DrawPath(&ring, &cp);
        }
        const float arm = d * 0.16f;
        Gdiplus::Pen mark((hover || pressed) ? Gdiplus::Color(255, 255, 255, 255)
                                             : Gp(MutedColor()),
                          (Gdiplus::REAL)Max2(2, S(2)));
        mark.SetStartCap(Gdiplus::LineCapRound);
        mark.SetEndCap(Gdiplus::LineCapRound);
        g.DrawLine(&mark, cx - arm, cy - arm, cx + arm, cy + arm);
        g.DrawLine(&mark, cx + arm, cy - arm, cx - arm, cy + arm);
    }
}

void PaintToggleButton(const DRAWITEMSTRUCT* dis) {
    HDC hdc = dis->hDC;
    RECT rc = dis->rcItem;
    PaintControlBackdrop(hdc, rc, dis->hwndItem);
    const bool on = ToggleState(dis->hwndItem);
    const bool disabled = (dis->itemState & ODS_DISABLED) != 0;
    const bool hover = (g_hover_btn == dis->hwndItem) && !disabled;
    wchar_t caption[128] = {};
    GetWindowTextW(dis->hwndItem, caption, 128);
    const int sw = S(36), sh = S(20);
    const int sx = rc.right - sw;
    DrawTextIn(hdc, g_font_base,
               disabled ? FaintColor() : (hover ? AccentDarkColor() : Ink2Color()),
               rc.left, rc.top, rc.right - rc.left - sw - S(8), rc.bottom - rc.top,
               caption, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    float sw_pos = 0.0f, sw_press = 0.0f;
    GetToggleVisual(on, sw_pos, sw_press);
    DrawSwitch(hdc, sx, rc.top + (rc.bottom - rc.top - sh) / 2, sw, sh, on, sw_pos, sw_press);
}

void PaintGlassButton(const DRAWITEMSTRUCT* dis, bool primary, bool accentSoft,
                      bool feedback) {
    HDC hdc = dis->hDC;
    RECT rc = dis->rcItem;
    const bool disabled = (dis->itemState & ODS_DISABLED) != 0;
    const bool hover = (g_hover_btn == dis->hwndItem) && !disabled;
    const bool pressed = (dis->itemState & ODS_SELECTED) != 0;

    PaintControlBackdrop(hdc, rc, dis->hwndItem);

    COLORREF txt;
    const bool dk = g_dark_ui;
    Gdiplus::Color cTop, cBot, cBorderTop, cBorderBot, cRimTop, cRimBot, cGloss, cDeep;
    if (disabled) {
        cTop = dk ? Gdiplus::Color(26, 255, 255, 255) : Gdiplus::Color(70, 255, 255, 255);
        cBot = dk ? Gdiplus::Color(14, 255, 255, 255) : Gdiplus::Color(38, 246, 250, 255);
        cBorderTop = cBorderBot = dk ? Gdiplus::Color(38, 255, 255, 255)
                                     : Gdiplus::Color(40, 60, 60, 67);
        cRimTop = cRimBot = Gdiplus::Color(0, 255, 255, 255);
        cGloss = Gdiplus::Color(0, 255, 255, 255);
        cDeep = Gdiplus::Color(0, 0, 0, 0);
        txt = dk ? FaintColor() : RGB(148, 163, 184);
    } else if (primary) {
        cTop = pressed ? Gdiplus::Color(244, 36, 132, 250)
                       : (hover ? Gdiplus::Color(248, 78, 172, 255)
                                : Gdiplus::Color(242, 52, 148, 255));
        cBot = pressed ? Gdiplus::Color(238, 0, 94, 216)
                       : (hover ? Gdiplus::Color(240, 8, 120, 242)
                                : Gdiplus::Color(236, 0, 102, 226));
        cBorderTop = Gdiplus::Color(150, 255, 255, 255);
        cBorderBot = Gdiplus::Color(70, 205, 232, 255);
        cRimTop = Gdiplus::Color(118, 255, 255, 255);
        cRimBot = Gdiplus::Color(38, 255, 255, 255);
        cGloss = Gdiplus::Color(88, 255, 255, 255);
        cDeep = Gdiplus::Color(28, 0, 42, 120);
        txt = RGB(255, 255, 255);
    } else if (accentSoft) {
        if (feedback) {
            cTop = hover ? Gdiplus::Color(244, 68, 220, 126) : Gdiplus::Color(240, 44, 204, 110);
            cBot = pressed ? Gdiplus::Color(238, 14, 150, 68) : Gdiplus::Color(234, 20, 165, 82);
            cBorderTop = Gdiplus::Color(145, 255, 255, 255);
            cBorderBot = Gdiplus::Color(68, 205, 255, 220);
            cRimTop = Gdiplus::Color(112, 255, 255, 255);
            cRimBot = Gdiplus::Color(34, 255, 255, 255);
            cGloss = Gdiplus::Color(82, 255, 255, 255);
            cDeep = Gdiplus::Color(24, 0, 80, 34);
            txt = RGB(255, 255, 255);
        } else {
            cTop = pressed ? Gdiplus::Color(232, 226, 232, 240)
                           : (hover ? Gdiplus::Color(250, 255, 255, 255)
                                    : Gdiplus::Color(240, 255, 255, 255));
            cBot = pressed ? Gdiplus::Color(220, 202, 212, 226)
                           : (hover ? Gdiplus::Color(232, 243, 248, 255)
                                    : Gdiplus::Color(214, 240, 247, 255));
            cBorderTop = Gdiplus::Color(90, 60, 60, 67);
            cBorderBot = Gdiplus::Color(64, 60, 60, 67);
            cRimTop = Gdiplus::Color(205, 255, 255, 255);
            cRimBot = Gdiplus::Color(105, 255, 255, 255);
            cGloss = Gdiplus::Color(116, 255, 255, 255);
            cDeep = Gdiplus::Color(24, 30, 41, 82);
            txt = RGB(23, 23, 23);
        }
    } else {
        if (dk) {
            cTop = pressed ? Gdiplus::Color(74, 255, 255, 255)
                           : (hover ? Gdiplus::Color(56, 255, 255, 255)
                                    : Gdiplus::Color(38, 255, 255, 255));
            cBot = pressed ? Gdiplus::Color(42, 255, 255, 255)
                           : (hover ? Gdiplus::Color(30, 255, 255, 255)
                                    : Gdiplus::Color(18, 255, 255, 255));
            cBorderTop = Gdiplus::Color(hover ? 112 : 72, 255, 255, 255);
            cBorderBot = Gdiplus::Color(hover ? 78 : 48, 255, 255, 255);
            cRimTop = Gdiplus::Color(hover ? 162 : 128, 255, 255, 255);
            cRimBot = Gdiplus::Color(hover ? 74 : 52, 190, 225, 255);
            cGloss = Gdiplus::Color(hover ? 58 : 42, 255, 255, 255);
            cDeep = Gdiplus::Color(34, 0, 0, 0);
            txt = RGB(255, 255, 255);
        } else {
            cTop = pressed ? Gdiplus::Color(190, 255, 255, 255)
                           : (hover ? Gdiplus::Color(170, 255, 255, 255)
                                    : Gdiplus::Color(132, 255, 255, 255));
            cBot = pressed ? Gdiplus::Color(116, 242, 249, 255)
                           : (hover ? Gdiplus::Color(108, 243, 250, 255)
                                    : Gdiplus::Color(72, 242, 248, 255));
            cBorderTop = Gdiplus::Color(hover ? 92 : 52, 60, 60, 67);
            cBorderBot = Gdiplus::Color(hover ? 66 : 34, 60, 60, 67);
            cRimTop = Gdiplus::Color(hover ? 230 : 186, 255, 255, 255);
            cRimBot = Gdiplus::Color(hover ? 128 : 86, 168, 220, 255);
            cGloss = Gdiplus::Color(hover ? 108 : 88, 255, 255, 255);
            cDeep = Gdiplus::Color(18, 20, 36, 78);
            txt = RGB(23, 23, 23);
        }
    }

    if (GdiplusToken()) {
        Gdiplus::Graphics g(hdc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
        const float bx = (float)rc.left + 0.5f;
        const float by = (float)rc.top + 0.5f;
        const float bw = (float)(rc.right - rc.left) - 1.0f;
        const float bh = (float)(rc.bottom - rc.top) - 1.0f;
        const float br = bh * 0.5f;

        auto fill_ring = [&](const Gdiplus::RectF& outer_r, float outer_rad,
                             float inset, const Gdiplus::Color& top,
                             const Gdiplus::Color& bot) {
            const Gdiplus::RectF inner_r(outer_r.X + inset, outer_r.Y + inset,
                                         outer_r.Width - inset * 2.0f,
                                         outer_r.Height - inset * 2.0f);
            if (inner_r.Width <= 0.0f || inner_r.Height <= 0.0f) return;
            Gdiplus::GraphicsPath ring;
            ring.SetFillMode(Gdiplus::FillModeAlternate);
            AddRoundRect(ring, outer_r, outer_rad);
            AddRoundRect(ring, inner_r, (std::max)(0.0f, outer_rad - inset));
            Gdiplus::LinearGradientBrush rb(Gdiplus::RectF(bx, by, bw, bh), top, bot, 90.0f);
            g.FillPath(&rb, &ring);
        };

        if (!disabled) {
            const Gdiplus::Color sh = primary
                ? Gdiplus::Color(hover ? 42 : 26, 0, 90, 220)
                : (dk ? Gdiplus::Color(pressed ? 16 : 34, 0, 0, 0)
                      : Gdiplus::Color(pressed ? 10 : (hover ? 24 : 16), 30, 41, 82));
            FillRoundRect(g, bx, by + 1.0f, bw, bh, br, sh);
        }

        const Gdiplus::RectF body_rc(bx + 1.0f, by + 1.0f, bw - 2.0f, bh - 2.0f);
        const float body_br = br - 1.0f;
        Gdiplus::GraphicsPath bp;
        AddRoundRect(bp, body_rc, body_br);

        Gdiplus::LinearGradientBrush body(body_rc, cTop, cBot, 90.0f);
        g.FillPath(&body, &bp);

        if (!disabled) {
            g.SetClip(&bp);
            Gdiplus::LinearGradientBrush hl(
                Gdiplus::RectF(bx, by, bw, bh * 0.50f), cGloss,
                Gdiplus::Color(0, 255, 255, 255), 90.0f);
            g.FillRectangle(&hl, bx, by, bw, bh * 0.50f);
            const float deep_y = by + bh * 0.72f;
            Gdiplus::LinearGradientBrush deep(
                Gdiplus::RectF(bx, deep_y, bw, bh * 0.28f),
                Gdiplus::Color(0, cDeep.GetR(), cDeep.GetG(), cDeep.GetB()),
                cDeep, 90.0f);
            g.FillRectangle(&deep, bx, deep_y, bw, bh * 0.28f);
            g.ResetClip();
        }

        if (!disabled)
            fill_ring(body_rc, body_br, 2.0f, cRimTop, cRimBot);

        fill_ring(Gdiplus::RectF(bx, by, bw, bh), br, 1.0f, cBorderTop, cBorderBot);

        if (pressed && !disabled)
            FillRoundRect(g, body_rc.X + 2.0f, body_rc.Y + 2.0f,
                          body_rc.Width - 4.0f, body_rc.Height - 4.0f,
                          (std::max)(0.0f, body_br - 2.0f),
                          Gdiplus::Color(22, 255, 255, 255));
    }

    wchar_t caption[64] = {};
    GetWindowTextW(dis->hwndItem, caption, 64);
    DrawTextIn(hdc, g_font_section, txt, rc.left, rc.top, rc.right - rc.left,
               rc.bottom - rc.top, caption, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

void ApplyAutoLocateToggle(HWND hDlg, HWND btn) {
    DlgState* st = g_st;
    if (!st) return;
    st->autoLocate = ToggleState(btn);
    UpdateUiState(st);
    // 放在 UpdateUiState 之后：定位失败时的错误提示才不会被重新刷成默认提示
    if (st->autoLocate && st->mode == 1) TryLocate(st, hDlg);
    if (btn) InvalidateRect(btn, nullptr, FALSE);
}

// ---- 对话框过程 ----

LRESULT CALLBACK DlgProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    DlgState* st = g_st;
    switch (msg) {
    case WM_INITDIALOG:
        g_st = (DlgState*)lp;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, lp);
        return TRUE;

    case WM_LBUTTONDOWN: {
        if (!st) break;
        POINT pt{ GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        if (pt.y >= 0 && pt.y < g_lay.title_h) {
            POINT sp{};
            GetCursorPos(&sp);
            ReleaseCapture();
            SendMessageW(hwnd, WM_NCLBUTTONDOWN, HTCAPTION, MAKELPARAM(sp.x, sp.y));
            return TRUE;
        }
        if (st->mode == 1) {
            const Layout& L = g_lay;
            auto inField = [&](int fx, int fy, int fw, int fh) {
                return pt.x >= fx && pt.x < fx + fw && pt.y >= fy && pt.y < fy + fh;
            };
            HWND target = nullptr;
            if (inField(L.lat_field_x, L.coord_y, L.coord_w, L.coord_h)) target = st->hEditLat;
            else if (inField(L.lon_field_x, L.coord_y, L.coord_w, L.coord_h)) target = st->hEditLon;
            if (target && IsWindowEnabled(target)) {
                POINT cp = pt;
                MapWindowPoints(hwnd, target, &cp, 1);
                RECT cr{};
                GetClientRect(target, &cr);
                if (cp.x < 0) cp.x = 0;
                if (cp.y < 0) cp.y = 0;
                if (cp.x >= cr.right) cp.x = cr.right - 1;
                if (cp.y >= cr.bottom) cp.y = cr.bottom - 1;
                SendMessageW(target, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(cp.x, cp.y));
                SendMessageW(target, WM_LBUTTONUP, 0, MAKELPARAM(cp.x, cp.y));
                return TRUE;
            }
        }
        if (GetFocus() != hwnd) SetFocus(hwnd);
        return TRUE;
    }

    case WM_SETTINGCHANGE: {
        if (!st) break;
        // 只有「跟随系统」档才跟随系统深浅色变化；手动选了浅色 / 深色时保持不动
        if (st->uiTheme == 0 && lp &&
            lstrcmpiW(reinterpret_cast<LPCWSTR>(lp), L"ImmersiveColorSet") == 0) {
            ApplyDlgUiTheme(hwnd);
        }
        return TRUE;
    }

    case WM_ERASEBKGND:
        return 1;

    case WM_PAINT: {
        PAINTSTRUCT ps{};
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc{};
        GetClientRect(hwnd, &rc);
        const int w = rc.right - rc.left;
        const int h = rc.bottom - rc.top;
        if (w > 0 && h > 0) {
            HDC mem = CreateCompatibleDC(hdc);
            HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
            HGDIOBJ old = SelectObject(mem, bmp);
            PaintAll(hwnd, mem, w, h);
            BitBlt(hdc, 0, 0, w, h, mem, 0, 0, SRCCOPY);
            SelectObject(mem, old);
            DeleteObject(bmp);
            DeleteDC(mem);
        }
        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORSTATIC: {
        // 自动定位开启时经纬度 EDIT 是禁用态，系统发的是 WM_CTLCOLORSTATIC 而不是
        // WM_CTLCOLOREDIT；不处理就会用默认底色画出一个方形色块，把胶囊圆角盖住。
        HDC hdc = (HDC)wp;
        SetTextColor(hdc, msg == WM_CTLCOLOREDIT ? InkColor() : MutedColor());
        SetBkMode(hdc, OPAQUE);
        SetBkColor(hdc, FieldFillColor());
        return (LRESULT)FieldBgBrush();
    }

    case WM_CTLCOLORBTN:
        return (LRESULT)WhiteBrush();

    case WM_DRAWITEM: {
        LPDRAWITEMSTRUCT outer = (LPDRAWITEMSTRUCT)lp;
        const int cw = outer->rcItem.right - outer->rcItem.left;
        const int ch = outer->rcItem.bottom - outer->rcItem.top;
        if (cw <= 0 || ch <= 0) return FALSE;
        HDC out = outer->hDC;
        HDC mem = CreateCompatibleDC(out);
        HBITMAP bmp = CreateCompatibleBitmap(out, cw, ch);
        HGDIOBJ old = SelectObject(mem, bmp);
        DRAWITEMSTRUCT local = *outer;
        local.hDC = mem;
        local.rcItem = RECT{ 0, 0, cw, ch };

        BOOL ok = FALSE;
        const UINT id = outer->CtlID;
        if (id == IDC_TITLE_CLOSE) {
            PaintCloseButton(&local);
            ok = TRUE;
        } else if (id == IDC_CHECK_AUTO) {
            PaintToggleButton(&local);
            ok = TRUE;
        } else if (id == IDC_BTN_OK || id == IDC_BTN_APPLY || id == IDC_BTN_CANCEL ||
                   (id >= IDC_START_HOUR_DEC && id <= IDC_END_MIN_INC)) {
            const bool primary = (id == IDC_BTN_OK);
            const bool accentSoft = (id == IDC_BTN_APPLY);
            const bool feedback = accentSoft && st && st->applyFeedback;
            PaintGlassButton(&local, primary, accentSoft, feedback);
            ok = TRUE;
        }
        if (ok)
            BitBlt(out, outer->rcItem.left, outer->rcItem.top, cw, ch, mem, 0, 0, SRCCOPY);
        SelectObject(mem, old);
        DeleteObject(bmp);
        DeleteDC(mem);
        return ok;
    }

    case WM_COMMAND: {
        if (!st) break;
        const UINT id = LOWORD(wp);
        const UINT code = HIWORD(wp);
        if (code == EN_SETFOCUS || code == EN_KILLFOCUS) {
            InvalidateRect(hwnd, nullptr, FALSE);
            return TRUE;
        }
        if (code == EN_CHANGE && (id == IDC_EDIT_LAT || id == IDC_EDIT_LON)) {
            if (st->uiReady) UpdateUiState(st);
            return TRUE;
        }
        if (id == IDC_TITLE_CLOSE && code == BN_CLICKED) {
            DestroyWindow(hwnd);
            return TRUE;
        }
        if (id == IDC_BTN_CANCEL || id == IDCANCEL) {
            DestroyWindow(hwnd);
            return TRUE;
        }
        if (id == IDC_BTN_OK || id == IDOK) {
            if (SaveFromDialog(st, hwnd)) {
                st->result = true;
                DestroyWindow(hwnd);
            }
            return TRUE;
        }
        if (id == IDC_BTN_APPLY && code == BN_CLICKED) {
            if (SaveFromDialog(st, hwnd)) {
                st->saved = true;
                ShowApplyFeedback(st, hwnd);
            }
            return TRUE;
        }
        if ((id == IDC_MODE_SEG || id == IDC_CLICK_SEG) && code == BN_CLICKED) {
            UpdateUiState(st);
            return TRUE;
        }
        if (id == IDC_UI_THEME_SEG && code == BN_CLICKED) {
            // 设置页深浅色：立即预览当前对话框，点「应用 / 确定」才写入配置
            ApplyDlgUiTheme(hwnd);
            return TRUE;
        }
        if (id == IDC_CHECK_AUTO && (code == BN_CLICKED || code == BN_DOUBLECLICKED)) {
            ToggleOwnerButton((HWND)lp);
            ApplyAutoLocateToggle(hwnd, (HWND)lp);
            return TRUE;
        }
        if (id >= IDC_START_HOUR_DEC && id <= IDC_END_MIN_INC &&
            (code == BN_CLICKED || code == BN_DOUBLECLICKED)) {
            const bool endRow = (id >= IDC_END_HOUR_DEC);
            const bool inc = (id == IDC_START_HOUR_INC || id == IDC_START_MIN_INC ||
                              id == IDC_END_HOUR_INC || id == IDC_END_MIN_INC);
            const bool hour = (id == IDC_START_HOUR_DEC || id == IDC_START_HOUR_INC ||
                               id == IDC_END_HOUR_DEC || id == IDC_END_HOUR_INC);
            int& t = endRow ? st->darkEnd : st->darkStart;
            if (hour) {
                const int h = ((t / 60 + (inc ? 1 : -1)) % 24 + 24) % 24;
                t = h * 60 + (t % 60);
            } else {
                t = ((t + (inc ? kMinuteStep : -kMinuteStep)) % 1440 + 1440) % 1440;
            }
            UpdateUiState(st);
            return TRUE;
        }
        break;
    }

    case DM_GETDEFID:
        return MAKELRESULT(IDC_BTN_OK, DC_HASDEFID);

    case WM_TIMER: {
        if (!st) break;
        if (wp == kToggleTimer) {
            const ULONGLONG now = GetTickCount64();
            float dt = 0.012f;
            if (g_toggleLast != 0) {
                const float sec = (float)((double)(now - g_toggleLast) / 1000.0);
                if (sec > 0.002f) dt = (std::min)(0.03f, sec);
            }
            g_toggleLast = now;
            if (!g_toggle.dragging) {
                const float k = 520.0f, c = 34.0f;
                g_toggle.vel += ((g_toggle.target - g_toggle.pos) * k - g_toggle.vel * c) * dt;
                g_toggle.pos += g_toggle.vel * dt;
                if (std::fabs(g_toggle.pos - g_toggle.target) < 0.001f &&
                    std::fabs(g_toggle.vel) < 0.01f) {
                    g_toggle.pos = g_toggle.target;
                    g_toggle.vel = 0.0f;
                }
            }
            if (std::fabs(g_toggle.press - g_toggle.pressTarget) > 0.0005f) {
                float np = g_toggle.press +
                           (g_toggle.pressTarget - g_toggle.press) *
                               (std::min)(1.0f, dt * 22.0f);
                if (std::fabs(np - g_toggle.pressTarget) < 0.01f) np = g_toggle.pressTarget;
                g_toggle.press = np;
            }
            const bool moving = g_toggle.dragging || g_toggle.pressed ||
                                std::fabs(g_toggle.pos - g_toggle.target) > 0.001f ||
                                std::fabs(g_toggle.vel) > 0.01f ||
                                std::fabs(g_toggle.press - g_toggle.pressTarget) > 0.001f;
            if (moving) {
                if (st->hToggle) InvalidateRect(st->hToggle, nullptr, FALSE);
            } else {
                KillTimer(hwnd, kToggleTimer);
                g_toggleLast = 0;
            }
            return TRUE;
        }
        if (wp == kApplyTimer) {
            st->applyFeedback = false;
            if (st->hBtnApply) {
                SetWindowTextW(st->hBtnApply, L"应用");
                InvalidateRect(st->hBtnApply, nullptr, FALSE);
            }
            KillTimer(hwnd, kApplyTimer);
            return TRUE;
        }
        break;
    }

    case WM_CLOSE:
        DestroyWindow(hwnd);
        return TRUE;

    case WM_DESTROY:
        // 活动窗口销毁时系统会把激活交给它的所有者；所有者此时若还被禁用（等 Show() 返回后才恢复），
        // 系统就只能去激活 Z 序里的下一个窗口，造成「关闭设置后跳到别的窗口」。这里先把所有者恢复可用。
        if (HWND owner = GetWindow(hwnd, GW_OWNER)) {
            if (IsWindow(owner) && !IsWindowEnabled(owner)) EnableWindow(owner, TRUE);
        }
        KillTimer(hwnd, kToggleTimer);
        KillTimer(hwnd, kApplyTimer);
        if (g_field_bg_brush) {
            DeleteObject(g_field_bg_brush);
            g_field_bg_brush = nullptr;
            g_field_bg_brush_color = 0;
        }
        return TRUE;
    }
    return FALSE;
}

void ApplyDwmTheme(HWND hDlg) {
    if (HMODULE dwm = LoadLibraryW(L"dwmapi.dll")) {
        typedef HRESULT(__stdcall* PFN_DSA)(HWND, DWORD, const void*, DWORD);
        if (auto pDSA = (PFN_DSA)GetProcAddress(dwm, "DwmSetWindowAttribute")) {
            int pref = 2;
            pDSA(hDlg, 33, &pref, sizeof(pref));
            BOOL dark = g_dark_ui ? TRUE : FALSE;
            pDSA(hDlg, 20, &dark, sizeof(dark));
            // 圆角由 DWM 处理；无边框窗口不需要额外边框描边，设为 COLOR_NONE 避免顶部/四周出现黑线。
            constexpr DWORD kDwmColorNone = 0xFFFFFFFE;
            pDSA(hDlg, 34, &kDwmColorNone, sizeof(kDwmColorNone));
        }
        FreeLibrary(dwm);
    }
}

// ---- 设置页深浅色（跟随系统 / 浅色 / 深色） ----

bool ResolveDarkUi(int mode) {
    if (mode == 1) return false;   // 浅色
    if (mode == 2) return true;    // 深色
    DWORD value = 1, size = sizeof(value);
    if (RegGetValueW(HKEY_CURRENT_USER, kPersonalizeKey, L"AppsUseLightTheme",
                     RRF_RT_REG_DWORD, nullptr, &value, &size) != ERROR_SUCCESS) {
        return false;
    }
    return value == 0;
}

// 主题切换过渡遮罩：用切换前整窗（含子控件）的屏幕快照盖住客户区，
// 等新主题的所有控件同步重绘完成后再一次性撤掉，避免逐个子控件重绘时出现闪跳。
HBITMAP g_theme_snap = nullptr;
int g_theme_snap_w = 0, g_theme_snap_h = 0;
constexpr const wchar_t* kThemeSnapClass = L"AutoThemeThemeSnap";

LRESULT CALLBACK ThemeSnapProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps{};
        HDC dc = BeginPaint(hwnd, &ps);
        if (g_theme_snap) {
            HDC mem = CreateCompatibleDC(dc);
            HGDIOBJ old = SelectObject(mem, g_theme_snap);
            BitBlt(dc, 0, 0, g_theme_snap_w, g_theme_snap_h, mem, 0, 0, SRCCOPY);
            SelectObject(mem, old);
            DeleteDC(mem);
        }
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_NCHITTEST:
        return HTTRANSPARENT;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// 切深浅色：同步 DWM 配色并整窗重绘（含所有子控件），用快照遮罩盖住重绘过程。
void ApplyUiTheme(HWND hDlg, bool refreshFrame) {
    if (!hDlg) return;
    if (!refreshFrame) {
        ApplyDwmTheme(hDlg);
        return;
    }

    // 1. 截下切换前的客户区画面（含 EDIT、自绘按钮、分段导航等所有子窗口）
    RECT cr{};
    GetClientRect(hDlg, &cr);
    POINT tl{ 0, 0 };
    ClientToScreen(hDlg, &tl);
    const int w = cr.right - cr.left;
    const int h = cr.bottom - cr.top;
    HBITMAP snap = nullptr;
    if (w > 0 && h > 0 && IsWindowVisible(hDlg)) {
        HDC screen = GetDC(nullptr);
        if (screen) {
            HDC mem = CreateCompatibleDC(screen);
            if (mem) {
                snap = CreateCompatibleBitmap(screen, w, h);
                if (snap) {
                    HGDIOBJ old = SelectObject(mem, snap);
                    if (!BitBlt(mem, 0, 0, w, h, screen, tl.x, tl.y, SRCCOPY)) {
                        SelectObject(mem, old);
                        DeleteObject(snap);
                        snap = nullptr;
                    } else {
                        SelectObject(mem, old);
                    }
                }
                DeleteDC(mem);
            }
            ReleaseDC(nullptr, screen);
        }
    }

    // 2. 有快照就先盖一层同画面顶窗，遮住下面正在重绘的控件
    HWND overlay = nullptr;
    if (snap) {
        g_theme_snap = snap;
        g_theme_snap_w = w;
        g_theme_snap_h = h;
        HINSTANCE inst = GetModuleHandleW(nullptr);
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = ThemeSnapProc;
        wc.hInstance = inst;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = kThemeSnapClass;
        RegisterClassExW(&wc);   // 已注册时返回 0，类本身仍然可用
        overlay = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, kThemeSnapClass,
                                  L"", WS_POPUP, tl.x, tl.y, w, h, hDlg, nullptr, inst,
                                  nullptr);
        if (overlay) {
            ShowWindow(overlay, SW_SHOWNOACTIVATE);
            UpdateWindow(overlay);   // 先让旧画面完整显示，避免下面重绘透出来
        }
    }

    // 3. 新主题整窗同步重绘（不擦背景，自绘控件都自行整块覆盖）
    RedrawWindow(hDlg, nullptr, nullptr,
                 RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);

    // 4. 标题栏与内容一起切换，然后撤掉遮罩
    ApplyDwmTheme(hDlg);
    if (overlay) DestroyWindow(overlay);
    if (snap) DeleteObject(snap);
    g_theme_snap = nullptr;
    g_theme_snap_w = g_theme_snap_h = 0;
}

// 按当前 uiTheme 档位刷新设置页外观：立即预览，深浅色真正变了才整窗重绘。
void ApplyDlgUiTheme(HWND hDlg) {
    DlgState* st = g_st;
    if (!st) return;
    const bool dark = ResolveDarkUi(st->uiTheme);
    if (dark == g_dark_ui) {
        if (hDlg) InvalidateRect(hDlg, nullptr, FALSE);
        return;
    }
    g_dark_ui = dark;
    if (g_field_bg_brush) {
        DeleteObject(g_field_bg_brush);
        g_field_bg_brush = nullptr;
        g_field_bg_brush_color = 0;
    }
    ApplyUiTheme(hDlg, true);
}

int CALLBACK FontFoundProc(const LOGFONTW*, const TEXTMETRICW*, DWORD, LPARAM lp) {
    if (lp) *(bool*)lp = true;
    return 0;
}

bool FontFaceInstalled(const wchar_t* face) {
    HDC dc = GetDC(nullptr);
    if (!dc) return false;
    LOGFONTW lf{};
    lf.lfCharSet = DEFAULT_CHARSET;
    lstrcpynW(lf.lfFaceName, face, LF_FACESIZE);
    bool found = false;
    EnumFontFamiliesExW(dc, &lf, FontFoundProc, (LPARAM)&found, 0);
    ReleaseDC(nullptr, dc);
    return found;
}

// ---- 布局与控件创建 ----

void ComputeLayout() {
    Layout& L = g_lay;
    L.w = S(540);   // 留出底栏外观分段宽度，避免「跟随系统」文字顶到胶囊边
    L.h = S(506);
    L.margin = S(20);
    L.title_h = S(46);
    L.close_w = S(32);
    L.close_h = S(32);
    L.close_x = L.w - S(16) - L.close_w;
    L.close_y = (L.title_h - L.close_h) / 2;

    L.card_x = L.margin;
    L.card_y = S(50);
    L.card_w = L.w - 2 * L.margin;
    L.card_h = S(380);
    L.content_x = L.card_x + S(20);
    L.content_w = L.card_w - S(40);

    L.sec1_title_y = L.card_y + S(16);
    L.seg_pad = S(6);
    L.mode_track_x = L.content_x;
    L.mode_track_y = S(94);
    L.mode_track_w = L.content_w;
    L.mode_track_h = S(38);

    L.panel_x = L.content_x;
    L.panel_y = S(148);
    L.panel_w = L.content_w;
    L.panel_h = S(154);

    L.row_top[0] = S(176);
    L.row_top[1] = S(228);
    L.row_h = S(38);
    L.field_inset = S(6);        // 上下内缩
    L.field_inset_x = S(14);     // 左右内缩：要把 EDIT 的直角完全藏进胶囊圆角里
    L.part_field_w = S(64);
    L.part_field_h = S(34);
    L.stepper_w = S(32);
    L.stepper_h = S(32);
    const int right = L.panel_x + L.panel_w - S(18);
    {
        // 每行：「时」− 数值 + 、「分」− 数值 + ，整体靠右对齐
        const int gap_s = S(4), gap_g = S(14);
        const int group_w = L.stepper_w + gap_s + L.part_field_w + gap_s + L.stepper_w;
        const int bx = right - group_w * 2 - gap_g;
        L.h_dec_x = bx;
        L.h_field_x = L.h_dec_x + L.stepper_w + gap_s;
        L.h_inc_x = L.h_field_x + L.part_field_w + gap_s;
        L.m_dec_x = L.h_inc_x + L.stepper_w + gap_g;
        L.m_field_x = L.m_dec_x + L.stepper_w + gap_s;
        L.m_inc_x = L.m_field_x + L.part_field_w + gap_s;
    }
    L.fixed_hint_y = S(274);

    L.toggle_x = L.panel_x + S(18);
    L.toggle_y = S(158);
    L.toggle_w = L.panel_w - S(36);
    L.toggle_h = S(30);

    L.coord_y = S(200);
    L.coord_h = S(36);
    L.coord_w = S(140);
    L.lat_lbl_x = L.panel_x + S(18);
    L.lat_lbl_w = S(30);
    L.lat_field_x = L.lat_lbl_x + L.lat_lbl_w + S(8);
    L.lon_field_x = right - L.coord_w;
    L.lon_lbl_w = S(30);
    L.lon_lbl_x = L.lon_field_x - S(8) - L.lon_lbl_w;

    L.info_x = L.panel_x + S(18);
    L.info_y = S(244);
    L.info_w = L.panel_w - S(36);
    L.info1_h = S(20);
    L.info2_y = S(268);
    L.info2_h = S(20);

    L.off_title_y = S(196);
    L.off_body_y = S(228);

    L.sec2_title_y = S(320);
    L.click_track_x = L.content_x;
    L.click_track_y = S(348);
    L.click_track_w = L.content_w;
    L.click_track_h = S(38);

    L.status_x = L.content_x;
    L.status_y = S(394);
    L.status_w = L.content_w;
    L.status_h = S(20);

    L.btn_y = S(446);
    L.btn_h = S(40);
    L.ok_w = S(84);
    L.ok_x = L.card_x + L.card_w - L.ok_w;
    L.cancel_w = S(70);
    L.cancel_x = L.ok_x - S(10) - L.cancel_w;
    L.apply_w = S(70);
    L.apply_x = L.cancel_x - S(10) - L.apply_w;

    // 底栏左侧：设置页外观分段（跟随系统 / 浅色 / 深色），与「应用 / 取消 / 确定」同排
    L.ui_seg_track_x = L.card_x;
    L.ui_seg_track_w = L.apply_x - S(14) - L.ui_seg_track_x;
    L.ui_seg_track_h = S(30);
    L.ui_seg_track_y = L.btn_y + (L.btn_h - L.ui_seg_track_h) / 2;
}

HWND CreateSeg(HWND hDlg, HINSTANCE hInst, UINT id, int x, int y, int w, int h,
               SegControl* sc) {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    if (!GetClassInfoExW(hInst, kSegClass, &wc)) {
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = SegWndProc;
        wc.hInstance = hInst;
        wc.hCursor = LoadCursorW(nullptr, IDC_HAND);
        wc.lpszClassName = kSegClass;
        RegisterClassExW(&wc);
    }
    sc->hwnd = CreateWindowExW(0, kSegClass, L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                               x, y, w, h, hDlg, (HMENU)(UINT_PTR)id, hInst, sc);
    return sc->hwnd;
}

void CreateControls(DlgState* st, HWND hDlg, HINSTANCE hInst) {
    const Layout& L = g_lay;

    auto mkBtn = [&](UINT id, const wchar_t* text, int x, int y, int w, int h,
                     DWORD style) -> HWND {
        HWND c = CreateWindowExW(0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | style,
                                 x, y, w, h, hDlg, (HMENU)(UINT_PTR)id, hInst, nullptr);
        if (c) {
            SendMessageW(c, WM_SETFONT, (WPARAM)g_font_base, TRUE);
            WNDPROC prev = (WNDPROC)SetWindowLongPtrW(c, GWLP_WNDPROC, (LONG_PTR)BtnProc);
            if (!g_origBtnProc) g_origBtnProc = prev;
        }
        return c;
    };

    st->hClose = mkBtn(IDC_TITLE_CLOSE, L"", L.close_x, L.close_y, L.close_w,
                       L.close_h, BS_OWNERDRAW);

    g_segMode.count = 3;
    g_segMode.labels[0] = L"固定时间";
    g_segMode.labels[1] = L"日出日落";
    g_segMode.labels[2] = L"关闭自动";
    g_segMode.value = &st->mode;
    g_segMode.hover = -1;
    st->hSegMode = CreateSeg(hDlg, hInst, IDC_MODE_SEG,
                             L.mode_track_x - L.seg_pad, L.mode_track_y - L.seg_pad,
                             L.mode_track_w + 2 * L.seg_pad,
                             L.mode_track_h + 2 * L.seg_pad, &g_segMode);

    g_segClick.count = 3;
    g_segClick.labels[0] = L"不切换";
    g_segClick.labels[1] = L"单击切换";
    g_segClick.labels[2] = L"双击切换";
    g_segClick.value = &st->clickAction;
    g_segClick.hover = -1;
    st->hSegClick = CreateSeg(hDlg, hInst, IDC_CLICK_SEG,
                              L.click_track_x - L.seg_pad, L.click_track_y - L.seg_pad,
                              L.click_track_w + 2 * L.seg_pad,
                              L.click_track_h + 2 * L.seg_pad, &g_segClick);

    g_segUi.count = 3;
    g_segUi.labels[0] = L"跟随系统";
    g_segUi.labels[1] = L"浅色";
    g_segUi.labels[2] = L"深色";
    g_segUi.value = &st->uiTheme;
    g_segUi.hover = -1;
    st->hSegUi = CreateSeg(hDlg, hInst, IDC_UI_THEME_SEG,
                           L.ui_seg_track_x - L.seg_pad, L.ui_seg_track_y - L.seg_pad,
                           L.ui_seg_track_w + 2 * L.seg_pad,
                           L.ui_seg_track_h + 2 * L.seg_pad, &g_segUi);

    // 时间步进按钮：每行「时」− / + 与「分」− / +，小时按 1 小时、分钟按 5 分钟调整
    auto mkStep = [&](UINT id, const wchar_t* text, int x, int rowY) -> HWND {
        return mkBtn(id, text, x, rowY + S(2), L.stepper_w, L.stepper_h,
                     BS_OWNERDRAW | WS_TABSTOP);
    };
    st->hHourDec[0] = mkStep(IDC_START_HOUR_DEC, L"−", L.h_dec_x, L.row_top[0]);
    st->hHourInc[0] = mkStep(IDC_START_HOUR_INC, L"+", L.h_inc_x, L.row_top[0]);
    st->hMinDec[0] = mkStep(IDC_START_MIN_DEC, L"−", L.m_dec_x, L.row_top[0]);
    st->hMinInc[0] = mkStep(IDC_START_MIN_INC, L"+", L.m_inc_x, L.row_top[0]);
    st->hHourDec[1] = mkStep(IDC_END_HOUR_DEC, L"−", L.h_dec_x, L.row_top[1]);
    st->hHourInc[1] = mkStep(IDC_END_HOUR_INC, L"+", L.h_inc_x, L.row_top[1]);
    st->hMinDec[1] = mkStep(IDC_END_MIN_DEC, L"−", L.m_dec_x, L.row_top[1]);
    st->hMinInc[1] = mkStep(IDC_END_MIN_INC, L"+", L.m_inc_x, L.row_top[1]);

    // 自动定位开关
    st->hToggle = mkBtn(IDC_CHECK_AUTO, L"自动定位（按 IP）", L.toggle_x, L.toggle_y,
                        L.toggle_w, L.toggle_h, BS_OWNERDRAW | WS_TABSTOP);
    SetToggleState(st->hToggle, st->autoLocate);

    auto mkEdit = [&](UINT id, int x, int y, int w, int h) -> HWND {
        // 单行 EDIT 的文字行盒贴客户区顶部；字体 (-14: height 20, ascent 16, 数字字高约 10)
        // 下字形光学中心在行盒顶下方约 10.5px，行盒顶与 EDIT 顶对齐时需把 EDIT 下移 2px
        // 才能让数字在 36px 胶囊里上下居中（实测：EDIT 顶 205→字形中心偏上 2px，207 正好居中）。
        const int text_y = y + S(1);
        const int text_h = h + S(1);
        HWND c = CreateWindowExW(0, L"EDIT", L"",
                                 WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_CLIPSIBLINGS |
                                     ES_AUTOHSCROLL,
                                 x, text_y, w, text_h, hDlg, (HMENU)(UINT_PTR)id,
                                 hInst, nullptr);
        if (c) {
            SendMessageW(c, WM_SETFONT, (WPARAM)g_font_base, TRUE);
            // 左右内缩加大后 EDIT 起点右移，用较小的左内边距把文字拉回胶囊视觉内边距
            SendMessageW(c, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN,
                         MAKELPARAM(S(4), S(4)));
        }
        return c;
    };

    const int ex = L.field_inset_x, ey = L.field_inset;
    st->hEditLat = mkEdit(IDC_EDIT_LAT, L.lat_field_x + ex, L.coord_y + ey,
                          L.coord_w - ex * 2, L.coord_h - ey * 2);
    st->hEditLon = mkEdit(IDC_EDIT_LON, L.lon_field_x + ex, L.coord_y + ey,
                          L.coord_w - ex * 2, L.coord_h - ey * 2);
    SendMessageW(st->hEditLat, EM_SETLIMITTEXT, 12, 0);
    SendMessageW(st->hEditLon, EM_SETLIMITTEXT, 12, 0);
    SetWindowTextW(st->hEditLat, CoordText(ThemeConfigStore::Instance().Get().lat).c_str());
    SetWindowTextW(st->hEditLon, CoordText(ThemeConfigStore::Instance().Get().lon).c_str());

    st->hBtnOk = mkBtn(IDC_BTN_OK, L"确定", L.ok_x, L.btn_y, L.ok_w, L.btn_h,
                       BS_OWNERDRAW | WS_TABSTOP);
    st->hBtnApply = mkBtn(IDC_BTN_APPLY, L"应用", L.apply_x, L.btn_y, L.apply_w,
                          L.btn_h, BS_OWNERDRAW | WS_TABSTOP);
    st->hBtnCancel = mkBtn(IDC_BTN_CANCEL, L"取消", L.cancel_x, L.btn_y, L.cancel_w,
                           L.btn_h, BS_OWNERDRAW | WS_TABSTOP);

    st->uiReady = true;
    UpdateUiState(st);
}

// ---- 关闭设置页后的前台窗口归还 ----
// TrafficMonitor 默认把任务栏窗口 SetParent 进 Shell_TrayWnd（是任务栏的子窗口），
// 对这个子窗口调 SetForegroundWindow(hParent) 会把整个任务栏（Shell_TrayWnd）提到前台。
// 于是关掉设置页后，用户原本在用的窗口丢了前台，看起来就像「自动切换到了别的窗口」。
// 做法：打开设置页前先记下当时的前台窗口；关闭后还给它，若它不可用（最小化 / 隐藏 /
// 任务栏等外壳窗口 / 菜单），就从 Z 序顶部找一个普通应用窗口还回去。
bool IsShellSurfaceClass(const wchar_t* cls) {
    static const wchar_t* kShellClasses[] = {
        L"Shell_TrayWnd", L"Shell_SecondaryTrayWnd", L"Progman", L"WorkerW",
        L"Windows.UI.Core.CoreWindow",
    };
    for (const wchar_t* c : kShellClasses)
        if (lstrcmpiW(cls, c) == 0) return true;
    return false;
}

bool IsCloakedWindow(HWND h) {
    BOOL cloaked = FALSE;
    if (HMODULE dwm = GetModuleHandleW(L"dwmapi.dll")) {
        typedef HRESULT(WINAPI* PFN_GWA)(HWND, DWORD, void*, DWORD);
        if (auto p = (PFN_GWA)GetProcAddress(dwm, "DwmGetWindowAttribute")) {
            if (SUCCEEDED(p(h, 14 /*DWMWA_CLOAKED*/, &cloaked, sizeof(cloaked))))
                return cloaked != FALSE;
        }
    }
    return false;
}

// 能否把前台还给这个窗口（用于「打开设置页前的前台窗口」）
bool IsRestorableForeground(HWND h) {
    if (!h || !IsWindow(h) || !IsWindowVisible(h) || IsIconic(h)) return false;
    // 只接受顶层窗口。TrafficMonitor 的任务栏窗口是嵌在 Shell_TrayWnd 里的子窗口，
    // 对子窗口 SetForegroundWindow 会把根窗口（整个任务栏）激活成前台，用户看到的就是
    // 「关掉设置后自动切换到了别的窗口」。外壳窗口本身（任务栏 / 桌面）也排除。
    if (GetAncestor(h, GA_ROOT) != h) return false;
    wchar_t cls[64] = {};
    GetClassNameW(h, cls, 63);
    if (IsShellSurfaceClass(cls)) return false;
    if (lstrcmpiW(cls, L"#32768") == 0) return false;           // 弹出菜单窗口
    if (lstrcmpiW(cls, L"tooltips_class32") == 0) return false; // 悬停提示
    if (lstrcmpiW(cls, L"AutoThemeThemeSnap") == 0) return false; // 设置页换肤遮罩
    return !IsCloakedWindow(h);
}

// Z 序顶部第一个普通应用窗口（排除外壳窗口、工具窗、本进程窗口和没有标题的窗口）
HWND FindTopAppWindow() {
    const DWORD selfPid = GetCurrentProcessId();
    for (HWND h = GetTopWindow(nullptr); h; h = GetWindow(h, GW_HWNDNEXT)) {
        if (!IsRestorableForeground(h)) continue;
        if (GetWindow(h, GW_OWNER) != nullptr) continue;
        const LONG_PTR ex = GetWindowLongPtrW(h, GWL_EXSTYLE);
        if ((ex & WS_EX_TOOLWINDOW) && !(ex & WS_EX_APPWINDOW)) continue;
        if (GetWindowTextLengthW(h) == 0) continue;
        DWORD pid = 0;
        GetWindowThreadProcessId(h, &pid);
        if (pid == selfPid) continue;
        return h;
    }
    return nullptr;
}

void RestoreForegroundWindow(HWND target) {
    if (!target || !IsWindow(target)) return;
    if (GetForegroundWindow() == target) return;
    if (SetForegroundWindow(target)) return;
    // 前台锁拦截时临时挂到当前前台线程再试一次
    HWND fg = GetForegroundWindow();
    const DWORD fgTid = fg ? GetWindowThreadProcessId(fg, nullptr) : 0;
    const DWORD tid = GetCurrentThreadId();
    if (fgTid && fgTid != tid) {
        AttachThreadInput(tid, fgTid, TRUE);
        SetForegroundWindow(target);
        AttachThreadInput(tid, fgTid, FALSE);
    }
}

} // namespace

bool COptionsDlg::Show(HWND hParent, CAutoThemePlugin* plugin) {
    // 打开设置页之前的前台窗口：关闭后要还给它（见上方说明）
    HWND prevFg = GetForegroundWindow();
    // 从任务栏右键菜单进入时，这里的前台已经是任务栏窗口/弹出菜单（不可还原）。
    // 用户真正在用的窗口必须在创建设置窗口之前从 Z 序里记下来：关窗时系统会先把别的
    // 窗口激活到 Z 序顶部，事后再扫描就会把前台还给错误的应用。
    HWND fallbackApp = IsRestorableForeground(prevFg) ? nullptr : FindTopAppWindow();
    HINSTANCE hInst = hParent
        ? (HINSTANCE)GetWindowLongPtrW(hParent, GWLP_HINSTANCE)
        : GetModuleHandleW(nullptr);

    ThemeConfig cfg = ThemeConfigStore::Instance().Get();

    DlgState state;
    state.plugin = plugin;
    state.mode = (cfg.mode < 0 || cfg.mode > 2) ? 2 : cfg.mode;
    state.clickAction = (cfg.clickAction < 0 || cfg.clickAction > 2) ? 1 : cfg.clickAction;
    state.darkStart = cfg.darkStartMin;
    state.darkEnd = cfg.darkEndMin;
    state.autoLocate = cfg.autoLocate;
    state.uiTheme = (cfg.uiTheme < 0 || cfg.uiTheme > 2) ? 0 : cfg.uiTheme;
    // 设置页外观按「跟随系统 / 浅色 / 深色」档位决定（默认跟随系统）
    g_dark_ui = ResolveDarkUi(state.uiTheme);

    g_st = &state;
    g_hover_btn = nullptr;
    g_toggle = ToggleAnim{};
    g_toggle.pos = state.autoLocate ? 1.0f : 0.0f;
    g_toggle.target = g_toggle.pos;
    g_toggleLast = 0;

    struct {
        DLGTEMPLATE tpl{};
        WORD menu = 0;
        WORD cls = 0;
        wchar_t title[16]{};
    } tmpl;
    tmpl.tpl.style = kDlgStyle;
    tmpl.tpl.cx = 500;
    tmpl.tpl.cy = 506;
    lstrcpynW(tmpl.title, L"自动深浅色", 16);

    HWND hDlg = CreateDialogIndirectParamW(hInst, &tmpl.tpl, hParent, DlgProc,
                                           (LPARAM)&state);
    if (!hDlg) {
        g_st = nullptr;
        return false;
    }
    state.hDlg = hDlg;

    // 当前显示器 DPI
    {
        UINT dpi = 0;
        if (HMODULE u32 = GetModuleHandleW(L"user32.dll")) {
            typedef UINT(WINAPI* PFN_GDFW)(HWND);
            if (auto p = (PFN_GDFW)GetProcAddress(u32, "GetDpiForWindow"))
                dpi = p(hDlg);
        }
        if (!dpi) {
            HDC dc = GetDC(nullptr);
            dpi = (UINT)GetDeviceCaps(dc, LOGPIXELSX);
            ReleaseDC(nullptr, dc);
        }
        g_dpi = dpi ? (int)dpi : 96;
    }

    // 界面字体优先用思源黑体（Noto Sans SC），没装时退回微软雅黑 UI。
    const wchar_t* uiFace = FontFaceInstalled(L"Noto Sans SC") ? L"Noto Sans SC"
                                                              : L"Microsoft YaHei UI";
    auto makeFont = [&](int px, int weight) -> HFONT {
        LOGFONTW lf{};
        lf.lfHeight = -S(px);
        lf.lfWeight = weight;
        lf.lfCharSet = DEFAULT_CHARSET;
        lf.lfOutPrecision = OUT_TT_PRECIS;
        lf.lfQuality = CLEARTYPE_QUALITY;
        wcscpy_s(lf.lfFaceName, uiFace);
        return CreateFontIndirectW(&lf);
    };
    g_font_base = makeFont(14, FW_NORMAL);
    g_font_small = makeFont(12, FW_NORMAL);
    g_font_section = makeFont(14, FW_MEDIUM);
    g_font_title = makeFont(15, FW_MEDIUM);

    g_segMode = SegControl{};
    g_segClick = SegControl{};
    g_segUi = SegControl{};
    ComputeLayout();
    ApplyDwmTheme(hDlg);
    CreateControls(&state, hDlg, hInst);

    const Layout& L = g_lay;
    const int W = L.w, H = L.h;

    RECT wa{};
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    HMONITOR mon = MonitorFromWindow(hParent ? hParent : GetForegroundWindow(),
                                     MONITOR_DEFAULTTONEAREST);
    if (mon && GetMonitorInfoW(mon, &mi)) wa = mi.rcWork;
    else {
        wa.left = 0;
        wa.top = 0;
        wa.right = GetSystemMetrics(SM_CXSCREEN);
        wa.bottom = GetSystemMetrics(SM_CYSCREEN);
    }
    int workW = wa.right - wa.left;
    int workH = wa.bottom - wa.top;
    int px = wa.left + (workW - W) / 2;
    int py = wa.top + (workH - H) / 2;
    if (hParent) {
        RECT rc{};
        if (GetWindowRect(hParent, &rc)) {
            int cx = rc.left + (rc.right - rc.left - W) / 2;
            int cy = rc.top + (rc.bottom - rc.top - H) / 2;
            if (cx >= wa.left && cy >= wa.top && cx + W <= wa.right && cy + H <= wa.bottom) {
                px = cx;
                py = cy;
            }
        }
    }

    if (hParent) EnableWindow(hParent, FALSE);
    SetWindowPos(hDlg, nullptr, px, py, W, H, SWP_NOZORDER | SWP_SHOWWINDOW);
    SetFocus(hDlg);
    InvalidateRect(hDlg, nullptr, TRUE);
    UpdateWindow(hDlg);

    MSG msg{};
    int gm = -1;
    while ((gm = (int)GetMessageW(&msg, nullptr, 0, 0)) > 0) {
        if (!IsWindow(hDlg)) break;
        if (!IsDialogMessageW(hDlg, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (!IsWindow(hDlg)) break;
    }
    if (IsWindow(hDlg)) DestroyWindow(hDlg);

    if (hParent) EnableWindow(hParent, TRUE);
    // 关闭后把前台还给打开设置页之前正在用的窗口（而不是对任务栏子窗口 SetForegroundWindow，
    // 那会把整个任务栏提到前台，用户看到的就是「关掉设置后自动切换到了别的窗口」）。
    {
        HWND restore = IsRestorableForeground(prevFg) ? prevFg
                     : (IsRestorableForeground(fallbackApp) ? fallbackApp : FindTopAppWindow());
        if (!restore && hParent && IsRestorableForeground(hParent)) restore = hParent;
        RestoreForegroundWindow(restore);
    }
    if (gm == 0) PostQuitMessage((int)msg.wParam);

    DeleteObject(g_font_base);
    DeleteObject(g_font_small);
    DeleteObject(g_font_section);
    DeleteObject(g_font_title);
    g_font_base = g_font_small = g_font_section = g_font_title = nullptr;
    if (g_field_bg_brush) {
        DeleteObject(g_field_bg_brush);
        g_field_bg_brush = nullptr;
        g_field_bg_brush_color = 0;
    }
    g_origBtnProc = nullptr;
    g_hover_btn = nullptr;
    g_segMode = SegControl{};
    g_segClick = SegControl{};
    g_segUi = SegControl{};
    g_lay = Layout{};
    g_st = nullptr;

    return state.result || state.saved;
}