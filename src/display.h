#pragma once
#include <physicalmonitorenumerationapi.h>
#include <highlevelmonitorconfigurationapi.h>
#include <lowlevelmonitorconfigurationapi.h>

// All state below Screen belongs to the window thread. Workers receive value copies.
enum Control { Light, Contrast, Volume, Mute, Preset, Red, Green, Blue, Sharp, Input, Power, Hdr, Count };
constexpr BYTE code[] = {0x10, 0x12, 0x62, 0x8D, 0x14, 0x16, 0x18, 0x1A, 0x87, 0x60, 0xD6};
constexpr int MaxScreens = 16, MaxChoices = 32;
struct Feature {
    int value, maximum, n, choices[MaxChoices];
    bool valid;
    unsigned pending;
    int requested;
    bool highLevel = false;
};
struct Target {
    HMONITOR handle;
    LUID adapter;
    UINT32 id;
    WCHAR dev[32], path[128];
    bool modern, cloned, pro;
};
struct Screen {
    Target target;
    WCHAR name[80], info[64];
    Feature f[Count];
    bool scanned[2], busy[2], portrait;
    unsigned seen, locked;
    bool linkFailed;
};
static Screen monitors[MaxScreens];
static int total, selected;
static unsigned generation, sequence;
static bool preview;
static HWND panel;
constexpr UINT ResultMsg = WM_APP + 4;
static bool same(const Target &a, const Target &b) {
    return a.adapter.HighPart == b.adapter.HighPart && a.adapter.LowPart == b.adapter.LowPart && a.id == b.id &&
           !lstrcmpW(a.path, b.path) && !lstrcmpW(a.dev, b.dev);
}
static bool hdrInfo(Target &t, Feature &f) {
    DISPLAYCONFIG_GET_ADVANCED_COLOR_INFO_2 v{};
    v.header = {DISPLAYCONFIG_DEVICE_INFO_GET_ADVANCED_COLOR_INFO_2, sizeof v, t.adapter, t.id};
    t.modern = DisplayConfigGetDeviceInfo(&v.header) == ERROR_SUCCESS;
    if (t.modern) {
        f.valid = v.highDynamicRangeSupported && !v.advancedColorLimitedByPolicy;
        f.value = v.activeColorMode == DISPLAYCONFIG_ADVANCED_COLOR_MODE_HDR;
    } else {
        DISPLAYCONFIG_GET_ADVANCED_COLOR_INFO old{};
        old.header = {DISPLAYCONFIG_DEVICE_INFO_GET_ADVANCED_COLOR_INFO, sizeof old, t.adapter, t.id};
        if (DisplayConfigGetDeviceInfo(&old.header) != ERROR_SUCCESS)
            return false;
        f.valid = old.advancedColorSupported && !old.advancedColorForceDisabled && !old.wideColorEnforced;
        f.value = old.advancedColorEnabled;
    }
    f.maximum = 1;
    return true;
}
static bool setHdr(Target t, int value) {
    Feature f{};
    if (!hdrInfo(t, f) || !f.valid)
        return false;
    if (f.value == value)
        return true;
    if (t.modern) {
        DISPLAYCONFIG_SET_HDR_STATE v{};
        v.header = {DISPLAYCONFIG_DEVICE_INFO_SET_HDR_STATE, sizeof v, t.adapter, t.id};
        v.enableHdr = value;
        return DisplayConfigSetDeviceInfo(&v.header) == ERROR_SUCCESS;
    }
    DISPLAYCONFIG_SET_ADVANCED_COLOR_STATE v{};
    v.header = {DISPLAYCONFIG_DEVICE_INFO_SET_ADVANCED_COLOR_STATE, sizeof v, t.adapter, t.id};
    v.enableAdvancedColor = value;
    return DisplayConfigSetDeviceInfo(&v.header) == ERROR_SUCCESS;
}
struct Match {
    Target *t;
    bool primary;
};
static BOOL CALLBACK findMonitor(HMONITOR h, HDC, LPRECT, LPARAM p) {
    auto &a = *(Match *)p;
    MONITORINFOEXW mi{};
    mi.cbSize = sizeof mi;
    if (GetMonitorInfoW(h, &mi) && !lstrcmpW(a.t->dev, mi.szDevice)) {
        a.t->handle = h;
        a.primary = (mi.dwFlags & MONITORINFOF_PRIMARY) != 0;
        return FALSE;
    }
    return TRUE;
}
static bool topology(Screen *out, int &size) {
    UINT32 np = 0, nm = 0;
    if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &np, &nm) || !np || np > 1024 || nm > 4096)
        return false;
    auto p = (DISPLAYCONFIG_PATH_INFO *)HeapAlloc(GetProcessHeap(), 0, np * sizeof(DISPLAYCONFIG_PATH_INFO));
    auto m = (DISPLAYCONFIG_MODE_INFO *)HeapAlloc(GetProcessHeap(), 0, nm * sizeof(DISPLAYCONFIG_MODE_INFO));
    bool ok = p && m && !QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &np, p, &nm, m, nullptr);
    size = 0;
    for (UINT32 i = 0; ok && i < np && size < MaxScreens; i++) {
        auto src = p[i].sourceInfo;
        auto dst = p[i].targetInfo;
        DISPLAYCONFIG_SOURCE_DEVICE_NAME a{};
        a.header = {DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME, sizeof a, src.adapterId, src.id};
        if (DisplayConfigGetDeviceInfo(&a.header))
            continue;
        DISPLAYCONFIG_TARGET_DEVICE_NAME b{};
        b.header = {DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME, sizeof b, dst.adapterId, dst.id};
        DisplayConfigGetDeviceInfo(&b.header);
        Screen s{};
        Target &t = s.target;
        t.adapter = dst.adapterId;
        t.id = dst.id;
        lstrcpynW(t.dev, a.viewGdiDeviceName, 32);
        lstrcpynW(t.path, b.monitorDevicePath, 128);
        Match match{&t, false};
        EnumDisplayMonitors(nullptr, nullptr, findMonitor, (LPARAM)&match);
        if (!t.handle)
            continue;
        if (*b.monitorFriendlyDeviceName)
            lstrcpynW(s.name, b.monitorFriendlyDeviceName, 80);
        else
            wsprintfW(s.name, L"显示器 %d", size + 1);
        // This DDC firmware uses 8-bit user gains but advertises a maximum of 100.
        t.pro =
            b.edidManufactureId == 0x6c50 && b.edidProductCodeId == 0x2006 && !lstrcmpiW(s.name, L"27U8A Pro");
        DEVMODEW dm{};
        dm.dmSize = sizeof dm;
        if (EnumDisplaySettingsW(t.dev, ENUM_CURRENT_SETTINGS, &dm)) {
            s.portrait = dm.dmPelsHeight > dm.dmPelsWidth;
            auto r = dst.refreshRate;
            unsigned hz =
                r.Denominator ? unsigned(double(r.Numerator) / r.Denominator + .5) : dm.dmDisplayFrequency;
            const WCHAR *link = dst.outputTechnology == DISPLAYCONFIG_OUTPUT_TECHNOLOGY_DISPLAYPORT_EXTERNAL
                                    ? L"   ·   DP"
                                : dst.outputTechnology == DISPLAYCONFIG_OUTPUT_TECHNOLOGY_HDMI ? L"   ·   HDMI"
                                                                                               : L"";
            wsprintfW(s.info, L"%u × %u   ·   %u Hz%s", dm.dmPelsWidth, dm.dmPelsHeight, hz, link);
        }
        hdrInfo(t, s.f[Hdr]);
        for (int j = 0; j < size; j++)
            if (out[j].target.handle == t.handle)
                t.cloned = out[j].target.cloned = true;
        if (match.primary && size) {
            out[size] = out[0];
            out[0] = s;
        } else
            out[size] = s;
        ++size;
    }
    if (p)
        HeapFree(GetProcessHeap(), 0, p);
    if (m)
        HeapFree(GetProcessHeap(), 0, m);
    bool duplicate[MaxScreens]{};
    for (int i = 0; i < size; i++)
        for (int j = i + 1; j < size; j++)
            if (!lstrcmpiW(out[i].name, out[j].name))
                duplicate[i] = duplicate[j] = true;
    for (int i = 0; i < size; i++)
        if (duplicate[i]) {
            WCHAR suffix[12];
            wsprintfW(suffix, L" · %d", i + 1);
            lstrcatW(out[i].name, suffix);
        }
    return ok && size;
}

