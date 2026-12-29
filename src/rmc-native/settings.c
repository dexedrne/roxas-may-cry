#include "campaign.h"
#include "settings.h"
#include "look.h"
#include "tweaks_game.h"

unsigned menu_buttons(void);
void menu_pad_text(char *text, size_t cap, int row);
int menu_key(int title);

void menu_encode(unsigned char *dst, const char *src) {
    while (*src) {
        char c = *src++;
        if (c >= 'A' && c <= 'Z')
            *dst++ = 0x2e + c - 'A';
        else if (c >= 'a' && c <= 'z')
            *dst++ = 0x9a + c - 'a';
        else if (c >= '0' && c <= '9')
            *dst++ = 0x21 + c - '0';
        else
            switch (c) {
            case ' ':
                *dst++ = 1;
                break;
            case ':':
                *dst++ = 0x52;
                break;
            case '\'':
                *dst++ = 0x57;   /* as the port's encode_system_text: "Axel Won't Cry" */
                break;
            case '(':
                *dst++ = 0x5a;
                break;
            case ')':
                *dst++ = 0x5b;
                break;
            case '/':
                *dst++ = 0x4b;
                break;
            case '-':
                *dst++ = 0x2c;
                break;
            case '.':
                *dst++ = 0x4f;
                break;
            default:
                rmc_fail("Unsupported menu glyph");
            }
    }
    *dst = 0;
}
enum page { STOCK, HOME, MORE, CHARACTER, CHEATS, DISPLAY, GAMEPLAY, CONTROLLER, ABOUT, MULTIPLIERS, ROXAS_COSTUME };
enum { EXTRA_ID = 30100, HELP_ID };
static enum page page;
static int standalone, from_title, stock_rows;
static int title_count_rows, title_focus;
static char title_labels[4][70];
static u64 active_list, saved[4];
static unsigned char rows[4][70], help[128], extra[40];
static const char *feedback;
static int feedback_row;
static const char *const characters[] = {"Roxas", "Xion", "Xion (hooded)", "Axel"};
static const char *const screens[] = {"Roxas May Cry", "Xion Always Cries", "Axel Won't Cry"};
struct option {
    const char *label, *section, *key;
};
static const struct option cheats[] = {{"Infinite HP", "cheats", "cheat_infinite_hp"},
                                       {"Infinite MP", "cheats", "cheat_infinite_mp"},
                                       {"Infinite Drive", "cheats", "cheat_infinite_drive"}};
static const struct option multipliers[] = {{"EXP", "cheats", "cheat_exp_mult"},
                                       {"Drop rate", "cheats", "cheat_drop_mult"}};
static const struct option gameplay[] = {{"Tutorial HP", "gameplay", "tutorial_fight"},
                                         {"Names", "gameplay", "names_in_text"},
                                         {"Save labels", "gameplay", "save_difficulty"}};
static Fn4 orig_message, orig_build, orig_input, orig_help, orig_open, orig_title, orig_tick, orig_riku_hp;

