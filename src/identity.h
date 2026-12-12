#pragma once
// Keep raw EDID and serial numbers out of persistent storage and diagnostics.
struct Identity {
    WCHAR model[10];
    WORD widthMm, heightMm, year;
    BYTE week;
    DWORD serialHash;
    bool verified;
};
static void modelCode(Identity &id, WORD manufacturer, WORD product) {
    unsigned v = (manufacturer >> 8) | (manufacturer & 255) << 8;
    WCHAR maker[4]{};
    for (int i = 0; i < 3; i++) {
        unsigned x = (v >> (10 - i * 5)) & 31;
        if (!x || x > 26)
            return;
        maker[i] = WCHAR(L'A' + x - 1);
    }
    wsprintfW(id.model, L"%s%04X", maker, product);
}
static bool parseEdid(Identity &id, const BYTE *b, DWORD size) {
    const BYTE header[] = {0, 255, 255, 255, 255, 255, 255, 0};
    if (size < 128 || memcmp(header, b, 8))
        return false;
    BYTE sum = 0;
    for (int i = 0; i < 128; i++)
        sum += b[i];
    if (sum || b[18] != 1)
        return false;
    Identity a{};
    modelCode(a, b[8] | (b[9] << 8), b[10] | (b[11] << 8));
    if (!a.model[0] || (id.model[0] && lstrcmpiW(a.model, id.model)))
        return false;
    if (b[16] < 54)
        a.week = b[16];
    if (b[17] && b[17] < 200)
        a.year = 1990 + b[17];
    if (b[21] && b[22]) {
        a.widthMm = b[21] * 10;
        a.heightMm = b[22] * 10;
    }
    DWORD serial = 0;
    memcpy(&serial, b + 12, sizeof serial);
    if (serial && serial != 0xffffffff)
        a.serialHash = serial * 2654435761u;
    for (int off = 54; off <= 108; off += 18) {
        const BYTE *d = b + off;
        if (d[0] || d[1]) {
            int w = d[12] + ((d[14] & 240) << 4), h = d[13] + ((d[14] & 15) << 8);
            if (w >= 50 && h >= 40 && (!a.widthMm || (abs(w - a.widthMm) < 15 && abs(h - a.heightMm) < 15))) {
                a.widthMm = w;
                a.heightMm = h;
            }
        } else if (d[3] == 0xff) {
            DWORD hash = 2166136261u;
            int n = 0;
            for (int j = 5; j < 18 && d[j] >= 32; j++)
                if (d[j] != 32) {
                    hash = (hash ^ d[j]) * 16777619u;
                    n++;
                }
            if (n >= 4)
                a.serialHash = hash;
        }
    }
    a.verified = true;
    id = a;
    return true;
}
static Identity readIdentity(const DISPLAYCONFIG_TARGET_DEVICE_NAME &d) {
    Identity result{};
    modelCode(result, d.edidManufactureId, d.edidProductCodeId);
    const WCHAR *path = d.monitorDevicePath;
    if (wcsncmp(path, L"\\\\?\\DISPLAY#", 12) != 0)
        return result;
    const WCHAR *end = wcsstr(path + 4, L"#{");
    if (!end || end - path > 125)
        return result;
    WCHAR key[232] = L"SYSTEM\\CurrentControlSet\\Enum\\";
    int i = lstrlenW(key);
    for (auto p = path + 4; p != end; p++)
        key[i++] = *p == '#' ? L'\\' : *p;
    lstrcatW(key, L"\\Device Parameters");
    BYTE edid[4096];
    DWORD n = sizeof edid;
    if (!RegGetValueW(HKEY_LOCAL_MACHINE, key, L"EDID", RRF_RT_REG_BINARY, nullptr, edid, &n))
        parseEdid(result, edid, n);
    return result;
}
static const WCHAR *connection(DISPLAYCONFIG_VIDEO_OUTPUT_TECHNOLOGY t) {
    switch (t) {
    case DISPLAYCONFIG_OUTPUT_TECHNOLOGY_DISPLAYPORT_EXTERNAL:
        return L"DP";
    case DISPLAYCONFIG_OUTPUT_TECHNOLOGY_HDMI:
        return L"HDMI";
    case DISPLAYCONFIG_OUTPUT_TECHNOLOGY_DISPLAYPORT_EMBEDDED:
        return L"eDP";
    case DISPLAYCONFIG_OUTPUT_TECHNOLOGY_DVI:
        return L"DVI";
    case DISPLAYCONFIG_OUTPUT_TECHNOLOGY_HD15:
        return L"VGA";
    case DISPLAYCONFIG_OUTPUT_TECHNOLOGY_MIRACAST:
        return L"Miracast";
    case DISPLAYCONFIG_OUTPUT_TECHNOLOGY_INTERNAL:
        return L"内置";
    default:
        return L"";
    }
}
