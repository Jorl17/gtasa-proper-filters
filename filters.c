/* AppRecipes.ProperShadersFilters.asi: extra colour filter styles for SA Proper Shaders 12-26.
 *
 * [RockstarFilters] ColorFilter in "ProperShaders - PostFX.ini" knows 0 (Neutral), 1 (PC/Xbox) and 2 (PS2), and
 * Proper Shaders treats any higher value as 2. The F4 editor builds its dropdown from the {0=...|1=...} list in the
 * comment after the key, so we add entries there and give them a meaning here.
 *
 * 3 = PS2 Brighter (App Recipes): the PS2 filter, with ScreenExpOffset_Day raised by 1.5, ScreenExpOffset_Night by
 * 1.0 and GammaOffset by 0.15 over the values in the ini. With a colour filter on, Proper Shaders lowers the exposure
 * by ScreenExpOffset, and the PS2 filter darkens the picture further with its tint.
 *
 * We hook the function in ProperShaders.asi that reads [RockstarFilters] into its settings block (Proper Shaders
 * calls it at start and when the settings are applied or reloaded). After it returns, we read ColorFilter from the
 * ini ourselves and adjust the block. We check the function's bytes first and leave Proper Shaders alone when they
 * differ, for example in another version. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string.h>

enum { STYLE_PS2 = 2, STYLE_PS2_BRIGHTER = 3 };

/* The function's address and settings block in ProperShaders.asi 12-26 (image base 0x10000000). */
#define PS_BASE 0x10000000u
#define READ_FILTERS_RVA (0x100e8ce0u - PS_BASE)
#define OFS_COLOR_FILTER 0x04
#define OFS_EXP_DAY 0x0c
#define OFS_EXP_NIGHT 0x10
#define OFS_GAMMA 0x18

/* The first 0x35 bytes of the function. The two absolute addresses in it (at 0x22 and 0x31) move with the base. */
static const unsigned char kExpected[] = {
    0x55, 0x8b, 0xec, 0x83, 0xe4, 0xf8, 0x83, 0xec, 0x0c, 0x53, 0x56, 0x57, 0x83, 0xec, 0x08, 0xc7, 0x44, 0x24,
    0x1c, 0x02, 0x00, 0x00, 0x00, 0x8b, 0xc4, 0xc7, 0x44, 0x24, 0x14, 0x00, 0x00, 0x00, 0x00, 0xbe, 0xfc, 0xfa,
    0x30, 0x10, 0x83, 0xec, 0x08, 0x8b, 0xf9, 0x8b, 0xd4, 0x8b, 0xce, 0xc7, 0x00, 0x90, 0x97, 0x31, 0x10};
#define STOLEN 6 /* push ebp; mov ebp, esp; and esp, -8 */

typedef void(__fastcall *ReadFilters)(void *settings, void *unused);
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

static void __fastcall read_filters_hook(void *settings, void *unused) {
    g_original(settings, unused);
    int style = (int)GetPrivateProfileIntA("RockstarFilters", "ColorFilter", 0, g_ini);
    if (style != STYLE_PS2_BRIGHTER) return;
    unsigned char *s = (unsigned char *)settings;
    *(int *)(s + OFS_COLOR_FILTER) = STYLE_PS2;
    *(float *)(s + OFS_EXP_DAY) += 1.5f;
    *(float *)(s + OFS_EXP_NIGHT) += 1.0f;
    float gamma = *(float *)(s + OFS_GAMMA) + 0.15f;
    *(float *)(s + OFS_GAMMA) = gamma > 1.0f ? 1.0f : gamma;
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
    if (!matches(target, (unsigned int)(uintptr_t)ps)) {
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
    if (!VirtualProtect(target, STOLEN, PAGE_EXECUTE_READWRITE, &old)) return;
    target[0] = 0xe9;
    *(int *)(target + 1) = (int)((unsigned char *)(void *)read_filters_hook - (target + 5));
    target[5] = 0x90;
    VirtualProtect(target, STOLEN, old, &old);
    FlushInstructionCache(GetCurrentProcess(), target, STOLEN);
    log_line("Extra colour filters on: ColorFilter 3 = PS2 Brighter (App Recipes).");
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
