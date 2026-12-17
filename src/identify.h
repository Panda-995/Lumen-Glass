#pragma once
// Four thin layered windows, not a full-screen bitmap. They exist only while
// confirming an explicit selection. The panel owns the timer, not the windows.
struct PulseStrip {
    HWND window;
    POINT at;
    Surface image;
};
static PulseStrip strips[4];
static ULONGLONG pulseStart;
static constexpr UINT pulseMs = 800, stillMs = 350;

static void stopPulse() {
    if (!strips[0].window)
        return;
    KillTimer(panel, Pulse);
    for (auto &s : strips) {
        if (s.window)
            DestroyWindow(s.window);
        s.window = nullptr;
        s.image.drop();
    }
}
static BYTE pulseAlpha(ULONGLONG ms) {
    if (ms >= pulseMs)
        return 0;
    // One smooth rise, then a longer, softer fall.
    float t = ms < 280 ? ms / 280.f : (pulseMs - ms) / 520.f;
    return BYTE(200 * t * t * (3 - 2 * t) + .5f);
}
static bool paintPulse(BYTE opacity) {
    POINT origin{};
    BLENDFUNCTION blend{AC_SRC_OVER, 0, opacity, AC_SRC_ALPHA};
    for (auto &s : strips) {
        SIZE size{s.image.w, s.image.h};
        if (!UpdateLayeredWindow(s.window, nullptr, &s.at, &size, s.image.dc, &origin, 0, &blend, ULW_ALPHA))
            return false;
    }
    return true;
}
static void tickPulse() {
    if (!strips[0].window)
        return; // A timer message can outlive cancellation.
    ULONGLONG ms = GetTickCount64() - pulseStart;
    if (ms >= (reduced ? stillMs : pulseMs) || (!reduced && !paintPulse(pulseAlpha(ms))))
        stopPulse();
}
static bool pulseBounds(const Target &target, RECT &r) {
    // Mock displays have no desktop coordinates. Preview the effect on the
    // panel's own monitor only in --preview; never guess in the live picker.
    bool mockScreen = preview && !target.handle && !target.dev[0];
    if (target.cloned || (!mockScreen && (topologyDirty || !target.handle || !target.dev[0])))
        return false;
    HMONITOR monitor = mockScreen ? MonitorFromWindow(panel, MONITOR_DEFAULTTONULL) : target.handle;
    MONITORINFOEXW mi{};
    mi.cbSize = sizeof mi;
    if (!monitor || !GetMonitorInfoW(monitor, &mi) || (!mockScreen && lstrcmpW(mi.szDevice, target.dev)))
        return false;
    r = mi.rcMonitor; // Include the taskbar, negative origins and rotated desktops.
    return true;
}
static void identifyScreen(const Target &target) {
    stopPulse();
    RECT r{};
    if (!visible || !IsWindowVisible(panel) || !pulseBounds(target, r))
        return;
    constexpr DWORD style = WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW;
    int pad = 0;
    Ink ramp[90]; // Up to 500% at 18 logical pixels.
    for (int i = 0; i < 4; ++i) {
        auto &s = strips[i];
        s.window = CreateWindowExW(style, L"Static", nullptr, WS_POPUP | WS_DISABLED, r.left, r.top, 1, 1,
                                   nullptr, nullptr, instance, nullptr);
        if (!s.window)
            return stopPulse();
        if (!i) {
            // The target and the panel can have different per-monitor DPI.
            pad = MulDiv(18, GetDpiForWindow(s.window), 96);
            if (pad < 1 || pad > int(ARRAYSIZE(ramp)) || 2 * pad >= r.right - r.left ||
                2 * pad >= r.bottom - r.top)
                return stopPulse();
            for (int d = 0; d < pad; ++d) {
                float v = d / float(pad), core = bound(1.5f - 9 * v);
                ramp[d] = premultiply(mix(blue, accent, .65f * core), .54f * (1 - v) * (1 - v) + .46f * core);
            }
        }
        // Top and bottom own the corners. Match the nearest edge there so
        // the glow is continuous and the translucent strips never overlap.
        bool horizontal = i < 2;
        s.at = {i == 3 ? r.right - pad : r.left, horizontal ? (i ? r.bottom - pad : r.top) : r.top + pad};
        int w = horizontal ? r.right - r.left : pad, h = horizontal ? pad : r.bottom - r.top - 2 * pad;
        if (!s.image.resize(w, h))
            return stopPulse();
        for (int y = 0; y < h; ++y) {
            Ink *row = (Ink *)s.image.pixels + y * w;
            for (int x = 0; x < w; ++x) {
                int d = horizontal ? y : x;
                if (i & 1)
                    d = pad - d - 1;
                if (horizontal) {
                    if (x < d)
                        d = x;
                    if (w - x - 1 < d)
                        d = w - x - 1;
                }
                row[x] = ramp[d];
            }
        }
    }
    if (!paintPulse(reduced ? 155 : 0))
        return stopPulse();
    pulseStart = GetTickCount64();
    if (!SetTimer(panel, Pulse, reduced ? stillMs : 16, nullptr))
        return stopPulse();
    for (auto &s : strips)
        if (!SetWindowPos(s.window, HWND_TOPMOST, 0, 0, 0, 0,
                          SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW))
            return stopPulse();
}
