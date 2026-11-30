/* PS2 growth rewards of Bladeless (Wisdom slot) and Light & Dark (Limit slot); V0.20 patch lines 6317-6329.
 *
 * The form level-up (3e8380) reads the growth table (5c9030: five words per form, row[form-1]) when the growth level n of the
 * new form level rises (fmlv byte +1: 1,1,2,2,3,3,4 for forms 2 and 3, so at LV3, LV5 and LV7).  In the base character's list
 * it finds row[n-2] and writes row[n-1] over it, and names row[n-1] in the level-up window.  A zero "find" value matches the
 * first empty slot, so a row whose only non-zero word is the reward of the next step makes the game add that reward and keep
 * the earlier ones.  Each frame the two rows follow the form's level byte:
 *     level 0..2 -> {0,R1,0,0,0}    3..4 -> {0,0,R2,0,0}    5..6 -> {0,0,0,R3,0}    7.. -> {0,0,0,0,0}
 * The grant and its message stay the game's.  A form whose ini row (wisdom_growth, limit_growth) is not all zero keeps it. */
#include "tweaks_game.h"
#ifdef _WIN32
#include <windows.h>
#endif

/* {form, ini row, reward of the step to LV3, LV5, LV7} */
static const struct FormRewards {
    unsigned form;
    const char *row;
    u16 rewards[3];
} form_rewards[] = {{2, "wisdom_growth", {0x188, 0x19b, 0x187}},  /* Reaction Boost, Item Boost, Air Combo Boost */
                    {3, "limit_growth", {0x18d, 0x195, 0x186}}}; /* Drive Boost, Draw, Combo Boost */

void rmc_form_reward_row(unsigned level, const u16 rewards[3], u16 row[5]) {
    memset(row, 0, 5 * sizeof *row);
    unsigned step = level < 3 ? 1 : level < 5 ? 2 : level < 7 ? 3 : 0;
    if (step)
        row[step] = rewards[step - 1];
}
/* The steps come from the loaded fmlv table: count at +4, 8-byte records {form << 4 | level, growth level, ...} at +8. */
static void check_levels(uintptr_t table, unsigned form) {
    static const u8 expected[7] = {1, 1, 2, 2, 3, 3, 4};
    u32 count = rd32(table + 4);
    for (unsigned level = 1; level <= 7; level++) {
        u32 i = 0;
        while (i < count && rd8(table + 8 + 8 * (uintptr_t)i) != (form << 4 | level))
            i++;
        if (i == count || rd8(table + 8 + 8 * (uintptr_t)i + 1) != expected[level - 1])
            rmc_fail("Form growth levels differ from 1,1,2,2,3,3,4; set ps2_form_rewards=off for this data");
    }
}
/* The table is in the image's read-only data. */
static void make_writable(uintptr_t table) {
#ifdef _WIN32
    static int done;
    DWORD old;
    if (!done && !VirtualProtect((void *)table, 50, PAGE_READWRITE, &old))
        rmc_fail("Form growth table cannot be made writable");
    done = 1;
#else
    (void)table;
#endif
}
void tweaks_growth_frame(void) {
    static uintptr_t checked;
    if (!rmc_int("forms", "ps2_form_rewards"))
        return;
    uintptr_t table = data_at(0x5c9030), fmlv = (uintptr_t)rd64(data_at(0x2ae5708));
    for (unsigned i = 0; i < sizeof form_rewards / sizeof form_rewards[0]; i++) {
        const struct FormRewards *f = &form_rewards[i];
        int configured = 0;
        for (unsigned j = 0; j < 5; j++)
            configured |= rmc_value("forms", f->row, j) != 0;
        if (configured)
            continue;
        if (fmlv && fmlv != checked)
            check_levels(fmlv, f->form);
        u16 row[5], current[5];
        rmc_form_reward_row(rd8(data_at(0x9abda0) + 0xe04 + 0x38 * (f->form - 1) + 2), f->rewards, row);
        memcpy(current, (const void *)(table + 10 * (f->form - 1)), sizeof current);
        if (!memcmp(current, row, sizeof row))
            continue;
        make_writable(table);
        memcpy((void *)(table + 10 * (f->form - 1)), row, sizeof row);
    }
    if (fmlv)
        checked = fmlv;
}
