#define _POSIX_C_SOURCE 200809L
#include "logo.c"
#include <assert.h>
#include <sys/stat.h>
#include <unistd.h>

static int hide=1, credit_hooks;
static u64 layout_ptr, menu_ptr;
static int screen_setting, packs[4] = {1, 1, 1, 0}, writes, fail_write;
static char *(*hook)(char *, const char *);
const wchar_t *rmc_folder;

int look_available(int target) { return target >= 0 && target < 4 && packs[target]; }
int rmc_int(const char *section, const char *key)
{
    assert(!strcmp(section, "display"));
    if (!strcmp(key,"title_credit")) return hide;
    assert(!strcmp(key, "title_screen"));
    return screen_setting;
}
int settings_store(const char *section, const char *key, int v)
{
    assert(!strcmp(section, "display") && !strcmp(key, "title_screen"));
    if (fail_write) return 0;
    screen_setting = v;
    ++writes;
    return 1;
}

static char *stock(char *out, const char *name)
{
    sprintf(out, "menu/us/%s", name);
    return out;
}
void rmc_hook(unsigned id, void *fn, void **original)
{
    if (id==0x11a2f0) { ++credit_hooks; return; }
    if (id==0x2b4590 || id==0x1948c0) return;
    assert(id == 0x2e3f20);
    hook = fn;
    *original = stock;
}

void rmc_fail(const char *message) { fprintf(stderr,"%s\n",message); abort(); }
unsigned char *rmc_site(unsigned id) {
    if (id==0xb1d5d0) return (void *)&layout_ptr;
    if (id==0xb1d5d8) return (void *)&menu_ptr;
    assert(id==0x19701a || id==0x197033);
    return (void *)(uintptr_t)id;
}
static u64 passthrough(u64 a,u64 b,u64 c,u64 d) { (void)b;(void)c;(void)d; return a; }
static void test_layout(void) {
    static u8 obj[256],lay[80000],offsets[32],group[20],props[5*24],active[5*0x1a0];
    u64 l=(u64)obj+0x50;
    layout_original=passthrough; layout_ptr=(u64)obj;
    wr32(layout_ptr+0x40,26);wr64(layout_ptr+0x48,1000);
    wr32(l+0x38,105);wr64(l+0x10,(u64)lay);wr64(l+0x30,(u64)offsets);
    wr64(l+0x28,(u64)group);wr16((u64)group+2,5);
    wr64(l+0x20,(u64)props);
    wr32((u64)props,4);wr32((u64)props+24,7);wr32((u64)props+48,3);wr32((u64)props+72,5);wr32((u64)props+96,6);
    wr64(l+0x58,(u64)active);wr32(l+0x60,5);wr32((u64)lay+79092,0x47303954);
    wr32((u64)lay+12,200);wr32((u64)lay+20,400);
    title_depth=1;
    packs[3]=1;
    for (int s=0;s<3;s++) {
        screen_setting=s;
        lay[79096+136*(1+s)]=10+s;                     /* the screen's logo geometry is copied in */
        assert(draw_layout(l,0,0,0)==l && lay[292]==10+s);
        assert(rd64((u64)active+0x60)==1000+256u*(s ? 11+s : 4));
        assert(rd64((u64)active+0x200)==1000+256u*(14+s));
        assert(rd64((u64)active+2*0x1a0+0x60)==1000+256u*(17+3*s));   /* the boot sketches follow the screen too */
        assert(rd64((u64)active+3*0x1a0+0x60)==1000+256u*(18+3*s));
        assert(rd64((u64)active+4*0x1a0+0x60)==1000+256u*(19+3*s));
    }
    packs[3]=0; screen_setting=2;                      /* AXEL without his pack: ROXAS */
    assert(draw_layout(l,0,0,0)==l && rd64((u64)active+0x60)==1000+256u*4 && rd64((u64)active+0x200)==1000+256u*14 &&
           rd64((u64)active+2*0x1a0+0x60)==1000+256u*17 && rd64((u64)active+3*0x1a0+0x60)==1000+256u*18 &&
           rd64((u64)active+4*0x1a0+0x60)==1000+256u*19);
    wr32(layout_ptr+0x40,9); wr64((u64)active+0x60,7); /* the plain title layout: untouched */
    assert(draw_layout(l,0,0,0)==l && rd64((u64)active+0x60)==7);
    title_depth=0; screen_setting=0;
}
static void test_credit(void) {
    u8 seq[64]={0},table[39*44+16*20]={0};
    u64 parts=(u64)table+39*44;
    wr64((u64)seq+8,(u64)table);
    const unsigned ids[]={28,27,20,21};
    for (unsigned i=0;i<4;i++) wr32(parts+(8+i)*20+16,ids[i]);
    for (int site=0;site<2;site++) for (int i=0;i<16;i++) {
        wr64((u64)seq+0x28,parts+i*20);
        unsigned n=i==8 ? 8 : 4;
        title_depth=0;
        assert(credit_count(batch_end[site],(u64)seq,n)==n);
        title_depth=1;
        assert(credit_count(batch_end[site],(u64)seq,n)==(i==8 || i==10 || i==11 ? 0 : n));
        assert(credit_count(0,(u64)seq,n)==n);
    }
    title_depth=0;
}
static void write_magic(const char *path, const char *magic)
{
    FILE *f = fopen(path, "wb");
    assert(f && fwrite(magic, 1, 4, f) == 4 && !fclose(f));
}
/* a 26-texture screens layout (BAR + IMGZ, 64-byte IMGD headers): bad 1 = a 32-bit picture in slot 12 (1,088 bytes, the native
 * slot 4 has 320), 2 = slot 13 of another format, same size, 3 = a logo in slot 15 bigger than slot 7 */
