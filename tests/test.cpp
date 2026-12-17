// Compiles against the real panel. HDR writes are substituted in this test.
// --verify-brightness additionally writes the current (unchanged) level to screen 1.
#define NTDDI_VERSION 0x0A000010
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <assert.h>
#include <initializer_list>
static bool simulate = false, modern = true, allowed = true, hdrEnabled = false;
static LONG WINAPI fakeGet(DISPLAYCONFIG_DEVICE_INFO_HEADER *h) {
    if (!simulate)
        return DisplayConfigGetDeviceInfo(h);
    if (h->type == DISPLAYCONFIG_DEVICE_INFO_GET_ADVANCED_COLOR_INFO_2 && modern) {
        auto a = (DISPLAYCONFIG_GET_ADVANCED_COLOR_INFO_2 *)h;
        a->advancedColorActive = 1;
        a->highDynamicRangeSupported = allowed;
        a->activeColorMode =
            hdrEnabled ? DISPLAYCONFIG_ADVANCED_COLOR_MODE_HDR : DISPLAYCONFIG_ADVANCED_COLOR_MODE_WCG;
        return 0;
    }
    if (h->type == DISPLAYCONFIG_DEVICE_INFO_GET_ADVANCED_COLOR_INFO && !modern) {
        auto a = (DISPLAYCONFIG_GET_ADVANCED_COLOR_INFO *)h;
        a->advancedColorSupported = allowed;
        a->advancedColorEnabled = hdrEnabled;
        return 0;
    }
    return ERROR_NOT_SUPPORTED;
}
static LONG WINAPI fakeSet(DISPLAYCONFIG_DEVICE_INFO_HEADER *h) {
    assert(simulate && h->id == 59 && h->adapterId.LowPart == 998);
    if (modern) {
        assert(h->type == DISPLAYCONFIG_DEVICE_INFO_SET_HDR_STATE);
        hdrEnabled = ((DISPLAYCONFIG_SET_HDR_STATE *)h)->enableHdr;
    } else {
        assert(h->type == DISPLAYCONFIG_DEVICE_INFO_SET_ADVANCED_COLOR_STATE);
        hdrEnabled = ((DISPLAYCONFIG_SET_ADVANCED_COLOR_STATE *)h)->enableAdvancedColor;
    }
    return 0;
}
#define DisplayConfigGetDeviceInfo fakeGet
#define DisplayConfigSetDeviceInfo fakeSet
#define wWinMain LumenEntry
#include "../src/main.cpp"
static void pump() {
    for (int i = 0; i < 600; i++) {
        MSG m{};
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE))
            DispatchMessageW(&m);
        if (!active().busy[0] && !active().busy[1] && !pendingWrites())
            return;
        Sleep(10);
    }
    assert(!"monitor request timeout");
}
static void checkFrame() {
    layout(true);
    HDC dc = GetDC(panel);
    paint(dc);
    ReleaseDC(panel, dc);
    for (int i = 0; i < hitCount; i++) {
        auto a = hits[i];
        assert(a.x >= 0 && a.y >= 0 && a.x + a.w <= width + 1 && a.y + a.h <= contentEnd + 1);
        assert(hit(a.x + a.w / 2, a.y + a.h / 2) == a.id);
    }
}
static void clickControl(int id) {
    checkFrame();
    auto a = findHit(id);
    assert(a);
    LPARAM pos = MAKELPARAM(px(a->x + a->w / 2) - inset(), px(a->y + a->h / 2 - scrollOffset) - inset());
    SendMessageW(panel, WM_LBUTTONDOWN, MK_LBUTTON, pos);
    SendMessageW(panel, WM_LBUTTONUP, 0, pos);
}
static void checkStopped() {
    for (auto &strip : strips)
        assert(!strip.window && !strip.image.dc && !strip.image.bitmap);
    assert(!KillTimer(panel, Pulse));
}
// Opt in with --pulse: exercise the real mouse/keyboard paths and layered
// windows with mock controls. The screen hosting the test panel is highlighted.
static void checkPulsePicker() {
    for (int cmd : {Show, Quick}) {
        command(cmd);
        assert(visible && page == Home && quick == (cmd == Quick));
        checkStopped();
        reduced = cmd == Quick;
        RECT r{};
        assert(pulseBounds(active().target, r));
        clickControl(Devices);
        assert(page == PickScreen);
        checkStopped();
        HWND foreground = GetForegroundWindow();
        unsigned writes = sequence;
        clickControl(Choice + 1);
        assert(selected == 1 && page == Home && !active().f[Light].valid);
        assert(GetForegroundWindow() == foreground && sequence == writes && !pendingWrites());
        int pad = strips[0].image.h;
        assert(pad > 0);
        RECT expected[] = {{r.left, r.top, r.right, r.top + pad},
                           {r.left, r.bottom - pad, r.right, r.bottom},
                           {r.left, r.top + pad, r.left + pad, r.bottom - pad},
                           {r.right - pad, r.top + pad, r.right, r.bottom - pad}};
        constexpr DWORD flags =
            WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TOPMOST;
        for (int i = 0; i < 4; ++i) {
            HWND h = strips[i].window;
            RECT actual{};
            assert(IsWindowVisible(h) && GetWindowRect(h, &actual) && EqualRect(&actual, &expected[i]));
            assert((GetWindowLongPtrW(h, GWL_EXSTYLE) & flags) == flags);
        }
        ULONGLONG deadline = pulseStart + 2000;
        while (strips[0].window && GetTickCount64() < deadline) {
            MSG m;
            while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE))
                DispatchMessageW(&m);
            Sleep(5);
        }
        checkStopped();
        clickControl(Devices);
        checkFrame();
        for (int i = 0; i < hitCount && focusId != Choice + 1; ++i)
            SendMessageW(panel, WM_KEYDOWN, VK_DOWN, 0);
        SendMessageW(panel, WM_KEYDOWN, VK_RETURN, 0);
        assert(selected == 1 && page == Home && strips[0].window); // reselect
        HWND old = strips[0].window;
        clickControl(Devices);
        clickControl(Choice);
        assert(selected == 0 && strips[0].window && !IsWindow(old));
        SendMessageW(panel, WM_DISPLAYCHANGE, 0, 0);
        SendMessageW(panel, WM_TIMER, Pulse, 0);
        checkStopped();
        total = 1;
        clickControl(Devices);
        assert(page == Home && strips[0].window);
        command(Hide);
        checkStopped();
        total = 2;
    }
    puts("PASS selection pulse: main/tray, keyboard, reselection, geometry, timeout and cancellation");
}
int wmain(int argc, wchar_t **argv) {
    assert(!pulseAlpha(0) && pulseAlpha(280) == 200 && !pulseAlpha(800));
    for (UINT i = 1; i <= pulseMs; ++i)
        assert(i <= 280 ? pulseAlpha(i - 1) <= pulseAlpha(i) : pulseAlpha(i - 1) >= pulseAlpha(i));
    puts("PASS single pulse envelope");
    BYTE b[128] = {0, 255, 255, 255, 255, 255, 255, 0, 0x50, 0x6c, 6, 32, 1};
    b[16] = 29;
    b[17] = 36;
    b[18] = 1;
    b[21] = 60;
    b[22] = 34;
    for (int i = 0; i < 127; i++)
        b[127] -= b[i];
    Identity id{};
    assert(!parseEdid(id, b, 127) && parseEdid(id, b, 128) && id.verified && id.year == 2026 &&
           id.widthMm == 600 && id.serialHash && !lstrcmpW(id.model, L"TCL2006"));
    b[53] ^= 1;
    assert(!parseEdid(id, b, 128));
    Screen old{}, candidates[2]{};
    old.identity = candidates[0].identity = candidates[1].identity = id;
    candidates[0].target.id = 1;
    candidates[1].target.id = 2;
    assert(matchScreen(old, candidates, 2) < 0);
    candidates[1].identity.serialHash++;
    assert(matchScreen(old, candidates, 2) == 0);
    int rest = 0;
    assert(wheelSteps(30, rest, false) == 0 && wheelSteps(90, rest, false) == 1 &&
           wheelSteps(-240, rest, true) == -10);
    assert(stepValue(99, 100, 5) == 100 && stepValue(2, 255, -1) == 0);
    puts("PASS EDID validation, ambiguous display routing, fractional wheel deltas");
    Feature f{};
    const char *caps = "(vcp(10 14(05 06 0B) 60(11 12 0f 10) 62 D6(01 04 05)))";
    assert(supports(caps, code[Input], f) && f.n == 4 && f.choices[2] == 15);
    f = {};
    assert(!supports(caps, 0x12, f));
    assert(!supports("xxvc", 0x12, f));
    assert(!supports("vcp(14(06 0B)", 0x14, f) && f.n == 0);
    assert(supports("VCP\t(14(06 0B 06))", 0x14, f) && f.n == 2);
    running = true;
    assert(enqueue({{}, 0, 0, 0, -1, 0}));
    assert(enqueue({{}, 0, 1, 0, Light, 30}));
    assert(enqueue({{}, 0, 2, 1, Light, 50}));
    assert(enqueue({{}, 0, 3, 0, Light, 40}));
    assert(waiting == 3 && jobs[0].value == 40 && jobs[1].value == 50 && jobs[2].key == -1);
    invalidateJobs();
    Job step{{}, generation, 1, 0, Light, 0};
    step.relative = true;
    step.wheelDelta = 3;
    assert(enqueue(step) && enqueue(step) && waiting == 1 && jobs[0].wheelDelta == 6);
    step.wheelDelta = -6;
    assert(enqueue(step) && jobs[0].wheelDelta == 0);
    running = false;
    invalidateJobs();
    puts("PASS VCP lists, queue isolation, coalescing, write priority");
    simulate = true;
    Target t{};
    t.id = 59;
    t.adapter.LowPart = 998;
    for (int i = 0; i < 2; i++) {
        modern = i == 0;
        allowed = true;
        assert(hdrInfo(t, f) && f.valid && !f.value);
        assert(setHdr(t, true) && hdrEnabled);
        assert(hdrInfo(t, f) && f.value);
        assert(setHdr(t, false) && !hdrEnabled);
        allowed = false;
        assert(!setHdr(t, true) && !hdrEnabled);
    }
    puts("PASS simulated Windows HDR on/off, WCG, legacy and unavailable");
    simulate = false;
    bool pulseTest = argc > 1 && !lstrcmpW(argv[1], L"--pulse");
    if (pulseTest)
        SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    instance = GetModuleHandleW(nullptr);
    WNDCLASSW wc{};
    wc.hInstance = instance;
    wc.lpfnWndProc = windowProc;
    wc.lpszClassName = L"Lumen.Test";
    RegisterClassW(&wc);
    panel = CreateWindowExW(WS_EX_TOOLWINDOW, wc.lpszClassName, L"test", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr,
                            instance, nullptr);
    assert(panel);
    preview = true;
    mock();
    if (pulseTest) {
        checkPulsePicker();
        DestroyWindow(panel);
        return 0;
    }
    visible = true;
    prepare();
    reduced = true;
    for (float scale : {1.f, 1.25f, 1.5f, 2.f}) {
        dpi = scale;
        for (int small = 0; small < 2; small++) {
            quick = small;
            page = Home;
            selected = 0;
            checkFrame();
            assert(findHit(Light) && findHit(Hdr) && findHit(More));
            assert((findHit(Startup) != nullptr) == !quick);
            assert(sky.w > 0 && ((Ink *)sky.pixels)[sky.w * 10 + 10]);
            assert(findHit(Contrast)->x > margin + 60);
            int saved = active().f[Light].value;
            scrollBrightness(-68);
            checkFrame();
            assert(active().f[Light].value == saved - 68);
            scrollBrightness(68);
            activate(Info);
            checkFrame();
            assert(page == Diagnostics && findHit(Refresh));
            back();
            checkFrame();
            activate(Hdr);
            assert(active().f[Hdr].value);
            activate(Hdr);
            activate(More);
            checkFrame();
            assert(findHit(Blacks) && findHit(Mode));
            activate(Blacks);
            checkFrame();
            assert(findHit(BlackR) && findHit(BlackG) && findHit(BlackB));
            back();
            activate(Mode);
            checkFrame();
            assert(page == PickMode && findHit(Choice));
            back();
            checkFrame();
            activate(Preset);
            checkFrame();
            activate(Choice + 1);
            checkFrame();
            activate(Input);
            checkFrame();
            activate(Choice);
            assert(page == Warning);
            checkFrame();
            activate(Cancel);
            back();
            activate(Power);
            checkFrame();
            activate(Cancel);
            back();
            activate(Devices);
            checkFrame();
            activate(Choice + 1);
            checkFrame();
            assert(findHit(Hdr) && !findHit(Light));
            activate(Devices);
            activate(Choice);
        }
    }
    puts("PASS main, tray, monitor picker, HDR-only, presets, confirmation, 100-200% DPI");
    DWORD before = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
    int cycles = argc > 1 && !lstrcmpW(argv[1], L"--stress") ? 1000 : 15;
    for (int n = 0; n < cycles; n++) {
        hide();
        visible = true;
        prepare();
        checkFrame();
    }
    DWORD after = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
    printf("PASS %d open/close cycles GDI objects %lu -> %lu\n", cycles, before, after);
    assert(after <= before + 2);
    hide();
    preview = false;
    total = selected = 0;
    if (argc > 1 && !lstrcmpW(argv[1], L"--verify-brightness")) {
        visible = true;
        InterlockedExchange(&panelOpen, 1);
        refresh();
        pump();
        assert(total);
        auto &f = active().f[Light];
        assert(f.valid && f.maximum > 0);
        int v = f.value;
        note[0] = 0;
        sendValue(Light, v);
        pump();
        assert(!note[0] && v == f.value);
        printf("PASS physical monitor %ls DDC/CI same-value write, confirmed %d/%d\n", active().name, v,
               f.maximum);
        hide();
    }
    if (argc > 1 && !lstrcmpW(argv[1], L"--verify-rgb")) {
        visible = true;
        prepare();
        quick = false;
        page = Details;
        reduced = true;
        dpi = 1.25f;
        InterlockedExchange(&panelOpen, 1);
        refresh();
        pump();
        checkFrame();
        assert(total && active().target.pro && active().f[Preset].value == 6 && !active().f[Hdr].value);
        assert(findHit(EnableRGB) && !findHit(Red));
        activate(EnableRGB);
        pump();
        checkFrame();
        bool pass = active().f[Preset].value == 11 && !offerRGB();
        for (int i = Red; i <= Blue && pass; i++) {
            Feature f = active().f[i];
            pass = f.valid && f.maximum == 255 && findHit(i) && f.value > 1;
            if (!pass)
                break;
            note[0] = 0;
            adjust(i, -1);
            pump();
            int observed = active().f[i].value;
            sendValue(i, f.value);
            pump();
            int restored = active().f[i].value;
            pass = !note[0] && observed == f.value - 1 && restored == f.value;
            printf("Channel %02X: %d -> %d -> %d (max %d)\n", code[i], f.value, observed, restored, f.maximum);
        }
        sendValue(Preset, 6);
        pump();
        checkFrame();
        assert(pass && offerRGB() && active().f[Preset].value == 6);
        puts("PASS 27U8A Pro custom preset and RGB controls, original preset restored");
        hide();
    }
    if (argc > 1 && !lstrcmpW(argv[1], L"--detect")) {
        visible = true;
        prepare();
        quick = false;
        page = Home;
        reduced = true;
        dpi = 1.25f;
        InterlockedExchange(&panelOpen, 1);
        refresh();
        pump();
        checkFrame();
        assert(total == 2 && active().target.pro && active().f[Light].valid && active().f[Hdr].valid);
        assert(!active().f[Volume].valid && !active().f[Mute].valid);
        activate(More);
        pump();
        checkFrame();
        assert(active().f[Input].valid && active().f[Preset].valid);
        assert(active().identity.verified && active().f[BlackR].valid && active().f[BlackG].valid &&
               active().f[BlackB].valid);
        printf("Physical controls: %d, MCCS: %x, EDID: %ls\n", reported(), active().mccs,
               active().identity.model);
        if (active().f[Preset].value == 11) {
            assert(active().f[Red].maximum == 255 && findHit(Red) && findHit(Green) && findHit(Blue));
        }
        back();
        activate(Devices);
        activate(Choice + 1);
        pump();
        checkFrame();
        assert(!hasMain() && active().linkFailed && findHit(Hdr) && !findHit(More));
        activate(Devices);
        activate(Choice);
        pump();
        checkFrame();
        assert(findHit(Light) && active().target.pro);
        auto &f = active().f[Contrast];
        assert(f.valid);
        f.pending = 123;
        Reply rejected{{active().target, generation, 123, selected, Contrast, f.value + 1}, f, false};
        result(rejected);
        checkFrame();
        assert(!findHit(Contrast));
        activate(Refresh);
        pump();
        checkFrame();
        assert(findHit(Contrast));
        puts("PASS actual 27U8A Pro / ARZOPA identification, DDC vs HDMI bus failure, HDR, switch back, "
             "simulated read-only + refresh");
        hide();
    }
    Surface iconTest{};
    iconTest.resize(240, 64);
    for (int x = 0; x < 240; x++)
        for (int y = 0; y < 64; y++)
            ((Ink *)iconTest.pixels)[240 * y + x] = x < 120 ? 0xfff3f3f3 : 0xff161820;
    for (int n = 0; n < 6; n++) {
        int size = 16 + 4 * (n % 3);
        auto h = brightnessIcon(size, n < 3);
        assert(h);
        DrawIconEx(iconTest.dc, 20 + 40 * n - size / 2, 32 - size / 2, h, size, size, 0, nullptr, DI_NORMAL);
        DestroyIcon(h);
    }
    GdiFlush();
    FILE *out = fopen("icons.bmp", "wb");
    BITMAPFILEHEADER file{0x4d42, 54 + 240 * 64 * 4, 0, 0, 54};
    BITMAPINFOHEADER info{40, 240, -64, 1, 32, 0, 0, 0, 0, 0, 0};
    fwrite(&file, sizeof(file), 1, out);
    fwrite(&info, sizeof(info), 1, out);
    fwrite(iconTest.pixels, 240 * 64 * 4, 1, out);
    fclose(out);
    iconTest.drop();
    DestroyWindow(panel);
    return 0;
}
