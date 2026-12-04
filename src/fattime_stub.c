// rp2350 has no rtc, so fatfs gets a fixed date
// (fatfs only needs a timestamp for new/modified files)
#include "ff.h"

DWORD get_fattime(void) {
    return ((DWORD)(2026 - 1980) << 25) | ((DWORD)12 << 21) | ((DWORD)1 << 16);
}

void time_init(void) {}
