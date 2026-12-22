/* cpproto.c: see cpproto.h */
#include "cpproto.h"
static u32 head(u8 *to, u32 type, u32 len) { u32 *h = (u32 *)to; h[0] = CP_MAGIC; h[1] = len; h[2] = type; h[3] = ~type; return 16 + len; }
static u32 put(u8 *p, u32 v) { p[0] = (u8)v; p[1] = (u8)(v >> 8); p[2] = (u8)(v >> 16); p[3] = (u8)(v >> 24); return 4; }
static u32 text(u8 *p, const char *s) { u32 n = 0; while (s[n]) { p[n] = (u8)s[n]; n++; } return n; }
static u32 number(u8 *p, u32 v) { u8 t[12]; u32 k = 0, n = 0; do t[k++] = (u8)('0' + v % 10); while (v /= 10); while (k) p[n++] = t[--k]; return n; }
static u32 file(u8 *to, const char *name, const char *content, u32 value) {      /* content NULL = a 4 byte number */
    u8 *p = to + 16; u32 n = 4, l = text(p + 4, name);
    p[4 + l] = 0; put(p, l + 1); n += l + 1;
    if (content) { l = text(p + n + 4, content); put(p + n, l); n += 4 + l; } else { put(p + n, 4); put(p + n + 4, value); n += 8; }
    return head(to, CP_SEND_FILE, n);
}
u32 cp_command(u8 *to, u32 c) { put(to + 16, c); return head(to, CP_COMMAND, 4); }
u32 cp_heartbeat(u8 *to) { return head(to, CP_HEARTBEAT, 0); }
u32 cp_touch(u8 *to, u32 a, u32 x, u32 y) { put(to + 16, a); put(to + 20, x); put(to + 24, y); put(to + 28, 0); return head(to, CP_TOUCH, 16); }
u32 cp_mic(u8 *to, u32 n) { put(to + 16, 5); put(to + 20, 0); put(to + 24, 3); return head(to, CP_AUDIO, 12 + n); }
u32 cp_startup(u32 i, u8 *to, u32 now) {
    static const u32 open[7] = { 800, 480, 30, 5, 49152, 2, 2 };                 /* width, height, pictures per second, format, packet size, box version, phone mode */
    u8 *p = to + 16; u32 n = 0, k;
    switch (i) {
    case 0: return file(to, "/tmp/screen_dpi", NULL, 160);
    case 1: for (k = 0; k < 7; k++) n += put(p + n, open[k]); return head(to, CP_OPEN, n);
    case 2: return file(to, "/tmp/night_mode", NULL, 0);
    case 3: return file(to, "/tmp/hand_drive_mode", NULL, 0);
    case 4: return file(to, "/tmp/charge_mode", NULL, 1);
    case 5: return file(to, "/etc/box_name", "WinCE", 0);
    case 6: n = text(p, "{\"mediaDelay\":300,\"syncTime\":"); n += number(p + n, now); n += text(p + n, ",\"androidAutoSizeW\":800,\"androidAutoSizeH\":480}"); return head(to, CP_BOX_SETTINGS, n);
    case 7: return cp_command(to, CMD_WIFI_ON);
    case 8: return cp_command(to, CMD_WIFI5G);
    case 9: return cp_command(to, CMD_MIC);
    default: return cp_command(to, CMD_AUDIO_USB);
    }
}
const char *cp_name(u32 t) {
    switch (t) {
    case CP_OPEN: return "OPEN"; case CP_PLUGGED: return "PLUGGED"; case CP_PHASE: return "PHASE"; case CP_UNPLUGGED: return "UNPLUGGED"; case CP_VIDEO: return "VIDEO"; case CP_AUDIO: return "AUDIO";
    case CP_COMMAND: return "COMMAND"; case CP_BOX_SETTINGS: return "BOX_SETTINGS"; case CP_MEDIA: return "MEDIA_DATA"; case CP_VERSION: return "SW_VERSION"; case 0x0d: return "BT_NAME"; case 0x0e: return "WIFI_NAME";
    case 0x12: return "BT_PAIRED"; case 0x18: return "HICAR";
    }
    return "other";
}