static u64 message(u64 id, u64 b, u64 c, u64 d) {
    unsigned key = (unsigned)id & 0x7fff;
    if (key == EXTRA_ID)
        return (u64)extra;
    if (key == HELP_ID)
        return (u64)help;
    const unsigned char *text = campaign_message((int)id);
    if (text)
        return (u64)text;
    return (u64)names_display((int)id, (void *)orig_message(id, b, c, d));
}
static u64 widget(u64 menu, int row) { return rd64(rd64(menu + 0x28) + 8 * row); }
static void label(int row, const char *s) {
    if (from_title) {
        snprintf(title_labels[row], sizeof title_labels[row], "%s", s);
        return;
    }
    rows[row][0] = 0x0b;
    rows[row][1] = 76;
    menu_encode(rows[row] + 2, s);
    wr64(widget(active_list, row) + 0x1f8, (u64)rows[row]);
}
static void draw_page(void) {
    static const char *const fixed[][4] = {
        [HOME] = {"Character", "Cheats", "Controller", "More"},
        [MORE] = {"Display", "Gameplay", "About", "Back"},
        [ROXAS_COSTUME] = {"Roxas (KH2)", "Roxas (HD)", "Back", ""},
        [CHARACTER] = {"Roxas", "Xion", "Xion (hooded)", "Settings"},
        [GAMEPLAY] = {"", "", "", "Back"},
        [DISPLAY] = {"Roxas May Cry", "Xion Always Cries", "Axel Won't Cry", "Back"},
        [CONTROLLER] = {"", "", "", "Back"},
        [CHEATS] = {"", "", "", "Multipliers"},
        [MULTIPLIERS] = {"", "", "Back", ""},
        [ABOUT] = {"Roxas May Cry", "Steam KH2FM", "Native build 88", "Back"}};
    char text[64];
    for (int i = 0; i < 4; i++) {
        const char *s = "";
        if ((page == CHEATS && i < 3) || (page == MULTIPLIERS && i < 2) || (page == GAMEPLAY && i < 3)) {
            const struct option *o = (page == CHEATS ? cheats : page == MULTIPLIERS ? multipliers : gameplay) + i;
            int value = rmc_int(o->section, o->key);
            if (page == MULTIPLIERS)
                snprintf(text, sizeof text, "%s x%d", o->label, value);
            else
                snprintf(text, sizeof text, "%s: %s", o->label,
                         page == GAMEPLAY && i == 1 ? (value ? "All" : "Menus") : (value ? "On" : "Off"));
            s = text;
        } else {
            s = page == HOME && from_title ? (i < 3 ? fixed[HOME][i+1] : "") : fixed[page][i];
            /* The fourth row is Axel while his pack is installed; without it the row is "Settings", as before. */
            if (RMC_TWO_LOOKS && page == CHARACTER && i == 2) {
                s = "Settings";
            } else if (page == CHARACTER && (i < 3 || look_available(3))) {
                /* Axel with the chakram set: the row also names his weapon; confirming it while he is current switches it. */
                if (i == 3 && look_weapon_ready())
                    snprintf(text, sizeof text, "Axel: %s%s", look_weapon() ? "Chakrams" : "Keyblade",
                             look_current() == 3 ? " (current)" : "");
                else {
                    int current = look_current();
                    snprintf(text, sizeof text, "%s%s", characters[i], !look_available(i) ? " -" :
                             (current == i || (i == 0 && current == 4)) ? " (current)" : "");
                }
                s = text;
            } else if (page == ROXAS_COSTUME && i < 2) {
                snprintf(text,sizeof text,"%s%s",fixed[page][i],look_current()==(i?4:0)?" (current)":"");
                s=text;
            } else if (RMC_TWO_LOOKS && page == DISPLAY && i == 1) {
                s = "Back";
            } else if (page == DISPLAY && i < 3) {
                /* the three title screens; a screen whose pack is missing is not offered */
                snprintf(text, sizeof text, "%s%s", screens[i], !title_screen_available(i) ? " -" :
                         title_screen() == i ? " (current)" : "");
                s = text;
            } else if (page == CONTROLLER && i < 3) {
                menu_pad_text(text, sizeof text, i);
                s = text;
            }
        }
        label(i, s);
    }
}
static const char *hint(void) {
    if (page == CHARACTER || page == ROXAS_COSTUME) {
        int row = (int)call4(0x2f7fb0, active_list, 0, 0, 0);
        if (page == CHARACTER) {
            if (row == 0 && look_available(4)) return "Confirm to choose Roxas costume";
            if ((RMC_TWO_LOOKS && row == 2) || (row == 3 && !look_available(3))) return "Confirm to open settings";
            if ((row == 1 || row == 2) && !look_available(row)) return "Missing character pack";
        } else if (row == 2) return "Confirm to go back";
        const char *why = look_reason(!standalone);
        if (why) return why;
        if (feedback && row == feedback_row) return feedback;
        if (page == ROXAS_COSTUME) return "Confirm to change Roxas costume";
        if (row == 3 && look_current() == 3 && look_weapon_ready())
            return "Confirm to switch weapon: Keyblade / Chakrams";
        return "Confirm to change character";
    }
    if (page == DISPLAY) {
        int row = from_title ? title_focus : (int)call4(0x2f7fb0, active_list, 0, 0, 0);
        if (row == (RMC_TWO_LOOKS ? 1 : 3)) return "Confirm to go back";
        if (row >= 0 && row < 4 && !title_screen_available(row)) return "Missing character pack";
        if (feedback && row == feedback_row) return feedback;
        return "Title screen - R3 / F7 on the title cycles";
    }
    if (feedback) {
        int row = from_title ? title_focus : (int)call4(0x2f7fb0, active_list, 0, 0, 0);
        if (row == feedback_row) return feedback;
    }
    if (page == CHEATS || page == MULTIPLIERS) {
        int row = from_title ? title_focus : (int)call4(0x2f7fb0, active_list, 0, 0, 0);
        if (page == MULTIPLIERS && row == 2) return "Confirm to go back";
        if (page == CHEATS && row == 3) return "Confirm to open multipliers";
        return "Confirm to change - applies immediately";
    }
    if (page == GAMEPLAY) {
        static const char *const hints[] = {"Next tutorial fight", "Applies to player names",
                                            "Next save list", "Back"};
        unsigned row = from_title ? (unsigned)title_focus : (unsigned)call4(0x2f7fb0, active_list, 0, 0, 0);
        return row < 4 ? hints[row] : "Gameplay";
    }
    if (page == CONTROLLER)
        return "Use Steam Input for controller mapping";
    return "Roxas May Cry";
}
static void show_help(void) {
    menu_encode(help, hint());
    call4(0x2fa1d0, 0x8000 | HELP_ID, 1, 0, 0);
}
static void enter(enum page next, int cursor) {
    page = next;
    int count = (next == ROXAS_COSTUME || next == MULTIPLIERS || (next == HOME && from_title)) ? 3 : 4;
    if (RMC_TWO_LOOKS && next == CHARACTER) count = 3;
    if (RMC_TWO_LOOKS && next == DISPLAY) count = 2;
    if (from_title) {
        title_count_rows = count;
        title_focus = cursor;
        draw_page();
        return;
    }
    wr16(active_list + 4, count);
    if (next == STOCK)
        for (int i = 0; i < 4; i++)
            wr64(widget(active_list, i) + 0x1f8, saved[i]);
    else
        draw_page();
    call5(0x2f8c90, active_list, cursor, 1, 0, 2);
}
static u64 build(u64 a, u64 b, u64 c, u64 d) {
    u64 result = orig_build(a, b, c, d);
    if (rd32(data_at(0x900724)) != 3)
        return result;
    active_list = rd64(data_at(0xbef650));
    stock_rows = rd16(active_list + 4);
    if (stock_rows != 2 && stock_rows != 3)
        rmc_fail("Unexpected save menu row count");
    typedef void (*Row)(u64, int, int, int, u64, int, u64, u64);
    Row add = (Row)rmc_site(0x2f8e20);
    for (int i = stock_rows; i < 4; i++) {
        menu_encode(extra, "Change Character");
        add(active_list, i, 0, 0, rd64(data_at(0xbef680)), 0x8000 | EXTRA_ID, data_at(0x5ba580),
            data_at(0x5ba580) + 8);
        call4(0x2f8db0, active_list, i, 0, UINT32_MAX);
        u64 w = widget(active_list, i);
        call4(0x166ba0, w, 0, 0, 0);
        call4(0x1672c0, w, 0, 0, 0);
    }
    static unsigned char root_labels[2][32];
    menu_encode(root_labels[0], "Change Character");
    menu_encode(root_labels[1], "Roxas May Cry");
    for (int i = stock_rows; i < 4; i++)
        wr64(widget(active_list, i) + 0x1f8, (u64)root_labels[i - stock_rows]);
    for (int i = 0; i < 4; i++)
        saved[i] = rd64(widget(active_list, i) + 0x1f8);
    feedback = NULL;
    if (!standalone) look_save_open();
    enter(standalone ? HOME : STOCK, 0);
    return result;
}
static u64 help_update(u64 a, u64 b, u64 c, u64 d) {
    if (active_list && active_list == rd64(data_at(0xbef650)) && rd32(data_at(0x900724)) == 3 &&
        !call4(0x2f5f30, 0, 0, 0, 0) &&
        (page != STOCK || (int)call4(0x2f7fb0, active_list, 0, 0, 0) >= stock_rows)) {
        show_help();
        return 0;
    }
    return orig_help(a, b, c, d);
}
static int change_value(const struct option *o) {
    int value = rmc_int(o->section, o->key);
    if (page == MULTIPLIERS) {
        static const int steps[] = {1, 2, 3, 5, 10, 1};
        for (int i = 0; i < 5; i++)
            if (value == steps[i]) {
                value = steps[i + 1];
                break;
            }
    } else
        value = !value;
    return settings_store(o->section, o->key, value);
}
static void return_to_parent(void) {
    switch (page) {
    case ROXAS_COSTUME: enter(CHARACTER, 0); break;
    case MULTIPLIERS: enter(CHEATS, 3); break;
    case DISPLAY: enter(MORE, 0); break;
    case GAMEPLAY: enter(MORE, 1); break;
    case ABOUT: enter(MORE, 2); break;
    case MORE: enter(HOME, from_title ? 2 : 3); break;
    case CONTROLLER: enter(HOME, from_title ? 1 : 2); break;
    case CHEATS: enter(HOME, from_title ? 0 : 1); break;
    case HOME: enter(STOCK, 3); break;
    case CHARACTER:
        if (standalone) enter(HOME, 0);
        else enter(STOCK, stock_rows);
        break;
    case STOCK: break;
    }
}
static int select_row(int row) {
    if (row == -1 || (row < 0 && row != -2 && row != -4))
        return row;
    if (row >= 4)
        return -1;
    feedback = NULL;
    feedback_row = row;
    if (page == STOCK) {
        if (row < stock_rows)
            return row;
        enter(row == stock_rows ? CHARACTER : HOME, 0);
    } else if (row < 0) {
        if (page == HOME && standalone)
            return row;
        return_to_parent();
    } else if (page == MORE && row == 3) {
        return_to_parent();
    } else if (page == HOME || page == MORE) {
        static const enum page links[][4] = {{CHARACTER, CHEATS, CONTROLLER, MORE},
                                             {DISPLAY, GAMEPLAY, ABOUT, HOME}};
        if (page == HOME && from_title && ++row > 3) return -1;
        enter(links[page == MORE][row], 0);
    } else if (page == CHARACTER) {
        if (RMC_TWO_LOOKS && row>=2) enter(HOME, 0);
        else if (row==0 && look_available(4)) enter(ROXAS_COSTUME,look_current()==4);
        else if (row == 3 && !look_available(3))
            enter(HOME, 0);
        else if (row == 3 && look_current() == 3 && look_weapon_ready())
            feedback = look_weapon_set(!look_weapon(), !standalone);
        else
            feedback = look_request(row, !standalone);
    } else if (page == ROXAS_COSTUME) {
        if(row<2) feedback=look_request(row?4:0,!standalone);
        else enter(CHARACTER,0);
    } else if (page == CHEATS && row == 3) {
        enter(MULTIPLIERS, 0);
    } else if (page == MULTIPLIERS && row >= 2) {
        return_to_parent();
    } else if (page == CHEATS || (page == GAMEPLAY && row < 3) || page == MULTIPLIERS) {
        if (!change_value((page == CHEATS ? cheats : page == MULTIPLIERS ? multipliers : gameplay) + row))
            feedback = "Could not save rmc.ini";
    } else if (RMC_TWO_LOOKS && page == DISPLAY && row == 1) {
        return_to_parent();
    } else if (page == DISPLAY && row < 3) {
        if (!title_screen_available(row))
            feedback = "Missing character pack";
        else if (!settings_store("display", "title_screen", row))
            feedback = "Could not save rmc.ini";
    } else if (row == 3)
        return_to_parent();
    if (from_title) {
        draw_page();
        return -1;
    }
    call4(0x2eb740, row < 0 ? 3 : 2, 1, 0, 0);
    if (page != STOCK) {
        draw_page();
        show_help();
    }
    return -1;
}
static u64 input(u64 list, u64 b, u64 c, u64 d) {
    uintptr_t caller = (uintptr_t)__builtin_return_address(0);
    int row = (int)orig_input(list, b, c, d);
    if (caller != data_at(0x2e9ebf) || list != active_list || rd32(data_at(0x900724)) != 3)
        return (u32)row;
    if (page == CONTROLLER && row == -1)
        draw_page();
    return (u32)select_row(row);
}
static Fn4 orig_start_task,orig_draw_pass;
static u64 start_task;
static int clean_camp_frame;

