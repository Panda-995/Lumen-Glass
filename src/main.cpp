
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define NTDDI_VERSION 0x0A000010
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <objidl.h>
#include <gdiplus.h>
#include <math.h>

#include "display.h"
#include "paint.h"

constexpr WCHAR runKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr UINT TrayMsg = WM_APP + 1, CommandMsg = WM_APP + 2;
enum Command { Hide, Show, Quick, Quit, Switch };
enum Action {
    None = -1,
    Close = 100,
    Refresh,
    Expand,
    Devices,
    More,
    Startup,
    Back,
    Info,
    Blacks,
    EnableRGB,
    Confirm,
    Cancel,
    Choice = 200
};
enum View { Home, Details, PickScreen, PickPreset, PickInput, PickMode, Diagnostics, Shadows, Warning };
enum Timers { Motion = 1, Notify, Rescan, Dispatch, Pulse };
static const WCHAR *names[] = {L"亮度", L"对比度", L"音量",     L"静音",   L"色温",       L"红色",
                               L"绿色", L"蓝色",   L"锐度",     L"饱和度", L"色调",       L"红色",
                               L"绿色", L"蓝色",   L"图像模式", L"输入源", L"关闭显示器", L"HDR"};
static const WCHAR *className = L"Lumen.Glass.3";
static HINSTANCE instance;
static ULONG_PTR token;
static UINT taskbarCreated;
static NOTIFYICONDATAW tray;
static bool topologyDirty = true;
static bool quick, visible, autoStart, reduced, acrylic;
static int page, hover = None, down = None, focusId = None, choiceValue;
static float width, height, margin, scrollOffset, contentEnd, maxHeight;
static int px(float x) { return int(x * dpi + .5f); }
static int inset() { return int(ceilf(.293f * px(24))) + 1; }
static int shown(const Feature &f) { return f.pending ? f.requested : f.value; }
static int pct(const Feature &f) { return f.maximum ? (shown(f) * 100 + f.maximum / 2) / f.maximum : 0; }
static bool pendingWrites() {
    for (int i = 0; i < total; i++)
        for (auto &f : monitors[i].f)
            if (f.pending)
                return true;
    return false;
}
static Screen &active() { return monitors[selected]; }
static WCHAR note[128];
static ULONGLONG openTime, pageTime, toggleTime, hoverTime;
static int pageDirection = 1;
static int animatedSwitch = None;
static void layout(bool position = false);
static void show(int cmd);
static void hide();
static void activate(int id);
static void stopPulse();
static void identifyScreen(const Target &target);
static void command(int cmd);
static void redraw() {
    if (visible)
        InvalidateRect(panel, nullptr, FALSE);
}
static void notify(const WCHAR *s) {
    if (!visible)
        return;
    lstrcpynW(note, s, 128);
    SetTimer(panel, Notify, 2750, nullptr);
    redraw();
}
static void animate() {
    redraw();
    if (!reduced && visible)
        SetTimer(panel, Motion, 15, nullptr);
}
static float progress(ULONGLONG start, int ms) {
    if (!start || reduced)
        return 1;
    float v = bound(float(GetTickCount64() - start) / ms);
    return 1 - (1 - v) * (1 - v) * (1 - v);
}
static bool startupCommand(WCHAR *dest) {
    WCHAR path[MAX_PATH];
    DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (!n || n >= MAX_PATH)
        return false;
    wsprintfW(dest, L"\"%s\" --background", path);
    return true;
}
static bool starts() {
    WCHAR got[512]{}, expected[512]{};
    DWORD size = sizeof got;
    return startupCommand(expected) &&
           !RegGetValueW(HKEY_CURRENT_USER, runKey, L"lumen", RRF_RT_REG_SZ, nullptr, got, &size) &&
           !lstrcmpiW(expected, got);
}
static bool changeStartup(bool on) {
    if (preview) {
        autoStart = on;
        return true;
    }
    WCHAR cmd[512]{};
    if (!startupCommand(cmd))
        return false;
    LONG err = on ? RegSetKeyValueW(HKEY_CURRENT_USER, runKey, L"lumen", REG_SZ, cmd,
                                    (lstrlenW(cmd) + 1) * sizeof(WCHAR))
                  : (starts() ? RegDeleteKeyValueW(HKEY_CURRENT_USER, runKey, L"lumen") : ERROR_FILE_NOT_FOUND);
    autoStart = starts();
    return !err && autoStart == on;
}
static int matchScreen(const Screen &old, Screen *list, int n) {
    int match = -1, count = 0;
    for (int i = 0; i < n; i++) {
        const auto &a = old.identity, &b = list[i].identity;
        if (a.serialHash && b.serialHash && a.serialHash != b.serialHash)
            continue;
        if (same(old.target, list[i].target))
            return i;
        if (a.model[0] && !lstrcmpiW(a.model, b.model) && a.serialHash && a.serialHash == b.serialHash) {
            match = i;
            ++count;
        }
    }
    return count == 1 ? match : -1;
}
static void scanActive(bool detail) {
    if (!total || preview || !visible)
        return;
    auto &s = active();
    if (s.busy[detail] || s.scanned[detail])
        return;
    s.busy[detail] = enqueue({s.target, generation, 0, selected, -1 - int(detail), 0});
    if (!s.busy[detail])
        notify(L"无法启动检测，请重试");
}
static void mock() {
    total = 2;
    for (int i = 0; i < 2; i++) {
        auto &s = monitors[i];
        s.target.pro = !i;
        s.target.bits = 10;
        s.identity = {};
        lstrcpyW(s.identity.model, i ? L"GWD2160" : L"TCL2006");
        s.identity.widthMm = i ? 340 : 600;
        s.identity.heightMm = i ? 220 : 340;
        s.identity.year = 2026;
        s.identity.verified = true;
        s.mccs = i ? 0 : 0x201;
        s.linkFailed = i;
        s.lastError = i ? 0xC0262582 : 0;
        lstrcpyW(s.name, i ? L"ARZOPA" : L"27U8A Pro");
        lstrcpyW(s.info, i ? L"1600 × 2560   ·   60 Hz" : L"3840 × 2160   ·   160 Hz");
        s.portrait = i != 0;
        s.scanned[0] = s.scanned[1] = true;
        int values[] = {78, 51, 36, 2, 6, 47, 48, 50, 60, 56, 50, 50, 50, 50, 1, 15, 1, 0};
        for (int k = 0; k < Count; k++) {
            auto &f = s.f[k];
            f.value = values[k];
            f.maximum = k == Hdr ? 1 : 100;
            f.valid = !i || k == Hdr;
        }
        s.f[Preset] = {6, 255, 4, {5, 6, 8, 11}, !i, 0, 0};
        s.f[Input] = {15, 14, 4, {17, 18, 15, 16}, !i, 0, 0};
        s.f[Mode] = {1, 255, 3, {1, 2, 3}, !i, 0, 0};
        s.f[Power] = {1, 255, 3, {1, 4, 5}, !i, 0, 0};
    }
}
static void refresh(bool warm = false) {
    if (!visible)
        return;
    stopPulse();
    if (preview) {
        if (!total)
            mock();
    } else {
        if (pendingWrites()) {
            SetTimer(panel, Rescan, 240, nullptr);
            return;
        }
        Screen fresh[MaxScreens]{};
        int n = 0;
        bool ok = topology(fresh, n);
        if (!ok) {
            notify(L"未找到显示器，请重新检测");
            n = 0;
        }
        int sel = matchScreen(active(), fresh, n);
        if (sel < 0)
            sel = 0;
        if (warm)
            for (int i = 0; i < n; i++)
                for (int j = 0; j < total; j++) {
                    auto &prev = monitors[j];
                    if (same(prev.target, fresh[i].target) &&
                        prev.identity.serialHash == fresh[i].identity.serialHash &&
                        prev.f[Hdr].value == fresh[i].f[Hdr].value) {
                        fresh[i].locked = prev.locked;
                        fresh[i].verified = prev.verified;
                    }
                }
        if (warm && n && same(active().target, fresh[sel].target) &&
            active().identity.serialHash == fresh[sel].identity.serialHash &&
            active().f[Hdr].value == fresh[sel].f[Hdr].value) {
            for (int k = Light; k < Preset; k++)
                fresh[sel].f[k] = active().f[k];
        }
        invalidateJobs();
        memcpy(monitors, fresh, sizeof monitors);
        total = n;
        selected = sel;
        topologyDirty = false;
        scanActive(false);
        if (page == Details || page == Diagnostics || page == Shadows)
            scanActive(true);
    }
    layout();
}
static int dragId = None, dragScreen;
static unsigned dragEpoch;
static int proposed, dragLast;
static bool dragging() { return dragId != None && dragScreen == selected && dragEpoch == generation; }
static void sendValue(int k, int v) {
    auto &s = active();
    auto &f = s.f[k];
    if (!f.valid || !total || (s.locked & (1u << k)) || (rgb(k) && s.f[Preset].pending))
        return;
    if (k != Hdr && s.f[Hdr].pending)
        return;
    if (picker(k) && !listed(f, v))
        return;
    if (!picker(k) && k != Mute && k != Power && (v < 0 || v > f.maximum))
        return;
    if (preview) {
        if (k == Preset && s.target.pro) {
            for (int i = Red; i <= Blue; i++) {
                s.f[i].maximum = v == 11 ? 255 : 100;
                s.f[i].value = v == 11 ? 121 : 47;
            }
        }
        f.value = v;
        redraw();
        return;
    }
    Job j{s.target, generation, ++sequence, selected, k, v, f.highLevel};
    j.maximum = f.maximum;
    if (!enqueue(j)) {
        notify(L"写入失败，请重试");
        return;
    }
    f.pending = j.serial;
    f.requested = v;
    s.seen |= 1u << k;
    if (k == Hdr)
        redraw();
}
static void updateHint();
static void result(Reply &r) {
    auto j = r.j;
    if (j.epoch != generation || j.screen >= total)
        return;
    Screen &s = monitors[j.screen];
    int k = j.key;
    if (k < 0) {
        int i = -1 - k;
        s.busy[i] = false;
        if (i == 1) {
            s.advertised = j.advertised;
            s.mccs = j.mccs;
        }
        if (!r.ok)
            s.lastError = j.error;
        s.scanned[i] = true;
        if (i == 0 && !r.ok) {
            s.linkFailed = true;
            s.scanned[1] = true;
        }
        if (i == 0 && !s.linkFailed && !(s.seen & 15) && j.screen == selected)
            scanActive(true);
        for (int q = i ? Preset : Light; q < (i ? Hdr : Preset); q++)
            if (!(s.seen & (1u << q)))
                s.f[q] = {};
    } else {
        auto &f = s.f[k];
        if (!j.serial) {
            s.seen |= 1u << k;
            if (!f.pending)
                f = r.f;
        } else {
            if (f.pending != j.serial)
                return;
            f.pending = 0;
            if (r.f.valid) {
                f.valid = true;
                f.value = r.f.value;
                f.highLevel = r.f.highLevel;
                if (r.f.maximum)
                    f.maximum = r.f.maximum;
            }
            if (r.ok && (k == Preset || k == Hdr || k == Mode)) {
                s.locked = 0;
                s.verified = 0;
            }
            if (r.ok && r.f.valid && !(j.relative && !j.wheelDelta))
                s.verified |= 1u << k;
            if (!r.ok && r.f.valid && r.f.value != j.value && k != Hdr) {
                s.verified &= ~(1u << k);
                s.locked |= 1u << k;
            }
            if (j.relative && !r.f.valid) {
                f.valid = false;
                s.lastError = j.error;
                s.linkFailed = !!j.error;
            }
            if (!r.ok && j.screen == selected)
                notify(k == Hdr                 ? L"HDR 未切换，请检查 Windows 显示设置"
                       : (s.locked & (1u << k)) ? L"当前模式未接受修改，换模式后点刷新"
                                                : L"未能确认修改，请检查显示器模式");
            if (r.ok && (k == Input || k == Hdr || k == Mode))
                topologyDirty = true;
            if (r.ok && (k == Input || k == Hdr || k == Mode) && visible)
                SetTimer(panel, Rescan, 550, nullptr);
        }
    }
    if (j.screen == selected && (k == Light || k == -1))
        updateHint();
    if (visible && j.screen == selected) {
        layout();
        redraw();
    }
}
static const WCHAR *description(int k, int v, WCHAR *buf) {
    if (k == Preset) {
        const WCHAR *values[] = {L"",        L"sRGB",       L"原生",   L"4000 K", L"5000 K",
                                 L"6500 K",  L"7500 K",     L"8200 K", L"9300 K", L"10000 K",
                                 L"11500 K", L"自定义 RGB", L"用户 2", L"用户 3"};
        if (v > 0 && v < (int)ARRAYSIZE(values))
            return values[v];
    } else if (k == Input) {
        switch (v) {
        case 1:
            return L"VGA 1";
        case 2:
            return L"VGA 2";
        case 3:
            return L"DVI 1";
        case 4:
            return L"DVI 2";
        case 15:
            return L"DisplayPort 1";
        case 16:
            return L"DisplayPort 2";
        case 17:
            return L"HDMI 1";
        case 18:
            return L"HDMI 2";
        }
    }
    wsprintfW(buf, k == Mode ? L"模式 %02X" : L"0x%02X", v);
    return buf;
}
static int choiceKey();
#include "ui.h"