// Parse just the VCP section. A byte inside a value list isn't another feature.
static int hexDigit(char c) {
    if (c >= '0' && c <= '9')
        return c - '0';
    c |= 32;
    return c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
}
static bool supports(const char *p, BYTE key, Feature &f) {
    for (; *p; p++)
        if ((p[0] | 32) == 'v' && (p[1] | 32) == 'c' && (p[2] | 32) == 'p')
            break;
    if (!*p)
        return false;
    p += 3;
    while (*p == ' ')
        p++;
    if (*p != '(')
        return false;
    int depth = 1, current = -1;
    bool found = false;
    while (*++p && depth) {
        if (*p == '(') {
            depth++;
            continue;
        }
        if (*p == ')') {
            depth--;
            continue;
        }
        int x = hexDigit(p[0]), y = hexDigit(p[1]);
        if (x < 0 || y < 0)
            continue;
        int v = x * 16 + y;
        p++;
        if (depth == 1) {
            current = v;
            found |= v == key;
        } else if (depth == 2 && current == key && f.n < MaxChoices)
            f.choices[f.n++] = v;
    }
    return found;
}
static bool rgb(int k) { return k >= Red && k <= Blue; }
static bool sample(HANDLE h, int k, Feature &f, bool byteGain = false) {
    DWORD x = 0, y = 0;
    MC_VCP_CODE_TYPE type{};
    if (!GetVCPFeatureAndVCPFeatureReply(h, code[k], &type, &x, &y) || x > 65535 || y > 65535)
        return false;
    if (k == Mute) {
        x &= 255;
        if (x != 1 && x != 2)
            return false;
    } else if (k == Input || k == Preset || k == Power)
        x &= 255;
    else {
        if (k == Volume) {
            x &= 255;
            y &= 255;
            if (x >= 254)
                return false;
        }
        // The 27U8A Pro reports max=100 even when custom RGB is encoded as bytes.
        if (byteGain && rgb(k) && y == 100)
            y = 255;
        if (!y || x > y || type != MC_SET_PARAMETER)
            return false;
    }
    f.value = (int)x;
    f.maximum = (int)y;
    f.valid = true;
    return true;
}
constexpr DWORD UnsupportedVcp = 0xC0262584;
static bool busError(DWORD e) { return e >= 0xC0262580 && e <= 0xC0262583; }
// Retry only transient transport failures. Some drivers support the high-level
// path even if direct VCP reads do not work. Pair reads and writes on that path.
static bool highRead(HANDLE h, int k, Feature &f) {
    DWORD lo = 0, v = 0, hi = 0;
    bool ok = k == Light      ? GetMonitorBrightness(h, &lo, &v, &hi)
              : k == Contrast ? GetMonitorContrast(h, &lo, &v, &hi)
                              : false;
    if (!ok || lo || !hi || hi > 65535 || v > hi)
        return false;
    f.highLevel = f.valid = true;
    f.value = v;
    f.maximum = hi;
    return true;
}
static bool probeValue(HANDLE h, int k, Feature &f, bool userGain, DWORD &err) {
    err = 0;
    SetLastError(0);
    if (sample(h, k, f, userGain))
        return true;
    err = GetLastError();
    if (err && err != UnsupportedVcp && (k == Light || k == Contrast || !busError(err))) {
        Sleep(65);
        if (sample(h, k, f, userGain)) {
            err = 0;
            return true;
        }
        err = GetLastError();
    }
    if (k == Light || k == Contrast) {
        if (highRead(h, k, f)) {
            err = 0;
            return true;
        }
    }
    return false;
}
static bool listed(const Feature &f, int value) {
    for (int i = 0; i < f.n; i++)
        if (f.choices[i] == value)
            return true;
    return false;
}
struct Job {
    Target t;
    unsigned epoch, serial;
    int screen, key, value; // -1 core scan, -2 detailed scan
    bool highLevel = false;
};
struct Reply {
    Job j;
    Feature f;
    bool ok;
};
static SRWLOCK lock = SRWLOCK_INIT;
static Job jobs[MaxScreens * (Count + 2)];
static int waiting;
static bool running;
static volatile LONG epochNow;
static void deliver(Job j, Feature f, bool ok) {
    auto r = (Reply *)HeapAlloc(GetProcessHeap(), 0, sizeof(Reply));
    if (!r)
        return;
    *r = {j, f, ok};
    if (!PostMessageW(panel, ResultMsg, 0, (LPARAM)r))
        HeapFree(GetProcessHeap(), 0, r);
}
static bool currentJob(Job j) { return j.epoch == (unsigned)InterlockedCompareExchange(&epochNow, 0, 0); }
static bool takeJob(Job &j, bool writesOnly) {
    AcquireSRWLockExclusive(&lock);
    bool have = waiting && (!writesOnly || jobs[0].key >= 0);
    if (have) {
        j = jobs[0];
        --waiting;
        memmove(jobs, jobs + 1, waiting * sizeof(Job));
    } else if (!writesOnly)
        running = false;
    ReleaseSRWLockExclusive(&lock);
    return have;
}
static void runJob(Job j);
static void drainWrites() {
    Job next;
    while (takeJob(next, true))
        runJob(next);
}
static volatile LONG panelOpen;
static bool scan(Job j, HANDLE h) {
    int failures = 0, successes = 0;
    bool detail = j.key == -2;
    bool userGain = false;
    char *caps = nullptr;
    DWORD len = 0;
    bool gotLength = detail && GetCapabilitiesStringLength(h, &len);
    if (detail && !gotLength && busError(GetLastError())) {
        Sleep(80);
        gotLength = GetCapabilitiesStringLength(h, &len);
    }
    if (gotLength && len > 0 && len < 65536) {
        caps = (char *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, len + 1);
        if (caps && !CapabilitiesRequestAndCapabilitiesReply(h, caps, len)) {
            Sleep(90);
            if (!CapabilitiesRequestAndCapabilitiesReply(h, caps, len))
                caps[0] = 0;
        }
    }
    for (int i = detail ? Preset : Light; i < (detail ? Hdr : Preset) && currentJob(j); i++) {
        drainWrites();
        if (!currentJob(j) || !InterlockedCompareExchange(&panelOpen, 0, 0))
            break;
        Feature f{};
        bool advertised = caps && supports(caps, code[i], f);
        if (detail && caps && *caps && !advertised && (i == Power || i == Preset || i == Input))
            continue;
        if ((i == Input || i == Preset || i == Power) && !f.n)
            continue;
        DWORD error = 0;
        if (probeValue(h, i, f, userGain, error)) {
            ++successes;
            if ((i == Input || i == Preset) && (!listed(f, f.value) || f.n < 2))
                continue;
            if (i == Power && (!listed(f, 4) || f.value != 1))
                continue;
            if (i == Preset)
                userGain = j.t.pro && f.value == 11;
            Job update = j;
            update.key = i;
            deliver(update, f, true);
        } else if (busError(error) && ++failures >= 2 && !successes)
            break;
    }
    if (caps)
        HeapFree(GetProcessHeap(), 0, caps);
    return successes || failures < 2;
}
static void runJob(Job j) {
    if (!currentJob(j))
        return;
    Feature f{};
    bool ok = false;
    if (j.key >= 0 && j.t.path[0]) {
        DISPLAYCONFIG_TARGET_DEVICE_NAME d{};
        d.header = {DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME, sizeof d, j.t.adapter, j.t.id};
        if (DisplayConfigGetDeviceInfo(&d.header) || lstrcmpW(j.t.path, d.monitorDevicePath)) {
            deliver(j, f, false);
            return;
        }
    }
    if (j.key == Hdr) {
        ok = setHdr(j.t, j.value);
        if (ok)
            Sleep(300);
        for (int n = 0; n < 5; n++) {
            f = {};
            if (hdrInfo(j.t, f) && f.valid && f.value == j.value)
                break;
            if (!ok)
                break;
            Sleep(200);
        }
        deliver(j, f, ok && f.valid && f.value == j.value);
        return;
    }
    MONITORINFOEXW mi{};
    mi.cbSize = sizeof mi;
    DWORD n = 0;
    PHYSICAL_MONITOR pm{};
    if (!j.t.cloned && GetMonitorInfoW(j.t.handle, &mi) && !lstrcmpW(mi.szDevice, j.t.dev) &&
        GetNumberOfPhysicalMonitorsFromHMONITOR(j.t.handle, &n) && n == 1 &&
        GetPhysicalMonitorsFromHMONITOR(j.t.handle, 1, &pm)) {
        HANDLE h = pm.hPhysicalMonitor;
        if (j.key < 0) {
            ok = scan(j, h);
        } else {
            bool permitted = true;
            if (j.t.pro && rgb(j.key)) {
                Feature mode{};
                permitted = sample(h, Preset, mode) && mode.value == 11;
            }
            ok = permitted && (j.highLevel ? (j.key == Light ? SetMonitorBrightness(h, j.value)
                                                             : SetMonitorContrast(h, j.value))
                                           : SetVCPFeature(h, code[j.key], j.value));
            if (j.key != Input && j.key != Power) {
                Sleep(j.key == Preset ? 320 : 75);
                auto readCurrent = [&]() {
                    return j.highLevel ? highRead(h, j.key, f) : sample(h, j.key, f, j.t.pro && rgb(j.key));
                };
                bool read = readCurrent();
                if (!read || f.value != j.value) {
                    Sleep(180);
                    Feature previous = f;
                    f = {};
                    read = readCurrent();
                    if (!read)
                        f = previous;
                }
                ok = ok && read && f.value == j.value;
                if (ok && j.key == Preset) {
                    // Publish all three gains before unlocking the new preset.
                    for (int channel = Red; channel <= Blue; channel++) {
                        Feature gain{};
                        sample(h, channel, gain, j.t.pro && j.value == 11);
                        Job update = j;
                        update.serial = 0;
                        update.key = channel;
                        deliver(update, gain, true);
                    }
                }
            }
        }
        DestroyPhysicalMonitors(1, &pm);
    }
    deliver(j, f, ok);
}
static DWORD WINAPI worker(void *) {
    Job j;
    while (takeJob(j, false))
        runJob(j);
    return 0;
}
// Pending slider writes coalesce independently for each display and VCP.
static bool enqueue(Job j) {
    AcquireSRWLockExclusive(&lock);
    int i = 0;
    while (i < waiting && (jobs[i].screen != j.screen || jobs[i].key != j.key))
        i++;
    if (i == waiting) {
        if (waiting == (int)ARRAYSIZE(jobs)) {
            ReleaseSRWLockExclusive(&lock);
            return false;
        }
        if (j.key >= 0)
            while (i && jobs[i - 1].key < 0) {
                jobs[i] = jobs[i - 1];
                --i;
            }
        ++waiting;
    }
    jobs[i] = j;
    if (!running) {
        HANDLE h = CreateThread(nullptr, 0, worker, nullptr, 0, nullptr);
        if (h) {
            running = true;
            CloseHandle(h);
        } else
            waiting = 0;
    }
    bool ok = running;
    ReleaseSRWLockExclusive(&lock);
    return ok;
}
static void invalidateJobs() {
    AcquireSRWLockExclusive(&lock);
    ++generation;
    InterlockedExchange(&epochNow, generation);
    waiting = 0;
    ReleaseSRWLockExclusive(&lock);
}
