/*
 * ROG Fan Control - replacement for ROG Gaming Center's "Fan Boost" slider
 * on the ASUS ROG GL553VD (Windows).
 *
 * Talks to the ASUS ATKACPI driver exactly like Gaming Center's
 * AsusWin32API.ATKLib does:
 *   DeviceIoControl(\\.\ATKACPI, 0x0022240C, [method][argLen][args...])
 *   DEVS(0x00110015, value)  set fan boost: 0 = Auto, 1..50 = offset, 255 = MAX
 *   DSTS(0x00110013)         fan rpm = (result & 0xFFFF) * 100
 */
#ifndef UNICODE
#define UNICODE
#endif
#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <shellapi.h>
#include <stdio.h>
#include <string.h>

#define IOCTL_ATK      0x0022240C
#define M_DSTS         0x53545344
#define M_DEVS         0x53564544
#define DEV_SLIDER     0x00110015
#define DEV_RPM        0x00110013
#define PRESENT        0x00010000
#define FAN_LIMIT      50      /* Gaming Center default SystemFanLimit (not set in registry) */
#define MAX_VALUE      255
#define RPM_MAX_MARK   25500   /* at MAX the EC reports 255*100, not real rpm (Gaming Center shows [MAX]) */

#define APP_CLASS      L"ROGFanControlWnd"
#define APP_TITLE      L"ROG Fan Boost"
#define REG_KEY        L"Software\\ROGFanControl"
#define WM_TRAY        (WM_APP + 1)
#define WM_SHOWME      (WM_APP + 2)
#define T_RPM          1
#define T_APPLY        2
#define T_RESUME       3
#define ID_OPEN        100
#define ID_AUTO        101
#define ID_MAX         102
#define ID_EXIT        103

/* palette */
#define C_BG     RGB(18, 6, 7)
#define C_RED    RGB(255, 42, 58)
#define C_DRED   RGB(140, 0, 16)
#define C_TRACK  RGB(58, 20, 22)
#define C_TEXT   RGB(242, 230, 230)
#define C_DIM    RGB(185, 163, 165)
#define C_AMBER  RGB(255, 176, 0)
#define C_BTN    RGB(42, 12, 14)
#define C_BTNHOT RGB(74, 20, 24)

static HANDLE g_atk = INVALID_HANDLE_VALUE;
static HWND g_wnd;
static int g_percent;          /* 0..100, same scale as Gaming Center's slider */
static int g_rpm = -1;
static BOOL g_dragging;
static int g_hot = 0;           /* 1 = Auto button, 2 = Max button */
static wchar_t g_msg[160];
static NOTIFYICONDATAW g_nid;
static UINT g_taskbarCreated;
static int g_dpi = 96;
static HFONT f_title, f_sub, f_rpm, f_unit, f_state, f_btn, f_msg;

static int S(int v) { return MulDiv(v, g_dpi, 96); }