static int choiceKey() { return page == PickMode ? Mode : page == PickInput ? Input : Preset; }
static void moveTo(int p) {
    pageDirection = (p == Home || (p == Details && page != Home) || page == Warning) ? -1 : 1;
    page = p;
    pageTime = GetTickCount64();
    hover = focusId = None;
    scrollOffset = 0;
    note[0] = 0;
    if ((p == Details || p == Diagnostics) && !active().linkFailed)
        scanActive(true);
    layout();
    animate();
}
static void back() {
    if (page == Home)
        hide();
    else if (page == Warning && choiceValue > 0)
        moveTo(PickInput);
    else if (page == Shadows || page == PickMode || page == PickPreset || page == PickInput || page == Warning)
        moveTo(Details);
    else
        moveTo(Home);
}
static void activate(int id) {
    Screen &s = active();
    if (id >= Choice) {
        int i = id - Choice;
        if (page == PickScreen && i < total) {
            stopPulse();
            if (selected != i && !preview && !monitors[i].busy[0] && !monitors[i].busy[1]) {
                auto &next = monitors[i];
                next.seen = 0;
                next.linkFailed = false;
                next.scanned[0] = next.scanned[1] = false;
                for (int k = Preset; k < Hdr; k++)
                    if (!next.f[k].pending)
                        next.f[k] = {};
                hdrInfo(next.target, next.f[Hdr]);
            }
            selected = i;
            scanActive(false);
            moveTo(Home);
            identifyScreen(active().target);
        } else if (page == PickMode || page == PickInput || page == PickPreset) {
            int k = choiceKey();
            auto &f = s.f[k];
            if (i >= f.n)
                return;
            int v = f.choices[i];
            if (f.value == v)
                moveTo(Details);
            else if (k == Input) {
                choiceValue = v;
                moveTo(Warning);
            } else {
                sendValue(k, v);
                moveTo(Details);
            }
        }
        return;
    }
    switch (id) {
    case Close:
        hide();
        break;
    case Expand:
        show(Show);
        break;
    case Refresh:
        note[0] = 0;
        refresh();
        pageTime = GetTickCount64();
        animate();
        break;
    case Devices:
        if (total > 1)
            moveTo(PickScreen);
        else if (total == 1)
            identifyScreen(s.target);
        break;
    case Info:
        moveTo(Diagnostics);
        break;
    case Blacks:
        moveTo(Shadows);
        break;
    case Mode:
        moveTo(PickMode);
        break;
    case More:
        moveTo(Details);
        break;
    case Back:
    case Cancel:
        back();
        break;
    case EnableRGB:
        if (!s.f[Preset].pending && offerRGB())
            sendValue(Preset, 11);
        layout();
        redraw();
        break;
    case Preset:
        if (!s.f[Preset].pending)
            moveTo(PickPreset);
        break;
    case Input:
        moveTo(PickInput);
        break;
    case Power:
        choiceValue = -1;
        moveTo(Warning);
        break;
    case Confirm:
        if (page == Warning) {
            if (choiceValue > 0)
                sendValue(Input, choiceValue);
            else
                sendValue(Power, 4);
            moveTo(Details);
        }
        break;
    case Hdr:
    case Mute:
    case Startup:
        if (id == Startup) {
            if (!changeStartup(!autoStart)) {
                notify(L"无法修改登录启动项");
                return;
            }
        } else {
            auto &f = s.f[id];
            if (!f.valid || f.pending)
                return;
            sendValue(id, id == Hdr ? !f.value : (f.value == 1 ? 2 : 1));
        }
        animatedSwitch = id;
        toggleTime = GetTickCount64();
        animate();
        break;
    }
}
#include "window.h"
