/* Host test of tweaks_growth.c against synthetic game memory.  Expected values come from the V0.20 patch lines 6317-6329 and
 * from the listing of the level-up function (3e8380), not from the code under test.
 *   growth-test on          rows for every level, other rows untouched, the game's loops over LV1..LV7 keep all three rewards
 *   growth-test off         the option off: no byte written
 *   growth-test configured  wisdom_growth set by the user: that row is left alone, the Limit row still follows the level
 *   growth-test data        a growth-level table with other steps: the named failure */
#include "tweaks_game.h"
#include <assert.h>

static u8 table[8 + 50 + 8], save[0x1000], fmlv[8 + 8 * 64];
static u64 fmlv_pointer;
static const char *failure;
unsigned char *rmc_site(unsigned id) {
    switch (id) {
    case 0x5c9030: return table + 8;
    case 0x9abda0: return save;
    case 0x2ae5708: return (unsigned char *)&fmlv_pointer;
    }
    assert(!"unexpected site");
    return NULL;
}
void rmc_fail(const char *message) {
    failure = message;
    puts(message);
    exit(strstr(message, "Form growth levels differ") ? 7 : 1);
}
void tweaks_growth_frame(void);
void rmc_form_reward_row(unsigned level, const u16 rewards[3], u16 row[5]);
static u16 word(unsigned form, unsigned k) { return rd16((uintptr_t)table + 8 + 10 * (form - 1) + 2 * k); }
static void level(unsigned form, unsigned value) { save[0xe04 + 0x38 * (form - 1) + 2] = (u8)value; }

/* 3e852f..3e85cf: find, replace the low 15 bits, keep bit 15; the message id is the replacement */
static u16 game_replace(u16 *slots, int n, u16 find, u16 with) {
    for (int i = 0; i < n; i++)
        if ((slots[i] & 0x7fff) == find) {
            slots[i] = (u16)((slots[i] & 0x8000) | (with & 0x7fff));
            break;
        }
    return with;
}
static const u8 growth[8] = {0, 1, 1, 2, 2, 3, 3, 4};
static void load(const char *text) {
    char error[256];
    FILE *f = fmemopen((void *)text, strlen(text), "r");
    assert(f && rmc_config_load(f, error, sizeof error));
    fclose(f);
}
int main(int argc, char **argv) {
    static const u16 want[2][4] = {{2, 0x188, 0x19b, 0x187}, {3, 0x18d, 0x195, 0x186}};
    const char *mode = argc > 1 ? argv[1] : "on";
    unsigned n = 0;
    wr32((uintptr_t)fmlv + 4, 35);
    for (unsigned form = 1; form <= 5; form++)
        for (unsigned l = 1; l <= 7; l++, n++) {
            fmlv[8 + 8 * n] = (u8)(form << 4 | l);
            fmlv[8 + 8 * n + 1] = growth[l];
        }
    fmlv_pointer = (u64)(uintptr_t)fmlv;
    for (unsigned i = 0; i < sizeof table; i++)
        table[i] = (u8)(0xa0 + i);
    memset(table + 8 + 10, 0, 20); /* the mod's zero rows of Wisdom and Limit */
    u8 before[sizeof table];
    memcpy(before, table, sizeof table);
    level(2, 3);
    level(3, 5);
    if (!strcmp(mode, "off")) {
        load("[forms]\nps2_form_rewards=off\n");
        tweaks_growth_frame();
        assert(!memcmp(before, table, sizeof table));
    } else if (!strcmp(mode, "configured")) {
        load("[forms]\nps2_form_rewards=on\nwisdom_growth=0,98,99,100,101\n");
        wr16((uintptr_t)table + 8 + 10 + 2, 98);
        memcpy(before, table, sizeof table);
        tweaks_growth_frame();
        assert(!memcmp(before, table, 8 + 20) && word(3, 3) == 0x186 && !word(3, 1) && !word(3, 2));
    } else if (!strcmp(mode, "data")) {
        load("[forms]\nps2_form_rewards=on\n");
        fmlv[8 + 8 * (14 + 2) + 1] = 5; /* form 3 level 3, as in the PS2 file */
        tweaks_growth_frame();
        assert(!"a table with other steps must fail");
    } else {
        load("[forms]\nps2_form_rewards=on\n");
        for (int i = 0; i < 2; i++)
            for (unsigned l = 0; l < 10; l++) {
                unsigned form = want[i][0], other = want[1 - i][0], step = l <= 2 ? 1 : l <= 4 ? 2 : l <= 6 ? 3 : 0;
                level(form, l);
                level(other, 7);
                tweaks_growth_frame();
                for (unsigned k = 0; k < 5; k++)
                    assert(word(form, k) == (k && k == step ? want[i][step] : 0) && !word(other, k));
                assert(!memcmp(before, table, 8 + 10) && !memcmp(before + 8 + 30, table + 8 + 30, 20 + 8));
            }
        for (int i = 0; i < 2; i++) {
            u16 base[80] = {0x8189, 0x008a, 0, 0x8052}, form[24] = {0, 0x80dc, 0x80dd, 0, 0, 0x81a7}, before_form[24];
            memcpy(before_form, form, sizeof form);
            for (unsigned l = 1; l < 7; l++) {
                u16 row[5];
                level(want[i][0], l);
                tweaks_growth_frame();
                memcpy(row, table + 8 + 10 * (want[i][0] - 1), sizeof row);
                unsigned g = growth[l + 1];
                if (g <= growth[l])
                    continue;
                assert(game_replace(form, 24, row[g - 1], row[g]) == 0);
                assert(game_replace(base, 80, row[g - 2], row[g - 1]) == want[i][(l + 1) / 2]);
            }
            assert(base[2] == want[i][1] && base[4] == want[i][2] && base[5] == want[i][3]);
            assert(!memcmp(before_form, form, sizeof form));
        }
    }
    assert(!failure);
    printf("form growth rewards: %s passed\n", mode);
    return 0;
}
