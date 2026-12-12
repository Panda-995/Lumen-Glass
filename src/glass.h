#pragma once
// GDI regions have one-bit edges. Keep the blur inside a single, smooth
// alpha contour. The small owned surface is only regenerated on resize.
static HWND rim;
static int rimW, rimH, rimPad;
static Ink premultiply(Ink color, float opacity) {
    unsigned a = (unsigned)(bound(opacity) * 255 + .5f);
    return a << 24 | (((color >> 16 & 255) * a + 127) / 255) << 16 |
           (((color >> 8 & 255) * a + 127) / 255) << 8 | ((color & 255) * a + 127) / 255;
}
static void dropRim() {
    if (rim) {
        DestroyWindow(rim);
        rim = nullptr;
    }
    rimW = rimH = 0;
}
static void placeRim(bool rebuild = false) {
    if (!visible || !IsWindowVisible(panel))
        return;
    RECT r{};
    GetWindowRect(panel, &r);
    int gap = inset();
    InflateRect(&r, gap, gap);
    int w = r.right - r.left, h = r.bottom - r.top;
    if (w < 50 || h < 50)
        return;
    int pad = px(15);
    if (rim && !rebuild && rimW == w && rimH == h && rimPad == pad) {
        SetWindowPos(rim, nullptr, r.left - pad, r.top - pad, 0, 0,
                     SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_SHOWWINDOW);
        return;
    }
    if (!rim)
        rim = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
                              L"Static", nullptr, WS_POPUP, 0, 0, 0, 0, panel, nullptr, instance, nullptr);
    if (!rim)
        return;
    Surface edge{};
    if (!edge.resize(w + 2 * pad, h + 2 * pad))
        return;
    ZeroMemory(edge.pixels, size_t(edge.w) * edge.h * 4);
    float radius = px(24);
    for (int j = 0; j < edge.h; j++) {
        float y = j - pad + .5f, dy = fabsf(y - h * .5f) - (h * .5f - radius);
        float top = bound(1 - y / h);
        for (int i = 0; i < edge.w; i++) {
            float x = i - pad + .5f, dx = fabsf(x - w * .5f) - (w * .5f - radius);
            if (dx < 0 && dy < 0)
                continue;
            float d = ((dx > 0 && dy > 0) ? sqrtf(dx * dx + dy * dy) : (dx > dy ? dx : dy)) - radius;
            float side = radius - (dx > dy ? dx : dy);
            if (d < -23 * dpi || d > pad)
                continue;
            float light = bound(.40f * top + .36f * (1 - x / w) + .16f);
            float shadow = .27f * bound(1 - d / pad) * bound(1 - d / pad);
            float coverage = bound(.5f - d);
            float inside = bound((d + 1.78f * dpi) / dpi);
            Ink tone = mix(0xff465469, 0xff9db6d0, light);
            tone = mix(tone, 0xffe9f6ff, light * bound((d + 1.55f * dpi) / dpi) * .65f);
            // Feather both sides of the inscribed blur surface. No native effect goes past the curved outline.
            float depth = -d / dpi;
            float refraction = bound((16.5f - depth) / 9);
            refraction = refraction * refraction * (3 - 2 * refraction);
            float envelope = bound(1 - (depth - 7) * .028f * (depth - 7));
            Ink base = mix(0xff191f30, 0xff566176, light);
            tone = mix(base, tone, inside);
            float weight = side < gap ? .69f + .31f * envelope : .98f * refraction;
            inside = inside + (1 - inside) * weight;
            float a = coverage * inside + (1 - coverage) * shadow;
            Ink c = mix(0xff060916, tone, a > 0 ? coverage * inside / a : 0);
            ((Ink *)edge.pixels)[j * edge.w + i] = premultiply(c, a);
        }
    }
    POINT dest{r.left - pad, r.top - pad}, origin{};
    SIZE size{edge.w, edge.h};
    BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    if (UpdateLayeredWindow(rim, nullptr, &dest, &size, edge.dc, &origin, 0, &blend, ULW_ALPHA)) {
        rimW = w;
        rimH = h;
        rimPad = pad;
        HWND prev = GetWindow(panel, GW_HWNDPREV);
        SetWindowPos(rim, prev, 0, 0, 0, 0,
                     (prev == rim ? SWP_NOZORDER : 0) | SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE |
                         SWP_SHOWWINDOW | SWP_NOOWNERZORDER);
    }
    edge.drop();
}
// A monochrome sun drawn at taskbar pixel size. Supersample the eight rays
// and the hollow center without initializing the UI renderer at login.
static HICON brightnessIcon(int n, bool darkInk) {
    Surface icon{};
    if (n < 12 || n > 256 || !icon.resize(n, n))
        return nullptr;
    for (int j = 0; j < n; j++)
        for (int i = 0; i < n; i++) {
            int count = 0;
            for (int v = 0; v < 6; v++)
                for (int u = 0; u < 6; u++) {
                    float x = fabsf((i + (u + .5f) / 6) / n - .5f) * 16,
                          y = fabsf((j + (v + .5f) / 6) / n - .5f) * 16;
                    if (y > x) {
                        float t = x;
                        x = y;
                        y = t;
                    }
                    float rad = x * x + y * y;
                    float rx = x, ry = y;
                    if (y > .41421356f * x) {
                        rx = (x + y) * .70710678f;
                        ry = (x - y) * .70710678f;
                    }
                    rx -= bound(rx, 5.8f, 7.f);
                    if ((rad >= 2.30f * 2.30f && rad <= 3.90f * 3.90f) || rx * rx + ry * ry < .77f * .77f)
                        count++;
                }
            ((Ink *)icon.pixels)[j * n + i] = premultiply(darkInk ? 0xff171b20 : white, count / 36.f);
        }
    HBITMAP mask = CreateBitmap(n, n, 1, 1, nullptr);
    ICONINFO ii{TRUE, 0, 0, mask, icon.bitmap};
    HICON result = CreateIconIndirect(&ii);
    DeleteObject(mask);
    icon.drop();
    return result;
}
static void trayIcon(bool update) {
    if (preview)
        return;
    DWORD light = 1, cb = sizeof light;
    RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                 L"SystemUsesLightTheme", RRF_RT_REG_DWORD, nullptr, &light, &cb);
    int n = GetSystemMetricsForDpi(SM_CXSMICON, GetDpiForSystem());
    HICON fresh = brightnessIcon(n, light != 0);
    if (!fresh)
        return;
    HICON old = tray.hIcon;
    tray.hIcon = fresh;
    if (update)
        Shell_NotifyIconW(NIM_MODIFY, &tray);
    if (old)
        DestroyIcon(old);
}
