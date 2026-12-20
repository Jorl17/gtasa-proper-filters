/* AppRecipes.ProperShadersFilters.asi: extra colour filter styles for SA Proper Shaders 12-26.
 *
 * [RockstarFilters] ColorFilter in "ProperShaders - PostFX.ini" knows 0 (Neutral), 1 (PC/Xbox) and 2 (PS2), and
 * Proper Shaders treats any higher value as 2. The F4 editor builds its dropdown from the {0=...|1=...} list in the
 * comment after the key, so we add entries there and give them a meaning here.
 *
 * Our styles are in kStyles below: each is one of Proper Shaders' filters with amounts added to ScreenExpOffset_Day,
 * ScreenExpOffset_Night, WhitePointOverride and GammaOffset, and a factor for ColorFilterIntensity, over the values in
 * the ini. With a colour filter on, Proper Shaders lowers the exposure by ScreenExpOffset and uses WhitePointOverride
 * (1.5) in place of WhitePoint (1.1), and the PS2 filter darkens the picture further with its tint. A lower white
 * point brightens the picture, and a lower gamma lifts the shadows. The gamma must stay above 1: at 1 or less
 * Proper Shaders leaves its gamma conversion off and the picture jumps darker. At start we write the names of all styles into the list after ColorFilter, so the
 * dropdown always matches kStyles.
 *
 * We hook the function in ProperShaders.asi that reads [RockstarFilters] into its settings block. Proper Shaders
 * calls it at start, and the F4 editor calls it with its unsaved values whenever an option changes. The function
 * clamps ColorFilter to 0..2, so we raise that limit to 127 in its code, and after it returns we turn our style
 * number into the base filter and the adjusted values. We check the function's bytes first and leave Proper Shaders
 * alone when they differ, for example in another version. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string.h>

enum Filter { FILTER_NEUTRAL = 0, FILTER_PC = 1, FILTER_PS2 = 2, FIRST_STYLE = 3 };

typedef struct {
    const char *name;
    enum Filter filter;
    float exposure_day, exposure_night, white_point, gamma, intensity_scale;
} Style;

/* ColorFilter = FIRST_STYLE + index. */
static const Style kStyles[] = {
    /* name                              filter      exp day  exp night  white  gamma  intensity */
    {"PS2 Light (App Recipes)",          FILTER_PS2, 0.5f,    0.5f,      -0.2f, -0.1f, 1.0f},
    {"PS2 Brighter (App Recipes)",       FILTER_PS2, 1.0f,    0.5f,      -0.4f, -0.2f, 1.0f},
    {"PS2 Brightest (App Recipes)",      FILTER_PS2, 1.5f,    1.0f,      -0.5f, -0.2f, 0.9f},
    {"PS2 Soft Tint (App Recipes)",      FILTER_PS2, 1.0f,    0.5f,      -0.4f, -0.2f, 0.6f},
    {"PC/Xbox Brighter (App Recipes)",   FILTER_PC,  1.0f,    0.5f,      -0.4f, -0.2f, 1.0f},
};
#define STYLE_COUNT ((int)(sizeof kStyles / sizeof kStyles[0]))

/* The function's address and settings block in ProperShaders.asi 12-26 (image base 0x10000000). */
#define PS_BASE 0x10000000u
#define READ_FILTERS_RVA (0x100e8ce0u - PS_BASE)
#define OFS_COLOR_FILTER 0x04
#define OFS_INTENSITY 0x08
#define OFS_EXP_DAY 0x0c
#define OFS_EXP_NIGHT 0x10
#define OFS_WHITE_POINT 0x14
#define OFS_GAMMA 0x18

/* The first 0x35 bytes of the function. The two absolute addresses in it (at 0x22 and 0x31) move with the base. */
static const unsigned char kExpected[] = {
    0x55, 0x8b, 0xec, 0x83, 0xe4, 0xf8, 0x83, 0xec, 0x0c, 0x53, 0x56, 0x57, 0x83, 0xec, 0x08, 0xc7, 0x44, 0x24,
    0x1c, 0x02, 0x00, 0x00, 0x00, 0x8b, 0xc4, 0xc7, 0x44, 0x24, 0x14, 0x00, 0x00, 0x00, 0x00, 0xbe, 0xfc, 0xfa,
    0x30, 0x10, 0x83, 0xec, 0x08, 0x8b, 0xf9, 0x8b, 0xd4, 0x8b, 0xce, 0xc7, 0x00, 0x90, 0x97, 0x31, 0x10};
