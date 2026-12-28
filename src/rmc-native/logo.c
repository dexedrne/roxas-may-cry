#include "tweaks_game.h"
#include "config.h"
#include "settings.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

extern int look_available(int target);
static char *(*menu_path)(char *, const char *);

/* Title screens: 0 ROXAS MAY CRY, 1 XION KNOWS BEST, 2 AXEL WON'T CRY.  [display] title_screen picks one
 * (default 0), R3 (or F7) on the title screen cycles through the screens whose character pack is installed (settings.c title),
 * the selected screen supplies the starting look to New Game (campaign.c choose).  With the screens
 * layout menu/us/rmcsc.2ld (+ remastered/menu/us/rmcsc.2ld/-0..-16.png) every picture and logo is resident and draw_layout
 * switches live; without it each screen has its own layout alias (rmc01 / rmc12 / rmc34), read at the next title load. */
int title_screen_available(int screen)
{
    if (RMC_TWO_LOOKS) return screen == 0;
    return screen == 0 || (screen == 1 && (look_available(1) || look_available(2))) || (screen == 2 && look_available(3));
}
int title_screen(void)
{
    int screen = rmc_int("display", "title_screen");
    return screen >= 0 && screen <= 2 && title_screen_available(screen) ? screen : 0;
}
int title_screen_next(int screen)
{
    for (int i = 1; i <= 3; ++i)
        if (title_screen_available((screen + i) % 3)) return (screen + i) % 3;
    return 0;
}
int title_screen_cycle(void)
{
    int current = title_screen(), to = title_screen_next(current);
    /* Keep the saved choice if its pack is temporarily unavailable and only the fallback remains. */
    if (to == current) return current;
    if (!settings_store("display", "title_screen", to)) {
        fprintf(stderr, "RMC: could not save the title screen in rmc.ini\n");
        return current;
    }
    return to;
}
static FILE *open_packed(const char *relative)
{
    if (!rmc_folder) return NULL;
    size_t length = wcslen(rmc_folder) + strlen(relative) + 2;
    wchar_t *path = malloc(length * sizeof *path);
    if (!path) return 0;
    wcscpy(path, rmc_folder);
    size_t i = wcslen(path);
    path[i++] = L'/';
    while (*relative) path[i++] = (unsigned char)*relative++;
    path[i] = 0;
#ifdef _WIN32
    FILE *f = _wfopen(path, L"rb");
#else
    char *local = malloc(length * MB_CUR_MAX);
    FILE *f = local && wcstombs(local, path, length * MB_CUR_MAX) != (size_t)-1 ? fopen(local, "rb") : NULL;
    free(local);
#endif
    free(path);
    return f;
}
static int packed_file(const char *relative, const char *magic)
{
    FILE *f = open_packed(relative);
    if (!f) return 0;
    char prefix[4];
    int ok = fread(prefix, 1, sizeof prefix, f) == sizeof prefix && !memcmp(prefix, magic, 4);
    fclose(f);
    return ok;
}
/* Load after R3 used to glitch, loading the same data again (the port's runtime/file_layer.c
 * kh_title_screens_check has the evidence): draw_layout below draws slot 12 / 13 in place of the picture (slot 4) and 14..16 in
 * place of the logo (slot 7).  The native title needs them in their native slot's allocation: with a 512x512 32-bit picture on
 * screen (1,048,640 bytes, the rmcsc.2ld of 2026-11-22 01:13 / release 1.2.6) instead of the native 8-bit one (263,232 bytes) the
 * Load menu's save check reports "No system storage found".  Such a layout is not used (a log line; the screen aliases or the
 * mod's own title take over). */
static int read_at(FILE *f, long at, void *out, size_t n)
{
    return !fseek(f, at, SEEK_SET) && fread(out, 1, n, f) == n;
}
int title_screens_check(FILE *f, char *why, size_t cap)
{
    unsigned char bar[48], z[16];
    unsigned imgz = 0;
    if (!read_at(f, 0, bar, 48) || memcmp(bar, "BAR\1", 4)) { snprintf(why, cap, "not a BAR file"); return 0; }
    memcpy(&imgz, bar + 40, 4);
    if (!read_at(f, (long)imgz, z, 16) || memcmp(z, "IMGZ", 4)) { snprintf(why, cap, "no IMGZ in its second entry"); return 0; }
    if (z[12] != 26 || z[13] || z[14] || z[15]) { snprintf(why, cap, "IMGZ holds %u textures, not 26", z[12] | z[13] << 8); return 0; }
    for (int slot = 12; slot < 17; ++slot) {
        int native = slot < 14 ? 4 : 7;
        unsigned se[2], ne[2];
        unsigned char sh[64], nh[64];
        if (!read_at(f, (long)imgz + 16 + 8 * slot, se, 8) || !read_at(f, (long)imgz + 16 + 8 * native, ne, 8) || se[1] < 64 ||
            ne[1] < 64 || !read_at(f, (long)(imgz + se[0]), sh, 64) || !read_at(f, (long)(imgz + ne[0]), nh, 64)) {
            snprintf(why, cap, "texture %d unreadable", slot);
            return 0;
        }
        if (se[1] != ne[1] || memcmp(sh + 8, nh + 8, 56)) {
            snprintf(why, cap, "texture %d is %u bytes, its native slot %d is %u", slot, se[1], native, ne[1]);
            return 0;
        }
    }
    return 1;
}
static int screens_usable(void)
{
    FILE *f = open_packed("menu/us/rmcsc.2ld");
    char why[160] = "";
    int verdict = f && title_screens_check(f, why, sizeof why);
    if (f) fclose(f);
    if (!verdict)
        fprintf(stderr, "RMC: title-screens-layout-unsafe: menu/us/rmcsc.2ld: %s; with that texture on screen the Load menu cannot "
                        "read the save file, so the screens layout is not used\n", why);
    return verdict;
}

