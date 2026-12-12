#pragma once
// The shell reports mouse entry for our icon but doesn't forward wheel input.
// Arm the wheel listener on entry only; release on leave, click or shell restart.
constexpr UINT TrayScroll = WM_APP + 8;
constexpr UINT_PTR CheckHover = 10;
static HHOOK wheelListener;
static RECT trayRect;
static int trayResidual, sliderResidual;

static int wheelSteps(int delta, int &residual, bool fast) {
    residual += delta;
    int ticks = residual / WHEEL_DELTA;
    residual %= WHEEL_DELTA;
    return ticks * (fast ? 5 : 1);
}
static void updateHint() {
    if (preview || !tray.hWnd)
        return;
    WCHAR tip[128] = L"Lumen  ·  滚轮调亮度";
    if (total) {
        const auto &s = active();
        WCHAR detail[40]{};
        if (s.locked & 1)
            lstrcpyW(detail, L"亮度当前只读");
        else if (s.f[Light].valid)
            wsprintfW(detail, L"亮度 %d%%  ·  滚轮调节", pct(s.f[Light]));
        else
            lstrcpyW(detail, s.linkFailed ? L"DDC/CI 通信失败" : L"亮度不可用");
        wsprintfW(tip, L"%s\n%s", s.name, detail);
    }
    if (lstrcmpW(tip, tray.szTip)) {
        lstrcpynW(tray.szTip, tip, ARRAYSIZE(tray.szTip));
        UINT old = tray.uFlags;
        tray.uFlags = NIF_TIP | NIF_SHOWTIP;
        Shell_NotifyIconW(NIM_MODIFY, &tray);
        tray.uFlags = old;
    }
}
static void stopWheel() {
    KillTimer(panel, CheckHover);
    if (wheelListener) {
        UnhookWindowsHookEx(wheelListener);
        wheelListener = nullptr;
    }
    trayResidual = 0;
}
static bool mouseOverTray() {
    NOTIFYICONIDENTIFIER id{};
    id.cbSize = sizeof id;
    id.hWnd = panel;
    id.uID = tray.uID;
    POINT pt{};
    RECT bounds{};
    // A collapsed overflow icon can resolve to the chevron. Never follow it there.
    if (!GetCursorPos(&pt) || FAILED(Shell_NotifyIconGetRect(&id, &bounds)) || !PtInRect(&bounds, pt) ||
        (wheelListener && !EqualRect(&bounds, &trayRect)))
        return false;
    trayRect = bounds;
    DWORD host = 0, under = 0;
    GetWindowThreadProcessId(GetShellWindow(), &host);
    GetWindowThreadProcessId(WindowFromPoint(pt), &under);
    return host && under == host;
}
static LRESULT CALLBACK iconWheel(int n, WPARAM event, LPARAM data) {
    if (n == HC_ACTION && event == WM_MOUSEWHEEL) {
        const auto &e = *(const MSLLHOOKSTRUCT *)data;
        if (PtInRect(&trayRect, e.pt) && PostMessageW(panel, TrayScroll, e.mouseData, 0))
            return 1;
    }
    return CallNextHookEx(nullptr, n, event, data);
}
static void armWheel() {
    if (!preview && !wheelListener && mouseOverTray()) {
        wheelListener = SetWindowsHookExW(WH_MOUSE_LL, iconWheel, instance, 0);
        if (wheelListener && !SetTimer(panel, CheckHover, 125, nullptr))
            stopWheel();
    }
}
static void scrollBrightness(int ticks) {
    if (!ticks || dragging())
        return;
    if (preview) {
        if (total && active().f[Light].valid)
            adjust(Light, ticks);
        return;
    }
    // Keep the selected physical display, never fall through to another one on disconnect.
    if (!total || topologyDirty) {
        if (visible || pendingWrites())
            return;
        Screen fresh[MaxScreens]{};
        int n = 0;
        if (!topology(fresh, n))
            return;
        int next = total ? matchScreen(active(), fresh, n) : 0;
        if (next < 0)
            return;
        invalidateJobs();
        memcpy(monitors, fresh, sizeof monitors);
        selected = next;
        total = n;
        topologyDirty = false;
    }
    auto &s = active();
    if (s.target.cloned || s.f[Hdr].pending || (s.locked & 1)) {
        updateHint();
        return;
    }
    auto &f = s.f[Light];
    if (visible) {
        if (f.valid)
            sendValue(Light, stepValue(shown(f), f.maximum, ticks));
        redraw();
        return;
    }
    Job j{s.target, generation, ++sequence, selected, Light, 0};
    j.relative = true;
    j.wheelDelta = ticks;
    if (enqueue(j)) {
        f.requested = stepValue(shown(f), f.maximum, ticks);
        f.pending = j.serial;
    }
}
