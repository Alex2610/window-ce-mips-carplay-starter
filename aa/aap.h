/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (c) 2026-2027 Alex2610. Part of Android Auto for MediaNav, see LICENSES.md. No warranty */
/* aap.h: the head unit's side of Android Auto over a cable. Plain C without an operating system: the program around it moves the bytes,
 * shows the pictures and plays the sound. What the phone sends goes into aap_feed, everything else happens in the callbacks. */
#ifndef AAP_H
#define AAP_H
#ifndef AAP_MAJOR
#define AAP_MAJOR 1
#define AAP_MINOR 7
#endif
#ifndef AAP_DPI
#define AAP_DPI 140
#endif
#ifndef AAP_VIDEO_UNACKED
#define AAP_VIDEO_UNACKED 1                 /* pictures the phone may send before we have shown them. More only means more delay */
#endif
enum { AAP_INPUT = 1, AAP_SENSOR, AAP_VIDEO, AAP_MEDIA, AAP_SPEECH, AAP_SYSTEM, AAP_MIC, AAP_CHANNELS };
enum { AAP_IDLE, AAP_VERSION, AAP_TLS, AAP_DISCOVERY, AAP_RUNNING, AAP_ENDED };
enum { AAP_TOUCH_DOWN = 0, AAP_TOUCH_UP = 1, AAP_TOUCH_MOVE = 2 };
typedef struct Aap Aap;
typedef struct {
    void *user;
    int (*send)(void *user, const void *d, unsigned n);                       /* bytes for the phone, 0 = fine */
    void (*lock)(void *user, int on);                                         /* aap_touch, aap_shown, aap_ping and aap_bye may come from other threads */
    unsigned (*ms)(void *user);                                               /* a clock */
    void (*log)(void *user, const char *text, int value, int has_value);
    void (*video)(void *user, const unsigned char *d, unsigned n);            /* NAL units with start codes. Call aap_shown once for every call of this, later or at once */
    void (*audio)(void *user, int channel, const unsigned char *d, unsigned n);   /* 16 bit samples. n = 0: stream begins (d = 0) */
    void (*mic)(void *user, int on);                                          /* 1: the phone wants to hear the driver, 0: no longer. May be 0 */
    void (*damage)(void *user, int frame, int ch);                             /* aa_tls_repair was filled */
    const char *cert, *key; unsigned certlen, keylen;                         /* PEM with final zero. No cert: stops after the version (a test of the cable) */
    unsigned char seed[64];
} AapConfig;
Aap *aap_open(const AapConfig *);
void aap_close(Aap *);
int aap_start(Aap *);                                                         /* sends the first message */
int aap_feed(Aap *, const unsigned char *d, unsigned n);                      /* < 0: it is over */
int aap_state(const Aap *);
int aap_broken(const Aap *);                                                 /* 1: ended because something did not decrypt */
void aap_touch(Aap *, int x, int y, int action);
void aap_shown(Aap *);
void aap_ping(Aap *);
void aap_bye(Aap *);
int aap_music_asked(const Aap *);                                            /* counts how often the phone wanted to be the one that plays */
void aap_music_lost(Aap *);                                                   /* somebody chose the radio: the phone pauses its music, and may still speak */
void aap_mic(Aap *, const void *samples, unsigned n);                         /* what the microphone hears: 16000 Hz, mono, 16 bit; n bytes, a multiple of 4, up to 4096 */
void aap_audio_rate(int channel, int *rate, int *channels);
#endif