static char *title_path(char *out, const char *name)
{
    char *result = menu_path(out, name);
    if (strcmp(name, "title.2ld") || strcmp(result, "menu/us/title.2ld")) return result;
    if (packed_file("menu/us/rmcsc.2ld", "BAR\1") && screens_usable()) {
        for (int i = 0; i < 26; i++) {
            char hd[64];
            snprintf(hd, sizeof hd, "remastered/menu/us/rmcsc.2ld/-%d.png", i);
            if (!packed_file(hd, "\211PNG")) {
                rmc_fail("Incomplete title screens artwork");
                return result;
            }
        }
        memcpy(result, "menu/us/rmcsc.2ld", sizeof "menu/us/rmcsc.2ld");
        return result;
    }
    /* without the screens layout: the chosen screen's own alias (look digit, logo digit as tools/package.py names them) */
    static const char *const aliases[] = {"menu/us/rmc01.2ld", "menu/us/rmc12.2ld", "menu/us/rmc34.2ld"};
    const char *path = aliases[title_screen()];
    if (!packed_file(path, "BAR\1")) return result;
    for (int slot = 0; slot < 12; ++slot) {
        char hd[64];
        snprintf(hd, sizeof hd, "remastered/%s/-%d.png", path, slot);
        if (!packed_file(hd, "\211PNG")) return result;
    }
    memcpy(result, path, sizeof "menu/us/rmc01.2ld");
    return result;
}

static Fn4 title_original, layout_original, submit_original;
static unsigned title_depth;
static uintptr_t batch_end[2];
static u64 title_task(u64 a,u64 b,u64 c,u64 d) {
    ++title_depth;
    u64 result=title_original(a,b,c,d);
    --title_depth;
    return result;
}

/* the screens layout (26 textures, the native 105 properties, b"T90G" + 4 logo geometries at byte 79092 of the layout):
 * picture slot 4 -> 4 / 12 / 13, logo slot 7 -> 14 / 15 / 16, boot sketch slot 3 / 5 / 6 -> 17+3*screen + {0,1,2}, and that
 * logo's sprite UV and part rectangles */
static u64 draw_layout(u64 layout,u64 b,u64 c,u64 d) {
    u64 obj=layout-0x50;
    if (title_depth && (obj==rd64(data_at(0xb1d5d0)) || obj==rd64(data_at(0xb1d5d8))) &&
        rd32(obj+0x40)==26 && rd32(layout+0x38)==105) {
        u64 lay=rd64(layout+0x10), geometry=lay+79092;
        if (rd32(geometry)!=0x47303954) rmc_fail("Invalid title screens geometry");
        int screen=title_screen();
        u64 seq=lay+rd32(rd64(layout+0x30)+24), source=geometry+4+136*(1+screen);
        memcpy((void *)(seq+rd32(seq+12)+92),(void *)source,16);
        memcpy((void *)(seq+rd32(seq+20)),(void *)(source+16),120);
        unsigned group=rd32(layout+0x78);
        u64 active=rd64(layout+0x58),textures=rd64(obj+0x48);
        if (group<20 && active && textures) {
            u64 record=rd64(layout+0x28)+20*group;
            unsigned first=rd16(record), count=rd32(layout+0x60);
            if (count>rd16(record+2) || first+count>105) rmc_fail("Invalid title screens property range");
            u64 props=rd64(layout+0x20)+24*first;
            for (unsigned i=0;i<count;i++) {
                unsigned slot=rd32(props+24*i);
                if (slot==4) slot=screen ? 11+screen : 4;
                else if (slot==7) slot=14+screen;
                else if (slot==3) slot=17+3*screen;
                else if (slot==5) slot=18+3*screen;
                else if (slot==6) slot=19+3*screen;
                else continue;
                wr64(active+i*0x1a0+0x60,textures+256*slot);
            }
        }
    }
    return layout_original(layout,b,c,d);
}

static unsigned credit_count(uintptr_t caller,u64 seq,unsigned count) {
    if (!title_depth || (caller!=batch_end[0] && caller!=batch_end[1]) ||
        !seq || (count!=4 && count!=8)) return count;
    u64 parts=rd64(seq+8)+39*44, part=rd64(seq+0x28);
    if (count==8) return part==parts+8*20 && rd32(part+16)==28 && rd32(part+36)==27 ? 0 : count;
    return ((part==parts+10*20 && rd32(part+16)==20) ||
            (part==parts+11*20 && rd32(part+16)==21)) ? 0 : count;
}
__attribute__((used,noinline)) static u64 submit_credit(u64 count,u64 b,u64 c,u64 seq) {
    return submit_original(credit_count((uintptr_t)__builtin_return_address(0),seq,count),b,c,0);
}
#ifdef _WIN32
/* f_1969a0 keeps the active sequence in nonvolatile RDI at both submit calls. */
__attribute__((naked)) static void submit_entry(void) { __asm__("mov %rdi,%r9\n jmp submit_credit"); }
#else
#define submit_entry submit_credit
#endif
void logo_plan(void)
{
    rmc_hook(0x2e3f20, title_path, (void **)&menu_path);
    rmc_hook(0x2b4590, title_task, (void **)&title_original);
    rmc_hook(0x1948c0, draw_layout, (void **)&layout_original);
    if (rmc_int("display","title_credit")) {
        batch_end[0]=data_at(0x19701a);
        batch_end[1]=data_at(0x197033);
        rmc_hook(0x11a2f0, submit_entry, (void **)&submit_original);
    }
}
