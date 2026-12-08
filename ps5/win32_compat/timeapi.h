/* fefw-ps5-recomp — Win32 timeapi.h shim for PS5 */
#ifndef FEFW_PS5_WIN32_COMPAT_TIMEAPI_H
#define FEFW_PS5_WIN32_COMPAT_TIMEAPI_H

#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

#define TIMERR_NOERROR 0u
static inline UINT timeBeginPeriod(UINT uPeriod) { (void)uPeriod; return TIMERR_NOERROR; }
static inline UINT timeEndPeriod(UINT uPeriod) { (void)uPeriod; return TIMERR_NOERROR; }

#ifdef __cplusplus
}
#endif

#endif