static u64 start_loop(u64 task,u64 b,u64 c,u64 d) {
    start_task=task;
    u64 result=orig_start_task(task,b,c,d);
    start_task=0;
    return result;
}

/* Each frame rebuilds this draw queue after updating the permanent DK objects. */
static u64 draw_pass(u64 task,u64 b,u64 c,u64 d) {
    if (clean_camp_frame) {
        u64 manager=rd64(task+0x18),prev=0;
        for (u64 obj=rd64(manager+0x18);obj;) {
            u32 next=rd32(obj+0xc),group=rd32(obj+0x14);
            u64 following=call4(0x4ad270,next,0,0,0);
            if (group==1 || group==2) {
                if (prev) wr32(prev+0xc,next);
                else wr64(manager+0x18,following);
            } else prev=obj;
            obj=following;
        }
    }
    return orig_draw_pass(task,b,c,d);
}
static u64 open_menu(u64 id, u64 mode, u64 c, u64 d) {
    uintptr_t caller = (uintptr_t)__builtin_return_address(0);
    standalone = caller == data_at(0x15731e) && !id && ((menu_buttons() & 0x40) || menu_key(0));
    if (standalone) {
        id = 1;
        mode = 0;
    }
    if (caller==data_at(0x15731e) && !id && start_task) {
        clean_camp_frame=1;
        call4(0x150060,start_task,0,0,0);
        clean_camp_frame=0;
    }
    campaign_handback();
    active_list = 0;
    page = STOCK;
    return orig_open(id, mode, c, d);
}
#ifdef _WIN32
#include "title_dialog.inc"
#elif defined(SETTINGS_TEST)
static void title_dialog(void);
#else
static void title_dialog(void) { abort(); }
#endif

