/* lang.h: the texts exist twice. Italian unless AA_ENGLISH is defined:  XFLAGS="-DAA_ENGLISH" ./build.sh ... */
#ifndef AA_LANG_H
#define AA_LANG_H
#ifdef AA_ENGLISH
#define TR(it, en) en
#else
#define TR(it, en) it
#endif
#endif
