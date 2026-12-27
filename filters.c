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
 * alone when they differ, for example in another version.
 *
 * At night the tint of the PS2 filter turns the glow around a street lamp into a flat cyan disc. The PS2 Light styles
 * correct that in our version of the filter's shader (shader/ps2_filter.hlsl), which replaces the one in
 * RockstarFilters.psfx. We send the correction in the alpha of g_vColor1, which Proper Shaders' own shader does not
 * use, so with the original shader the styles still work, without the correction.
 *
 * We also fade the sun's star (StarFlare_Sun) in and out smoothly. Proper Shaders' StarExtract shader decides whether
 * the sun is hidden by testing the depth at 5 points around it on every frame, so the star jumps between 0, 20, 40,
 * 60, 80 and 100% when a building passes in front of the sun. We turn that test off through its own switch
 * (g_StarSunProbe.z) and instead multiply the star's colour (g_StarSunColor) by how much of the sun the game itself
 * sees, from 5 line-of-sight checks toward the sun, faded with a time constant of kSunFadeSeconds. PORTING.md says how
 * each address was found. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "plugin_log.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

enum Filter { FILTER_NEUTRAL = 0, FILTER_PC = 1, FILTER_PS2 = 2, FIRST_STYLE = 3 };

/* How the PS2 filter treats spots brighter than it can show. The shader has the same numbers. */
enum Highlights {
    HIGHLIGHTS_ORIGINAL = 0,
    HIGHLIGHTS_HOTSPOTS = 1,
    HIGHLIGHTS_HOTSPOTS_WHITE = 2,
    HIGHLIGHTS_HOTSPOTS_SMALL = 3,
    HIGHLIGHTS_WHOLE = 4,
    HIGHLIGHTS_WHOLE_WHITE = 5,
};

typedef struct {
    const char *name;
    enum Filter filter;
    float exposure_day, exposure_night, white_point, gamma, intensity_scale;
    enum Highlights highlights;
    float hdr_lights; /* how far lights at night rise in HDR, with AppRecipes.HdrOutput.asi: 1.5 is up to 2.5 times */
} Style;

