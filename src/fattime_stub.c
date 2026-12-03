// RP2350 has no RTC peripheral, so the library's rtc.c can't build.
// FatFs only needs a timestamp for new/modified files; a fixed date is fine.
#include "ff.h"

DWORD get_fattime(void) {
    return ((DWORD)(2026 - 1980) << 25) | ((DWORD)12 << 21) | ((DWORD)1 << 16);
}

void time_init(void) {}