/* ------------------------------------------------------------------ ATK */
static BOOL atk_open(void)
{
    if (g_atk != INVALID_HANDLE_VALUE) return TRUE;
    g_atk = CreateFileW(L"\\\\.\\ATKACPI", GENERIC_READ | GENERIC_WRITE,
                        FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    return g_atk != INVALID_HANDLE_VALUE;
}

static BOOL atk_call(DWORD method, DWORD a0, DWORD a1, int nargs, DWORD *result)
{
    BYTE in[100] = {0}, out[100] = {0};
    DWORD got = 0, *p = (DWORD *)in;
    if (!atk_open()) return FALSE;
    p[0] = method;
    p[1] = (DWORD)(nargs * 4);
    p[2] = a0;
    p[3] = a1;
    if (!DeviceIoControl(g_atk, IOCTL_ATK, in, 8 + nargs * 4, out, sizeof out, &got, NULL)) {
        CloseHandle(g_atk);
        g_atk = INVALID_HANDLE_VALUE;
        return FALSE;
    }
    if (result) *result = got >= 4 ? *(DWORD *)out : 0;
    return TRUE;
}

static int read_rpm(void)
{
    DWORD v;
    if (!atk_call(M_DSTS, DEV_RPM, 0, 1, &v) || !(v & PRESENT)) return -1;
    return (int)(v & 0xFFFF) * 100;
}

static int percent_to_value(int pct)
{
    int prod, q, r;
    if (pct >= 100) return MAX_VALUE;           /* same as Gaming Center */
    /* Gaming Center: (int)Math.Round(pct * limit/100.0) - .NET rounds halves to even */
    prod = pct * FAN_LIMIT;
    q = prod / 100;
    r = prod % 100;
    if (r > 50 || (r == 50 && (q & 1))) q++;
    return q;
}

static void apply_fan(void)
{
    DWORD r;
    if (atk_call(M_DEVS, DEV_SLIDER, (DWORD)percent_to_value(g_percent), 2, &r))
        g_msg[0] = 0;
    else
        lstrcpynW(g_msg, L"Can't reach the ASUS ATKACPI driver. Keep \"ATK Package\" installed "
                         L"(only Gaming Center can be removed).", 160);
}

/* ------------------------------------------------------------- settings */
static void load_setting(void)
{
    DWORD v = 0, sz = sizeof v;
    if (RegGetValueW(HKEY_CURRENT_USER, REG_KEY, L"Percent", RRF_RT_REG_DWORD, NULL, &v, &sz) == ERROR_SUCCESS) {
        g_percent = v > 100 ? 100 : (int)v;
        return;
    }
    /* first run: start from Gaming Center's saved slider position */
    sz = sizeof v;
    if (RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\ASUS\\ROG Gaming Center\\ROG ATKStatus",
                     L"SystemFanOffset", RRF_RT_REG_DWORD, NULL, &v, &sz) == ERROR_SUCCESS)
        g_percent = v > 100 ? 100 : (int)v;
}

static void save_setting(void)
{
    HKEY k;
    DWORD v = (DWORD)g_percent;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, REG_KEY, 0, NULL, 0, KEY_SET_VALUE, NULL, &k, NULL) == ERROR_SUCCESS) {
        RegSetValueExW(k, L"Percent", 0, REG_DWORD, (BYTE *)&v, sizeof v);
        RegCloseKey(k);
    }
}

/* ----------------------------------------------------------------- tray */
static const wchar_t *state_text(wchar_t *buf, int n)
{
    if (g_percent >= 100) lstrcpynW(buf, L"MAX", n);
    else if (g_percent == 0) lstrcpynW(buf, L"AUTO", n);
    else _snwprintf(buf, n, L"BOOST %d%%", g_percent);
    return buf;
}

static void tray_update(BOOL add)
{
    wchar_t st[32];
    g_nid.cbSize = sizeof g_nid;
    g_nid.hWnd = g_wnd;
    g_nid.uID = 1;
    g_nid.uFlags = NIF_ICON | NIF_TIP | NIF_MESSAGE;
    g_nid.uCallbackMessage = WM_TRAY;
    g_nid.hIcon = (HICON)LoadImageW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(1), IMAGE_ICON,
                                    GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0);
    if (g_rpm == RPM_MAX_MARK)
        _snwprintf(g_nid.szTip, 128, L"ROG Fan Boost - MAX");
    else if (g_rpm >= 0)
        _snwprintf(g_nid.szTip, 128, L"ROG Fan Boost - %s - %d RPM", state_text(st, 32), g_rpm);
    else
        _snwprintf(g_nid.szTip, 128, L"ROG Fan Boost - %s", state_text(st, 32));
    Shell_NotifyIconW(add ? NIM_ADD : NIM_MODIFY, &g_nid);
}

static void show_window(void)
{
    ShowWindow(g_wnd, IsIconic(g_wnd) ? SW_RESTORE : SW_SHOW);
    SetForegroundWindow(g_wnd);
    SetActiveWindow(g_wnd);
    SetFocus(g_wnd);
}

/* --------------------------------------------------------------- layout */
static RECT r_track(void) { RECT r = { S(24), S(172), S(440), S(180) }; return r; }
static RECT r_auto(void)  { RECT r = { S(24), S(226), S(114), S(260) }; return r; }
static RECT r_max(void)   { RECT r = { S(124), S(226), S(214), S(260) }; return r; }

static void set_percent(int p, BOOL debounce)
{
    if (p < 0) p = 0;
    if (p > 100) p = 100;
    if (p == g_percent && debounce) return;
    g_percent = p;
    InvalidateRect(g_wnd, NULL, FALSE);
    if (debounce) SetTimer(g_wnd, T_APPLY, 500, NULL);   /* Gaming Center waits 500 ms too */
    else { KillTimer(g_wnd, T_APPLY); apply_fan(); save_setting(); tray_update(FALSE); }
}

