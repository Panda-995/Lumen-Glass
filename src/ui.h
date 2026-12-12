#pragma once
struct Hit {
    int id;
    float x, y, w, h, start, end;
};
static Hit hits[64];
static int hitCount;
static Hit *findHit(int id) {
    for (int i = 0; i < hitCount; i++)
        if (hits[i].id == id)
            return &hits[i];
    return nullptr;
}
static int hit(float x, float y) {
    for (int i = hitCount - 1; i >= 0; i--) {
        auto &a = hits[i];
        if (x >= a.x && x < a.x + a.w && y >= a.y && y < a.y + a.h)
            return a.id;
    }
    return None;
}
static void area(int id, float x, float y, float w, float h, float start = 0, float end = 0) {
    if (hitCount >= (int)ARRAYSIZE(hits))
        return;
    hits[hitCount++] = {id, x, y, w, h, start, end};
    if (id == focusId)
        box(x + 1, y + 1, w - 2, h - 2, 12, 0, accent, 1.6f);
}
static void circle(int id, float x, float y) {
    area(id, x - 18, y - 18, 36, 36);
    float r = down == id ? 14 : 16;
    glass(x - r, y - r, 2 * r, 2 * r, r, hover == id || down == id);
    if (id == Close) {
        line(x - 4, y - 4, x + 4, y + 4, white);
        line(x + 4, y - 4, x - 4, y + 4, white);
    } else if (id == Refresh) {
        Pen p(white, 1.55f);
        p.SetStartCap(LineCapRound);
        p.SetEndCap(LineCapRound);
        canvas->DrawArc(&p, x - 6, y - 6, 12.f, 12.f, -34.f, 287.f);
        line(x + 5, y - 7, x + 5, y - 3, white);
        line(x + 1, y - 3, x + 5, y - 3, white);
    } else if (id == Expand) {
        for (int i = -1; i <= 1; i += 2) {
            line(x + 6 * i, y + 6 * i, x + 6 * i, y + i, white);
            line(x + 6 * i, y + 6 * i, x + i, y + 6 * i, white);
        }
        line(x - 5, y - 5, x + 5, y + 5, white);
    } else
        chevron(x - 1, y, -1, white, 5);
}
static float rowH() { return quick ? 47 : 53; }
static bool powerAllowed() {
    auto &f = active().f[Power];
    for (int i = 0; f.valid && i < f.n; i++)
        if (f.choices[i] == 4)
            return true;
    return false;
}
static bool hasExtra() {
    auto &s = active();
    for (int i = Preset; i < Power; i++)
        if (s.f[i].valid)
            return true;
    return powerAllowed();
}
static float headerH() { return page == Home ? (quick ? 68 : 130) : 68; }
static float skyH() { return quick ? 122 : 151; }
static bool hasMain() {
    auto &s = active();
    return s.f[Light].valid || s.f[Volume].valid || s.f[Contrast].valid || s.f[Mute].valid;
}
static bool offerRGB() {
    auto &s = active();
    auto &f = s.f[Preset];
    if (!s.target.pro || !f.valid || f.value == 11 || !(s.f[Red].valid || s.f[Green].valid || s.f[Blue].valid))
        return false;
    for (int i = 0; i < f.n; i++)
        if (f.choices[i] == 11)
            return true;
    return false;
}
static bool detailRow(int k) { return active().f[k].valid && (!rgb(k) || !offerRGB()); }
static float measure() {
    auto &s = active();
    float h = headerH(), r = rowH();
    if (page == Home) {
        if (total && (!s.scanned[0] || s.f[Light].valid))
            h += skyH() + 10;
        else if (!hasMain())
            h += 68;
        for (int k = Contrast; k <= Mute; k++)
            if (s.f[k].valid || (total && !s.scanned[0] && k == Contrast))
                h += r;
        h += r + 14;
        if (total && !s.linkFailed && (!s.scanned[1] || hasExtra()))
            h += r;
        if (!quick)
            h += r + 12;
    } else if (page == Details) {
        if (!s.scanned[1] && !hasExtra())
            h += 95;
        else if (!hasExtra())
            h += 85;
        if (offerRGB())
            h += r;
        for (int k = Preset; k < Power; k++)
            if (detailRow(k))
                h += r;
        if (powerAllowed())
            h += r;
    } else if (page == Warning)
        h += 151;
    else
        h += (page == PickScreen ? total : s.f[page == PickInput ? Input : Preset].n) * r;
    return h + 15;
}
static void displayMark(float x, float y, bool vertical) {
    float w = vertical ? 19 : 34, h = vertical ? 30 : 22;
    box(x - w / 2 - 1, y - h / 2 - 1, w + 2, h + 2, 4, 0xff111423, 0xb1ffffff, .85f);
    wash(x - w / 2, y - h / 2, w, h, 3, 0xff3458bd, 0xff8ddcfa, w * .3f);
    GraphicsPath p;
    roundPath(p, x - w / 2, y - h / 2, w, h, 3);
    auto state = canvas->Save();
    canvas->SetClip(&p);
    LinearGradientBrush b(PointF(x - w / 2, y), PointF(x + w / 2, y + h / 4), Color(0xffe6b3f8),
                          Color(0xff281f86));
    canvas->FillEllipse(&b, x - w * .81f, y - h * .12f, w * 1.21f, h * 1.2f);
    LinearGradientBrush a(PointF(x, y), PointF(x + w / 2, y + h / 2), Color(0xff515ceb), Color(0xff96eaf9));
    canvas->FillEllipse(&a, x - w * .2f, y - h * .25f, w * 1.23f, h * 1.12f);
    canvas->Restore(state);
    if (!vertical) {
        line(x, y + 12, x, y + 15, dim, 2);
        line(x - 6, y + 16, x + 6, y + 16, dim);
    }
}
static void device(float y, int i, bool list) {
    auto &s = monitors[i];
    float m = margin, w = width - 2 * m, end = width - m;
    int id = list ? Choice + i : Devices;
    if (quick && !list)
        end -= 46;
    if (list || total > 1) {
        area(id, m - 6, y - 24, end - m + 10, 48);
        if (hover == id || down == id || (list && i == selected))
            box(m - 6, y - 24, end - m + 10, 48, 15, 0x1bffffff);
    }
    displayMark(m + 18, y - 1, s.portrait);
    label(total ? s.name : L"未发现显示器", m + 49, y - 9, end - m - 82, quick ? 14 : 16, white, true);
    label(total ? s.info : L"请检查显示器连接", m + 49, y + 11, end - m - 60, 12, dim, false, Left, true);
    if (list && selected == i) {
        line(m + w - 18, y, m + w - 14, y + 4, accent, 2);
        line(m + w - 14, y + 4, m + w - 6, y - 5, accent, 2);
    } else if (!list && total > 1)
        chevron(end - 13, y, 0, white, 5);
}
static float switchPos(int id, bool on) {
    float t = animatedSwitch == id ? progress(toggleTime, 235) : 1;
    return on ? t : 1 - t;
}
static float thumb(int id) {
    bool over = hover == id;
    return (down == id ? 13 : over ? 10.5f + progress(hoverTime, 130) * 1.5f : 10);
}
static void slider(int k, float x, float y, float end, bool big, int value) {
    float fill = x + (end - x) * bound(value * .01f);
    float h = big ? 6 : 5;
    box(x - h / 2, y - h / 2, end - x + h, h, h * .5f, big ? 0x47e4edff : 0x42e1e9fa);
    Ink c = k == Red ? 0xffff8981 : k == Green ? 0xff71e1ac : k == Blue ? 0xff86baff : white;
    box(x - h / 2, y - h / 2, fill - x + h, h, h * .5f, c);
    knob(fill, y, thumb(k) + (big ? 1 : 0));
}
static void bright(float y) {
    float x = margin - 3, w = width - 2 * x, h = skyH();
    auto &f = active().f[Light];
    bool ready = f.valid;
    int v = dragging() && dragId == Light && f.maximum ? (proposed * 100 + f.maximum / 2) / f.maximum : pct(f);
    landscape(x, y, w, h, ready ? v * .01f : .35f);
    float a = x + 23, b = x + w - 23;
    sun(a + 7, y + 26, 9, white);
    label(L"亮度", a + 25, y + 26, 65, 14, white, true);
    WCHAR text[24];
    wsprintfW(text, L"%d", v);
    float size = quick ? 37 : 47, cy = y + (quick ? 60 : 75);
    if (ready) {
        label(text, a - 2, cy, 110, size, white, true, Left, true);
        label(L"%", a + 2 + size * .577f * lstrlenW(text), cy + size * .16f, 42, size * .48f, 0xffe5ecfb, false,
              Left, true);
        slider(Light, a, y - (quick ? 25 : 30) + h, b, true, v);
        if (active().locked & (1u << Light))
            label(L"当前只读", x + w - 104, y + 24, 86, 13, white, false, Right);
        else
            area(Light, x + 4, y + h - 52, w - 8, 52, a, b);
    } else
        label(L"正在读取…", a, cy + 5, w - 50, 17);
}
static void row(int k, float y) {
    float m = margin, r = rowH(), end = width - m;
    auto &f = active().f[k < Count ? k : Hdr];
    bool locked = k < Count && (active().locked & (1u << k));
    bool enabled = k >= Count || (f.valid && !locked);
    if (rgb(k) && active().f[Preset].pending)
        enabled = false;
    bool slide = k == Contrast || k == Volume || (k >= Red && k <= Sharp);
    float start = m + (quick ? 91 : 101), stop = end - 65;
    if (enabled) {
        area(k, m - 7, y - r / 2 + 1, end - m + 14, r - 2, slide ? start : 0, slide ? stop : 0);
        if (hover == k && !slide)
            box(m - 7, y - r / 2 + 2, end - m + 14, r - 4, 14, 0x13ffffff);
    }
    if (k == Startup) {
        label(L"登录时自动启动", m + 1, y, 180, 13, dim);
        toggle(end - 46, y, switchPos(k, autoStart), true);
        return;
    }
    glyph(k, m + 12, y, k == Power ? 0xffffb2ab : white);
    label(k == More ? L"更多调节" : names[k], m + 35, y, slide ? 57 : 165, quick ? 14 : 15,
          k == Power ? 0xffffb2ab : white, k == Hdr);
    if (!enabled) {
        WCHAR state[48]{};
        if (locked) {
            if (k == Mute)
                lstrcpyW(state, f.value == 1 ? L"静音 · 当前只读" : L"未静音 · 当前只读");
            else if (rgb(k) && f.maximum == 255)
                wsprintfW(state, L"%d · 当前只读", f.value);
            else
                wsprintfW(state, L"%d%% · 当前只读", pct(f));
        }
        label(locked ? state : k == Hdr ? L"不可用" : L"读取中", end - 163, y, 162, 13, dim, false, Right);
    } else if (slide) {
        bool raw = rgb(k) && f.maximum == 255;
        int value = dragging() && dragId == k ? proposed : shown(f);
        int v = f.maximum ? (value * 100 + f.maximum / 2) / f.maximum : 0;
        slider(k, start, y, stop, false, v);
        WCHAR text[24];
        wsprintfW(text, raw ? L"%d" : L"%d%%", raw ? value : v);
        label(text, end - 54, y, 54, 15, white, false, Right, true);
    } else if (k == Hdr || k == Mute) {
        bool on = k == Hdr ? f.value != 0 : f.value == 1;
        if (f.pending)
            on = !on;
        if (f.pending)
            label(L"切换中", end - 137, y, 80, 12, dim, false, Right);
        toggle(end - 46, y, switchPos(k, on), true);
    } else {
        if (k == Preset || k == Input) {
            WCHAR text[32];
            label(description(k, f.value, text), end - 171, y, 150, 14, dim, false, Right);
        }
        chevron(end - 6, y, 1);
    }
}
static void drawContent() {
    auto &s = active();
    float m = margin, y = headerH(), r = rowH(), w = width - 2 * m;
    if (page == Home) {
        if (!quick) {
            logo(m + 12, 33, 12);
            label(L"Lumen", m + 35, 32, width - 156, 21, white, true, Left, true);
            circle(Refresh, width - m - 55, 33);
            circle(Close, width - m - 13, 33);
        } else
            circle(Expand, width - m - 13, 34);
        device(quick ? 34 : 91, selected, false);
        if (total && (s.f[Light].valid || !s.scanned[0])) {
            bright(y);
            y += skyH() + 10;
        } else if (!hasMain()) {
            glass(m - 3, y, w + 6, 57, 17, hover == Refresh);
            label(!total            ? L"请重新检测显示器"
                  : s.target.cloned ? L"复制模式下无法单独调节"
                  : s.linkFailed    ? L"DDC/CI 通信失败"
                                    : L"未检测到 DDC/CI",
                  m + 10, y + 28, w - 95, 14);
            label(L"重试", width - m - 55, y + 28, 44, 14, accent, true, Right);
            area(Refresh, m, y, w, 57);
            y += 68;
        }
        for (int k = Contrast; k <= Mute; k++)
            if (s.f[k].valid || (total && !s.scanned[0] && k == Contrast)) {
                row(k, y + r / 2);
                y += r;
            }
        bool more = total && !s.linkFailed && (!s.scanned[1] || hasExtra());
        glass(m - 5, y + 10, w + 10, r * (more ? 2 : 1) + 8, 21);
        if (more)
            line(m + 43, y + 14 + r, width - m - 9, y + 14 + r, 0x21ffffff, .85f);
        margin += 10;
        y += 14;
        row(Hdr, y + r / 2);
        y += r;
        if (more) {
            row(More, y + r / 2);
            y += r;
        }
        margin -= 10;
        if (!quick) {
            row(Startup, y + 12 + r / 2);
        }
    } else {
        circle(Back, m + 12, 33);
        const WCHAR *title = page == Details      ? L"更多调节"
                             : page == PickScreen ? L"选择显示器"
                             : page == PickInput  ? L"输入源"
                             : page == PickPreset ? L"色温"
                                                  : L"请确认";
        label(title, m + 40, 33, w - 80, 17, white, true, Center);
        if (page == Details)
            circle(Refresh, width - m - 13, 33);
        if (page == Details) {
            if (!hasExtra())
                label(s.scanned[1] ? L"当前未检测到其他可调项目" : L"正在读取显示器能力…", m, y + 38, w, 14,
                      dim, false, Center);
            for (int k = Preset; k < Power; k++) {
                if (k == Red && offerRGB()) {
                    bool busy = s.f[Preset].pending;
                    if (!busy)
                        area(EnableRGB, m - 5, y, w + 10, r);
                    glass(m - 5, y + 2, w + 10, r - 4, 17, hover == EnableRGB);
                    for (int j = 0; j < 3; j++)
                        glyph(Red + j, m + 13 + j * 11, y + r / 2);
                    label(busy ? L"切换色温中…" : L"启用 RGB 调节", m + 54, y + r / 2, w - 75, 14, white, true);
                    if (!busy)
                        chevron(width - m - 11, y + r / 2, 1);
                    y += r;
                }
                if (detailRow(k)) {
                    row(k, y + r / 2);
                    y += r;
                }
            }
            if (powerAllowed())
                row(Power, y + r / 2);
        } else if (page == Warning) {
            WCHAR titleText[96]{}, buf[32]{};
            if (choiceValue > 0)
                wsprintfW(titleText, L"切换至 %s？", description(Input, choiceValue, buf));
            else
                lstrcpyW(titleText, L"关闭这台显示器？");
            label(titleText, m, y + 17, w, 17, white, true, Center);
            label(choiceValue > 0 ? L"切换后可能需要用屏幕按键切回。" : L"可能需要按显示器电源键唤醒。", m,
                  y + 52, w, 13, dim, false, Center);
            for (int i = 0; i < 2; i++) {
                int id = i ? Confirm : Cancel;
                float x = m + i * (w + 12) / 2, b = (w - 12) / 2;
                box(x, y + 91, b, 43, 21, i ? blue : 0x26ffffff, hover == id ? white : 0x26ffffff);
                area(id, x, y + 91, b, 43);
                label(!i                ? L"取消"
                      : choiceValue > 0 ? L"切换"
                                        : L"关闭",
                      x, y + 112, b, 15, white, true, Center);
            }
        } else if (page == PickScreen) {
            for (int i = 0; i < total; i++) {
                device(y + r / 2, i, true);
                y += r;
            }
        } else {
            int k = page == PickInput ? Input : Preset;
            auto &f = s.f[k];
            for (int i = 0; i < f.n; i++) {
                WCHAR buf[32];
                bool on = f.value == f.choices[i];
                area(Choice + i, m - 5, y, w + 10, r);
                if (hover == Choice + i || on)
                    box(m - 5, y + 2, w + 10, r - 4, 14, 0x1dffffff);
                label(description(k, f.choices[i], buf), m + 10, y + r / 2, w - 55, 15, on ? accent : white);
                if (on) {
                    line(width - m - 24, y + r / 2, width - m - 20, y + r / 2 + 4, accent, 2);
                    line(width - m - 20, y + r / 2 + 4, width - m - 12, y + r / 2 - 5, accent, 2);
                }
                y += r;
            }
        }
    }
}
static void paint(HDC dc) {
    RECT rc{};
    GetClientRect(panel, &rc);
    int gap = inset();
    int w = rc.right + gap * 2, h = rc.bottom + gap * 2;
    if (!token || !w || !h || !frame.resize(w, h))
        return;
    {
        Bitmap target(w, h, w * 4, PixelFormat32bppPARGB, frame.pixels);
        Graphics g(&target);
        canvas = &g;
        g.Clear(acrylic ? 0x63101525 : 0xff182131);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        g.ScaleTransform(dpi, dpi);
        wash(-1, -1, width + 2, height + 2, 0, 0x293e639f, 0x30111b34, width * .65f);
        wash(-1, -1, width + 2, height + 2, 0, 0x055ebcea, 0x1645317a, -width * .65f);
        float t = progress(openTime, 260), p = progress(pageTime, 195);
        auto saved = g.Save();
        float scale = 1 - (1 - t) * (quick ? .052f : .034f);
        g.TranslateTransform((1 - p) * 12 + width * (1 - scale) * .5f,
                             (1 - t) * (quick ? 14 : 7) + height * (1 - scale) * (quick ? .88f : .55f) -
                                 scrollOffset);
        g.ScaleTransform(scale, scale);
        hitCount = 0;
        drawContent();
        g.Restore(saved);
        if (contentEnd > height) {
            float len = height * (height - 12) / contentEnd;
            box(width - 6, 6 + (height - 12 - len) * scrollOffset / (contentEnd - height), 3, len, 1.5f,
                0x60ffffff);
        }
        if (note[0]) {
            box(12, height - 58, width - 24, 44, 20, 0xff101a2a, 0x4fffffff);
            label(note, 20, height - 36, width - 40, 13, white, false, Center);
        }
        if (t < 1 || p < 1)
            box(0, 0, width, height, 0, alpha(0xff1b2332, (1 - t) * .69f + (1 - p) * .38f));

        canvas = nullptr;
    }
    BitBlt(dc, 0, 0, rc.right, rc.bottom, frame.dc, gap, gap, SRCCOPY);
}