/* ColorFilter = FIRST_STYLE + index. */
#define PS2_LIGHT FILTER_PS2, 0.5f, 0.5f, -0.2f, -0.1f, 1.0f
static const Style kStyles[] = {
    /* name, filter, exposure by day and at night, white point, gamma, intensity, highlights, HDR lights */
    {"PS2 Light (App Recipes)", PS2_LIGHT, HIGHLIGHTS_HOTSPOTS, 0.0f},
    {"PS2 Brighter (App Recipes)", FILTER_PS2, 1.0f, 0.5f, -0.4f, -0.2f, 1.0f, HIGHLIGHTS_ORIGINAL, 0.0f},
    {"PS2 Brightest (App Recipes)", FILTER_PS2, 1.5f, 1.0f, -0.5f, -0.2f, 0.9f, HIGHLIGHTS_ORIGINAL, 0.0f},
    {"PS2 Soft Tint (App Recipes)", FILTER_PS2, 1.0f, 0.5f, -0.4f, -0.2f, 0.6f, HIGHLIGHTS_ORIGINAL, 0.0f},
    {"PC/Xbox Brighter (App Recipes)", FILTER_PC, 1.0f, 0.5f, -0.4f, -0.2f, 1.0f, HIGHLIGHTS_ORIGINAL, 0.0f},
    {"PS2 Light, white lamps", PS2_LIGHT, HIGHLIGHTS_HOTSPOTS_WHITE, 0.0f},
    {"PS2 Light, small glow", PS2_LIGHT, HIGHLIGHTS_HOTSPOTS_SMALL, 0.0f},
    {"PS2 Light, whole picture", PS2_LIGHT, HIGHLIGHTS_WHOLE, 0.0f},
    {"PS2 Light, whole picture white", PS2_LIGHT, HIGHLIGHTS_WHOLE_WHITE, 0.0f},
    {"PS2 Light Old", PS2_LIGHT, HIGHLIGHTS_ORIGINAL, 0.0f},
    {"PS2 Light, whole picture, HDR lights", PS2_LIGHT, HIGHLIGHTS_WHOLE, 1.5f},
    {"PS2 Light, whole picture, strong HDR lights", PS2_LIGHT, HIGHLIGHTS_WHOLE, 3.0f},
    {"PS2 Light, small glow, HDR lights", PS2_LIGHT, HIGHLIGHTS_HOTSPOTS_SMALL, 1.5f},
    {"PS2 Light, small glow, strong HDR lights", PS2_LIGHT, HIGHLIGHTS_HOTSPOTS_SMALL, 3.0f},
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
static enum Highlights g_highlights; /* of the style in use */
static volatile float g_hdr_lights;  /* of the style in use */
static char g_ini[MAX_PATH];
static char g_log[MAX_PATH];

static void log_text(const char *format, ...) {
    va_list args;
    va_start(args, format);
    plugin_log_v(g_log, format, args);
    va_end(args);
}

static void log_line(const char *text) { log_text("%s", text); }

static void __fastcall read_filters_hook(void *settings, void *unused, void *source) {
    g_original(settings, unused, source);
    g_highlights = HIGHLIGHTS_ORIGINAL;
    g_hdr_lights = 0.0f;
    unsigned char *s = (unsigned char *)settings;
    int index = *(int *)(s + OFS_COLOR_FILTER) - FIRST_STYLE;
    if (index < 0) return;
    if (index >= STYLE_COUNT) { /* as Proper Shaders treats values above 2 */
        *(int *)(s + OFS_COLOR_FILTER) = FILTER_PS2;
        return;
    }
    const Style *style = &kStyles[index];
    *(int *)(s + OFS_COLOR_FILTER) = style->filter;
    g_highlights = style->highlights;
    g_hdr_lights = style->hdr_lights;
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

/* The sun star fade. In ProperShaders.asi 12-26, the function that sets a shader vector by name is a thiscall
 * (effect, name, const float *value) with ret 8. The StarExtract setup calls it for g_StarSunColor and then for
 * g_StarSunProbe from the two calls below, and we point only those two calls at our functions. */
#define SET_VECTOR_RVA (0x100fe440u - PS_BASE)
#define CALL_SUN_COLOR_RVA (0x100b089eu - PS_BASE)
#define CALL_SUN_PROBE_RVA (0x100b08aeu - PS_BASE)
static const unsigned char kSetVectorCode[] = {0x55, 0x8b, 0xec, 0x83, 0xec, 0x0c};
static const float kSunFadeSeconds = 0.35f;
typedef void(__fastcall *SetVector)(void *effect, void *unused, const char *name, const float *value);
static SetVector g_set_vector;
static float g_sun_seen = -1.0f; /* the faded share of the sun that is visible; -1 before the first frame */
static LARGE_INTEGER g_sun_time;

/* GTA SA 1.0 US: CWorld::GetIsLineOfSightClear, TheCamera (its matrix pointer at +0x14, position at +0x30 in the
 * matrix), CTimeCycle::m_VectorToSun[16] and CTimeCycle::m_CurrentStoredValue, from the gta-reversed project. */
#define GAME_LINE_OF_SIGHT_CLEAR 0x56A490u
static const unsigned char kLineOfSightCode[] = {0x83, 0xec, 0x5c, 0x66, 0x81, 0x3d, 0x78, 0xcd, 0xb7, 0x00};
#define GAME_CAMERA 0xB6F028u
#define GAME_VECTOR_TO_SUN 0xB7CA50u
#define GAME_STORED_VALUE 0xB79FD0u
typedef struct { float x, y, z; } Vec;
typedef char(__cdecl *LineOfSightClear)(const Vec *from, const Vec *to, char buildings, char vehicles, char peds,
                                        char objects, char dummies, char see_through, char camera_ignore);

static Vec cross(Vec a, Vec b) { return (Vec){a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
static Vec unit(Vec a) {
    float n = sqrtf(a.x * a.x + a.y * a.y + a.z * a.z);
    return n > 0 ? (Vec){a.x / n, a.y / n, a.z / n} : a;
}

/* The share of 5 points on the sun's disc, the centre and 4 around it, that the camera sees past buildings, cars
 * and objects. A negative result means the camera is not set up yet. */
static float sun_visible_now(void) {
    unsigned stored = *(volatile unsigned *)GAME_STORED_VALUE;
    uintptr_t matrix = *(volatile uintptr_t *)(GAME_CAMERA + 0x14);
    if (stored >= 16 || !matrix) return -1.0f;
    Vec sun = unit(*(const Vec *)(GAME_VECTOR_TO_SUN + 12 * stored));
    Vec camera = *(const Vec *)(matrix + 0x30);
    Vec u = unit(cross(sun, fabsf(sun.z) < 0.9f ? (Vec){0, 0, 1} : (Vec){1, 0, 0}));
    Vec w = cross(sun, u);
    const float distance = 800.0f, spread = 0.006f * 800.0f; /* about a third of a degree, the sun's size */
    static const float offsets[5][2] = {{0, 0}, {1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    LineOfSightClear clear = (LineOfSightClear)GAME_LINE_OF_SIGHT_CLEAR;
    int seen = 0;
    for (int i = 0; i < 5; i++) {
        float a = offsets[i][0] * spread, b = offsets[i][1] * spread;
        Vec to = {camera.x + sun.x * distance + u.x * a + w.x * b, camera.y + sun.y * distance + u.y * a + w.y * b,
                  camera.z + sun.z * distance + u.z * a + w.z * b};
        seen += clear(&camera, &to, 1, 1, 0, 1, 1, 0, 0) ? 1 : 0;
    }
    return seen / 5.0f;
}

static void __fastcall set_sun_color(void *effect, void *unused, const char *name, const float *value) {
    LARGE_INTEGER now, frequency;
    QueryPerformanceCounter(&now);
    QueryPerformanceFrequency(&frequency);
    float seen = sun_visible_now();
    if (seen >= 0.0f) {
        if (g_sun_seen < 0.0f) {
            g_sun_seen = seen;
        } else {
            double step = (double)(now.QuadPart - g_sun_time.QuadPart) / (double)frequency.QuadPart;
            if (step > 1.0) step = 1.0;
            g_sun_seen += (seen - g_sun_seen) * (float)(1.0 - exp(-step / kSunFadeSeconds));
        }
        g_sun_time = now;
    }
    float faded = g_sun_seen < 0.0f ? 1.0f : g_sun_seen;
    float color[4] = {value[0] * faded, value[1] * faded, value[2] * faded, value[3]};
    g_set_vector(effect, unused, name, color);
}

/* z switches the shader's own depth test of the sun on (above 0.5) or off. */
static void __fastcall set_sun_probe(void *effect, void *unused, const char *name, const float *value) {
    float probe[4] = {value[0], value[1], 0.0f, value[3]};
    g_set_vector(effect, unused, name, probe);
}

/* Point the call at site, a call to the set-vector function, at hook. */
static int redirect_call(unsigned char *site, unsigned char *set_vector, void *hook) {
    if (site[0] != 0xe8 || site + 5 + *(int *)(site + 1) != set_vector) return 0;
    DWORD old;
    if (!VirtualProtect(site, 5, PAGE_EXECUTE_READWRITE, &old)) return 0;
    *(int *)(site + 1) = (int)((unsigned char *)hook - (site + 5));
    VirtualProtect(site, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), site, 5);
    return 1;
}

static void install_sun_fade(HMODULE ps) {
    unsigned char *base = (unsigned char *)ps;
    unsigned char *set_vector = base + SET_VECTOR_RVA;
    unsigned char *color_call = base + CALL_SUN_COLOR_RVA, *probe_call = base + CALL_SUN_PROBE_RVA;
    int known = memcmp(set_vector, kSetVectorCode, sizeof kSetVectorCode) == 0 && color_call[0] == 0xe8 &&
                color_call + 5 + *(int *)(color_call + 1) == set_vector && probe_call[0] == 0xe8 &&
                probe_call + 5 + *(int *)(probe_call + 1) == set_vector &&
                memcmp((const void *)GAME_LINE_OF_SIGHT_CLEAR, kLineOfSightCode, sizeof kLineOfSightCode) == 0;
    if (!known) {
        log_line("ProperShaders.asi or gta_sa.exe is not the version we know: the sun star keeps its own test.");
        return;
    }
    g_set_vector = (SetVector)(void *)set_vector;
    if (redirect_call(color_call, set_vector, (void *)set_sun_color) &&
        redirect_call(probe_call, set_vector, (void *)set_sun_probe))
        log_line("Sun star fade on.");
}

/* The correction of bright spots. Before each frame's colour filter, Proper Shaders sets g_vColor1 from the call below,
 * and we point that call at our function. The game's balance between day and night models is 0 by day and 1 at night,
 * with an hour of change at dusk and at dawn. We use it as the strength, so by day the filter is the original one. */
#define CALL_COLOR1_RVA (0x100e8515u - PS_BASE)
#define NAME_COLOR1_RVA (0x10319630u - PS_BASE)
#define GAME_NIGHT_BALANCE 0x8D12C0u
static float night_balance(void) {
    float night = *(volatile float *)GAME_NIGHT_BALANCE;
    return night > 0.0f ? (night < 1.0f ? night : 1.0f) : 0.0f;
}

/* AppRecipes.HdrOutput.asi reads this on every frame. */
__declspec(dllexport) float __cdecl AppRecipesHdrLights(void) {
    return g_hdr_lights > 0.0f ? g_hdr_lights * night_balance() : 0.0f;
}

static void __fastcall set_filter_color1(void *effect, void *unused, const char *name, const float *value) {
    float color[4] = {value[0], value[1], value[2], value[3]};
    if (g_highlights != HIGHLIGHTS_ORIGINAL) {
        color[3] = 2.0f * (float)g_highlights + night_balance();
    }
    g_set_vector(effect, unused, name, color);
}

static void install_highlights(HMODULE ps) {
    unsigned char *base = (unsigned char *)ps;
    unsigned char *set_vector = base + SET_VECTOR_RVA, *call = base + CALL_COLOR1_RVA;
    if (memcmp(set_vector, kSetVectorCode, sizeof kSetVectorCode) != 0 ||
        memcmp(base + NAME_COLOR1_RVA, "g_vColor1", sizeof "g_vColor1") != 0) {
        log_line("ProperShaders.asi is not the version we know: the colour filters keep their bright spots.");
        return;
    }
    g_set_vector = (SetVector)(void *)set_vector;
    if (redirect_call(call, set_vector, (void *)set_filter_color1)) log_line("Correction of bright spots on.");
}

static void install_all(HMODULE ps) {
    install(ps);
    install_sun_fade(ps);
    install_highlights(ps);
}

/* ProperShaders.asi may load after us, so we wait for it on a thread. It reads its settings only once the game has
 * created its Direct3D device, well after the plugins are loaded. */
static DWORD WINAPI wait_for_proper_shaders(LPVOID unused) {
    (void)unused;
    for (int i = 0; i < 6000; i++) {
        HMODULE ps = GetModuleHandleA("ProperShaders.asi");
        if (ps) {
            install_all(ps);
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
            install_all(ps);
        else
            CloseHandle(CreateThread(NULL, 0, wait_for_proper_shaders, NULL, 0, NULL));
    }
    return TRUE;
}