/* Same mapping as Gaming Center's ROGGPUSliderBar.ComputerNewValue:
 * value = floor(x / (width / 99)), so the mouse gives 0..98, and 100 only at the
 * very end of the track (99 can't be reached). */
#define THUMB_D S(20)
static int track_usable(void) { RECT t = r_track(); return (t.right - t.left) - THUMB_D; }

static int percent_from_x(int x)
{
    RECT t = r_track();
    int usable = track_usable(), pos = x - t.left, v;
    if (pos <= 0) return 0;
    if (pos >= usable) return 100;                 /* last thumb-width of the track = MAX */
    v = (int)(((long long)pos * 99) / usable);     /* floor(x / (usable/99)) */
    return v >= 99 ? 98 : v;
}

/* thumb's left edge, as ROGGPUSliderBar.ModifyScrollRang places the dot */
static int thumb_left(void)
{
    RECT t = r_track();
    int usable = track_usable();
    if (g_percent >= 100) return t.left + usable;
    return t.left + MulDiv(usable, g_percent, 99);
}

/* keyboard steps skip 99, which Gaming Center's slider never produces */
static int step_percent(int from, int delta)
{
    int p = from + delta;
    if (p == 99) p = delta > 0 ? 100 : 98;
    if (from == 100 && delta < 0 && p > 98) p = 98;
    return p;
}

/* ---------------------------------------------------------------- paint */
static HFONT mkfont(int px, int weight)
{
    return CreateFontW(-S(px), 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                       CLEARTYPE_QUALITY, 0, L"Segoe UI");
}

static void make_fonts(void)
{
    f_title = mkfont(22, FW_BOLD);
    f_sub = mkfont(11, FW_NORMAL);
    f_rpm = mkfont(48, FW_BOLD);
    f_unit = mkfont(13, FW_NORMAL);
    f_state = mkfont(16, FW_BOLD);
    f_btn = mkfont(13, FW_SEMIBOLD);
    f_msg = mkfont(11, FW_NORMAL);
}

static void fill(HDC dc, RECT r, COLORREF c)
{
    HBRUSH b = CreateSolidBrush(c);
    FillRect(dc, &r, b);
    DeleteObject(b);
}

static void text(HDC dc, HFONT f, COLORREF c, const wchar_t *s, RECT r, UINT fmt)
{
    SelectObject(dc, f);
    SetTextColor(dc, c);
    DrawTextW(dc, s, -1, &r, fmt | DT_NOPREFIX);
}