#define STOLEN 6 /* push ebp; mov ebp, esp; and esp, -8 */

/* The clamp of ColorFilter: "mov dword [esp+0x1c], 2" stores the limit (its 2 at offset 0x13) and "cmp edx, 2" at
 * offset 0x6c compares with it (its 2 at 0x6e). */
#define LIMIT_STORE_AT 0x13
#define LIMIT_CMP_AT 0x6c
#define COLOR_FILTER_LIMIT 0x7f
static const unsigned char kClampCmp[] = {0x83, 0xfa, 0x02};

/* A __thiscall function: the settings block in ECX and one argument on the stack, which it removes (ret 4). As
 * __fastcall, ECX is the first argument, EDX the unused second, and the stack argument the third. */
typedef void(__fastcall *ReadFilters)(void *settings, void *unused, void *source);
static ReadFilters g_original;
static char g_ini[MAX_PATH];
static char g_log[MAX_PATH];

static void log_line(const char *text) {
    FILE *f = fopen(g_log, "a");
    if (!f) return;
    SYSTEMTIME t;
    GetLocalTime(&t);
    fprintf(f, "%04d-%02d-%02d %02d:%02d:%02d %s\n", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, text);
    fclose(f);
}

static void __fastcall read_filters_hook(void *settings, void *unused, void *source) {
    g_original(settings, unused, source);
    unsigned char *s = (unsigned char *)settings;
    int index = *(int *)(s + OFS_COLOR_FILTER) - FIRST_STYLE;
    if (index < 0) return;
    if (index >= STYLE_COUNT) { /* as Proper Shaders treats values above 2 */
        *(int *)(s + OFS_COLOR_FILTER) = FILTER_PS2;
        return;
    }
    const Style *style = &kStyles[index];
    *(int *)(s + OFS_COLOR_FILTER) = style->filter;
    *(float *)(s + OFS_INTENSITY) *= style->intensity_scale;
    *(float *)(s + OFS_EXP_DAY) += style->exposure_day;
    *(float *)(s + OFS_EXP_NIGHT) += style->exposure_night;
    float white = *(float *)(s + OFS_WHITE_POINT) + style->white_point;
    *(float *)(s + OFS_WHITE_POINT) = white < 0.1f ? 0.1f : white;
    float gamma = *(float *)(s + OFS_GAMMA) + style->gamma;
    *(float *)(s + OFS_GAMMA) = gamma < -1.0f ? -1.0f : gamma > 1.0f ? 1.0f : gamma;
}

/* Replace the {...} list on the ColorFilter line of the ini with Proper Shaders' three filters and our styles. We
 * write the file only when the list differs, and leave every other byte as it is. */
