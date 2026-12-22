/* cpproto.h: the wire format of the Carlinkit CPC200 CarPlay dongles, host side. Learned from the open source projects node-CarPlay and pycarplay,
 * used with a CPC200-CCPA (firmware 2025.10.15). The dongle does Apple's part, this only talks to the dongle. See docs/CARPLAY.md.
 * Every message: magic 0x55aa55aa, payload length, type, type inverted (16 bytes, little endian), then the payload. */
#ifndef CPPROTO_H
#define CPPROTO_H
#include "wince.h"
#define CP_MAGIC 0x55aa55aau
enum { CP_OPEN = 1, CP_PLUGGED = 2, CP_PHASE = 3, CP_UNPLUGGED = 4, CP_TOUCH = 5, CP_VIDEO = 6, CP_AUDIO = 7, CP_COMMAND = 8, CP_BOX_SETTINGS = 0x19, CP_MEDIA = 0x2a, CP_SEND_FILE = 0x99, CP_HEARTBEAT = 0xaa, CP_VERSION = 0xcc };
enum { CMD_RECORD = 1, CMD_RECORD_END = 2, CMD_HOST_UI = 3, CMD_SIRI = 5, CMD_NIGHT = 16, CMD_DAY = 17, CMD_NEXT = 204, CMD_PREV = 205, CMD_MIC = 7, CMD_FRAME = 12, CMD_AUDIO_USB = 23, CMD_WIFI5G = 25, CMD_PLAY = 201, CMD_PAUSE = 202, CMD_ANSWER = 300, CMD_HANG_UP = 301, CMD_VIDEO_FOCUS = 500, CMD_WIFI_ON = 1000, CMD_CONNECT = 1002, CMD_BT_CONNECTED = 1007, CMD_WIFI_CONNECTED = 1009, CMD_PAIR = 1012 };
enum { TOUCH_DOWN = 14, TOUCH_MOVE = 15, TOUCH_UP = 16 };
typedef struct { u32 magic, len, type, check; } CPHEAD;
#define cp_good(h) ((h)->magic == CP_MAGIC && (h)->check == ~(h)->type && (h)->len <= (1u << 20))
#define CP_STARTUP 11
/* each returns the message's size; to must have 256 bytes */
u32 cp_startup(u32 i, u8 *to, u32 unixtime);          /* message i of the greeting, in the order the dongle expects */
u32 cp_command(u8 *to, u32 command);
u32 cp_heartbeat(u8 *to);
u32 cp_touch(u8 *to, u32 action, u32 x, u32 y);        /* 0 to 10000 */
#define CP_MIC_HEAD 28
u32 cp_mic(u8 *to, u32 bytes);                         /* the head for microphone sound (16 kHz, mono, 16 bit). The sound itself goes to to + CP_MIC_HEAD */
const char *cp_name(u32 type);
#endif
