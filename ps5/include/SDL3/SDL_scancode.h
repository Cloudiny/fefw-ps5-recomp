#ifndef FEFW_PS5_SDL3_SCANCODE_H
#define FEFW_PS5_SDL3_SCANCODE_H
#include <SDL3/SDL.h>
#ifdef __cplusplus
extern "C" {
#endif
#define SDL_SCANCODE_A 4
#define SDL_SCANCODE_B 5
#define SDL_SCANCODE_C 6
#define SDL_SCANCODE_D 7
#define SDL_SCANCODE_E 8
#define SDL_SCANCODE_F 9
#define SDL_SCANCODE_G 10
#define SDL_SCANCODE_H 11
#define SDL_SCANCODE_I 12
#define SDL_SCANCODE_J 13
#define SDL_SCANCODE_K 14
#define SDL_SCANCODE_L 15
#define SDL_SCANCODE_M 16
#define SDL_SCANCODE_N 17
#define SDL_SCANCODE_O 18
#define SDL_SCANCODE_P 19
#define SDL_SCANCODE_Q 20
#define SDL_SCANCODE_R 21
#define SDL_SCANCODE_S 22
#define SDL_SCANCODE_T 23
#define SDL_SCANCODE_U 24
#define SDL_SCANCODE_V 25
#define SDL_SCANCODE_W 26
#define SDL_SCANCODE_X 27
#define SDL_SCANCODE_Y 28
#define SDL_SCANCODE_Z 29
#define SDL_SCANCODE_1 30
#define SDL_SCANCODE_9 38
#define SDL_SCANCODE_0 39
#define SDL_SCANCODE_F1 58
#define SDL_SCANCODE_F12 69
#define SDL_SCANCODE_KP_1 89
#define SDL_SCANCODE_KP_0 98
#define SDL_SCANCODE_LCTRL  224
#define SDL_SCANCODE_LSHIFT 225
#define SDL_SCANCODE_LGUI   227
#define SDL_SCANCODE_RCTRL  228
#define SDL_SCANCODE_RSHIFT 229
#define SDL_SCANCODE_RALT   230
#define SDL_SCANCODE_RGUI   231
#define SDL_SCANCODE_MINUS  45
#define SDL_SCANCODE_EQUALS 46
#define SDL_SCANCODE_LEFTBRACKET 47
#define SDL_SCANCODE_RIGHTBRACKET 48
#define SDL_SCANCODE_BACKSLASH 49
#define SDL_SCANCODE_SEMICOLON 51
#define SDL_SCANCODE_APOSTROPHE 52
#define SDL_SCANCODE_GRAVE 53
#define SDL_SCANCODE_COMMA 54
#define SDL_SCANCODE_PERIOD 55
#define SDL_SCANCODE_SLASH 56
#define SDL_SCANCODE_CAPSLOCK 57
#define SDL_SCANCODE_PRINTSCREEN 70
#define SDL_SCANCODE_SCROLLLOCK 71
#define SDL_SCANCODE_PAUSE 72
#define SDL_SCANCODE_INSERT 73
#define SDL_SCANCODE_HOME 74
#define SDL_SCANCODE_PAGEUP 75
#define SDL_SCANCODE_DELETE 76
#define SDL_SCANCODE_END 77
#define SDL_SCANCODE_PAGEDOWN 78
#define SDL_SCANCODE_NUMLOCKCLEAR 83
#define SDL_SCANCODE_KP_DIVIDE 84
#define SDL_SCANCODE_KP_MULTIPLY 85
#define SDL_SCANCODE_KP_MINUS 86
#define SDL_SCANCODE_KP_PLUS 87
#define SDL_SCANCODE_KP_ENTER 88
#define SDL_SCANCODE_KP_PERIOD 99
#define SDL_SCANCODE_APPLICATION 101
static inline const char *SDL_GetScancodeName(int sc) { (void)sc; return ""; }
static inline SDL_Scancode SDL_GetScancodeFromName(const char *name) { (void)name; return (SDL_Scancode)0; }
static inline const char *SDL_GetKeyName(int k) { (void)k; return ""; }
static inline void *SDL_GetEnvironment(void) { return NULL; }
static inline const char *SDL_GetEnvironmentVariable(void *env, const char *name) { (void)env; return name ? getenv(name) : NULL; }
#ifdef __cplusplus
}
#endif
#endif