static u64 title(u64 a, u64 b, u64 c, u64 d) {
    static int held, held_a, art_held;
    if (from_title) return 0;
    unsigned buttons=menu_buttons();
    /* R3 alone (XInput right thumb, 0x0080) or F7 on the title's list cycles the title screen; the screens layout
     * shows it at once (logo.c draw_layout), the per-screen aliases at the next title load */
    int art=buttons==0x80 || menu_key(2);
    if (art && !art_held && !rd8(data_at(0x9006b0)) && !rd32(data_at(0xb1d5ec)) &&
        rd64(data_at(0xb1d5d8)))
        title_screen_cycle();
    art_held=art;
    int key = (buttons & 0x200) || menu_key(1);
    int press = key && !held;
    held = key;
    int menu_up = !rd8(data_at(0x9006b0)) && !rd32(data_at(0xb1d5ec)) && rd64(data_at(0xb1d5d8));
    if (menu_up && rd32(data_at(0xb1d5f0)) == 3)
        wr32(data_at(0xb1d5f0), 4);
    int picked = menu_up && rd32(data_at(0xb1d5e4)) == 3 && (buttons & 0x1000) && !held_a;
    held_a = (buttons & 0x1000) != 0;
    if ((press && menu_up) || picked) {
        /* No field or save-point widgets are required at New Game / Load. */
        from_title = standalone = 1;
        active_list = 0;
        feedback = NULL;
        enter(HOME, 0);
        title_dialog();
        page = STOCK;
        from_title = standalone = 0;
        feedback = NULL;
        held_a = (menu_buttons() & 0x1000) != 0;
        held = (menu_buttons() & 0x200) || menu_key(1);
        return 0;
    }
    return orig_title(a, b, c, d);
}
static u64 tick(u64 a, u64 b, u64 c, u64 d) {
    campaign_frame();
    cheats_frame();
    look_frame();
    names_refresh();
    return orig_tick(a, b, c, d);
}
static u64 riku_hp(u64 args, u64 b, u64 c, u64 d) {
    u64 actor = 0;
    u64 place = data_at(0x717008);
    u16 room = rd16(place), battle = rd16(place + 6);
    // HE18_MS108 and HB17_MS405 reuse the opening duel's 1-HP Riku.
    int olympus = room == 0x1206 && battle == 0xab;
    int hollow_bastion = room == 0x1104 && (battle == 0x42 || battle == 0x55);
    int intro = room == 0x0312 && battle == 0x1301 && rmc_int("gameplay", "tutorial_fight");
    if ((olympus || hollow_bastion || intro) && rd32(args + 8) == 130) {
        u64 ref = call4(0x4ad270, rd32(args), 0, 0, 0);
        if (ref)
            actor = call4(0x4ad270, rd32(ref + 4), 0, 0, 0);
    }
    u64 result = orig_riku_hp(args, b, c, d);
    if (actor) {
        u64 sheet = rd64(actor + 0x5c0), enemy = call4(0x3ebf30, 135, 0, 0, 0),
            level = call4(0x3ee8c0, 0, 0, 0, 0);
        if (sheet && enemy && rd16(enemy) == 135 && level) {
            u32 hp = ((u32)rd16(enemy + 4) * rd16(level) + 99) / 100;
            if (hp) {
                wr32(sheet, hp);
                wr32(sheet + 4, hp);
            }
        }
    }
    return result;
}
void settings_plan(void) {
    if (memcmp(rmc_site(0x321fba), "\xba\x04\x00\x00\x00", 5))
        rmc_fail("Steam save list capacity mismatch");
    /* Both highlight tables are read-only after the startup transaction. */
    unsigned char *frames = rmc_site(0x5b8620);
    rmc_write_ptr(frames + 3, frames + 2, 1);
    rmc_write_ptr(frames + 7, frames + 6, 1);
    rmc_hook(0x2eb490, build, (void **)&orig_build);
    rmc_hook(0x2eb620, help_update, (void **)&orig_help);
    rmc_hook(0x2f9440, input, (void **)&orig_input);
    rmc_hook(0x1572b0,start_loop,(void **)&orig_start_task);
    rmc_hook(0x166640,draw_pass,(void **)&orig_draw_pass);
    rmc_hook(0x2e4950, open_menu, (void **)&orig_open);
    rmc_hook(0x2b35a0, title, (void **)&orig_title);
    rmc_hook(0x3ad9a0, message, (void **)&orig_message);
    rmc_hook(0x105e10, tick, (void **)&orig_tick);
    rmc_hook(0x431a70, riku_hp, (void **)&orig_riku_hp);
}
