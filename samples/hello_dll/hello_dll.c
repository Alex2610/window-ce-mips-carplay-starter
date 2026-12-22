/* hello_dll: the smallest DLL. The sysinfo sample loads it to find out whether the unit accepts DLLs that you built. */
#include "wince.h"

u32 hello_answer(void) { return 0x12345678u; }
u32 hello_add(u32 a, u32 b) { return a + b; }

BOOL DllEntry(HINSTANCE inst, DWORD reason, LPVOID reserved) { return TRUE; }
