#pragma once

#ifdef _WIN32

// clang-format off
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dwmapi.h>
// clang-format on

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>

namespace fluent_dialog
{

inline bool system_prefers_dark ()
{
    DWORD value = 0;
    DWORD size  = sizeof ( value );
    DWORD type  = 0;
    if ( RegGetValueW (
             HKEY_CURRENT_USER,
             L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
             L"AppsUseLightTheme",
             RRF_RT_REG_DWORD,
             &type,
             &value,
             &size
         )
         == ERROR_SUCCESS )
    {
        return value == 0;
    }
    return true;
}

inline void apply_dwm_frame ( HWND hwnd, bool dark )
{
    const BOOL dark_mode = dark ? TRUE : FALSE;
    if ( FAILED ( DwmSetWindowAttribute ( hwnd, 20, &dark_mode, sizeof ( dark_mode ) ) ) )
        DwmSetWindowAttribute ( hwnd, 19, &dark_mode, sizeof ( dark_mode ) );
    const DWORD    corner  = 2;                                // DWMWCP_ROUND
    const COLORREF border  = dark ? 0x004B372EU : 0x00E1D5CBU; // #2E374B / #CBD5E1
    const COLORREF caption = dark ? 0x002E211CU : 0x00FCFAF8U; // #1C212E / #F8FAFC
    const COLORREF text    = dark ? 0x00F9F5F1U : 0x002A170FU; // #F1F5F9 / #0F172A
    DwmSetWindowAttribute ( hwnd, 33, &corner, sizeof ( corner ) );
    DwmSetWindowAttribute ( hwnd, 34, &border, sizeof ( border ) );
    DwmSetWindowAttribute ( hwnd, 35, &caption, sizeof ( caption ) );
    DwmSetWindowAttribute ( hwnd, 36, &text, sizeof ( text ) );
}

struct ButtonSpec
{
    int          id = IDOK;
    std::wstring label;
    bool         primary = false;
    RECT         rect{};
};

struct State
{
    std::wstring              text;
    std::wstring              caption;
    UINT                      flags         = MB_OK;
    bool                      dark          = true;
    int                       dpi           = 96;
    int                       result        = 0;
    int                       cancel_result = IDCANCEL;
    int                       focus_index   = 0;
    int                       hover_index   = -1;
    int                       press_index   = -1;
    bool                      done          = false;
    bool                      tracking      = false;
    HFONT                     body_font     = nullptr;
    HFONT                     btn_font      = nullptr;
    HFONT                     glyph_font    = nullptr;
    RECT                      text_rect{};
    RECT                      badge_rect{};
    std::array<ButtonSpec, 2> buttons{};
    int                       button_count = 1;
};

inline int px ( const State& s, int logical )
{
    return MulDiv ( logical, s.dpi, 96 );
}

inline void fill_round_rect ( HDC dc, const RECT& r, int radius, COLORREF fill, COLORREF stroke )
{
    HBRUSH brush   = CreateSolidBrush ( fill );
    HPEN   pen     = CreatePen ( PS_SOLID, 1, stroke );
    auto   old_br  = SelectObject ( dc, brush );
    auto   old_pen = SelectObject ( dc, pen );
    RoundRect ( dc, r.left, r.top, r.right, r.bottom, radius * 2, radius * 2 );
    SelectObject ( dc, old_br );
    SelectObject ( dc, old_pen );
    DeleteObject ( brush );
    DeleteObject ( pen );
}

inline int hit_button ( const State& s, POINT pt )
{
    for ( int i = 0; i < s.button_count; ++i )
    {
        if ( PtInRect ( &s.buttons[ i ].rect, pt ) )
            return i;
    }
    return -1;
}

inline void paint_dialog ( HWND hwnd, State& s )
{
    PAINTSTRUCT ps{};
    HDC         dc = BeginPaint ( hwnd, &ps );
    RECT        client{};
    GetClientRect ( hwnd, &client );

    HDC     mem     = CreateCompatibleDC ( dc );
    HBITMAP bitmap  = CreateCompatibleBitmap ( dc, std::max ( 1L, client.right ), std::max ( 1L, client.bottom ) );
    auto    old_bmp = SelectObject ( mem, bitmap );

    const COLORREF bg           = s.dark ? 0x002E211CU : 0x00FCFAF8U; // #1C212E / #F8FAFC
    const COLORREF fg           = s.dark ? 0x00F0E8E2U : 0x003B291EU; // #E2E8F0 / #1E293B
    const COLORREF footer_bg    = s.dark ? 0x00251A16U : 0x00F5F1F1U; // #161A25 / #F1F1F5
    const COLORREF footer_line  = s.dark ? 0x0041332AU : 0x00E8E0DAU; // #2A3341 / #DAE0E8
    const COLORREF sec_fill     = s.dark ? 0x00423027U : 0x00FFFFFFU; // #273042 / #FFFFFF
    const COLORREF sec_hover    = s.dark ? 0x00553E32U : 0x00F9F5F1U; // #323E55 / #F1F5F9
    const COLORREF sec_press    = s.dark ? 0x0036261EU : 0x00F0E8E2U; // #1E2636 / #E2E8F0
    const COLORREF sec_border   = s.dark ? 0x005E473BU : 0x00E1D5CBU; // #3B475E / #CBD5E1
    const COLORREF sec_text     = s.dark ? 0x00FCFAF8U : 0x002A170FU; // #F8FAFC / #0F172A
    const COLORREF pri_fill     = 0x00EB6325U;                        // #2563EB
    const COLORREF pri_hover    = 0x00F6823BU;                        // #3B82F6
    const COLORREF pri_press    = 0x00D84E1DU;                        // #1D4ED8
    const COLORREF focus_border = 0x00F8BD38U;                        // #38BDF8

    HBRUSH bg_brush = CreateSolidBrush ( bg );
    FillRect ( mem, &client, bg_brush );
    DeleteObject ( bg_brush );

    const int footer_h = px ( s, 60 );
    RECT      footer{ 0, client.bottom - footer_h, client.right, client.bottom };
    HBRUSH    ft_brush = CreateSolidBrush ( footer_bg );
    FillRect ( mem, &footer, ft_brush );
    DeleteObject ( ft_brush );

    RECT   divider{ 0, footer.top, client.right, footer.top + 1 };
    HBRUSH div_brush = CreateSolidBrush ( footer_line );
    FillRect ( mem, &divider, div_brush );
    DeleteObject ( div_brush );

    const UINT icon_type = s.flags & MB_ICONMASK;
    if ( icon_type != 0 )
    {
        COLORREF       badge_fill = pri_fill;
        const wchar_t* symbol     = L"i";
        if ( icon_type == MB_ICONERROR )
        {
            badge_fill = 0x004444EFU; // #EF4444
            symbol     = L"×";
        }
        else if ( icon_type == MB_ICONWARNING )
        {
            badge_fill = 0x000B9EF5U; // #F59E0B
            symbol     = L"!";
        }
        else if ( icon_type == MB_ICONQUESTION )
        {
            badge_fill = 0x00EB6325U; // #2563EB
            symbol     = L"?";
        }
        HBRUSH bbr     = CreateSolidBrush ( badge_fill );
        HPEN   bpen    = CreatePen ( PS_SOLID, 1, badge_fill );
        auto   old_bbr = SelectObject ( mem, bbr );
        auto   old_bpn = SelectObject ( mem, bpen );
        Ellipse ( mem, s.badge_rect.left, s.badge_rect.top, s.badge_rect.right, s.badge_rect.bottom );
        SelectObject ( mem, old_bbr );
        SelectObject ( mem, old_bpn );
        DeleteObject ( bbr );
        DeleteObject ( bpen );

        SetBkMode ( mem, TRANSPARENT );
        SetTextColor ( mem, 0x00FFFFFFU );
        auto old_f = SelectObject ( mem, s.glyph_font );
        RECT br    = s.badge_rect;
        DrawTextW ( mem, symbol, -1, &br, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
        SelectObject ( mem, old_f );
    }

    SetBkMode ( mem, TRANSPARENT );
    SetTextColor ( mem, fg );
    auto old_body = SelectObject ( mem, s.body_font );
    RECT tr       = s.text_rect;
    DrawTextW ( mem, s.text.c_str (), -1, &tr, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX );
    SelectObject ( mem, old_body );

    auto old_btn = SelectObject ( mem, s.btn_font );
    for ( int i = 0; i < s.button_count; ++i )
    {
        const auto& btn   = s.buttons[ i ];
        const bool  hover = ( s.hover_index == i );
        const bool  press = ( s.press_index == i );
        const bool  focus = ( s.focus_index == i );
        COLORREF    fill  = btn.primary ? ( press ? pri_press : ( hover ? pri_hover : pri_fill ) )
                                        : ( press ? sec_press : ( hover ? sec_hover : sec_fill ) );
        COLORREF    edge  = focus ? focus_border : ( btn.primary ? fill : sec_border );
        COLORREF    txt   = btn.primary ? 0x00FFFFFFU : sec_text;
        fill_round_rect ( mem, btn.rect, px ( s, 6 ), fill, edge );
        SetTextColor ( mem, txt );
        RECT r = btn.rect;
        DrawTextW ( mem, btn.label.c_str (), -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
    }
    SelectObject ( mem, old_btn );

    BitBlt ( dc, 0, 0, client.right, client.bottom, mem, 0, 0, SRCCOPY );
    SelectObject ( mem, old_bmp );
    DeleteObject ( bitmap );
    DeleteDC ( mem );
    EndPaint ( hwnd, &ps );
}

inline LRESULT CALLBACK dialog_wnd_proc ( HWND hwnd, UINT msg, WPARAM wp, LPARAM lp )
{
    auto* s = reinterpret_cast<State*> ( GetWindowLongPtrW ( hwnd, GWLP_USERDATA ) );
    if ( msg == WM_NCCREATE )
    {
        const auto* cs = reinterpret_cast<const CREATESTRUCTW*> ( lp );
        SetWindowLongPtrW ( hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR> ( cs->lpCreateParams ) );
        return TRUE;
    }
    if ( !s )
        return DefWindowProcW ( hwnd, msg, wp, lp );

    switch ( msg )
    {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        paint_dialog ( hwnd, *s );
        return 0;
    case WM_MOUSEMOVE:
    {
        POINT pt{ static_cast<short> ( LOWORD ( lp ) ), static_cast<short> ( HIWORD ( lp ) ) };
        if ( !s->tracking )
        {
            TRACKMOUSEEVENT tme{ sizeof ( tme ), TME_LEAVE, hwnd, 0 };
            TrackMouseEvent ( &tme );
            s->tracking = true;
        }
        const int hit = hit_button ( *s, pt );
        if ( hit != s->hover_index )
        {
            s->hover_index = hit;
            InvalidateRect ( hwnd, nullptr, FALSE );
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        s->tracking    = false;
        s->hover_index = -1;
        s->press_index = -1;
        InvalidateRect ( hwnd, nullptr, FALSE );
        return 0;
    case WM_LBUTTONDOWN:
    {
        POINT     pt{ static_cast<short> ( LOWORD ( lp ) ), static_cast<short> ( HIWORD ( lp ) ) };
        const int hit = hit_button ( *s, pt );
        if ( hit >= 0 )
        {
            SetCapture ( hwnd );
            s->press_index = hit;
            s->focus_index = hit;
            InvalidateRect ( hwnd, nullptr, FALSE );
        }
        return 0;
    }
    case WM_LBUTTONUP:
    {
        POINT pt{ static_cast<short> ( LOWORD ( lp ) ), static_cast<short> ( HIWORD ( lp ) ) };
        if ( s->press_index >= 0 )
        {
            ReleaseCapture ();
            const int pressed = s->press_index;
            s->press_index    = -1;
            if ( hit_button ( *s, pt ) == pressed )
            {
                s->result = s->buttons[ pressed ].id;
                s->done   = true;
            }
            InvalidateRect ( hwnd, nullptr, FALSE );
        }
        return 0;
    }
    case WM_KEYDOWN:
        if ( wp == VK_ESCAPE )
        {
            s->result = s->cancel_result;
            s->done   = true;
            return 0;
        }
        if ( wp == VK_RETURN || wp == VK_SPACE )
        {
            const int idx = std::clamp ( s->focus_index, 0, s->button_count - 1 );
            s->result     = s->buttons[ idx ].id;
            s->done       = true;
            return 0;
        }
        if ( ( wp == VK_TAB || wp == VK_LEFT || wp == VK_RIGHT ) && s->button_count > 1 )
        {
            s->focus_index = ( s->focus_index + 1 ) % s->button_count;
            InvalidateRect ( hwnd, nullptr, FALSE );
            return 0;
        }
        break;
    case WM_CLOSE:
        s->result = s->cancel_result;
        s->done   = true;
        return 0;
    }
    return DefWindowProcW ( hwnd, msg, wp, lp );
}

inline int show ( HWND owner, const wchar_t* text, const wchar_t* caption, UINT flags = MB_OK )
{
    static bool registered = false;
    HINSTANCE   inst       = GetModuleHandleW ( nullptr );
    const auto* cls_name   = L"LogiOptionsOpenFluentDialog";
    if ( !registered )
    {
        WNDCLASSEXW wc{};
        wc.cbSize        = sizeof ( wc );
        wc.style         = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc   = dialog_wnd_proc;
        wc.hInstance     = inst;
        wc.hCursor       = LoadCursorW ( nullptr, IDC_ARROW );
        wc.lpszClassName = cls_name;
        if ( !RegisterClassExW ( &wc ) && GetLastError () != ERROR_CLASS_ALREADY_EXISTS )
            return MessageBoxW ( owner, text, caption, flags );
        registered = true;
    }

    State s;
    s.text    = text ? text : L"";
    s.caption = caption ? caption : L"Logi Options Open";
    s.flags   = flags;
    s.dark    = system_prefers_dark ();
    s.dpi     = owner ? static_cast<int> ( GetDpiForWindow ( owner ) ) : static_cast<int> ( GetDpiForSystem () );
    if ( s.dpi < 96 )
        s.dpi = 96;

    const UINT btn_type = flags & MB_TYPEMASK;
    const bool def_two  = ( flags & MB_DEFMASK ) == MB_DEFBUTTON2;
    if ( btn_type == MB_YESNO )
    {
        s.button_count  = 2;
        s.buttons[ 0 ]  = { IDYES, L"是", !def_two, {} };
        s.buttons[ 1 ]  = { IDNO, L"否", def_two, {} };
        s.focus_index   = def_two ? 1 : 0;
        s.cancel_result = IDNO;
    }
    else if ( btn_type == MB_OKCANCEL )
    {
        s.button_count  = 2;
        s.buttons[ 0 ]  = { IDOK, L"确定", !def_two, {} };
        s.buttons[ 1 ]  = { IDCANCEL, L"取消", def_two, {} };
        s.focus_index   = def_two ? 1 : 0;
        s.cancel_result = IDCANCEL;
    }
    else
    {
        s.button_count  = 1;
        s.buttons[ 0 ]  = { IDOK, L"确定", true, {} };
        s.focus_index   = 0;
        s.cancel_result = IDOK;
    }

    s.body_font = CreateFontW (
        -px ( s, 14 ),
        0,
        0,
        0,
        FW_NORMAL,
        FALSE,
        FALSE,
        FALSE,
        DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_SWISS,
        L"Segoe UI Variable Text"
    );
    s.btn_font = CreateFontW (
        -px ( s, 13 ),
        0,
        0,
        0,
        FW_SEMIBOLD,
        FALSE,
        FALSE,
        FALSE,
        DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_SWISS,
        L"Segoe UI Variable Text"
    );
    s.glyph_font = CreateFontW (
        -px ( s, 16 ),
        0,
        0,
        0,
        FW_BOLD,
        FALSE,
        FALSE,
        FALSE,
        DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_SWISS,
        L"Segoe UI Variable Display"
    );

    const bool has_icon  = ( flags & MB_ICONMASK ) != 0;
    const int  pad       = px ( s, 24 );
    const int  icon_sz   = has_icon ? px ( s, 28 ) : 0;
    const int  icon_gap  = has_icon ? px ( s, 14 ) : 0;
    const int  footer_h  = px ( s, 60 );
    const int  client_w  = px ( s, 440 );
    const int  text_left = pad + icon_sz + icon_gap;
    const int  text_w    = client_w - text_left - pad;

    HDC  probe  = GetDC ( owner );
    auto old_pf = SelectObject ( probe, s.body_font );
    RECT calc{ 0, 0, text_w, 0 };
    DrawTextW ( probe, s.text.c_str (), -1, &calc, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX );
    SelectObject ( probe, old_pf );
    ReleaseDC ( owner, probe );

    const int content_h = std::max ( icon_sz, static_cast<int> ( calc.bottom - calc.top ) );
    const int client_h  = pad + content_h + pad + footer_h;

    s.badge_rect = { pad, pad, pad + icon_sz, pad + icon_sz };
    s.text_rect  = {
        text_left,
        pad + ( has_icon && content_h > calc.bottom ? ( icon_sz - ( calc.bottom - calc.top ) ) / 2 : 0 ),
        client_w - pad,
        pad + content_h + px ( s, 4 )
    };

    const int btn_w   = px ( s, 92 );
    const int btn_h   = px ( s, 32 );
    const int btn_gap = px ( s, 10 );
    const int btn_top = client_h - footer_h + ( footer_h - btn_h ) / 2;
    int       right_x = client_w - pad;
    for ( int i = s.button_count - 1; i >= 0; --i )
    {
        s.buttons[ i ].rect = { right_x - btn_w, btn_top, right_x, btn_top + btn_h };
        right_x -= btn_w + btn_gap;
    }

    const DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU;
    RECT        win_rc{ 0, 0, client_w, client_h };
    AdjustWindowRectExForDpi ( &win_rc, style, FALSE, 0, static_cast<UINT> ( s.dpi ) );
    const int win_w = win_rc.right - win_rc.left;
    const int win_h = win_rc.bottom - win_rc.top;

    RECT anchor{};
    if ( owner && IsWindow ( owner ) )
        GetWindowRect ( owner, &anchor );
    else
        SystemParametersInfoW ( SPI_GETWORKAREA, 0, &anchor, 0 );
    const int pos_x = anchor.left + ( ( anchor.right - anchor.left ) - win_w ) / 2;
    const int pos_y = anchor.top + ( ( anchor.bottom - anchor.top ) - win_h ) / 2;

    HWND hwnd = CreateWindowExW (
        WS_EX_DLGMODALFRAME,
        cls_name,
        s.caption.c_str (),
        style,
        pos_x,
        pos_y,
        win_w,
        win_h,
        owner,
        nullptr,
        inst,
        &s
    );
    if ( !hwnd )
    {
        DeleteObject ( s.body_font );
        DeleteObject ( s.btn_font );
        DeleteObject ( s.glyph_font );
        return MessageBoxW ( owner, text, caption, flags );
    }

    apply_dwm_frame ( hwnd, s.dark );
    const bool reenable_owner = owner && IsWindow ( owner ) && IsWindowEnabled ( owner );
    if ( reenable_owner )
        EnableWindow ( owner, FALSE );

    ShowWindow ( hwnd, SW_SHOWNORMAL );
    UpdateWindow ( hwnd );
    SetForegroundWindow ( hwnd );

    MSG msg{};
    while ( !s.done && GetMessageW ( &msg, nullptr, 0, 0 ) > 0 )
    {
        if ( msg.message == WM_KEYDOWN && !msg.hwnd )
            msg.hwnd = hwnd;
        TranslateMessage ( &msg );
        DispatchMessageW ( &msg );
    }

    if ( reenable_owner )
    {
        EnableWindow ( owner, TRUE );
        SetForegroundWindow ( owner );
    }
    DestroyWindow ( hwnd );
    DeleteObject ( s.body_font );
    DeleteObject ( s.btn_font );
    DeleteObject ( s.glyph_font );
    return s.result ? s.result : s.cancel_result;
}

} // namespace fluent_dialog

#endif // _WIN32