static void write_dropdown_list(void) {
    HANDLE f = CreateFileA(g_ini, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return;
    DWORD size = GetFileSize(f, NULL), got = 0;
    char *text = size != INVALID_FILE_SIZE && size < (1u << 20) ? HeapAlloc(GetProcessHeap(), 0, size + 1) : NULL;
    if (text && (!ReadFile(f, text, size, &got, NULL) || got != size)) got = 0;
    CloseHandle(f);
    if (!text || got != size) goto done;
    text[size] = 0;

    char *line = text;
    while (line && !(strncmp(line, "ColorFilter", 11) == 0 && (line[11] == ' ' || line[11] == '=')))
        line = (line = strchr(line, '\n')) ? line + 1 : NULL;
    if (!line) goto done;
    char *eol = strchr(line, '\n');
    char *open = strstr(line, "{0=");
    char *close = open ? strchr(open, '}') : NULL;
    if (!open || !close || (eol && close > eol)) goto done;

    char list[1024];
    int n = snprintf(list, sizeof list, "{0=Neutral|1=PC/Xbox|2=PS2");
    for (int i = 0; i < STYLE_COUNT; i++)
        n += snprintf(list + n, sizeof list - n, "|%d=%s", FIRST_STYLE + i, kStyles[i].name);
    n += snprintf(list + n, sizeof list - n, "}");
    if ((size_t)(close + 1 - open) == (size_t)n && memcmp(open, list, n) == 0) goto done;

    f = CreateFileA(g_ini, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) goto done;
    DWORD put;
    WriteFile(f, text, (DWORD)(open - text), &put, NULL);
    WriteFile(f, list, (DWORD)n, &put, NULL);
    WriteFile(f, close + 1, (DWORD)(text + size - (close + 1)), &put, NULL);
    CloseHandle(f);
    log_line("Wrote our styles into the Color filter list in ProperShaders - PostFX.ini.");
done:
    if (text) HeapFree(GetProcessHeap(), 0, text);
}

static int matches(const unsigned char *code, unsigned int base) {
    unsigned char want[sizeof kExpected];
    memcpy(want, kExpected, sizeof want);
    unsigned int delta = base - PS_BASE;
    for (int at = 0x22; at <= 0x31; at += 0x0f) {
        unsigned int v;
        memcpy(&v, want + at, 4);
        v += delta;
        memcpy(want + at, &v, 4);
    }
    return memcmp(code, want, sizeof want) == 0;
}

static void install(HMODULE ps) {
    char dir[MAX_PATH];
    DWORD n = GetModuleFileNameA(ps, dir, MAX_PATH);
    while (n > 0 && dir[n - 1] != '\\') n--;
    dir[n] = 0;
    snprintf(g_ini, sizeof g_ini, "%ssettings\\ProperShaders - PostFX.ini", dir);
    snprintf(g_log, sizeof g_log, "%sAppRecipes.ProperShadersFilters.log", dir);

    unsigned char *target = (unsigned char *)ps + READ_FILTERS_RVA;
    if (!matches(target, (unsigned int)(uintptr_t)ps) ||
        memcmp(target + LIMIT_CMP_AT, kClampCmp, sizeof kClampCmp) != 0) {
        log_line("ProperShaders.asi is not the 12-26 version we know: extra colour filters are off.");
        return;
    }
    unsigned char *tramp = VirtualAlloc(NULL, 16, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!tramp) return;
    memcpy(tramp, target, STOLEN);
    tramp[STOLEN] = 0xe9;
    *(int *)(tramp + STOLEN + 1) = (int)((target + STOLEN) - (tramp + STOLEN + 5));
    g_original = (ReadFilters)(void *)tramp;

    DWORD old;
    const DWORD span = LIMIT_CMP_AT + sizeof kClampCmp;
    if (!VirtualProtect(target, span, PAGE_EXECUTE_READWRITE, &old)) return;
    target[LIMIT_STORE_AT] = COLOR_FILTER_LIMIT;
    target[LIMIT_CMP_AT + 2] = COLOR_FILTER_LIMIT;
    target[0] = 0xe9;
    *(int *)(target + 1) = (int)((unsigned char *)(void *)read_filters_hook - (target + 5));
    target[5] = 0x90;
    VirtualProtect(target, span, old, &old);
    FlushInstructionCache(GetCurrentProcess(), target, span);
    write_dropdown_list();
    log_line("Extra colour filters on.");
}

/* ProperShaders.asi may load after us, so we wait for it on a thread. It reads its settings only once the game has
 * created its Direct3D device, well after the plugins are loaded. */
static DWORD WINAPI wait_for_proper_shaders(LPVOID unused) {
    (void)unused;
    for (int i = 0; i < 6000; i++) {
        HMODULE ps = GetModuleHandleA("ProperShaders.asi");
        if (ps) {
            install(ps);
            return 0;
        }
        Sleep(10);
    }
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID reserved) {
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(self);
        HMODULE ps = GetModuleHandleA("ProperShaders.asi");
        if (ps)
            install(ps);
        else
            CloseHandle(CreateThread(NULL, 0, wait_for_proper_shaders, NULL, 0, NULL));
    }
    return TRUE;
}
