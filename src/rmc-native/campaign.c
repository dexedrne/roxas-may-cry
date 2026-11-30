#include "look.h"
#include "campaign.h"
#include "tweaks_game.h"
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

enum { LEVEL = 0x2498, PORTRAIT = 0x419c };
static const u32 tag[] = {0, 0, 0x584b4200, 0x58414400};
/* "Axel Won't Cry": Critical (level 2) with its own word in the same place.  A DLL from before the mode compares that word
 * with its two Xion tags only: it reads such a save as plain Critical and leaves the word in the save. */
enum { TAG_AXEL = 0x41584c00 }; /* "AXL", clear of the nine portrait bits like the two Xion words */

static const u32 original[] = {0xc331, 0xc332, 0xc333, 0xce33, 0xc334, 0xc335, 0xc336, 0xce34};
/* Both Xion save rows (Critical and Less Than Nothing) carry the one Xion name. */
static const char *const labels[] = {"Beginner",          "Standard",        "Critical",         "Less Than Nothing",
                                     "Xion Knows Best",   "Xion Always Cries", "Axel Won't Cry"};
enum { LABELS = sizeof labels / sizeof labels[0] };
static const char *const titles[] = {"Critical", "Less Than Nothing",
    "Potions restore HP. Ethers restore MP.", "Potions drain HP. Ethers drain MP.",
    "Roxas steps in", "Xion returns"};
static u8 label_text[LABELS][40], menu_text[6][96];
static void encode(u8 *dst, const char *s, int compact) {
    if (compact) {
        *dst++ = 11;
        *dst++ = 76;
    }
    for (; *s; ++s) {
        if (*s >= 'a' && *s <= 'z')
            *dst++ = 0x9a + *s - 'a';
        else if (*s >= 'A' && *s <= 'Z')
            *dst++ = 0x2e + *s - 'A';
        else if (*s == '\'')
            *dst++ = 0x57;
        else if (*s == ':')
            *dst++ = 0x52;
        else if (*s == '\n')
            *dst++ = 2;
        else
            *dst++ = *s == '.' ? 0x4f : 1;
    }
    *dst = 0;
}
const u8 *campaign_message(int id) {
    unsigned i = (id & 0x7fff) - 30000u;
    return i < 4 ? menu_text[i] : NULL;
}
const u8 *campaign_notice(int entering) { return menu_text[entering ? 5 : 4]; }

/* The KH2 serializer preserves all but the nine native portrait bits. New saves
 * use this word for the independent look and, on converted saves, the old mode. */
static int look_word(u32 word) {
    return (word & 0xffff0000u) == 0x4c4b0000u && ((word >> 9) & 7) < 5;
}
static int saved_mode(u64 save);
int campaign_saved_look(void) {
    u64 save=data_at(0x9a98b0);
    u32 word = rd32(save + PORTRAIT);
    if(RMC_TWO_LOOKS && !look_word(word) && saved_mode(save)) return 1;
    return look_word(word) ? (int)((word >> 9) & 7) : -1;
}
static int saved_mode(u64 save) {
    unsigned level = rd32(save + LEVEL);
    u32 word=rd32(save + PORTRAIT);
    return level >= 2 && level <= 3 && ((word & ~511u) == tag[level] ||
           (look_word(word) && ((word >> 12) & 15) == level)) ? (int)level : 0;
}
int campaign_mode(void) { return RMC_TWO_LOOKS ? 0 : saved_mode(data_at(0x9a98b0)); }
static int saved_axel(u64 save) {
    u32 word=rd32(save + PORTRAIT);
    return rd32(save + LEVEL) == 2 && ((word & ~511u) == TAG_AXEL || (look_word(word) && ((word >> 12) & 15) == 4));
}
/* Not a campaign_mode(): that one means Xion's gameplay actor, which this mode never uses. */
int campaign_axel(void) { return !RMC_TWO_LOOKS && saved_axel(data_at(0x9a98b0)); }

typedef u64 (*NoArgs)(void);
static NoArgs init, build, commit;
static u64 menu_init(void) {
    u64 result = init();
    wr32(data_at(0xb1d810), 0);
    return result;
}
static u64 menu_build(void) {
    u64 result = build();
    wr32(data_at(0xb1d810), 0);
    return result;
}
void campaign_store_look(int look) {
    u64 save=data_at(0x9a98b0);
    unsigned legacy=saved_axel(save)?4:(unsigned)saved_mode(save);
    wr32(save+PORTRAIT,(rd32(save+PORTRAIT)&511u) | 0x4c4b0000u | legacy<<12 | (unsigned)look<<9);
}
static u64 choose(void) {
    u64 cursor=data_at(0xb1d810), save=data_at(0x9a98b0);
    unsigned row=rd32(cursor);
    if(row>1) { rmc_fail("Invalid New Game difficulty row"); return 0; }
    int screen=title_screen();
    int look=screen==2?3:screen==1?(look_available(1)?1:2):0;
    look_reset();
    wr32(cursor, 2+row);
    u64 result=commit();
    wr32(cursor,row);
    wr32(save+PORTRAIT,rd32(save+PORTRAIT)&511u);
    campaign_store_look(look_available(look)?look:0);
    return result;
}