static void write_screens(const char *path, int bad)
{
    static unsigned char b[64 + 16 + 8 * 26 + 26 * 1100];
    memset(b, 0, sizeof b);
    memcpy(b, "BAR\1", 4);
    unsigned imgz = 64, at = 16 + 8 * 26;
    memcpy(b + 40, &imgz, 4);
    unsigned char *z = b + imgz;
    memcpy(z, "IMGZ", 4);
    z[12] = 26;
    for (int t = 0; t < 26; ++t) {
        int picture = t == 4 || t == 12 || t == 13;
        unsigned len = picture ? 320 : 256;
        if (bad == 1 && t == 12) len = 1088;
        if (bad == 3 && t == 15) len = 512;
        memcpy(z + 16 + 8 * t, &at, 4);
        memcpy(z + 20 + 8 * t, &len, 4);
        memcpy(z + at, "IMGD", 4);
        unsigned pixels = len - 64;
        memcpy(z + at + 12, &pixels, 4);
        z[at + 0x30] = picture ? 5 : 3;
        if (bad == 2 && t == 13) z[at + 0x30] = 3;
        at += len;
    }
    memcpy(z + at, "T90L", 4);
    FILE *f = fopen(path, "wb");
    assert(f && fwrite(b, 1, imgz + at + 4, f) == imgz + at + 4 && !fclose(f));
}
int main(void)
{
    char root[1024], path[64], out[128];
    char cwd[1024];
    assert(getcwd(cwd,sizeof cwd));
    assert(snprintf(root,sizeof root,"%s/rmc-logo-XXXXXX",getenv("TMPDIR") ? getenv("TMPDIR") : cwd)<(int)sizeof root);
    wchar_t wide[1024];
    assert(mkdtemp(root) && mbstowcs(wide, root, 1024) != (size_t)-1 && !chdir(root));
    rmc_folder = wide;
    hide=0;logo_plan();assert(!credit_hooks);
    hide=1;logo_plan();assert(credit_hooks==1);
    test_credit();test_layout();
    /* the cycle: ROXAS -> XION -> AXEL -> ROXAS, skipping a screen whose pack is missing; the choice is stored */
    packs[3]=1; screen_setting=0;
    assert(title_screen_cycle()==1 && title_screen_cycle()==2 && title_screen_cycle()==0 && writes==3);
    packs[3]=0;
    assert(title_screen_cycle()==1 && title_screen_cycle()==0);
    packs[1]=0; assert(title_screen_available(1)); packs[1]=1;      /* only the hooded pack: XION is still offered */
    packs[1]=0; packs[2]=0; screen_setting=1;
    assert(title_screen_next(0)==0);
    assert(title_screen_cycle()==0 && screen_setting==1 && writes==5);
    packs[1]=packs[2]=1;
    assert(title_screen()==1);
    fail_write=1;
    assert(title_screen_cycle()==1 && screen_setting==1 && writes==5);
    fail_write=0;
    screen_setting=2; assert(title_screen()==0);       /* stored AXEL, pack gone: ROXAS */
    screen_setting=7; assert(title_screen()==0);
    /* New Game: Xion modes -> XION, Axel Won't Cry -> AXEL, Critical / LTN leave it */
    screen_setting=0; packs[3]=1;
    packs[3]=0; screen_setting=1;

    /* title.2ld -> the chosen screen's alias only when it is complete */
    screen_setting = 1;
    assert(hook(out, "title.2ld") == out && !strcmp(out, "menu/us/title.2ld"));
    const char *dirs[] = {"menu", "menu/us", "remastered", "remastered/menu", "remastered/menu/us",
                          "remastered/menu/us/rmc12.2ld", "remastered/menu/us/rmc34.2ld"};
    for (size_t i = 0; i < sizeof dirs / sizeof *dirs; ++i) assert(!mkdir(dirs[i], 0700));
    write_magic("menu/us/rmc12.2ld", "BAR\1");
    for (int i = 0; i < 12; ++i) {
        snprintf(path, sizeof path, "remastered/menu/us/rmc12.2ld/-%d.png", i);
        assert(!strcmp(hook(out, "title.2ld"), "menu/us/title.2ld"));
        write_magic(path, "\211PNG");
    }
    assert(!strcmp(hook(out, "title.2ld"), "menu/us/rmc12.2ld"));
    screen_setting = 0;                                /* ROXAS: rmc01 is not there: the installed title */
    assert(!strcmp(hook(out, "title.2ld"), "menu/us/title.2ld"));
    packs[3] = 1; screen_setting = 2;
    write_magic("menu/us/rmc34.2ld", "BAR\1");
    for (int i = 0; i < 12; ++i) {
        snprintf(path, sizeof path, "remastered/menu/us/rmc34.2ld/-%d.png", i);
        write_magic(path, "\211PNG");
    }
    assert(!strcmp(hook(out, "title.2ld"), "menu/us/rmc34.2ld"));
    assert(!strcmp(hook(out, "titlejf.2ld"), "menu/us/titlejf.2ld"));
    assert(!strcmp(hook(out, "other.2ld"), "menu/us/other.2ld"));
    /* the screens layout wins over the aliases, for every screen */
    assert(!mkdir("remastered/menu/us/rmcsc.2ld",0700));
    write_screens("menu/us/rmcsc.2ld",0);
    for (int i=0;i<26;i++) {
        snprintf(path,sizeof path,"remastered/menu/us/rmcsc.2ld/-%d.png",i);
        write_magic(path,"\211PNG");
    }
    for (int s=0;s<3;s++) { screen_setting=s; assert(!strcmp(hook(out,"title.2ld"),"menu/us/rmcsc.2ld")); }
    /* A 32-bit picture (bigger than the native slot 4) in slot 12 / 13, or a logo unlike slot 7: the aliases take over */
    for (int bad=1;bad<=3;bad++) {
        write_screens("menu/us/rmcsc.2ld",bad);
        screen_setting=2; assert(!strcmp(hook(out,"title.2ld"),"menu/us/rmc34.2ld"));
        screen_setting=1; assert(!strcmp(hook(out,"title.2ld"),"menu/us/rmc12.2ld"));
    }
    write_magic("menu/us/rmcsc.2ld","BAR\1");                    /* a bare header is no layout either */
    screen_setting=2; assert(!strcmp(hook(out,"title.2ld"),"menu/us/rmc34.2ld"));
    write_screens("menu/us/rmcsc.2ld",0);
    screen_setting=2; assert(!strcmp(hook(out,"title.2ld"),"menu/us/rmcsc.2ld"));
    { FILE *f=fopen("menu/us/rmcsc.2ld","rb"); char why[160]; assert(f && title_screens_check(f,why,sizeof why)); fclose(f); }
    write_screens("menu/us/rmcsc.2ld",1);
    { FILE *f=fopen("menu/us/rmcsc.2ld","rb"); char why[160]; assert(f && !title_screens_check(f,why,sizeof why) && strstr(why,"texture 12 is 1088 bytes, its native slot 4 is 320")); fclose(f); }
    for (int i=0;i<26;i++) {
        snprintf(path,sizeof path,"remastered/menu/us/rmcsc.2ld/-%d.png",i);
        assert(!unlink(path));
    }
    assert(!unlink("menu/us/rmcsc.2ld") && !rmdir("remastered/menu/us/rmcsc.2ld"));
    for (int i = 0; i < 12; ++i) {
        snprintf(path, sizeof path, "remastered/menu/us/rmc12.2ld/-%d.png", i); assert(!unlink(path));
        snprintf(path, sizeof path, "remastered/menu/us/rmc34.2ld/-%d.png", i); assert(!unlink(path));
    }
    assert(!unlink("menu/us/rmc12.2ld") && !unlink("menu/us/rmc34.2ld"));
    for (size_t i = sizeof dirs / sizeof *dirs; i > 0; --i) assert(!rmdir(dirs[i - 1]));
    assert(!chdir("/") && !rmdir(root));
    puts("Title screens: R3 cycle with missing packs skipped, New Game follow, screens layout and per-screen aliases, live rebinding passed.");
}
