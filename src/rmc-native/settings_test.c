#include <assert.h>
#define SETTINGS_TEST
#include "settings.c"

static unsigned char menu[80], widgets[4][0x220], *slots[4], room[10], actor[0x600], status[16], enemy[16],
    level[16];
static u64 active, ref, layout = 42;
static u8 keys, running;
static u32 system_id = 3, title_mode, title_cursor, title_count;
static const u8 title_rows[8] = {0,1,0x12,0,2,3,4,0x13};
static int dialog_opens, planned_frames;
static int original_rows, built_rows, opened_via_cheats;
static void add_widget(u64 list, int row, int x, int y, u64 resource, int id, u64 desc, u64 animation) {
    assert(list == active && row == original_rows + built_rows && row < 4);
    assert(!x && !y && resource == layout && id == (0x8000 | EXTRA_ID) && animation == desc + 8);
    assert(message(id, 0, 0, 0) == (u64)extra);
    slots[row] = widgets[row];
    ++built_rows;
    wr16(active + 4, row + 1);
}
static u64 native_build(u64 a, u64 b, u64 c, u64 d) {
    (void)a;
    (void)b;
    (void)c;
    (void)d;
    built_rows = 0;
    wr16(active + 4, original_rows);
    for (int i = 0; i < 4; i++) {
        slots[i] = i < original_rows ? widgets[i] : NULL;
        wr64((u64)widgets[i] + 0x1f8, 100 + i);
    }
    return 7;
}
static u64 native_open(u64 id, u64 mode, u64 a, u64 b) {
    assert(id == 1 && mode == 0 && !a && !b);
    opened_via_cheats = 1;
    return build(0, 0, 0, 0);
}
static int point, appearance, requested = -1, mode, stores, fail_write;
static unsigned char *stock_text;
static int selected_row;
static u64 read_cursor(u64 list,u64 a,u64 b,u64 c) {
    (void)list; (void)a; (void)b; (void)c;
    return selected_row;
}
static u64 select_cursor(u64 list,u64 row,u64 a,u64 b,u64 c) {
    (void)list; (void)a; (void)b; (void)c;
    selected_row=(int)row;
    return 0;
}
static u64 stub(u64 a, u64 b, u64 c, u64 d) {
    (void)a;
    (void)b;
    (void)c;
    (void)d;
    return 0;
}
static u64 mock_message(u64 a, u64 b, u64 c, u64 d) {
    (void)a;
    (void)b;
    (void)c;
    (void)d;
    return (u64)stock_text;
}
static u64 mock_riku_hp(u64 a, u64 b, u64 c, u64 d) {
    (void)a;
    (void)b;
    (void)c;
    (void)d;
    wr32((u64)status, 2);
    wr32((u64)status + 4, 2);
    return 42;
}
static u8 draw_nodes[4][32];
static u64 mock_decode(u64 id, u64 b, u64 c, u64 d) {
    (void)b;
    (void)c;
    (void)d;
    if (clean_camp_frame) return id>=1 && id<=4?(u64)draw_nodes[id-1]:0;
    return id == 1 ? (u64)&ref : (u64)actor;
}
static u64 mock_enemy(u64 a, u64 b, u64 c, u64 d) {
    (void)b;
    (void)c;
    (void)d;
    assert(a == 135);
    return (u64)enemy;
}
static u64 mock_level(u64 a, u64 b, u64 c, u64 d) {
    (void)a;
    (void)b;
    (void)c;
    (void)d;
    return (u64)level;
}
unsigned char *rmc_site(unsigned id) {
    switch (id) {
    case 0x321fba:
        return (unsigned char *)"\xba\x04\0\0\0";
    case 0x2e4950:
        return (void *)open_menu;
    case 0x15731e:
        return NULL;
    case 0x900724:
        return (void *)&system_id;
    case 0x9006b0:
        return &running;
    case 0xb1d5ec:
        return (void *)&title_mode;
    case 0xb1d5d8:
        return (void *)&active;
    case 0xb1d5e4:
        return (unsigned char *)&title_cursor;
    case 0xb1d5f0:
        return (unsigned char *)&title_count;
    case 0x5b8620:
        return (unsigned char *)title_rows;
    case 0xbef650:
        return (void *)&active;
    case 0xbef680:
        return (void *)&layout;
    case 0x5ba580:
        return menu;
    case 0x2f7fb0: return (void *)read_cursor;
    case 0x2f8c90: return (void *)select_cursor;
    case 0x2f8e20:
        return (void *)add_widget;
    case 0x2f8db0:
    case 0x166ba0:
    case 0x1672c0:
    case 0x2eb740:
    case 0x2fa1d0:
        return (void *)stub;
    case 0x717008:
        return room;
    case 0x4ad270:
        return (void *)mock_decode;
    case 0x3ebf30:
        return (void *)mock_enemy;
    case 0x3ee8c0:
        return (void *)mock_level;
    default:
        abort();
    }
}
void rmc_write_ptr(unsigned char *dst, const void *src, size_t size) {
    assert(size == 1 && (dst == title_rows+3 || dst == title_rows+7));
    assert(*(const u8 *)src == dst[-1]);
    planned_frames++;
}
void rmc_hook(unsigned id, void *fn, void **orig) {
    (void)id;
    (void)fn;
    (void)orig;
}
void rmc_fail(const char *msg) {
    fprintf(stderr, "%s\n", msg);
    abort();
}
static unsigned buttons;
unsigned menu_buttons(void) { return buttons; }
void menu_pad_text(char *text, size_t cap, int row) { snprintf(text, cap, "Input %d", row); }
static u8 f7;
int menu_key(int t) { return t == 1 ? keys : t == 2 ? f7 : 0; }
void look_frame(void) {}
void cheats_frame(void) {}
void campaign_frame(void) {}
void campaign_handback(void) {}
const unsigned char *campaign_message(int id) {
    (void)id;
    return NULL;
}
int campaign_mode(void) { return mode; }
void look_save_open(void) { point=1; }
const char *look_reason(int save) { return save && !point ? "Left save point" : NULL; }
int look_current(void) { return appearance; }
const char *look_request(int target,int save) {
    if (look_reason(save)) return look_reason(save);
    if (!look_available(target)) return "Missing character pack";
    requested = appearance = target;
    return NULL;
}
static int hd_installed, axel_installed, chakram_set, weapon_value, weapon_sets;
int look_available(int target) { return target == 4 ? hd_installed : target == 3 ? axel_installed : target != 2; }
/* logo.c's title screens, as there (logo_test.c tests them in full) */
int title_screen_available(int s) { return !s || (s == 1 && (look_available(1) || look_available(2))) || (s == 2 && look_available(3)); }
int title_screen(void) { int s = rmc_int("display", "title_screen"); return s >= 0 && s <= 2 && title_screen_available(s) ? s : 0; }
int title_screen_next(int s) { for (int i = 1; i <= 3; ++i) if (title_screen_available((s + i) % 3)) return (s + i) % 3; return 0; }
int title_screen_cycle(void) { int to = title_screen_next(title_screen()); settings_store("display", "title_screen", to); return to; }
int look_weapon_ready(void) { return chakram_set; }
int look_weapon(void) { return weapon_value; }
const char *look_weapon_set(int value, int save) {
    if (look_reason(save)) return look_reason(save);
    ++weapon_sets;
    weapon_value = value;
    return NULL;
}
int settings_store(const char *s, const char *k, int v) {
    if (fail_write)
        return 0;
    ++stores;
    rmc_config_publish(s, k, v);
    return 1;
}
#ifndef _WIN32
static void title_dialog(void) {
    ++dialog_opens;
    assert(from_title && standalone && !active_list && page == HOME);
    assert(title_count_rows == 3 && !strcmp(title_labels[0], "Cheats"));
    select_row(0);
    assert(page == CHEATS && !strcmp(title_labels[0], "Infinite HP: Off"));
    select_row(0);
    assert(!strcmp(title_labels[0], "Infinite HP: On"));
    select_row(0);
    select_row(3);
    assert(page == MULTIPLIERS && !strcmp(title_labels[0], "EXP x1"));
    select_row(-2);
    assert(page == CHEATS && title_focus == 3);
    select_row(-2);
    assert(page == HOME && title_focus == 0);
    select_row(1);
    assert(page == CONTROLLER);
    select_row(3);
    assert(page == HOME && title_focus == 1);
}
#endif
static void menu_path(void) {
    active = (u64)menu;
    wr64(active + 0x28, (u64)slots);
    orig_title = stub;
    orig_build = native_build;
    orig_open = native_open;
    /* R3 alone cycles the title screen once per press (held: no repeat); without the Axel pack XION <-> ROXAS */
    buttons=0x80;
    title(0,0,0,0);title(0,0,0,0);
    assert(rmc_int("display","title_screen")==1);
    buttons=0; title(0,0,0,0);buttons=0x80; title(0,0,0,0);
    assert(rmc_int("display","title_screen")==0);
    buttons=0x80|0x1000; title(0,0,0,0);              /* R3 with another button: nothing */
    assert(rmc_int("display","title_screen")==0);
    buttons=0; title(0,0,0,0); f7=1; title(0,0,0,0); f7=0; title(0,0,0,0);   /* F7 does the same */
    assert(rmc_int("display","title_screen")==1);
    rmc_config_publish("display","title_screen",0);
    buttons=0; stores=0;
    settings_plan();
    assert(planned_frames == 2);
    title_count = 3;
    keys = 1;
    title(0, 0, 0, 0);
    title(0, 0, 0, 0);
    assert(dialog_opens == 1 && title_count == 4);
    keys = 0;
    title(0, 0, 0, 0);
    buttons = 0x200;
    title(0, 0, 0, 0);
    assert(dialog_opens == 2);
    title_cursor = 3;
    buttons = 0x1000;
    title(0, 0, 0, 0);
    title(0, 0, 0, 0);
    assert(dialog_opens == 3 && !opened_via_cheats && !from_title && !standalone && page == STOCK);
    title_cursor = buttons = stores = 0;
    original_rows = 2;
    assert(open_menu(1, 0, 0, 0) == 7 && !standalone && !from_title && page == STOCK && stock_rows == 2);
    assert(select_row(3) == -1 && page == HOME);
    if (RMC_TWO_LOOKS) {
        select_row(0);
        assert(page == CHARACTER && rd16(active+4) == 3);
        selected_row=2; assert(!strcmp(hint(),"Confirm to open settings"));
        select_row(1);
        assert(requested == 1);
        hd_installed=1;
        assert(select_row(0)==-1 && page==ROXAS_COSTUME && rd16(active+4)==3);
        assert(select_row(2)==-1 && page==CHARACTER);
        assert(select_row(-2)==-1 && page==STOCK && selected_row==stock_rows);
        return;
    }
    point = 0;
    original_rows = 3;
    assert(open_menu(1, 0, 0, 0) == 7 && page == STOCK && built_rows == 1);
    assert(select_row(0) == 0 && select_row(3) == -1 && page == CHARACTER);
    point=0;
    select_row(1);
    assert(requested == -1);
    point = 1;
    mode = 2;
    select_row(1);
    assert(requested == 1);
    requested=-1;
    mode = 0;
    select_row(2);
    assert(requested == -1);
    select_row(1);
    assert(requested == 1);
    select_row(-2);
    assert(page == STOCK && selected_row==stock_rows && rd64((u64)widgets[2] + 0x1f8) == saved[2]);
    standalone = 1;
    point = 0;
    enter(HOME, 0);
    select_row(0);select_row(0);assert(requested==0 && appearance==0);select_row(-2);
    select_row(1);
    assert(page == CHEATS);
    select_row(2);
    assert(rmc_int("cheats","cheat_infinite_drive"));
    select_row(3);
    assert(page == MULTIPLIERS);
    select_row(1);
    assert(rmc_int("cheats", "cheat_drop_mult") == 2);
    fail_write = 1;
    select_row(1);
    assert(feedback && stores == 2);
    selected_row=1; assert(!strcmp(hint(),"Could not save rmc.ini"));
    selected_row=0; assert(strcmp(hint(),"Could not save rmc.ini"));
    selected_row=2; assert(!strcmp(hint(),"Confirm to go back"));
    select_row(2);
    assert(page == CHEATS);
    fail_write = 0;
    select_row(-4);
    select_row(3);
    select_row(0);
    assert(page == DISPLAY && rd16(active + 4) == 4);
    select_row(1);
    assert(rmc_int("display", "title_screen") == 1);
    select_row(2);                                         /* Axel Won't Cry without the Axel pack: not taken */
    assert(rmc_int("display", "title_screen") == 1 && feedback && !strcmp(feedback, "Missing character pack"));
    selected_row=2; assert(!strcmp(hint(),"Missing character pack"));
    selected_row=1; assert(!strcmp(hint(),"Title screen - R3 / F7 on the title cycles"));
    selected_row=0; fail_write=1; select_row(0);
    assert(!strcmp(hint(),"Could not save rmc.ini") && rmc_int("display","title_screen")==1);
    selected_row=1; assert(!strcmp(hint(),"Title screen - R3 / F7 on the title cycles"));
    fail_write=0;
    select_row(0);
    assert(rmc_int("display", "title_screen") == 0);
    select_row(3);
    select_row(1);
    assert(page == GAMEPLAY);
    selected_row=0; fail_write=1; select_row(0);
    assert(!strcmp(hint(),"Could not save rmc.ini"));
    selected_row=1; assert(!strcmp(hint(),"Applies to player names"));
    fail_write=0;
    select_row(0);
    assert(!rmc_int("gameplay", "tutorial_fight"));
    select_row(-2);
    assert(page == MORE && selected_row == 1);
    select_row(2);
    assert(page == ABOUT);
    select_row(3);
    assert(page == MORE && selected_row == 2);
    select_row(3);
    assert(page == HOME && selected_row == 3);
    select_row(2);
    assert(page == CONTROLLER);
    select_row(3);
    assert(page == HOME && selected_row == 2 && select_row(-2) == -2);
    /* The Character page with the Axel pack installed: the fourth row is Axel (it was "Settings"). */
    unsigned char expect[70];
    enter(HOME, 0);
    select_row(0);
    menu_encode(expect, "Settings");
    assert(page == CHARACTER && !strcmp((char *)rows[3] + 2, (char *)expect));
    selected_row=3; assert(!strcmp(hint(),"Confirm to open settings"));
    selected_row=2; assert(!strcmp(hint(),"Missing character pack"));
    assert(select_row(2)==-1 && feedback && !strcmp(hint(),"Missing character pack"));
    menu_encode(expect,"Xion (hooded) -");
    assert(!strcmp((char *)rows[2]+2,(char *)expect));
    selected_row=1; assert(!strcmp(hint(),"Confirm to change character"));
    axel_installed = 1;
    enter(CHARACTER, 0);
    menu_encode(expect, "Axel");
    assert(!strcmp((char *)rows[3] + 2, (char *)expect) && rows[3][0] == 0x0b);
    requested = -1;
    assert(select_row(3) == -1 && page == CHARACTER && requested == 3 && appearance == 3);
    menu_encode(expect, "Axel (current)");
    assert(!strcmp((char *)rows[3] + 2, (char *)expect));
    menu_encode(expect, "Roxas");
    assert(!strcmp((char *)rows[0] + 2, (char *)expect));
    selected_row=0;
    assert(!strcmp(hint(),"Confirm to change character"));
    hd_installed=1;
    assert(!strcmp(hint(),"Confirm to choose Roxas costume"));
    assert(select_row(0)==-1 && page==ROXAS_COSTUME && rd16(active+4)==3);
    assert(select_row(1)==-1 && requested==4 && appearance==4);
    menu_encode(expect, "Roxas (HD) (current)");
    assert(!strcmp((char *)rows[1] + 2, (char *)expect));
    assert(select_row(-2)==-1 && page==CHARACTER);
    menu_encode(expect, "Roxas (current)");
    assert(!strcmp((char *)rows[0] + 2, (char *)expect));
    assert(select_row(0)==-1 && page==ROXAS_COSTUME && rd16(active+4)==3);
    assert(!strcmp(hint(), "Confirm to change Roxas costume"));
    assert(select_row(0)==-1 && requested==0 && appearance==0);
    assert(select_row(-2)==-1 && page==CHARACTER);
    assert(select_row(3)==-1 && requested==3);
    hd_installed=0;
    /* With the chakram set the Axel row names his weapon, and confirming it while he is current switches the weapon. */
    chakram_set = 1;
    draw_page();
    menu_encode(expect, "Axel: Keyblade (current)");
    assert(!strcmp((char *)rows[3] + 2, (char *)expect));
    requested = -1;
    assert(select_row(3) == -1 && weapon_sets == 1 && weapon_value == 1 && requested == -1 && appearance == 3);
    menu_encode(expect, "Axel: Chakrams (current)");
    assert(!strcmp((char *)rows[3] + 2, (char *)expect));
    assert(select_row(3) == -1 && weapon_sets == 2 && weapon_value == 0);
    appearance = 1;                                        /* another look current: the row picks Axel, as before */
    draw_page();
    menu_encode(expect, "Axel: Keyblade");
    assert(!strcmp((char *)rows[3] + 2, (char *)expect));
    assert(select_row(3) == -1 && weapon_sets == 2 && requested == 3 && appearance == 3);
    chakram_set = 0;
    draw_page();
    menu_encode(expect, "Axel (current)");
    assert(!strcmp((char *)rows[3] + 2, (char *)expect));
    /* With the Axel pack R3 visits all three title screens, whatever the current look */
    rmc_config_publish("display", "title_screen", 0);
    wr8(data_at(0x9006b0), 0);
    wr32(data_at(0xb1d5ec), 0);
    wr64(data_at(0xb1d5d8), 1);
    for (int want = 1; want <= 3; ++want) {
        appearance = want & 3;
        buttons = 0; title(0, 0, 0, 0); buttons = 0x80; title(0, 0, 0, 0);
        assert(rmc_int("display", "title_screen") == want % 3);
    }
    {
        enter(DISPLAY, 0);
        menu_encode(expect, "Axel Won't Cry");
        assert(!strcmp((char *)rows[2] + 2, (char *)expect));
        menu_encode(expect, "Roxas May Cry (current)");
        assert(!strcmp((char *)rows[0] + 2, (char *)expect));
        enter(CHARACTER, 0);
    }
    appearance = 2;
    buttons = 0; title(0, 0, 0, 0);
    wr64(data_at(0xb1d5d8), 0);
    select_row(0);
    assert(requested == 0 && appearance == 0);
    select_row(-2);
    axel_installed = 0;
    standalone = 1;
    enter(HOME, 0);
    assert(select_row(-2) == -2);
}
static void test_names(void) {
    const unsigned char original[] = {7,    0x3f, 0xa8, 0xb1, 0,    0x3f, 0xa8, 0xb1, 0x9a,
                                      0xac, 1,    0x3f, 0xa8, 0xb1, 0x9a, 0xac, 0};
    orig_message = mock_message;
    stock_text = (unsigned char *)original;
    const unsigned char *p = (void *)message(104, 0, 0, 0);
    assert(p != original && !memcmp(p, original, sizeof original));
    appearance = 1;
    names_refresh();
    assert(!memcmp(p, original, 5) && p[5] == 0x45 && p[10] == 0x45);
    assert((void *)message(104, 0, 0, 0) == p && (void *)message(0xc91a, 0, 0, 0) == original);
    rmc_config_publish("gameplay", "names_in_text", 0);
    names_refresh();
    assert(!memcmp(p, original, sizeof original));
    const unsigned char label[] = {0x3f, 0xa8, 0xb1, 0x9a, 0xac, 0};
    p = names_display(0x851f, label);
    assert(p[0] == 0x45 && !p[4]);
    appearance = 3; /* Axel: four glyphs, like Xion */
    names_refresh();
    assert(p[0] == 0x2e && p[1] == 0xb1 && p[2] == 0x9e && p[3] == 0xa5 && !p[4]);
    appearance = 2;
    names_refresh();
    assert(p[0] == 0x45 && !p[4]);
    appearance = 3;
    names_refresh();
    assert(p[0] == 0x2e && !p[4]);
    appearance = 4;
    names_refresh();
    assert(!memcmp(p, label, sizeof label));
    appearance = 0;
    names_refresh();
    assert(!memcmp(p, label, 6));
}
static void check_riku_hp(u16 place, u16 battle, u32 param, u32 expected) {
    u32 args[] = {1, 0, param};
    wr16((u64)room, place);
    wr16((u64)room + 6, battle);
    assert(riku_hp((u64)args, 0, 0, 0) == 42);
    assert(rd32((u64)status) == expected && rd32((u64)status + 4) == expected);
}
static void test_riku_hp(void) {
    orig_riku_hp = mock_riku_hp;
    wr32((u64)&ref + 4, 2);
    wr64((u64)actor + 0x5c0, (u64)status);
    wr16((u64)enemy, 135);
    wr16((u64)enemy + 4, 151);
    wr16((u64)level, 11);
    rmc_config_publish("gameplay", "tutorial_fight", 0);
    check_riku_hp(0x0312, 0x1301, 130, 2);
    rmc_config_publish("gameplay", "tutorial_fight", 1);
    check_riku_hp(0x0312, 0x1301, 130, 17);
    check_riku_hp(0x0412, 0x1301, 130, 2);

    wr16((u64)enemy + 4, 300);
    wr16((u64)level, 142);
    check_riku_hp(0x1206, 0xab, 130, 426);
    check_riku_hp(0x1104, 0x42, 130, 426);
    check_riku_hp(0x1104, 0x55, 130, 426);
    rmc_config_publish("gameplay", "tutorial_fight", 0);
    check_riku_hp(0x1206, 0xab, 130, 426);
    check_riku_hp(0x1104, 0x42, 130, 426);
    check_riku_hp(0x1104, 0x55, 130, 426);
    check_riku_hp(0x1104, 0x19, 130, 2);
    check_riku_hp(0x1104, 0x42, 131, 2);
    check_riku_hp(0x1106, 0x42, 130, 2);
    check_riku_hp(0x1206, 0xab, 131, 2);
    check_riku_hp(0x1206, 0xac, 130, 2);
    check_riku_hp(0x1106, 0xab, 130, 2);
}
static void test_camp_draw(void) {
    u8 task[32]={0},manager[40]={0};
    const u32 groups[]={1,3,2,0};
    for (int i=0;i<4;i++) {
        wr32((u64)draw_nodes[i]+0x14,groups[i]);
        wr32((u64)draw_nodes[i]+0xc,i==3?0:i+2);
    }
    wr64((u64)task+0x18,(u64)manager);
    wr64((u64)manager+0x18,(u64)draw_nodes[0]);
    orig_draw_pass=stub;
    draw_pass((u64)task,0,0,0);
    assert(rd64((u64)manager+0x18)==(u64)draw_nodes[0] && rd32((u64)draw_nodes[1]+0xc)==3);
    clean_camp_frame=1;
    draw_pass((u64)task,0,0,0);
    clean_camp_frame=0;
    assert(rd64((u64)manager+0x18)==(u64)draw_nodes[1] && rd32((u64)draw_nodes[1]+0xc)==4);
}
int main(void) {
    char err[128];
    assert(rmc_config_load(NULL, err, sizeof err));
    menu_path();
    test_names();
    test_riku_hp();
    test_camp_draw();
    puts("Native settings routes, field and save-point pickers, persistence errors, message control codes and Riku HP (intro, Olympus and Hollow Bastion) "
         "passed");
    if (!RMC_TWO_LOOKS) puts("Axel: the Character page's fourth row, its Keyblade / Chakrams switch, the title artwork rule and the name in texts passed");
    return 0;
}
