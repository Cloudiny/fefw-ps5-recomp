/* fefw-ps5-recomp — Win32 xinput.h stub for PS5 (DualSense handled by libScePad) */
#ifndef FEFW_PS5_WIN32_COMPAT_XINPUT_H
#define FEFW_PS5_WIN32_COMPAT_XINPUT_H
#include <windows.h>
typedef struct _XINPUT_GAMEPAD {
    WORD wButtons;
    BYTE bLeftTrigger, bRightTrigger;
    SHORT sThumbLX, sThumbLY, sThumbRX, sThumbRY;
} XINPUT_GAMEPAD;
typedef struct _XINPUT_STATE {
    DWORD dwPacketNumber;
    XINPUT_GAMEPAD Gamepad;
} XINPUT_STATE;
typedef struct _XINPUT_VIBRATION {
    WORD wLeftMotorSpeed, wRightMotorSpeed;
} XINPUT_VIBRATION;
#define XUSER_MAX_COUNT 4
#define ERROR_DEVICE_NOT_CONNECTED 1167u
static inline DWORD XInputGetState(DWORD idx, XINPUT_STATE *st) { (void)idx; (void)st; return ERROR_DEVICE_NOT_CONNECTED; }
static inline DWORD XInputSetState(DWORD idx, XINPUT_VIBRATION *vib) { (void)idx; (void)vib; return ERROR_DEVICE_NOT_CONNECTED; }
#endif
