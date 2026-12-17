#pragma once
using namespace Gdiplus;
using Ink = ARGB;
constexpr Ink white = 0xfffafcff, dim = 0xffe1ebfb, accent = 0xff99dafa, blue = 0xff338dff;
static float bound(float a, float lo = 0, float hi = 1) { return a < lo ? lo : a > hi ? hi : a; }
static Ink alpha(Ink c, float a) { return (c & 0xffffff) | (Ink(bound(a) * 255) << 24); }
static Ink mix(Ink a, Ink b, float t) {
    int x = (int)(bound(t) * 256), y = 256 - x;
    return 0xff000000 | ((((a & 0xff00ff) * y + (b & 0xff00ff) * x) >> 8) & 0xff00ff) |
           ((((a & 0xff00) * y + (b & 0xff00) * x) >> 8) & 0xff00);
}
static void roundPath(GraphicsPath &p, float x, float y, float w, float h, float r) {
    r = bound(r, 0, (w < h ? w : h) / 2);
    float d = r * 2;
    if (d < .1f) {
        p.AddRectangle(RectF(x, y, w, h));
        return;
    }
    p.AddArc(x, y, d, d, 180, 90);
    p.AddArc(x + w - d, y, d, d, 270, 90);
    p.AddArc(x + w - d, y + h - d, d, d, 0, 90);
    p.AddArc(x, y + h - d, d, d, 90, 90);
    p.CloseFigure();
}
struct Surface {
    HDC dc;
    HBITMAP bitmap;
    HGDIOBJ old;
    BYTE *pixels;
    int w, h;
    void drop() {
        if (dc) {
            if (old)
                SelectObject(dc, old);
            if (bitmap)
                DeleteObject(bitmap);
            DeleteDC(dc);
        }
        *this = {};
    }
    bool resize(int x, int y) {
        if (dc && w == x && h == y)
            return true;
        drop();
        BITMAPINFO info{};
        auto &b = info.bmiHeader;
        b.biSize = sizeof b;
        b.biWidth = x;
        b.biHeight = -y;
        b.biPlanes = 1;
        b.biBitCount = 32;
        dc = CreateCompatibleDC(nullptr);
        if (!dc)
            return false;
        bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, (void **)&pixels, nullptr, 0);
        if (!bitmap || !(old = SelectObject(dc, bitmap))) {
            drop();
            return false;
        }
        w = x;
        h = y;
        return true;
    }
};
static Surface frame, sky;
static int previousLight = -2;
static float dpi = 1;
static Graphics *canvas;
static void box(float x, float y, float w, float h, float r, Ink fill, Ink stroke = 0, float sw = 1) {
    GraphicsPath path;
    roundPath(path, x, y, w, h, r);
    if (fill) {
        SolidBrush b(fill);
        canvas->FillPath(&b, &path);
    }
    if (stroke) {
        Pen p(stroke, sw);
        canvas->DrawPath(&p, &path);
    }
}
static void wash(float x, float y, float w, float h, float r, Ink a, Ink b, float dx = 0) {
    GraphicsPath path;
    roundPath(path, x, y, w, h, r);
    LinearGradientBrush brush(PointF(x, y - 1), PointF(x + dx, y + h + 1), Color(a), Color(b));
    brush.SetWrapMode(WrapModeTileFlipXY);
    canvas->FillPath(&brush, &path);
}
static void dot(float x, float y, float r, Ink fill, Ink border = 0, float sw = 1) {
    if (fill) {
        SolidBrush b(fill);
        canvas->FillEllipse(&b, x - r, y - r, r * 2, r * 2);
    }
    if (border) {
        Pen p(border, sw);
        canvas->DrawEllipse(&p, x - r, y - r, r * 2, r * 2);
    }
}
static void line(float x, float y, float u, float v, Ink c, float sw = 1.6f) {
    Pen p(c, sw);
    p.SetStartCap(LineCapRound);
    p.SetEndCap(LineCapRound);
    canvas->DrawLine(&p, x, y, u, v);
}
enum Justify { Left, Center, Right };
static void label(const WCHAR *s, float x, float y, float w, float size, Ink c = white, bool bold = false,
                  int align = Left, bool latin = false) {
    Font font(latin ? L"Segoe UI" : L"Microsoft YaHei UI", size, bold ? FontStyleBold : FontStyleRegular,
              UnitPixel);
    SolidBrush brush(c);
    StringFormat fmt;
    fmt.SetFormatFlags(StringFormatFlagsNoWrap | StringFormatFlagsNoClip);
    fmt.SetTrimming(StringTrimmingEllipsisCharacter);
    fmt.SetAlignment((StringAlignment)align);
    fmt.SetLineAlignment(StringAlignmentCenter);
    canvas->DrawString(s, -1, &font, RectF(x - size * .14f, y - size, w + size * .28f, size * 2), &fmt, &brush);
}
static void chevron(float x, float y, int dir, Ink c = dim, float s = 4) {
    if (dir == 0) {
        line(x - s, y - s / 2, x, y + s / 2, c);
        line(x, y + s / 2, x + s, y - s / 2, c);
    } else {
        line(x - dir * s / 2, y - s, x + dir * s / 2, y, c);
        line(x + dir * s / 2, y, x - dir * s / 2, y + s, c);
    }
}
static void sun(float x, float y, float r, Ink c) {
    dot(x, y, r * .49f, 0, c, r * .155f);
    for (int i = 0; i < 8; i++) {
        float a = i * .78539816f, dx = cosf(a) * r, dy = sinf(a) * r;
        line(x + dx * .79f, y + dy * .79f, x + dx, y + dy, c, r * .155f);
    }
}
static void logo(float x, float y, float r) {
    for (int i = 0; i < 12; i++) {
        float a = i * .5235988f, dx = cosf(a) * r, dy = sinf(a) * r;
        line(x + dx * .54f, y + dy * .54f, x + dx, y + dy, mix(0xffffcd87, 0xffbde9ff, (dy / r + 1) / 2),
             r * .18f);
    }
    dot(x, y, r * .26f, white);
}
static void glyph(int k, float x, float y, Ink c = white) {
    if (blackLevel(k))
        k = k - BlackR + Red;
    Pen pen(c, 1.7f);
    pen.SetStartCap(LineCapRound);
    pen.SetEndCap(LineCapRound);
    if (k == Hdr) {
        for (int i = 0; i < 8; i++) {
            float a = i * .78539816f, dx = cosf(a) * 10, dy = sinf(a) * 10;
            Ink t[] = {0xff9adfff, 0xff88aaff, 0xffaa99ff, 0xffffabde,
                       0xffffbb94, 0xffffe1a6, 0xffaeffd9, 0xff94edf9};
            line(x + dx * .43f, y + dy * .43f, x + dx, y + dy, t[i], 2.8f);
        }
    } else if (k == Contrast) {
        dot(x, y, 8, 0, c, 1.7f);
        SolidBrush b(c);
        canvas->FillPie(&b, x - 8, y - 8, 16.f, 16.f, 90.f, 180.f);
    } else if (k == Volume || k == Mute) {
        PointF p[] = {{x - 9, y - 3}, {x - 5, y - 3}, {x, y - 7}, {x, y + 7}, {x - 5, y + 3}, {x - 9, y + 3}};
        pen.SetLineJoin(LineJoinRound);
        canvas->DrawPolygon(&pen, p, 6);
        if (k == Volume) {
            canvas->DrawArc(&pen, x - 5, y - 5, 10.f, 10.f, -42.f, 84.f);
            canvas->DrawArc(&pen, x - 9, y - 9, 18.f, 18.f, -42.f, 84.f);
        } else {
            line(x + 4, y - 2.5f, x + 9, y + 2.5f, c);
            line(x + 4, y + 2.5f, x + 9, y - 2.5f, c);
        }
    } else if (k == Input) {
        box(x - 9, y - 7, 18, 12, 3, 0, c, 1.6f);
        line(x, y + 5, x, y + 8, c);
        line(x - 4, y + 8, x + 4, y + 8, c);
    } else if (k == Power) {
        canvas->DrawArc(&pen, x - 8, y - 8, 16.f, 16.f, -55.f, 290.f);
        line(x, y - 10, x, y, c, 2);
    } else if (k == Preset) {
        dot(x - 3, y + 2, 6, 0, 0xfffcb486, 2);
        dot(x + 3, y - 2, 6, 0, 0xff92d6ff, 2);
    } else if (k >= Red && k <= Blue)
        dot(x, y, 5, k == Red ? 0xffff887d : k == Green ? 0xff71e1ac : 0xff83b7ff);
    else if (k == Sharp) {
        line(x - 8, y + 6, x, y - 8, c);
        line(x, y - 8, x + 8, y + 6, c);
        line(x - 8, y + 6, x + 8, y + 6, c);
    } else
        for (int i = -1; i <= 1; i++) {
            float yy = y + 6 * i, xx = x + (i == 0 ? 4 : -3);
            line(x - 8, yy, xx - 3, yy, c);
            line(xx + 3, yy, x + 8, yy, c);
            dot(xx, yy, 2.3f, 0, c, 1.5f);
        }
}
// A small procedural landscape. The sun's elevation and the sky track the
// monitor value. Cache at logical resolution, including during knob animations.
static void landscape(float x, float y, float w, float h, float light) {
    int W = (int)(w * 1.5f), H = (int)(h * 1.5f), step = (int)(light * 100 + .5f);
    if (step != previousLight || W != sky.w || H != sky.h) {
        if (!sky.resize(W, H))
            return;
        previousLight = step;
        float l = step * .01f;
        float day = bound((l - .18f) / .40f), noon = bound((l - .62f) / .38f), night = bound((.30f - l) / .16f);
        float cy = .255f + .125f * sinf(3.14159f * l) - .09f * l, cx = .745f + .042f * l;
        Ink zenith = mix(mix(0xff071334, 0xff535d9e, day), 0xff267fcd, noon);
        Ink horizon = mix(mix(0xff465992, 0xffffb19d, day), 0xffcceaff, noon);
        Ink glowInk = mix(mix(0xff93ceff, 0xffffbe78, day), 0xffffeba9, noon);
        Ink disk = mix(0xffe1f6ff, 0xfffffae2, day);
        Ink ridges[] = {0xff9f8ec3, 0xff7166a0, 0xff454a83, 0xff293666, 0xff132543};
        for (auto &tone : ridges)
            tone = mix(mix(tone, 0xff101839, (1 - l) * .57f), 0xff4994ca, noon * .29f);
        static int lastWidth;
        static float ridge[5][600];
        if (W > (int)ARRAYSIZE(ridge[0]))
            return;
        if (lastWidth != W) {
            lastWidth = W;
            for (int i = 0; i < W; i++) {
                float u = float(i) / W;
                for (int k = 0; k < 5; k++) {
                    float phase = 3.1f * k + u * 8;
                    ridge[k][i] = .51f + k * .076f + .094f * sinf(phase * .89f - 1.5f) +
                                  .028f * sinf(phase * 2.1f) + .014f * sinf(phase * 3.33f) +
                                  .007f * sinf(u * 97 + k * 4) + .003f * cosf(u * 261 + k) +
                                  .002f * sinf(u * 455);
                }
            }
        }
        for (int j = 0; j < H; j++) {
            float v = float(j) / H;
            float s = bound(v * 1.96f);
            Ink base = mix(zenith, horizon, s * (.24f + s * .76f));
            for (int i = 0; i < W; i++) {
                float u = float(i) / W, dx = (u - cx) * W / H, dy = v - cy, d2 = dx * dx + dy * dy;
                float glow = 1 / (1 + 7 * d2);
                Ink c = mix(base, glowInk, glow * (.24f + day * .60f));
                c = mix(c, disk, (.25f + .65f * day) / (1 + 55 * d2));
                float lens = (dx - .043f) * (dx - .043f) + (dy + .048f) * (dy + .048f);
                c = mix(c, disk, bound((.013f - d2) * 735) * (1 - night * bound((.011f - lens) * 735)));
                // Only the closest visible ridge and its silhouette contribute to the pixel.
                for (int k = 4; k >= 0; --k) {
                    float d = v - ridge[k][i];
                    if (d * H < .5f)
                        continue;
                    Ink color = mix(ridges[k], glowInk, glow * (4 - k) * .19f);
                    c = mix(color, 0xffa7abdd, d * (4 - k) * .34f);
                    if (k < 4 && v > ridge[k + 1][i] - .5f / H)
                        c = mix(c, mix(ridges[k + 1], glowInk, glow * (3 - k) * .19f),
                                (v - ridge[k + 1][i]) * H + .5f);
                    break;
                }
                float mask = bound((.65f - u) * 1.55f);
                c = mix(c, 0xff0d1a3b, bound(mask * .75f + bound((v - .55f) * 1.65f)));
                ((Ink *)sky.pixels)[j * W + i] = c;
            }
        }
        if (night > 0)
            for (unsigned k = 1; k < 39; k++) {
                unsigned seed = k * 2654435761u;
                int i = W / 10 + (seed % unsigned(W * 8 / 10)), j = H / 18 + ((seed >> 12) % unsigned(H / 3));
                if (fabsf(float(i) / W - cx) < .068f)
                    continue;
                auto *pixel = (Ink *)sky.pixels + j * W + i;
                *pixel = mix(*pixel, white, night * (.38f + .17f * (k % 4)));
                pixel[1] = mix(pixel[1], white, night * .18f);
            }
    }
    Bitmap b(W, H, W * 4, PixelFormat32bppPARGB, sky.pixels);
    // Antialias clipped corners using a texture brush.
    TextureBrush texture(&b, WrapModeClamp);
    texture.TranslateTransform(x, y);
    texture.ScaleTransform(w / W, h / H);
    GraphicsPath shape;
    roundPath(shape, x, y, w, h, 23);
    canvas->FillPath(&texture, &shape);
    wash(x, y, w, h, 23, 0x14ffffff, 0x00ffffff);
    box(x + .5f, y + .5f, w - 1, h - 1, 22.5f, 0, 0x44ffffff, .9f);
}
static void glass(float x, float y, float w, float h, float r, bool over = false) {
    wash(x, y, w, h, r, over ? 0x40ffffff : 0x28ffffff, over ? 0x25ffffff : 0x09ffffff, w * .25f);
    box(x + .4f, y + .4f, w - .8f, h - .8f, r, 0, over ? 0x88ffffff : 0x46ffffff, .9f);
}
static void knob(float x, float y, float r, bool held = false) {
    if (held) {
        float a = r + 3;
        box(x - a - 1, y - r + 1, 2 * a + 2, 2 * r + 2, r + 1, 0x28122242);
        wash(x - a, y - r, 2 * a, 2 * r, r, 0xf9ffffff, 0x947bb2f0, 6);
        box(x - a + .5f, y - r + .5f, 2 * a - 1, 2 * r - 1, r - .5f, 0, 0xf3ffffff);
        line(x - 4, y - r + 3, x + 4, y - r + 3, 0xd4ffffff, 1.2f);
        return;
    }
    dot(x, y + 2, r + 2, 0x16030719);
    dot(x, y + 1, r + 1, 0x25030719);
    wash(x - r, y - r, 2 * r, 2 * r, r, 0xffffffff, 0xdcd1e6ff, r);
    dot(x, y, r - .3f, 0, 0xeaffffff, 1.1f);
}
static void toggle(float x, float y, float progress, bool enabled) {
    box(x, y - 13, 46, 26, 13, enabled ? mix(0xff586174, 0xff38c581, progress) : 0x20ffffff, 0x20ffffff);
    if (enabled)
        knob(x + 13 + 20 * progress, y, 10.7f);
    else
        dot(x + 13, y, 10, 0x60ffffff);
}