static void remember(int slot, u64 save) {
    u64 rows = rd64(data_at(0xbee368));
    if (slot < 0)
        slot = (s8)rd8(rows + 1);
    if ((unsigned)slot >= 99)
        return;
    if (!save)
        save = rd64(data_at(0xbee360));
    u64 row = rows + 40 * slot;
    u32 level = rd32(save + LEVEL);
    unsigned label = level < 4 ? 1 + level : 0;
    if (!RMC_TWO_LOOKS && saved_mode(save)) {
        label += 2;
        wr8(row + 0x23, 6);
    } else if (!RMC_TWO_LOOKS && saved_axel(save))
        label = 7; /* the portrait stays the save's own: the eye strip of sequence group 7 is Xion's */
    wr8(row + 0x25, label);
    if (!label)
        wr8(row + 0x20, 1); /* Native formatter indexes four strings with this byte. */
}
static u64 (*row_written)(int), (*row_read)(int, u64, unsigned), (*format_rows)(int);
static u64 write_row(int slot) {
    u64 result = row_written(slot);
    remember(slot, 0);
    return result;
}
static u64 read_row(int slot, u64 save, unsigned flags) {
    u64 result = row_read(slot, save, flags);
    if (flags & 16)
        remember(slot, save);
    return result;
}
static void add_label(u64 fields, unsigned label) {
    if (!label || label > LABELS || rd32(fields) != 0)
        return;
    for (int i = 2; i < 5; ++i) {
        u64 f = fields + 16 * i;
        unsigned kind = rd32(f);
        if (kind == 2) {
            if (i == 2 && rd64(f + 8) && rd32(f + 16) != UINT32_MAX) {
                wr64(f + 8, (u64)label_text[label - 1]);
                return;
            }
            wr32(f, 4);
        } else if (kind == UINT32_MAX) {
            wr32(f, 2);
            wr64(f + 8, (u64)label_text[label - 1]);
            return;
        }
    }
}
static u64 summary(int which) {
    u64 result = format_rows(which);
    if (!rmc_int("gameplay", "save_difficulty"))
        return result;
    u64 list = rd64(data_at(0xbef650)), fields = rd64(data_at(0xbef678)), rows = rd64(data_at(0xbee368));
    int first = (s16)rd16(list + 0x12), total = (s16)rd16(list + 0x16), visible = (s16)rd16(list + 4);
    if (first < 0 || total <= 0 || total > 99 || visible > 4)
        return result;
    for (int i = 0; i < visible; ++i) {
        u64 row = rows + 40 * ((first + i) % total);
        if (rd32(row + 8) & 16)
            add_label(fields + 80 * i, rd8(row + 0x25));
    }
    return result;
}
void campaign_actor_plan(void);
void campaign_plan(void) {
    u16 count=2;
    u32 ids[8];
    memcpy(ids,original,sizeof ids);
    ids[0]=0x8000|30000; ids[1]=0x8000|30001;
    ids[4]=0x8000|30002; ids[5]=0x8000|30003;
    if (rd16((u64)rmc_site(0x5b8700))!=4 || memcmp(rmc_site(0x5b870c), original, sizeof original))
        rmc_fail("New Game difficulty table mismatch");
    rmc_write(0x5b8700,&count,sizeof count);
    rmc_write(0x5b870c, ids, sizeof ids);
    for (unsigned i=0;i<sizeof titles/sizeof *titles;i++) encode(menu_text[i],titles[i],0);
    rmc_hook(0x2b84f0, menu_init, (void **)&init);
    rmc_hook(0x2b8520, menu_build, (void **)&build);
    rmc_hook(0x2b88c0, choose, (void **)&commit);
    campaign_actor_plan();
    for (unsigned i = 0; i < LABELS; ++i)
        encode(label_text[i], labels[i], i >= 3);
    rmc_hook(0x2ee350, write_row, (void **)&row_written);
    rmc_hook(0x2ee4a0, read_row, (void **)&row_read);
    rmc_hook(0x323250, summary, (void **)&format_rows);
}
