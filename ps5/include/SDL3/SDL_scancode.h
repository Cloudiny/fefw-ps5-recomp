#ifndef FEFW_PS5_SDL3_SCANCODE_H
#define FEFW_PS5_SDL3_SCANCODE_H
#include <SDL3/SDL.h>
#include <ctype.h>
#include <stdlib.h>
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
#define SDL_SCANCODE_2 31
#define SDL_SCANCODE_3 32
#define SDL_SCANCODE_4 33
#define SDL_SCANCODE_5 34
#define SDL_SCANCODE_6 35
#define SDL_SCANCODE_7 36
#define SDL_SCANCODE_8 37
#define SDL_SCANCODE_9 38
#define SDL_SCANCODE_0 39
#define SDL_SCANCODE_F1 58
#define SDL_SCANCODE_F2 59
#define SDL_SCANCODE_F3 60
#define SDL_SCANCODE_F4 61
#define SDL_SCANCODE_F5 62
#define SDL_SCANCODE_F6 63
#define SDL_SCANCODE_F7 64
#define SDL_SCANCODE_F8 65
#define SDL_SCANCODE_F9 66
#define SDL_SCANCODE_F10 67
#define SDL_SCANCODE_F11 68
#define SDL_SCANCODE_F12 69
#define SDL_SCANCODE_KP_1 89
#define SDL_SCANCODE_KP_2 90
#define SDL_SCANCODE_KP_3 91
#define SDL_SCANCODE_KP_4 92
#define SDL_SCANCODE_KP_5 93
#define SDL_SCANCODE_KP_6 94
#define SDL_SCANCODE_KP_7 95
#define SDL_SCANCODE_KP_8 96
#define SDL_SCANCODE_KP_9 97
#define SDL_SCANCODE_KP_0 98
#define SDL_SCANCODE_LCTRL  224
#define SDL_SCANCODE_LSHIFT 225
#define SDL_SCANCODE_LALT   226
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

typedef struct {
    int code;
    const char *name;
} _fefw_scancode_entry;

static inline const _fefw_scancode_entry *_fefw_scancode_table(size_t *out_count) {
    static const _fefw_scancode_entry kTable[] = {
        {4, "A"}, {5, "B"}, {6, "C"}, {7, "D"}, {8, "E"}, {9, "F"}, {10, "G"},
        {11, "H"}, {12, "I"}, {13, "J"}, {14, "K"}, {15, "L"}, {16, "M"}, {17, "N"},
        {18, "O"}, {19, "P"}, {20, "Q"}, {21, "R"}, {22, "S"}, {23, "T"}, {24, "U"},
        {25, "V"}, {26, "W"}, {27, "X"}, {28, "Y"}, {29, "Z"},
        {30, "1"}, {31, "2"}, {32, "3"}, {33, "4"}, {34, "5"},
        {35, "6"}, {36, "7"}, {37, "8"}, {38, "9"}, {39, "0"},
        {40, "Return"}, {41, "Escape"}, {42, "Backspace"}, {43, "Tab"}, {44, "Space"},
        {45, "-"}, {46, "="}, {47, "["}, {48, "]"}, {49, "\\"},
        {51, ";"}, {52, "'"}, {53, "`"}, {54, ","}, {55, "."}, {56, "/"},
        {57, "CapsLock"},
        {58, "F1"}, {59, "F2"}, {60, "F3"}, {61, "F4"}, {62, "F5"}, {63, "F6"},
        {64, "F7"}, {65, "F8"}, {66, "F9"}, {67, "F10"}, {68, "F11"}, {69, "F12"},
        {70, "PrintScreen"}, {71, "ScrollLock"}, {72, "Pause"},
        {73, "Insert"}, {74, "Home"}, {75, "PageUp"},
        {76, "Delete"}, {77, "End"}, {78, "PageDown"},
        {79, "Right"}, {80, "Left"}, {81, "Down"}, {82, "Up"},
        {83, "Numlock"},
        {84, "Keypad /"}, {85, "Keypad *"}, {86, "Keypad -"}, {87, "Keypad +"},
        {88, "Keypad Enter"},
        {89, "Keypad 1"}, {90, "Keypad 2"}, {91, "Keypad 3"},
        {92, "Keypad 4"}, {93, "Keypad 5"}, {94, "Keypad 6"},
        {95, "Keypad 7"}, {96, "Keypad 8"}, {97, "Keypad 9"},
        {98, "Keypad 0"}, {99, "Keypad ."}, {101, "Application"},
        {224, "Left Ctrl"}, {225, "Left Shift"}, {226, "Left Alt"}, {227, "Left GUI"},
        {228, "Right Ctrl"}, {229, "Right Shift"}, {230, "Right Alt"}, {231, "Right GUI"},
    };
    *out_count = sizeof(kTable) / sizeof(kTable[0]);
    return kTable;
}

static inline int _fefw_strcasecmp(const char *a, const char *b) {
    while (*a && *b) {
        int ca = tolower((unsigned char)*a++);
        int cb = tolower((unsigned char)*b++);
        if (ca != cb) return ca - cb;
    }
    return tolower((unsigned char)*a) - tolower((unsigned char)*b);
}

static inline const char *SDL_GetScancodeName(int sc) {
    size_t n = 0;
    const _fefw_scancode_entry *tbl = _fefw_scancode_table(&n);
    for (size_t i = 0; i < n; ++i) {
        if (tbl[i].code == sc) return tbl[i].name;
    }
    return "";
}

static inline SDL_Scancode SDL_GetScancodeFromName(const char *name) {
    if (!name || !name[0]) return (SDL_Scancode)0;
    size_t n = 0;
    const _fefw_scancode_entry *tbl = _fefw_scancode_table(&n);
    for (size_t i = 0; i < n; ++i) {
        if (_fefw_strcasecmp(tbl[i].name, name) == 0) return (SDL_Scancode)tbl[i].code;
    }
    return (SDL_Scancode)0;
}

static inline const char *SDL_GetKeyName(int k) { return SDL_GetScancodeName(k); }
static inline void *SDL_GetEnvironment(void) { return NULL; }
static inline const char *SDL_GetEnvironmentVariable(void *env, const char *name) { (void)env; return name ? getenv(name) : NULL; }
#ifdef __cplusplus
}
#endif
#endif