static void button(HDC dc, RECT r, const wchar_t *label, BOOL hot, BOOL active)
{
    HPEN pen = CreatePen(PS_SOLID, S(1) < 1 ? 1 : S(1), C_RED);
    HBRUSH br = CreateSolidBrush(active ? C_DRED : hot ? C_BTNHOT : C_BTN);
    SelectObject(dc, pen);
    SelectObject(dc, br);
    Rectangle(dc, r.left, r.top, r.right, r.bottom);
    DeleteObject(pen);
    DeleteObject(br);
    text(dc, f_btn, C_TEXT, label, r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

static void paint(HDC wdc)
{
    RECT cr, r, t = r_track();
    wchar_t buf[64];
    HDC dc;
    HBITMAP bmp;
    int w, h, i, x;
    HPEN pen;
    HBRUSH br;

    GetClientRect(g_wnd, &cr);
    w = cr.right; h = cr.bottom;
    dc = CreateCompatibleDC(wdc);
    bmp = CreateCompatibleBitmap(wdc, w, h);
    SelectObject(dc, bmp);
    SetBkMode(dc, TRANSPARENT);
    fill(dc, cr, C_BG);

    /* left accent bar like Gaming Center panels */
    r.left = 0; r.top = S(22); r.right = S(6); r.bottom = S(48);
    fill(dc, r, C_RED);

    r.left = S(24); r.top = S(18); r.right = w - S(24); r.bottom = S(50);
    text(dc, f_title, C_RED, L"F A N   B O O S T", r, DT_LEFT | DT_SINGLELINE);
    r.top = S(52); r.bottom = S(70);
    text(dc, f_sub, C_DIM, L"SYSTEM FAN  \x00B7  GL553VD", r, DT_LEFT | DT_SINGLELINE);

    /* rpm */
    if (g_rpm == RPM_MAX_MARK) lstrcpynW(buf, L"MAX", 64);
    else if (g_rpm >= 0) _snwprintf(buf, 64, L"%d", g_rpm);
    else lstrcpynW(buf, L"----", 64);
    {
        SIZE sz;
        RECT rr = { S(88), S(82), S(340), S(150) };
        HICON fan = (HICON)LoadImageW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(1), IMAGE_ICON,
                                      S(52), S(52), 0);
        if (fan) { DrawIconEx(dc, S(24), S(88), fan, S(52), S(52), 0, NULL, DI_NORMAL); DestroyIcon(fan); }
        SelectObject(dc, f_rpm);
        GetTextExtentPoint32W(dc, buf, lstrlenW(buf), &sz);
        text(dc, f_rpm, C_TEXT, buf, rr, DT_LEFT | DT_SINGLELINE);
        rr.left = S(88) + sz.cx + S(8); rr.top = S(120); rr.right = rr.left + S(60);
        if (g_rpm != RPM_MAX_MARK)
            text(dc, f_unit, C_DIM, L"RPM", rr, DT_LEFT | DT_SINGLELINE);
    }
    r.left = S(260); r.top = S(116); r.right = w - S(24); r.bottom = S(142);
    text(dc, f_state, g_percent >= 100 ? C_AMBER : C_RED, state_text(buf, 64), r,
         DT_RIGHT | DT_SINGLELINE);

    /* slider track */
    fill(dc, t, C_TRACK);
    x = thumb_left() + THUMB_D / 2;                 /* thumb centre */
    r = t; r.right = x;
    {
        /* simple two-tone gradient */
        int seg, n = 24;
        for (seg = 0; seg < n && r.right > t.left; seg++) {
            RECT s = r;
            int a = t.left + MulDiv(t.right - t.left, seg, n);
            int b = t.left + MulDiv(t.right - t.left, seg + 1, n);
            if (a >= x) break;
            s.left = a; s.right = b < x ? b : x;
            fill(dc, s, RGB(140 + (115 * seg) / n, (42 * seg) / n, 16 + (42 * seg) / n));
        }
    }
    /* ticks + labels */
    for (i = 0; i <= 4; i++) {
        int tx = t.left + MulDiv(t.right - t.left, i, 4);
        RECT tk = { tx, t.bottom + S(8), tx + 1, t.bottom + S(14) };
        fill(dc, tk, C_DIM);
    }
    r.left = t.left - S(10); r.top = t.bottom + S(16); r.right = t.left + S(60); r.bottom = r.top + S(18);
    text(dc, f_sub, C_DIM, L"Auto", r, DT_LEFT | DT_SINGLELINE);
    r.left = t.right - S(60); r.right = t.right + S(10);
    text(dc, f_sub, C_DIM, L"Max", r, DT_RIGHT | DT_SINGLELINE);

    /* percent readout, like Gaming Center's "0%" next to the slider */
    _snwprintf(buf, 64, L"%d%%", g_percent);
    r.left = t.right + S(16); r.top = t.top - S(10); r.right = w - S(12); r.bottom = t.bottom + S(10);
    text(dc, f_btn, C_TEXT, buf, r, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    /* thumb */
    pen = CreatePen(PS_SOLID, S(2), RGB(255, 208, 212));
    br = CreateSolidBrush(C_RED);
    SelectObject(dc, pen);
    SelectObject(dc, br);
    Ellipse(dc, x - S(10), (t.top + t.bottom) / 2 - S(10), x + S(10), (t.top + t.bottom) / 2 + S(10));
    DeleteObject(pen);
    DeleteObject(br);

    button(dc, r_auto(), L"Auto", g_hot == 1, g_percent == 0);
    button(dc, r_max(), L"Max", g_hot == 2, g_percent >= 100);

    if (g_msg[0]) {
        r.left = S(24); r.top = S(272); r.right = w - S(24); r.bottom = h - S(6);
        text(dc, f_msg, RGB(255, 128, 128), g_msg, r, DT_LEFT | DT_WORDBREAK);
    }

    BitBlt(wdc, 0, 0, w, h, dc, 0, 0, SRCCOPY);
    DeleteObject(bmp);
    DeleteDC(dc);
}

/* ------------------------------------------------------------ messages */
static LRESULT CALLBACK wndproc(HWND hw, UINT m, WPARAM wp, LPARAM lp)
{
    POINT pt;
    RECT t;

    if (m == g_taskbarCreated && m) { tray_update(TRUE); return 0; }

    switch (m) {
    case WM_CREATE:
        g_wnd = hw;
        tray_update(TRUE);
        apply_fan();                        /* re-apply saved setting on start */
        g_rpm = read_rpm();
        SetTimer(hw, T_RPM, 1000, NULL);
        SetTimer(hw, T_RESUME, 15000, NULL);  /* re-apply once more after other ASUS services start */
        return 0;

    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hw, &ps);
        paint(dc);
        EndPaint(hw, &ps);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;

    case WM_TIMER:
        if (wp == T_RPM) {
            int r = read_rpm();
            if (r != g_rpm) {
                g_rpm = r;
                if (IsWindowVisible(hw)) InvalidateRect(hw, NULL, FALSE);
                tray_update(FALSE);
            }
        } else if (wp == T_APPLY) {
            KillTimer(hw, T_APPLY);
            apply_fan();
            save_setting();
            tray_update(FALSE);
            InvalidateRect(hw, NULL, FALSE);
        } else if (wp == T_RESUME) {
            KillTimer(hw, T_RESUME);
            apply_fan();
        }
        return 0;

    case WM_POWERBROADCAST:
        if (wp == PBT_APMRESUMEAUTOMATIC || wp == PBT_APMRESUMESUSPEND)
            SetTimer(hw, T_RESUME, 3000, NULL);   /* the EC forgets the boost after sleep */
        return TRUE;

    case WM_LBUTTONDOWN:
        pt.x = (short)LOWORD(lp); pt.y = (short)HIWORD(lp);
        t = r_track();
        InflateRect(&t, S(12), S(14));
        if (PtInRect(&t, pt)) {
            g_dragging = TRUE;
            SetCapture(hw);
            set_percent(percent_from_x(pt.x), TRUE);
        } else {
            RECT a = r_auto(), b = r_max();
            if (PtInRect(&a, pt)) set_percent(0, FALSE);
            else if (PtInRect(&b, pt)) set_percent(100, FALSE);
        }
        return 0;

    case WM_MOUSEMOVE: {
        RECT a = r_auto(), b = r_max();
        int hot;
        pt.x = (short)LOWORD(lp); pt.y = (short)HIWORD(lp);
        if (g_dragging) set_percent(percent_from_x(pt.x), TRUE);
        hot = PtInRect(&a, pt) ? 1 : PtInRect(&b, pt) ? 2 : 0;
        if (hot != g_hot) {
            TRACKMOUSEEVENT tme = { sizeof tme, TME_LEAVE, hw, 0 };
            g_hot = hot;
            TrackMouseEvent(&tme);
            InvalidateRect(hw, NULL, FALSE);
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        if (g_hot) { g_hot = 0; InvalidateRect(hw, NULL, FALSE); }
        return 0;

    case WM_LBUTTONUP:
        if (g_dragging) { g_dragging = FALSE; ReleaseCapture(); }
        return 0;

    case WM_KEYDOWN:
        switch (wp) {
        case VK_LEFT: case VK_DOWN:  set_percent(step_percent(g_percent, -1), TRUE); break;
        case VK_RIGHT: case VK_UP:   set_percent(step_percent(g_percent, 1), TRUE); break;
        case VK_PRIOR: set_percent(step_percent(g_percent, 10), TRUE); break;
        case VK_NEXT:  set_percent(step_percent(g_percent, -10), TRUE); break;
        case VK_HOME:  set_percent(0, TRUE); break;
        case VK_END:   set_percent(100, TRUE); break;
        case VK_ESCAPE: ShowWindow(hw, SW_HIDE); break;
        }
        return 0;

    case WM_TRAY:
        if (lp == WM_LBUTTONUP || lp == WM_LBUTTONDBLCLK) {
            show_window();
        } else if (lp == WM_RBUTTONUP || lp == WM_CONTEXTMENU) {
            HMENU mn = CreatePopupMenu();
            AppendMenuW(mn, MF_STRING, ID_OPEN, L"Open");
            AppendMenuW(mn, MF_SEPARATOR, 0, NULL);
            AppendMenuW(mn, MF_STRING | (g_percent == 0 ? MF_CHECKED : 0), ID_AUTO, L"Auto");
            AppendMenuW(mn, MF_STRING | (g_percent >= 100 ? MF_CHECKED : 0), ID_MAX, L"Max");
            AppendMenuW(mn, MF_SEPARATOR, 0, NULL);
            AppendMenuW(mn, MF_STRING, ID_EXIT, L"Exit (fans back to Auto)");
            GetCursorPos(&pt);
            SetForegroundWindow(hw);
            TrackPopupMenu(mn, TPM_RIGHTBUTTON, pt.x, pt.y, 0, hw, NULL);
            DestroyMenu(mn);
        }
        return 0;

    case WM_SHOWME:
        show_window();
        return 0;

    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case ID_OPEN: show_window(); break;
        case ID_AUTO: set_percent(0, FALSE); break;
        case ID_MAX:  set_percent(100, FALSE); break;
        case ID_EXIT: {
            int saved = g_percent;
            g_percent = 0;
            apply_fan();                 /* leave the fans on BIOS auto control */
            g_percent = saved;           /* keep the user's choice for next start */
            DestroyWindow(hw);
            break;
        }
        }
        return 0;

    case WM_CLOSE:
        ShowWindow(hw, SW_HIDE);         /* keep running in the tray */
        return 0;

    case WM_DESTROY:
        Shell_NotifyIconW(NIM_DELETE, &g_nid);
        if (g_atk != INVALID_HANDLE_VALUE) CloseHandle(g_atk);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hw, m, wp, lp);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, PWSTR cmd, int show)
{
    WNDCLASSEXW wc = {0};
    MSG msg;
    HWND hw;
    HDC sdc;
    RECT r;
    BOOL tray_only = cmd && wcsstr(cmd, L"--tray") != NULL;
    HANDLE mutex;
    (void)prev; (void)show;

    if (cmd && wcsstr(cmd, L"--reset")) {   /* used by the uninstaller: fans back to Auto */
        g_percent = 0;
        apply_fan();
        return 0;
    }

    mutex = CreateMutexW(NULL, TRUE, L"ROGFanControl_SingleInstance");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND other = FindWindowW(APP_CLASS, NULL);
        if (other && !tray_only) {
            DWORD pid = 0;
            GetWindowThreadProcessId(other, &pid);
            AllowSetForegroundWindow(pid);   /* we were just launched by the user, so we may hand focus over */
            SendMessageTimeoutW(other, WM_SHOWME, 0, 0, SMTO_ABORTIFHUNG, 2000, NULL);
        }
        return 0;
    }

    SetProcessDPIAware();
    sdc = GetDC(NULL);
    g_dpi = GetDeviceCaps(sdc, LOGPIXELSX);
    ReleaseDC(NULL, sdc);
    make_fonts();
    load_setting();
    g_taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");

    wc.cbSize = sizeof wc;
    wc.lpfnWndProc = wndproc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    wc.hIconSm = (HICON)LoadImageW(inst, MAKEINTRESOURCEW(1), IMAGE_ICON, 16, 16, 0);
    wc.lpszClassName = APP_CLASS;
    RegisterClassExW(&wc);

    r.left = 0; r.top = 0; r.right = S(520); r.bottom = S(310);
    AdjustWindowRect(&r, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, FALSE);
    hw = CreateWindowExW(0, APP_CLASS, APP_TITLE,
                         WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                         CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top,
                         NULL, NULL, inst, NULL);
    {   /* dark title bar on Windows 10 20H1+ / 11 (attribute 20) */
        HMODULE dwm = LoadLibraryW(L"dwmapi.dll");
        if (dwm) {
            typedef HRESULT (WINAPI *SetAttr)(HWND, DWORD, LPCVOID, DWORD);
            SetAttr set = (SetAttr)(void *)GetProcAddress(dwm, "DwmSetWindowAttribute");
            BOOL on = TRUE;
            if (set) set(hw, 20, &on, sizeof on);
        }
    }
    if (!tray_only) show_window();

    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (mutex) CloseHandle(mutex);
    return 0;
}
