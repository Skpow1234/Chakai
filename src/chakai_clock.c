/* The real monotonic clock behind the tick commands. The unit tests do not link this file. */
#if !defined(_WIN32)
#define _POSIX_C_SOURCE 200809L
#endif

#include "chakai_internal.h"

#if defined(_WIN32)
#include <windows.h>

int64_t chakai_clock_ms(void)
{
    return (int64_t)GetTickCount64();
}
#else
#include <time.h>

int64_t chakai_clock_ms(void)
{
    struct timespec ts;

    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        return 0;
    }
    return (int64_t)ts.tv_sec * 1000 + (int64_t)(ts.tv_nsec / 1000000);
}
#endif
