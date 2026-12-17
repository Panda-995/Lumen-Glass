#pragma once
#include "glass.h"
#include "identify.h"
static bool placing;
static ULONGLONG dismissed;
static RECT work;
static void prepare() {
    if (!token) {
        GdiplusStartupInput in;
        GdiplusStartup(&token, &in, nullptr);
    }
    BOOL effects = TRUE;
    SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &effects, 0);
    reduced = !effects;
    BOOL dark = TRUE;
    DwmSetWindowAttribute(panel, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof dark);
    int rounding = DWMWCP_DONOTROUND;
    DwmSetWindowAttribute(panel, DWMWA_WINDOW_CORNER_PREFERENCE, &rounding, sizeof rounding);
    MARGINS margins{-1, -1, -1, -1};
    DwmExtendFrameIntoClientArea(panel, &margins);
    DWORD enabled = 1, size = sizeof enabled;
    RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                 L"EnableTransparency", RRF_RT_REG_DWORD, nullptr, &enabled, &size);
    HIGHCONTRASTW hc{};
    hc.cbSize = sizeof hc;
    SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof hc, &hc, 0);
    int material = enabled && !(hc.dwFlags & HCF_HIGHCONTRASTON) ? DWMSBT_TRANSIENTWINDOW : DWMSBT_NONE;
    struct Accent {
        int state, flags;
        DWORD color;
        int animation;
    } accent{4, 0, 0x2a261709, 0};
    struct Data {
        int attribute;
        void *value;
        SIZE_T length;
    } data{19, &accent, sizeof accent};
    using Configure = BOOL(WINAPI *)(HWND, Data *);
    auto configure =
        (Configure)(void *)GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetWindowCompositionAttribute");
    if (material == DWMSBT_NONE)
        accent.state = 0;
    acrylic = configure && configure(panel, &data) && accent.state;
    if (!acrylic)
        acrylic =
            SUCCEEDED(DwmSetWindowAttribute(panel, DWMWA_SYSTEMBACKDROP_TYPE, &material, sizeof material)) &&
            material == DWMSBT_TRANSIENTWINDOW;
}
static void releaseGraphics() {
    dropRim();
    frame.drop();
    sky.drop();
    previousLight = -2;
    if (token) {
        GdiplusShutdown(token);
        token = 0;
    }
}
static POINT anchor;
static void layout(bool position) {
    if (!visible || placing)
        return;
    placing = true;
    RECT rc{};
    GetWindowRect(panel, &rc);
    MONITORINFO mi{};
    mi.cbSize = sizeof mi;
    auto monitor = position || quick ? MonitorFromPoint(anchor, MONITOR_DEFAULTTONEAREST)
                                     : MonitorFromWindow(panel, MONITOR_DEFAULTTONEAREST);
    GetMonitorInfoW(monitor, &mi);
    work = mi.rcWork;
    width = quick ? 350 : 414;
    margin = quick ? 19 : 24;
    maxHeight = (work.bottom - work.top - 24) / dpi;
    contentEnd = measure();
    height = bound(contentEnd, 120, maxHeight);
    scrollOffset = bound(scrollOffset, 0, contentEnd - height);
    int gap = inset();
    int w = px(width), h = px(height), x = rc.left - gap, y = rc.top - gap;
    if (quick) {
        x = anchor.x - w / 2;
        y = work.bottom - h - px(10);
        if (work.left > mi.rcMonitor.left || work.right < mi.rcMonitor.right) {
            x = anchor.x < (work.left + work.right) / 2 ? work.left + px(10) : work.right - w - px(10);
            y = anchor.y - h / 2;
        } else if (work.top > mi.rcMonitor.top || anchor.y < (work.top + work.bottom) / 2)
            y = work.top + px(10);
    } else if (position) {
        x = (work.right + work.left - w) / 2;
        y = (work.top + work.bottom - h) / 2;
    }
    x = (int)bound(x, work.left + 8, work.right - w - 8);
    y = (int)bound(y, work.top + 8, work.bottom - h - 8);
    x += gap;
    y += gap;
    w -= gap * 2;
    h -= gap * 2;
    if (position || x != rc.left || y != rc.top || rc.right - rc.left != w || rc.bottom - rc.top != h)
        SetWindowPos(panel, quick ? HWND_TOPMOST : HWND_NOTOPMOST, x, y, w, h,
                     SWP_NOACTIVATE | SWP_NOOWNERZORDER);

    placing = false;
    placeRim();
    redraw();
}
static void flushSlider() {
    if (dragging() && dragLast != proposed) {
        sendValue(dragId, proposed);
        dragLast = proposed;
    }
}
static void endDrag() {
    KillTimer(panel, Dispatch);
    flushSlider();
    dragId = down = None;
    if (GetCapture() == panel)
        ReleaseCapture();
    redraw();
}
static void drag(float x) {
    auto a = findHit(dragId);
    if (!dragging() || !a || a->end <= a->start)
        return;
    proposed = (int)(bound((x - a->start) / (a->end - a->start)) * active().f[dragId].maximum + .5f);
    if (dragLast < 0)
        flushSlider();
    redraw();
}
static void hide() {
    stopPulse();
    if (!visible)
        return;
    endDrag();
    visible = false;
    InterlockedExchange(&panelOpen, 0);
    ShowWindow(panel, SW_HIDE);
    KillTimer(panel, Motion);
    KillTimer(panel, Notify);
    KillTimer(panel, Rescan);
    // Keep final writes alive even when the flyout loses focus immediately.
    AcquireSRWLockExclusive(&lock);
    while (waiting && jobs[waiting - 1].key < 0)
        --waiting;
    ReleaseSRWLockExclusive(&lock);
    releaseGraphics();
    SetWindowPos(panel, nullptr, 0, 0, 1, 1, SWP_NOZORDER | SWP_NOMOVE | SWP_NOACTIVATE);
}
static void stopWheel();
static void show(int cmd) {
    stopWheel();
    if (cmd == Quick && visible && quick) {
        hide();
        return;
    }
    if (visible && cmd == Show && !quick) {
        SetForegroundWindow(panel);
        return;
    }
    if (visible) {
        stopPulse();
        endDrag();
        visible = false;
        ShowWindow(panel, SW_HIDE);
        dropRim();
    }
    quick = cmd == Quick;
    SetWindowLongPtrW(panel, GWL_EXSTYLE, quick ? WS_EX_TOOLWINDOW : WS_EX_APPWINDOW);
    page = Home;
    note[0] = 0;
    hover = down = focusId = None;
    scrollOffset = 0;
    hitCount = 0;
    if (!preview)
        autoStart = starts();
    GetCursorPos(&anchor);
    if (quick && !preview) {
        NOTIFYICONIDENTIFIER id{};
        id.cbSize = sizeof id;
        id.hWnd = panel;
        id.uID = tray.uID;
        RECT r{};
        if (SUCCEEDED(Shell_NotifyIconGetRect(&id, &r)))
            anchor = {(r.left + r.right) / 2, (r.bottom + r.top) / 2};
    }
    if (!quick && preview)
        anchor = {1, 1};
    SetWindowPos(panel, nullptr, anchor.x, anchor.y, 1, 1, SWP_NOACTIVATE | SWP_NOZORDER | SWP_FRAMECHANGED);
    dpi = GetDpiForWindow(panel) / 96.f;
    prepare();
    visible = true;
    openTime = GetTickCount64();
    pageTime = 0;
    InterlockedExchange(&panelOpen, 1);
    refresh(true);
    layout(true);
    ShowWindow(panel, SW_SHOW);
    placeRim();
    SetForegroundWindow(panel);
    animate();
    UpdateWindow(panel);
}
static void command(int cmd) {
    if (cmd == Quit) {
        hide();

        PostQuitMessage(0);
    } else if (cmd == Hide)
        hide();
    else if (cmd == Show || cmd == Quick)
        show(cmd);
}
static bool iconV4;
static void addTray() {
    tray.cbSize = sizeof tray;
    tray.hWnd = panel;
    tray.uID = 1;
    tray.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
    tray.uCallbackMessage = TrayMsg;
    trayIcon(false);
    lstrcpyW(tray.szTip, L"Lumen  ·  滚轮调亮度");
    Shell_NotifyIconW(NIM_ADD, &tray);
    tray.uVersion = NOTIFYICON_VERSION_4;
    iconV4 = !!Shell_NotifyIconW(NIM_SETVERSION, &tray);
}
static void contextMenu() {
    POINT p{};
    GetCursorPos(&p);
    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING, Show, L"打开 Lumen");
    AppendMenuW(menu, MF_STRING | (starts() ? MF_CHECKED : 0), Switch, L"登录时自动启动");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, Quit, L"退出");
    SetForegroundWindow(panel);
    int n = TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_RETURNCMD, p.x, p.y, 0, panel, nullptr);
    DestroyMenu(menu);
    PostMessageW(panel, WM_NULL, 0, 0);
    if (n == Switch) {
        if (!changeStartup(!starts())) {
            show(Show);
            notify(L"无法修改登录启动项");
        }
        redraw();
    } else if (n)
        command(n);
}
static void adjust(int id, int delta) {
    auto a = findHit(id);
    if (!a || a->end <= a->start || id < 0 || id >= Count)
        return;
    auto &f = active().f[id];
    int v = (int)bound(shown(f) + delta, 0, f.maximum);
    if (v != shown(f)) {
        sendValue(id, v);
        redraw();
    }
}
#include "tray.h"
static void keyAction(int key) {
    if (key == VK_ESCAPE) {
        back();
        return;
    }
    if (!hitCount)
        return;
    if (key == VK_TAB || key == VK_UP || key == VK_DOWN) {
        bool reverse = key == VK_UP || (key == VK_TAB && GetKeyState(VK_SHIFT) < 0);
        int i = 0;
        while (i < hitCount && hits[i].id != focusId)
            i++;
        if (i == hitCount)
            i = reverse ? hitCount - 1 : 0;
        else
            i = (i + (reverse ? -1 : 1) + hitCount) % hitCount;
        auto a = hits[i];
        focusId = a.id;
        if (a.y < scrollOffset)
            scrollOffset = a.y;
        if (a.y + a.h > scrollOffset + height)
            scrollOffset = a.y + a.h - height;
        redraw();
    } else if (findHit(focusId)) {
        if (key == VK_RETURN || key == VK_SPACE)
            activate(focusId);
        if (key == VK_LEFT || key == VK_RIGHT)
            adjust(focusId, (key == VK_RIGHT ? 1 : -1) * (GetKeyState(VK_SHIFT) < 0 ? 5 : 1));
    }
}
static LRESULT CALLBACK windowProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    float x = (GET_X_LPARAM(lp) + inset()) / dpi, y = (GET_Y_LPARAM(lp) + inset()) / dpi + scrollOffset;
    if (taskbarCreated && msg == taskbarCreated && !preview) {
        stopWheel();
        addTray();
        return 0;
    }
    switch (msg) {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps{};
        auto dc = BeginPaint(h, &ps);
        if (visible)
            paint(dc);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_ACTIVATE:
        if (LOWORD(wp) == WA_INACTIVE && quick && visible && !placing) {
            dismissed = GetTickCount64();
            hide();
        }
        break;
    case WM_DESTROY:
        stopPulse();
        break;
    case WM_CLOSE:
        hide();
        return 0;
    case WM_ENDSESSION:
        if (wp)
            command(Quit);
        return 0;
    case WM_DISPLAYCHANGE:
    case WM_DEVICECHANGE:
        stopPulse();
        topologyDirty = true;
        if (visible && !preview)
            SetTimer(h, Rescan, 650, nullptr);
        return msg == WM_DEVICECHANGE ? TRUE : 0;
    case WM_POWERBROADCAST:
        stopPulse();
        if (wp == PBT_APMRESUMEAUTOMATIC)
            topologyDirty = true;
        if (visible && wp == PBT_APMRESUMEAUTOMATIC)
            SetTimer(h, Rescan, 850, nullptr);
        return TRUE;
    case WM_MOVE:
        if (!placing && visible && rim)
            placeRim();
        break;
    case WM_SETTINGCHANGE:
        stopPulse();
        if (tray.hWnd && (!lp || !lstrcmpiW((LPCWSTR)lp, L"ImmersiveColorSet")))
            trayIcon(true);
        if (visible) {
            prepare();
            redraw();
        }
        break;
    case WM_DPICHANGED: {
        dpi = LOWORD(wp) / 96.f;
        if (visible && !placing) {
            RECT r = *(RECT *)lp;
            SetWindowPos(h, nullptr, r.left, r.top, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOZORDER);
            layout();
        }
        return 0;
    }
    case WM_EXITSIZEMOVE:
        layout();
        return 0;
    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT) {
            SetCursor(LoadCursorW(nullptr, hover != None ? IDC_HAND : IDC_ARROW));
            return TRUE;
        }
        break;
    case WM_MOUSEMOVE: {
        if (dragging()) {
            drag(x);
            return 0;
        }
        int id = hit(x, y);
        if (id != hover) {
            sliderResidual = 0;
            hover = id;
            auto hot = findHit(id);
            if (hot && hot->end > hot->start) {
                hoverTime = GetTickCount64();
                animate();
            } else
                redraw();
        }
        TRACKMOUSEEVENT t{sizeof t, TME_LEAVE, h, 0};
        TrackMouseEvent(&t);
        return 0;
    }
    case WM_MOUSELEAVE:
        sliderResidual = 0;
        hover = None;
        redraw();
        return 0;
    case WM_LBUTTONDOWN: {
        focusId = None;
        down = hit(x, y);
        auto a = findHit(down);
        if (!a) {
            if (!quick && y < 65)
                SendMessageW(h, WM_NCLBUTTONDOWN, HTCAPTION, GetMessagePos());
            return 0;
        }
        SetCapture(h);
        if (a->end > a->start) {
            dragScreen = selected;
            dragId = down;
            dragEpoch = generation;
            dragLast = -1;
            drag(x);
            SetTimer(h, Dispatch, 90, nullptr);
        }
        redraw();
        return 0;
    }
    case WM_LBUTTONUP: {
        int id = down;
        bool click = id != None && id == hit(x, y) && !dragging();
        if (dragging())
            drag(x);
        endDrag();
        if (click)
            activate(id);
        return 0;
    }
    case WM_CAPTURECHANGED:
        if (down != None)
            endDrag();
        return 0;
    case WM_KEYDOWN:
        keyAction((int)wp);
        return 0;
    case WM_MOUSEWHEEL: {
        int steps =
            wheelSteps(GET_WHEEL_DELTA_WPARAM(wp), sliderResidual, (GET_KEYSTATE_WPARAM(wp) & MK_SHIFT) != 0);
        if (contentEnd > height) {
            scrollOffset = bound(scrollOffset - steps * 45, 0, contentEnd - height);
            redraw();
        } else if (steps)
            adjust(hover, steps);
        return 0;
    }
    case WM_TIMER:
        if (wp == Pulse) {
            tickPulse();
            return 0;
        }
        if (wp == CheckHover) {
            if (!mouseOverTray())
                stopWheel();
            return 0;
        }
        if (wp == Motion) {
            if (progress(openTime, 260) >= 1 && progress(pageTime, 195) >= 1 &&
                progress(toggleTime, 235) >= 1 && progress(hoverTime, 130) >= 1)
                KillTimer(h, Motion);
            redraw();
        } else if (wp == Notify) {
            note[0] = 0;
            KillTimer(h, Notify);
            redraw();
        } else if (wp == Rescan) {
            if (dragging() || pendingWrites())
                return 0;
            KillTimer(h, Rescan);
            if (page != Details && page != Home && page != Diagnostics)
                moveTo(Home);
            refresh();
        } else if (wp == Dispatch)
            flushSlider();
        return 0;
    case TrayScroll:
        if (wheelListener && mouseOverTray())
            scrollBrightness(wheelSteps(GET_WHEEL_DELTA_WPARAM(wp), trayResidual, GetKeyState(VK_SHIFT) < 0));
        return 0;
    case TrayMsg:
        lp = LOWORD(lp);
        if (lp == WM_MOUSEMOVE || lp == NIN_POPUPOPEN) {
            armWheel();
            return 0;
        }
        if (lp == WM_RBUTTONDOWN || lp == WM_LBUTTONDOWN)
            stopWheel();
        if ((lp == NIN_SELECT || lp == NIN_KEYSELECT || (!iconV4 && lp == WM_LBUTTONUP)) &&
            GetTickCount64() - dismissed > 220)
            command(Quick);
        if (lp == WM_CONTEXTMENU || (!iconV4 && lp == WM_RBUTTONUP))
            contextMenu();
        return 0;
    case CommandMsg:
        command((int)wp);
        return 0;
    case ResultMsg: {
        auto r = (Reply *)lp;
        result(*r);
        HeapFree(GetProcessHeap(), 0, r);
        return 0;
    }
    }
    return DefWindowProcW(h, msg, wp, lp);
}
int WINAPI wWinMain(HINSTANCE ins, HINSTANCE, LPWSTR args, int) {
    instance = ins;
    // No text fields. Avoid starting a text input service in the tray process.
    ImmDisableIME(0);
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    preview = wcsstr(args, L"--preview") != nullptr;
    if (preview)
        className = L"Lumen.Glass.3.Preview";
    int cmd = wcsstr(args, L"--quit")    ? Quit
              : wcsstr(args, L"--quick") ? Quick
              : wcsstr(args, L"--hide")  ? Hide
                                         : Show;
    bool silent = wcsstr(args, L"--background") != nullptr;
    HANDLE mutex = CreateMutexW(nullptr, TRUE, className);
    if (mutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND other = nullptr;
        for (int i = 0; i < 30 && !other; i++) {
            other = FindWindowW(className, nullptr);
            if (!other)
                Sleep(20);
        }
        if (other && !silent) {
            DWORD pid = 0;
            GetWindowThreadProcessId(other, &pid);
            AllowSetForegroundWindow(pid);
            PostMessageW(other, CommandMsg, cmd, 0);
        }
        return 0;
    }
    if (cmd == Quit || cmd == Hide)
        return 0;
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof wc;
    wc.hInstance = ins;
    wc.lpfnWndProc = windowProc;
    wc.lpszClassName = className;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(ins, MAKEINTRESOURCEW(1));
    if (!RegisterClassExW(&wc))
        return 1;
    panel = CreateWindowExW(WS_EX_TOOLWINDOW, className, L"Lumen", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, ins,
                            nullptr);
    if (!panel)
        return 2;
    taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    if (!preview)
        addTray();
    if (!silent)
        command(cmd);
    MSG m{};
    while (GetMessageW(&m, nullptr, 0, 0) > 0) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    stopWheel();
    if (!preview)
        Shell_NotifyIconW(NIM_DELETE, &tray);
    if (tray.hIcon)
        DestroyIcon(tray.hIcon);
    DestroyWindow(panel);
    return 0;
}
