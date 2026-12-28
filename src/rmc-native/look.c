#include "look.h"
#include "tweaks_game.h"
#include "settings.h"
#include "campaign.h"
#include <stdatomic.h>
#include <stdarg.h>
#include <wchar.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <share.h>
#define ci_equal(a,b) (!_stricmp(a,b))
#else
#include <strings.h>
#define ci_equal(a,b) (!strcasecmp(a,b))
#endif

#define N(a) (sizeof(a)/sizeof(*(a)))
static const char *const packs[] = {"roxas","xion","xion-hooded","axel","roxas-hd"};
enum { LOOKS=5, AXEL=3, ROXAS_HD=4 };
/* 0 Roxas's own battle voice, 1 Xion's (both costumes share it), 2 Axel's. */
static int voice_set(int look) {return look==AXEL ? 2 : look==1 || look==2;}
static const struct { const char *stem; int face; } forms[] = {
    {"P_EX100",36},{"P_EX100_BTLF",47},{"P_EX100_MAGF",38},{"P_EX100_KH1F",47},
    {"P_EX100_TRIF",5},{"P_EX100_ULTF",41},{"P_EX100_HTLF",3},{"P_EX101",36},
    {"P_EX101_BTLF",47},{"P_EX110_BTLF",0},{"P_EX121",36},{"P_EX100_WI",36},
    {"P_EX100_WI_MAGF",38},{"P_EX100_WI_KH1F",45},{"P_EX100_WI_ULTF",41},
    {"H_EX500",-1},{"P_EX110",-1},{"P_EX110_NPC_PAJAMAS",-1},{"H_EX510",-1},{"H_EX510_PAJAMAS",-1},
    {"P_EX120",-1},{"P_EX120_NPC_RED",-1},{"P_EX120_NPC_GREEN",-1},{"P_EX120_NPC_BLUE",-1}
};
enum { HIGH_SORA=15, THEATER_FIRST=20 };
/* face: the HD slot of the HUD face sheet, the LAST texture of the form's remastered folder in the player's files.
 * P_EX100_WI_KH1F's is slot 45 (46 textures; -39 is a 128x128 effect texture).  A pack made before that was known has its
 * sheet at -39 only: it stays complete (tools/package.py no longer installs that -39 over the effect texture; the form then
 * shows the stock HUD face). */
static int legacy_face(size_t i) {return !strcmp(forms[i].stem,"P_EX100_WI_KH1F") ? 39 : -1;}
static const char *const shop_faces[]={
    "menu/shopface/p_ex100.bin","menu/shopface/p_ex101.bin","menu/shopface/p_ex100_wi.bin"
};
static const char *const banks[] = {
#include "look_voice.inc"
};
static int ready[LOOKS], preference=-1, finishing, last_voice, gauge_pending, high_scene, scene_look;
static int save_room=-1;
static float save_position[3];
static int save_position_valid;
static _Atomic int bank_id[4], bank_dirty[4];
static _Atomic int bank_retired[4];
struct scd { int size; _Alignas(16) u8 data[]; };
static _Atomic(struct scd *) bank_cache[3][N(banks)];
static Fn4 face_original,shop_original,enqueue_original, bank_original, resource_original, release_original, end_original[2], preload_original, scene_end_original;
static u64 (*spawn_original)(u32,u64,float);

static int readable(u64 addr,size_t size) {
    if (!addr || addr>UINTPTR_MAX-size) return 0;
#ifdef _WIN32
    MEMORY_BASIC_INFORMATION mem;
    if (!VirtualQuery((const void *)addr,&mem,sizeof mem) || mem.State!=MEM_COMMIT ||
        mem.Protect & (PAGE_GUARD|PAGE_NOACCESS)) return 0;
    return addr+size<=(uintptr_t)mem.BaseAddress+mem.RegionSize;
#else
    return 1;
#endif
}

static FILE *open_asset(int target,const char *key) {
    if (!rmc_folder) return NULL;
    wchar_t path[1024];
    int n=swprintf(path,N(path),L"%ls/dll/rmc/looks/%hs/%hs",rmc_folder,packs[target],key);
    if (n<0 || (size_t)n>=N(path)) return NULL;
#ifdef _WIN32
    return _wfsopen(path,L"rb",_SH_DENYWR);
#else
    char host[4096];
    return wcstombs(host,path,sizeof host)<sizeof host ? fopen(host,"rb") : NULL;
#endif
}
/* The format the game's own DDS reader f_118a90 (0x140118b8e..0x140118e32) gives a header, by exact match of its pixel
 * format (+0x4c: size, flags, FourCC, RGBBitCount, R/G/B/A masks): 87 B8G8R8A8, 77 BC3 (DXT5/DXT4), 74 BC2 (DXT3/DXT2), 71 BC1
 * (DXT1) with bit count and masks 0; -1 for the four 16/24-bit layouts it declines without a texture; 0 for anything else: the
 * texture is then created with DXGI_FORMAT_UNKNOWN, D3D12 refuses it and the game writes through the null resource (f_10ad60).
 * Older KH3 look packs (Pillow: DXT5 with bit count 32) are all 0: switching to Xion / Axel / HD Roxas then
 * crashed (the phone's save-menu crash; PC 1.2.6 the same).  Same rows as the port's kh_dds_game_format. */
int look_dds_game_format(const unsigned char *b,size_t n) {
    if (n<128 || memcmp(b,"DDS ",4)) return -2;
    u32 v[8];
    memcpy(v,b+0x4c,sizeof v);      /* size flags fourcc bits r g b a */
    if (v[0]!=32) return 0;
    if (v[1]==0x41 && !v[2] && v[3]==32 && v[4]==0xff0000 && v[5]==0xff00 && v[6]==0xff && v[7]==0xff000000u) return 87;
    if (v[1]==4 && !v[3] && !v[4] && !v[5] && !v[6] && !v[7]) {
        if (!memcmp(b+0x54,"DXT5",4) || !memcmp(b+0x54,"DXT4",4)) return 77;
        if (!memcmp(b+0x54,"DXT3",4) || !memcmp(b+0x54,"DXT2",4)) return 74;
        if (!memcmp(b+0x54,"DXT1",4)) return 71;
    }
    if (v[1]==0x41 && !v[2] && v[3]==16 && ((v[4]==0xf00 && v[5]==0xf0 && v[6]==0xf && v[7]==0xf000) ||
                                            (v[4]==0x7c00 && v[5]==0x3e0 && v[6]==0x1f && v[7]==0x8000))) return -1;
    if (v[1]==0x40 && !v[2] && !v[7] && ((v[3]==24 && v[4]==0xff0000 && v[5]==0xff00 && v[6]==0xff) ||
                                         (v[3]==16 && v[4]==0xf800 && v[5]==0x7e0 && v[6]==0x1f))) return -1;
    return 0;
}
static int asset_header(int target,const char *key,const char *signature,size_t length) {
    FILE *f=open_asset(target,key);
    if (!f) return 0;
    u8 header[128];
    size_t want=!memcmp(signature,"DDS ",4) ? 128 : 20;
    int ok=fread(header,1,want,f)==want && !memcmp(header,signature,length);
    if (ok && !memcmp(signature,"SEDB",4)) {
        ok=!fseek(f,0,SEEK_END) && ftell(f)==(long)rd32((uintptr_t)header+16);
    }
    if (ok && want==128 && !look_dds_game_format(header,want)) {
        fprintf(stderr,"RMC: look-pack-dds-unreadable: dll/rmc/looks/%s/%s: the game's DDS reader cannot take its header (DXT with a "
                "nonzero bit count / masks?); the %s look is turned off until the pack is rebuilt\n",packs[target],key,packs[target]);
        ok=0;
    }
    fclose(f);
    return ok;
}
/* the HD sheets of a body: remastered/obj/<stem>.mdlx/-0.dds .. (the pack holds them for every body it has; none = the body
 * keeps its embedded textures).  Each one present must be readable by the game. */
static int body_sheets_ok(int target,const char *stem) {
    char key[128];
    for (int i=0;i<64;i++) {
        snprintf(key,sizeof key,"remastered/obj/%s.mdlx/-%d.dds",stem,i);
        FILE *f=open_asset(target,key);
        if (!f) return 1;
        fclose(f);
        if (!asset_header(target,key,"DDS ",4)) return 0;
    }
    return 1;
}

static int inspect_pack(int target) {
    char key[128];
    for (size_t i=0;i<THEATER_FIRST;++i) {
        if (!target && i!=HIGH_SORA) continue;
        if (target==AXEL && i>HIGH_SORA) continue;   /* the Axel pack's story rigs are optional */
        snprintf(key,sizeof key,"obj/%s.mdlx",forms[i].stem);
        if (!asset_header(target,key,"BAR\1",4)) return 0;
        if (target && !body_sheets_ok(target,forms[i].stem)) return 0;
        if (forms[i].face<0) continue;
        snprintf(key,sizeof key,"obj/%s.a.us",forms[i].stem);
        if (!asset_header(target,key,"BAR\1",4)) return 0;
        snprintf(key,sizeof key,"remastered/obj/%s.a.us/-%d.dds",forms[i].stem,forms[i].face);
        if (!asset_header(target,key,"DDS ",4)) {
            if (legacy_face(i)<0) return 0;
            snprintf(key,sizeof key,"remastered/obj/%s.a.us/-%d.dds",forms[i].stem,legacy_face(i));
            if (!asset_header(target,key,"DDS ",4)) return 0;
        }
    }
    if (!target) {
        for (int i=0;i<3;i++) {
            snprintf(key,sizeof key,"remastered/obj/H_EX500.mdlx/-%d.dds",i);
            if (!asset_header(0,key,"DDS ",4)) return 0;
        }
    } else if (target!=ROXAS_HD) {
        for (size_t i=0;i<N(banks);++i)
            if (!asset_header(target,banks[i],"SEDBSSCF",8)) return 0;
        for (size_t i=0;i<N(shop_faces);++i) {
            snprintf(key,sizeof key,"remastered/%s/-0.dds",shop_faces[i]);
            if (!asset_header(target,shop_faces[i],"BAR\1",4) || !asset_header(target,key,"DDS ",4)) return 0;
        }
    }
    return 1;
}
int look_available(int target) {
    return target==0 || (target>0 && target<(RMC_TWO_LOOKS ? 2 : LOOKS) && ready[target]);
}
/* The mode default: Xion in the Xion modes, Axel in Axel Won't Cry, each only with its pack. */
int look_current(void) {
    if (preference>=0) return preference;
    int stored=campaign_saved_look();
    if (stored<0) stored=campaign_axel() ? AXEL : campaign_mode() ? 1 : 0;
    if (look_available(stored)) return stored;
    /* Keep Xion when only the other costume is installed. Leave the save untouched. */
    if (stored==1 && look_available(2)) return 2;
    if (stored==2 && look_available(1)) return 1;
    return 0;
}

/* ---- the Axel look's optional chakram set: dll/rmc/looks/axel/weapons/chakram/obj/W_EX010*.mdlx (101 drop-in keyblade files
 * cut from KH2's B_EX110, Axel's weapon set) stand for the game's obj/<same name>.mdlx while Axel wears them; [character]
 * axel_weapon=1.  The game reads its keyblades itself; an opened weapon resource (+8 its object entry, +16 the model BAR) gets
 * the chakram BAR here, as a look body does, and the player's two weapon objects are rebound when the look or the setting
 * changes.  HD: the game finds remastered/dll/rmc/looks/axel/weapons/chakram/obj/<name>.mdlx/-0.dds (the one texture). */
static int weapon_ready, chakrams, weapon_dirty;
int look_weapon_ready(void) {return weapon_ready;}
int look_weapon(void) {return chakrams;}
static int weapon_stem(u64 resource,char stem[33]) {
    u64 row=rd64(resource+8);
    if (!readable(row,40)) return 0;
    memcpy(stem,(void *)(row+8),32);
    stem[32]=0;
    return !strncmp(stem,"W_EX010",7);
}
static int weapon_file(const char *stem) {
    char key[96];
    snprintf(key,sizeof key,"weapons/chakram/obj/%s.mdlx",stem);
    return asset_header(AXEL,key,"BAR\1",4);
}
static int weapon_wanted(const char *stem) {
    return weapon_ready && chakrams && look_current()==AXEL && weapon_file(stem);
}
struct weapon_bar {char stem[33]; u64 bar;};
static struct weapon_bar weapon_bars[128];

void look_shopface(char *path,size_t cap) {
    int target=look_current();
    if (!target || target==ROXAS_HD || !path) return;
    for (size_t i=0;i<N(shop_faces);i++) if (ci_equal(path,shop_faces[i])) {
        char alias[128];
        int n=snprintf(alias,sizeof alias,"dll/rmc/looks/%s/%s",packs[target],shop_faces[i]);
        if (n>0 && (size_t)n<sizeof alias && (size_t)n<cap) memcpy(path,alias,n+1);
        return;
    }
}
static u64 stock_shopface(u64 id,u64 out,u64 c,u64 d) {
    u64 result=shop_original(id,out,c,d);
    look_shopface((char *)out,260);
    return result;
}

static u64 player(void) {
    if (rd8(data_at(0x717008))==0xff) return 0;
    u64 actor=rd64(data_at(0x2a11100));
    if (!readable(actor,0xb00)) return 0;
    u64 sheet=rd64(actor+0x5c0),first=data_at(0x2a17290);
    return sheet>=first && sheet-first<80*0x278 && (sheet-first)%0x278==0 && (s32)rd32(sheet)>0?actor:0;
}
static u64 nearest_point(void) {
    u64 actor=player();
    if (!actor) return 0;
    u64 obj=rd64(data_at(0x2a171c8));
    for (int n=0;n<512 && readable(obj,0xb00);++n) {
        u32 entry=rd32(obj+8);
        u64 row=entry>>31?call4(0x4ad270,entry,0,0,0):0;
        if (readable(row,40) && !memcmp((void *)(row+8),"SAVE_POINT",11)) {
            float p[3],q[3];
            memcpy(p,(void *)(actor+0x670),sizeof p);
            memcpy(q,(void *)(obj+0x670),sizeof q);
            float x=p[0]-q[0],y=p[1]-q[1],z=p[2]-q[2];
            if (x*x+y*y+z*z<=60.f*60.f) return obj;
        }
        u32 next=rd32(obj+0xa90);
        if (!(next>>31)) break;
        obj=call4(0x4ad270,next,0,0,0);
    }
    return 0;
}
void look_save_open(void) {
    u64 actor=player();
    save_position_valid=actor!=0;
    save_room=rd16(data_at(0x717008));
    if (actor) memcpy(save_position,(void *)(actor+0x670),sizeof save_position);
}
static int at_save_point(u64 actor) {
    if (save_room!=rd16(data_at(0x717008))) return 0;
    if (!save_position_valid) return nearest_point()!=0;
    float pos[3];
    memcpy(pos,(void *)(actor+0x670),sizeof pos);
    int same=1;
    for (int i=0;i<3;i++) {
        float delta=pos[i]-save_position[i];
        same &= delta>-1.f && delta<1.f;
    }
    return same || nearest_point()!=0;
}

/* The native high-level reader appends the resource handle to BAR+12. Keep
 * each registered buffer alive for the life of the plugin. */
static u64 bars[LOOKS][N(forms)][2];
static int valid_bar(u64 bar,int size,int face) {
    if (size<16 || memcmp((void *)bar,"BAR",3) || (rd8(bar+3)&15)!=1) return 0;
    u32 count=rd32(bar+4);
    if (!count || count>((unsigned)size-16)/16) return 0;
    int primary=0,secondary=0;
    for (u32 i=0;i<count;i++) {
        u64 row=bar+16+16*i;
        u32 off=rd32(row+8),len=rd32(row+12);
        if (!len) continue;
        if (off<16+count*16 || off%4 || off>(unsigned)size || len>(unsigned)size-off) return 0;
        primary |= rd16(row)==(face?24:4);
        secondary |= rd16(row)==(face?25:7);
    }
    return primary && secondary;
}
static void look_note(const char *format,...);
static int instance_room(u64 model,u64 allocator,u64 actor);
static u64 get_bar(int target,int index,int face,u64 native) {
    u64 *entry=&bars[target][index][face];
    if (*entry) return *entry==UINT64_MAX?0:*entry;
    char key[112],member[64];
    snprintf(member,sizeof member,"obj/%s.%s",forms[index].stem,face?"a.us":"mdlx");
    snprintf(key,sizeof key,"dll/rmc/looks/%s/%s",packs[target],member);
    if (strnlen((const char *)data_at(0x2bd4340),260)+strlen(key)+2>260) return 0;
    FILE *file=open_asset(target,member);
    if (!file) return 0;
    int size=(int)call4(0x3a09b0,key,0,0,0);
    if (size<16 || size>16*1024*1024 || fseek(file,0,SEEK_END) || ftell(file)!=size) {
        fclose(file);
        return 0;
    }
    void *mem=malloc((size_t)size+127);
    if (!mem) { fclose(file); return 0; }
    u64 bar=((uintptr_t)mem+127)&~(uintptr_t)127;
    /* BAR members carry 32-bit game handles. A full segment table cannot
     * represent an arbitrary process-heap allocation. */
    u64 end=bar+(u32)size-1;
    if (call4(0x4ad270,call4(0x4ad240,bar,0,0,0),0,0,0)!=bar ||
        call4(0x4ad270,call4(0x4ad240,end,0,0,0),0,0,0)!=end) {
        fclose(file);free(mem);return 0;
    }
    rewind(file);
    if (fread((void *)bar,1,size,file)!=(size_t)size || !valid_bar(bar,size,face)) {
        fclose(file);free(mem);*entry=UINT64_MAX;return 0;
    }
    /* Keep the installed member locked against writes across the game's
     * size-less read. Its high-level loader installs the HD handle in BAR+12. */
    look_note("read %s size=%d",key,size);
    int result=(int)call4(0x3f9850,key,bar,0,0);
    fclose(file);
    look_note("registered %s result=%d",key,result);
    if (result!=size || !valid_bar(bar,size,face)) {
        /* A failed HD registration can retain the address until shutdown. */
        *entry=UINT64_MAX;
        return 0;
    }
    wr8(bar+3,(rd8(bar+3)&63)|(rd8(native+3)&192));
    call4(0x3a64f0,bar,0,0,0);
    call4(0x3a6840,bar,0,0,0);
    *entry=bar;
    return bar;
}

/* The chakram model of a keyblade file, read and registered as get_bar does for a look body (kept for the plugin's life). */
static u64 get_weapon_bar(const char *stem,u64 native) {
    struct weapon_bar *w=weapon_bars;
    while (w<weapon_bars+N(weapon_bars) && w->stem[0] && strcmp(w->stem,stem)) ++w;
    if (w==weapon_bars+N(weapon_bars)) return 0;
    if (w->stem[0]) return w->bar==UINT64_MAX?0:w->bar;
    snprintf(w->stem,sizeof w->stem,"%s",stem);
    w->bar=UINT64_MAX;
    char key[128],member[96];
    snprintf(member,sizeof member,"weapons/chakram/obj/%s.mdlx",stem);
    snprintf(key,sizeof key,"dll/rmc/looks/%s/%s",packs[AXEL],member);
    if (strnlen((const char *)data_at(0x2bd4340),260)+strlen(key)+2>260) return 0;
    FILE *file=open_asset(AXEL,member);
    if (!file) return 0;
    int size=(int)call4(0x3a09b0,key,0,0,0);
    if (size<16 || size>16*1024*1024 || fseek(file,0,SEEK_END) || ftell(file)!=size) {fclose(file);return 0;}
    void *mem=malloc((size_t)size+127);
    if (!mem) {fclose(file);return 0;}
    u64 bar=((uintptr_t)mem+127)&~(uintptr_t)127,end=bar+(u32)size-1;
    if (call4(0x4ad270,call4(0x4ad240,bar,0,0,0),0,0,0)!=bar ||
        call4(0x4ad270,call4(0x4ad240,end,0,0,0),0,0,0)!=end) {fclose(file);free(mem);return 0;}
    rewind(file);
    if (fread((void *)bar,1,size,file)!=(size_t)size || !valid_bar(bar,size,0)) {fclose(file);free(mem);return 0;}
    int result=(int)call4(0x3f9850,key,bar,0,0);
    fclose(file);
    if (result!=size || !valid_bar(bar,size,0)) return 0;
    wr8(bar+3,(rd8(bar+3)&63)|(rd8(native+3)&192));
    call4(0x3a64f0,bar,0,0,0);
    call4(0x3a6840,bar,0,0,0);
    w->bar=bar;
    return bar;
}
/* NMC's Holo-Mission companion Xion (N_PO010_BTL / N_PO010_RTN: one model on her own 62-bone rig) wears the Xion pack's
 * HD body -- dll/rmc/looks/xion/obj/<stem>.mdlx, HD sheets remastered/dll/rmc/looks/xion/obj/<stem>.mdlx/-0..-11.dds -- whenever
 * that pack is complete and holds both, whatever the look or the campaign mode (the companion and the playable Xion match).  Only
 * the model BAR is replaced: her motions (.mset), voice/effects (.a.us), AI program and collision (kept inside the pack file) and
 * her keyblade object N_PO010_SIT_RTN stay NMC's.  Read and registered as get_bar does, kept for the plugin's life. */
static const char *const companions[]={"N_PO010_BTL","N_PO010_RTN"};
static int companion_ready[N(companions)];
static u64 companion_bars[N(companions)];
static int companion_files(size_t i) {
    char key[96];
    snprintf(key,sizeof key,"remastered/obj/%s.mdlx/-0.dds",companions[i]);
    if (!asset_header(1,key,"DDS ",4)) return 0;
    snprintf(key,sizeof key,"obj/%s.mdlx",companions[i]);
    return asset_header(1,key,"BAR\1",4);
}
static int companion_index(u64 resource) {
    u64 row=rd64(resource+8);
    if (!readable(row,40)) return -1;
    for (size_t i=0;i<N(companions);++i) if (!strncmp((const char *)(row+8),companions[i],32)) return (int)i;
    return -1;
}
static u64 get_companion_bar(size_t i,u64 native) {
    u64 *entry=&companion_bars[i];
    if (*entry) return *entry==UINT64_MAX?0:*entry;
    *entry=UINT64_MAX;
    char key[128],member[64];
    snprintf(member,sizeof member,"obj/%s.mdlx",companions[i]);
    snprintf(key,sizeof key,"dll/rmc/looks/%s/%s",packs[1],member);
    if (strnlen((const char *)data_at(0x2bd4340),260)+strlen(key)+2>260) return 0;
    FILE *file=open_asset(1,member);
    if (!file) return 0;
    int size=(int)call4(0x3a09b0,key,0,0,0);
    if (size<16 || size>16*1024*1024 || fseek(file,0,SEEK_END) || ftell(file)!=size) {fclose(file);return 0;}
    void *mem=malloc((size_t)size+127);
    if (!mem) {fclose(file);return 0;}
    u64 bar=((uintptr_t)mem+127)&~(uintptr_t)127,end=bar+(u32)size-1;
    if (call4(0x4ad270,call4(0x4ad240,bar,0,0,0),0,0,0)!=bar ||
        call4(0x4ad270,call4(0x4ad240,end,0,0,0),0,0,0)!=end) {fclose(file);free(mem);return 0;}
    rewind(file);
    if (fread((void *)bar,1,size,file)!=(size_t)size || !valid_bar(bar,size,0)) {fclose(file);free(mem);return 0;}
    int result=(int)call4(0x3f9850,key,bar,0,0);
    fclose(file);
    if (result!=size || !valid_bar(bar,size,0)) return 0;
    wr8(bar+3,(rd8(bar+3)&63)|(rd8(native+3)&192));
    call4(0x3a64f0,bar,0,0,0);
    call4(0x3a6840,bar,0,0,0);
    *entry=bar;
    return bar;
}
struct resource {u64 address,body,face; struct resource *next;};
static struct resource *resources;
static struct resource **find_resource(u64 resource) {
    struct resource **p=&resources;
    while (*p && (*p)->address!=resource) p=&(*p)->next;
    return p;
}
/* High Sora in a Drive form (H_EX500_BTLF/MAGF/KH1F/TRIF/ULTF: the same 284-bone rig and model member as H_EX500, only
 * the textures differ) takes the H_EX500 row inside an event, so the look's H_EX500 (and its HD folder) stands for it. */
static int high_form(const char *stem) {
    static const char *const names[]={"H_EX500_BTLF","H_EX500_MAGF","H_EX500_KH1F","H_EX500_TRIF","H_EX500_ULTF"};
    for (size_t i=0;i<N(names);++i) if (!strncmp(stem,names[i],32)) return 1;
    return 0;
}
static int form_index(u64 resource) {
    u64 row=rd64(resource+8);
    if (!readable(row,40)) return -1;
    for (size_t i=0;i<N(forms);++i)
        if (!strncmp((char *)(row+8),forms[i].stem,32)) return (int)i;
    return high_form((const char *)(row+8)) ? HIGH_SORA : -1;
}
static int select_resource(u64 resource,int target,int i) {
    struct resource **p=find_resource(resource);
    u64 body=*p?(*p)->body:rd64(resource+16),face=*p?(*p)->face:rd64(resource+24);
    if (!body) return 0;
    if (target || i==HIGH_SORA) {
        if (!ready[target]) return 0;
        u64 next=get_bar(target,i,0,body);
        u64 next_face=face && forms[i].face>=0 ? get_bar(target,i,1,face) : face;
        if (!next || (face && !next_face)) return 0;
        if (!*p) {
            struct resource *entry=malloc(sizeof *entry);
            if (!entry) return 0;
            *entry=(struct resource){resource,body,face,NULL};
            *p=entry;
        }
        body=next;face=next_face;
    }
    wr64(resource+16,body);wr64(resource+24,face);
    return 1;
}
/* Gated by [character] scene_look, default 0): Roxas's own event rigs (P_EX110, H_EX510, pajamas) and high Sora
 * (H_EX500) follow the look in every campaign only with the setting; otherwise only in the Xion / Axel modes (campaign_mode() /
 * campaign_axel()).  The scene-roxas overlay (target 0) is never gated, and the normal body (index < HIGH_SORA) is the
 * field/battle swap, unchanged. */
static int swap_wanted(int index,int target) {
    if(index>=THEATER_FIRST){
        if(!target) return 0;
        char member[80];
        snprintf(member,sizeof member,"obj/%s.mdlx",forms[index].stem);
        return asset_header(target,member,"BAR\1",4);
    }
    if(index<HIGH_SORA) return index>=0 && target;
    if(index==HIGH_SORA) return high_scene && (target==0 || scene_look || campaign_mode() || campaign_axel());
    return target && (scene_look || campaign_mode() || campaign_axel());
}
static int select_weapon(u64 resource,const char *stem);
/* the companion's model BAR (the native one is kept for every native release, as for a look body). */
static int select_companion(u64 resource,size_t i) {
    struct resource **p=find_resource(resource);
    u64 native=*p?(*p)->body:rd64(resource+16);
    if (!native || !companion_ready[i]) return 0;
    u64 bar=get_companion_bar(i,native);
    if (!bar) return 0;
    if (!*p) {
        struct resource *entry=malloc(sizeof *entry);
        if (!entry) return 0;
        *entry=(struct resource){resource,native,rd64(resource+24),NULL};
        *p=entry;
    }
    wr64(resource+16,bar);
    return 1;
}
static u64 resource_open(u64 r,u64 b,u64 c,u64 d) {
    u64 result=resource_original(r,b,c,d);
    char stem[33];
    if (weapon_ready && rd64(r+16) && weapon_stem(r,stem)) {select_weapon(r,stem);return result;}
    int companion=companion_index(r);
    if (companion>=0) {select_companion(r,(size_t)companion);return result;}
    int index=form_index(r),target=look_current();
    if (swap_wanted(index,target)) select_resource(r,target,index);
    return result;
}
static u64 resource_end(u64 r,u64 b,u64 c,u64 d) {
    struct resource **p=find_resource(r),*entry=*p;
    if (entry) {
        wr64(r+16,entry->body);wr64(r+24,entry->face);
        *p=entry->next;free(entry);
    }
    return release_original(r,b,c,d);
}

/* 1: the resource now holds the wanted weapon BAR (or nothing had to change); 0: the chakram BAR could not be read. */
static int select_weapon(u64 resource,const char *stem) {
    struct resource **p=find_resource(resource);
    if (!weapon_wanted(stem)) {
        if (*p) {
            struct resource *entry=*p;
            wr64(resource+16,entry->body);wr64(resource+24,entry->face);
            *p=entry->next;free(entry);
        }
        return 1;
    }
    u64 native=*p?(*p)->body:rd64(resource+16);
    if (!native) return 1;
    u64 bar=get_weapon_bar(stem,native);
    if (!bar) return 0;
    if (!*p) {
        struct resource *entry=malloc(sizeof *entry);
        if (!entry) return 0;
        *entry=(struct resource){resource,native,rd64(resource+24),NULL};
        *p=entry;
    }
    wr64(resource+16,bar);
    return 1;
}
static Fn4 reopen_original[2];
/* f_3e6370 / f_3e63d0 release +16/+24/+32 through the resource heap's own lookup (f_39da10) and open the resource again: the
 * native BARs have to be back first, as at f_3e61e0 (a weapon resource is re-opened by the object constructor right after its
 * first open). */
static void restore_resource(u64 r) {
    struct resource **p=find_resource(r),*entry=*p;
    if (entry) {
        wr64(r+16,entry->body);wr64(r+24,entry->face);
        *p=entry->next;free(entry);
    }
}
static u64 reopen(u64 r,u64 b,u64 c,u64 d) {restore_resource(r);return reopen_original[0](r,b,c,d);}
static u64 reopen_entry(u64 r,u64 b,u64 c,u64 d) {restore_resource(r);return reopen_original[1](r,b,c,d);}
struct renders {u64 owner,spare[LOOKS-1];};
static struct renders idle[80];
static u64 active,active_instance,active_model,active_face;
static u64 get_face(u64 actor,u64 texture,u64 animation,u64 d) {
    if (!active_face || actor!=active || rd64(actor+0x7b0)!=active_instance || rd64(actor+0xa88)!=active_model)
        return face_original(actor,texture,animation,d);
    u64 previous=rd64(actor+0x928);
    wr64(actor+0x928,active_face);
    u64 result=face_original(actor,texture,animation,d);
    wr64(actor+0x928,previous);
    return result;
}
static int active_mode=-1;
static void retire(u64 actor) {
    if (actor==active) { active=active_instance=active_model=active_face=0; active_mode=-1; gauge_pending=0; }
    for (size_t i=0;i<N(idle);++i) if (idle[i].owner==actor) {
        for (int j=0;j<LOOKS-1;j++) if (idle[i].spare[j]) {
            u64 inst=idle[i].spare[j],mdl=rd64(inst+32);
            ((Fn4)rd64(rd64(mdl)+0x48))(mdl,call4(0x152590,0,0,0,0),inst,0);
        }
        idle[i]=(struct renders){0};
        break;
    }
}
/* The instances a weapon object left at its rebinds: freed when that object ends, as an actor's spares are. */
static struct renders weapon_idle[8];
/* T103 validation (2026-11-24, owner: a normal switch must never be refused).  Every instance a switch replaces stays a spare
 * (idle[], weapon_idle[]) until its object ends, and all of them come from the field heap the next build needs, so going round
 * the looks fills it.  When a build finds no gap (instance_room), the spares no frame can still draw are freed first and the
 * heap is measured again: every spare except an instance replaced in the last SPARE_SETTLE look frames (a frame already submitted
 * may still reference it, the reason the spares exist).  Switching back to a freed look builds its instance again.  Without
 * room even then the switch waits (waiting below) instead of being refused. */
enum {SPARE_SETTLE=8,WAIT_RETRY=30};
/* A switch the field heap has no room for even after the spares went waits here (-1 = none) and is tried again every
 * WAIT_RETRY frames while the field allows a switch (menu closed) -- after a room load in the new room's heap.  A newer request
 * replaces it; look_reset (new game, load) drops it. */
static int waiting=-1,waiting_save;   /* waiting_save: a save-point request waits for a save point again (review) */
static u64 waiting_retry,weapon_retry;
static u64 look_frames;   /* look_frame calls: one per game frame */
/* When the ring drops an entry still inside the window, nothing is freed until that entry's window is over (review). */
static struct {u64 inst,frame;} spare_recent[4];
static u64 spare_hold_until;
static void spare_retired(u64 inst) {
    u64 oldest=spare_recent[3].frame;
    if (spare_recent[3].inst && look_frames-oldest<SPARE_SETTLE && oldest+SPARE_SETTLE>spare_hold_until) spare_hold_until=oldest+SPARE_SETTLE;
    memmove(&spare_recent[1],&spare_recent[0],sizeof spare_recent-sizeof spare_recent[0]);
    spare_recent[0].inst=inst;spare_recent[0].frame=look_frames;
}
static int spare_settling(u64 inst) {
    if (look_frames<spare_hold_until) return 1;
    for (int i=0;i<4;i++) if (spare_recent[i].inst==inst && look_frames-spare_recent[i].frame<SPARE_SETTLE) return 1;
    return 0;
}
static int free_spare(u64 *slot) {
    if (!*slot || spare_settling(*slot)) return 0;
    u64 inst=*slot,mdl=rd64(inst+32);
    ((Fn4)rd64(rd64(mdl)+0x48))(mdl,call4(0x152590,0,0,0,0),inst,0);
    *slot=0;
    return 1;
}
/* every idle spare of `actor` and of the weapon objects; the number freed */
static int release_spares(u64 actor) {
    int n=0;
    for (size_t i=0;i<N(idle);++i) if (actor && idle[i].owner==actor) for (int j=0;j<LOOKS-1;j++) n+=free_spare(&idle[i].spare[j]);
    for (size_t i=0;i<N(weapon_idle);++i) if (weapon_idle[i].owner) for (int j=0;j<3;j++) n+=free_spare(&weapon_idle[i].spare[j]);
    return n;
}
static void retire_weapon(u64 object) {
    for (size_t i=0;i<N(weapon_idle);++i) if (weapon_idle[i].owner==object) {
        for (int j=0;j<3;j++) if (weapon_idle[i].spare[j]) {
            u64 inst=weapon_idle[i].spare[j],mdl=rd64(inst+32);
            ((Fn4)rd64(rd64(mdl)+0x48))(mdl,call4(0x152590,0,0,0,0),inst,0);
        }
        weapon_idle[i]=(struct renders){0};
    }
}
static u64 end_actor(u64 a,u64 b,u64 c,u64 d) {retire(a);retire_weapon(a);return end_original[0](a,b,c,d);}
static u64 end_model(u64 a,u64 b,u64 c,u64 d) {retire(a);retire_weapon(a);return end_original[1](a,b,c,d);}
/* One weapon object of the player ([player+0xd60], [+0xd68]): the wanted BAR in its resource and, when that is another
 * model, a render instance of it (bind_actor's steps). 1 = done or nothing to do, 0 = try again later. */
static int bind_weapon(u64 w) {
    char stem[33];
    u64 r=w+0x910,inst=rd64(w+0x7b0),old_model=rd64(w+0xa88);
    if (!readable(w,0xb00) || !inst || !old_model || !rd64(r+16) || rd64(inst+32)!=old_model || !weapon_stem(r,stem)) return 1;
    u64 before=rd64(r+16);
    if (!select_weapon(r,stem)) return 0;
    if (rd64(r+16)==before && call4(0x3e62e0,r,0,0,0)==old_model) return 1;   /* model and BAR agree (T103: compare the model too) */
    u64 model=call4(0x3e62e0,r,0,0,0),tex=call4(0x3e6310,r,0,0,0);
    if (!model || !tex || rd64(model)!=rd64(old_model)) {restore_resource(r);return 0;}
    if (model==old_model) return 1;
    struct renders *e=NULL;
    for (size_t i=0;i<N(weapon_idle) && !e;++i) if (weapon_idle[i].owner==w) e=&weapon_idle[i];
    for (size_t i=0;i<N(weapon_idle) && !e;++i) if (!weapon_idle[i].owner) e=&weapon_idle[i];
    if (!e) {restore_resource(r);return 0;}
    int j=0;
    while (j<3 && !(e->spare[j] && rd64(e->spare[j]+32)==model)) j++;   /* a spare of this model anywhere first (review) */
    if (j==3) {j=0;while (j<3 && e->spare[j]) j++;}
    if (j==3) {restore_resource(r);return 0;}
    u64 next=e->spare[j];
    if (!next) {
        u64 allocator=call4(0x152590,0,0,0,0);
        if (!instance_room(model,allocator,player())) {restore_resource(r);return 0;}   /* the retry must see the change again */
        next=((Fn4)rd64(rd64(model)+0x40))(model,allocator,0,0);
        if (!next) {restore_resource(r);return 0;}
        call4(0x1a4bb0,next,tex,0,0);
        call4(0x1a4e30,next,0,0,0);
    }
    e->owner=w;e->spare[j]=inst;spare_retired(inst);
    wr64(w+0xa88,model);wr64(w+0x7b0,next);wr64(w+0x7e0,tex);
    return 1;
}
static int bind_weapons(void) {
    u64 actor=player();
    if (!actor) return 0;
    int done=1;
    for (int j=0;j<2;j++) {
        u64 w=rd64(actor+0xd60+8*j);
        if (w) done&=bind_weapon(w);
    }
    return done;
}
/* The Weapon setting: Keyblade (0) or Chakrams (1), only offered for the Axel look with the set.  Same gates as a switch. */
const char *look_weapon_set(int value,int save) {
    if (!weapon_ready) return "Chakram files missing";
    const char *reason=look_reason(save);
    if (reason) return reason;
    if (!settings_store("character","axel_weapon",!!value)) return "Could not save rmc.ini";
    if (chakrams!=!!value) {weapon_dirty=1;weapon_retry=0;}
    chakrams=!!value;
    return NULL;
}

/* T103: room for a new render instance.  bind_actor / bind_weapon make it with the model's own builder, vfunc +0x40 --
 * f_1c21e0 for every player body -- from the field allocator f_152590 = [0x9ba920] (set only by the room loader; 7 MiB in the
 * Sandlot).  That allocator is f_19c3a0's first-fit block list (vtable 5b2bb0, or 5b2be8 at +8): H+0x48 its end, H+0x50 bytes
 * in use, list head H+0x60, each block +0 next and +0x10 its u32 size; f_19c2b0 takes a gap when gap >= align16(n)+0x30.
 * f_1c21e0 asks it for A = align16(vf+0x58) + 2*vf+8 + 48*(bones+0x13) and B = 192*bones (bones = u16 [[model+8]+0x10]) and
 * checks NEITHER: with no room it writes through a null block, so the `if (!next)` after the build never sees a failure.
 * The KH3-derived bodies make the instance big (regular Xion 427-496 KiB, Axel 624 KiB, stock Roxas 97 KiB).  So a switch first
 * asks for one gap holding both blocks plus 16 KiB; without it the idle spares are freed and, still short, the switch waits
 * (`waiting`; T103 validation -- it was refused with "Not enough memory here") (conservative: the
 * native code may place A and B in two gaps).  Another builder or
 * allocator is not measured (room assumed, as before). */
static const char *bind_failure;
static const char WAIT_TEXT[]="Switching at the next area";   /* the menu hint for a switch that waits (not a refusal) */
static const char WAIT_SAVE_TEXT[]="Switching at the next save point";
static u64 instance_need(u64 groups,u64 vf8,u64 bones) {
    u64 a=((((groups+15)&~15ull)+2*vf8+48*(bones+0x13))+15)&~15ull,b=(192*bones+15)&~15ull;
    return a+0x30+b+0x30+0x4000;   /* f_1a4bb0's TEXA/UVSC blocks are 0x2e0 / 0x70 each */
}
static u64 heap_largest(u64 heap) {
    u64 end=rd64(heap+0x48),c=heap+0x60,largest=0;
    for (int n=0;c!=end;n++) {
        if (n>=1<<20 || c<heap || c>=end) return 0;   /* not a list we know: treat as full */
        u64 next=rd64(c);
        u32 gap=(u32)next-(u32)c-rd32(c+0x10);
        if (gap>largest) largest=gap;
        c=next;
    }
    return largest;
}
static void look_note(const char *format,...);
static int waiting_quiet;   /* a retry of a waiting switch: no heap line unless it builds */
static int instance_room(u64 model,u64 allocator,u64 actor) {
    u64 heap=allocator;
    if (!allocator || rd64(rd64(model)+0x40)!=(u64)rmc_site(0x1c21e0)) return 1;
    if (rd64(allocator)==data_at(0x5b2be8)) heap=allocator-8;
    else if (rd64(allocator)!=data_at(0x5b2bb0)) return 1;
    u64 groups=(u32)((Fn4)rd64(rd64(model)+0x58))(model,0,0,0);
    u64 vf8=(u32)((Fn4)rd64(rd64(model)+0x8))(model,0,0,0);
    u64 need=instance_need(groups,vf8,rd16(rd64(model+8)+0x10)),largest=heap_largest(heap);
    if (largest<need) {
        int freed=release_spares(actor);
        if (freed) {
            if (!waiting_quiet) look_note("heap released %d spares: largest %llu -> %llu",freed,(unsigned long long)largest,
                                          (unsigned long long)heap_largest(heap));
            largest=heap_largest(heap);
        }
    }
    if (!waiting_quiet || largest>=need)
        look_note("heap used=%llu largest=%llu need=%llu",(unsigned long long)rd64(heap+0x50),(unsigned long long)largest,
                  (unsigned long long)need);
    if (largest>=need) return 1;
    bind_failure=WAIT_TEXT;
    return 0;
}

/* T103: the steps of each character switch, one line each, written and closed before the next native call, in
 * <mod>/dll/rmc-character.log -- a crash report then names the last step that ran.  The first line of a session moves the
 * previous session's log to rmc-character.prev.log, so the log of a session that crashed survives the next start. */
static int note_count,note_rotated,note_off;   /* note_off: host tests only */
static void look_note(const char *format,...) {
    if (!rmc_folder || note_off || note_count>=4096) return;
    char line[256];
    va_list list;
    va_start(list,format);
    int n=vsnprintf(line,sizeof line,format,list);
    va_end(list);
    if (n<0) return;
    wchar_t path[1024],previous[1024];
    if (swprintf(path,N(path),L"%ls/dll/rmc-character.log",rmc_folder)<0 ||
        swprintf(previous,N(previous),L"%ls/dll/rmc-character.prev.log",rmc_folder)<0) return;
    if (!note_rotated) {
        note_rotated=1;
#ifdef _WIN32
        _wremove(previous);
        _wrename(path,previous);
#else
        char from[4096],to[4096];
        if (wcstombs(from,path,sizeof from)<sizeof from && wcstombs(to,previous,sizeof to)<sizeof to) {remove(to);rename(from,to);}
#endif
    }
#ifdef _WIN32
    FILE *f=_wfsopen(path,L"ab",_SH_DENYWR);
#else
    char host[4096];
    FILE *f=wcstombs(host,path,sizeof host)<sizeof host?fopen(host,"ab"):NULL;
#endif
    if (!f) return;
    fprintf(f,"%s\n",line);
    fclose(f);
    ++note_count;
}

static int bind_actor(u64 actor,int target) {
    u64 r=actor+0x910,body=rd64(r+16),face=rd64(r+24),inst=rd64(actor+0x7b0),old_model=rd64(actor+0xa88);
    int index=form_index(r);
    if (index<0 || index>=HIGH_SORA || !body || !face || !inst || !old_model || rd64(inst+32)!=old_model) return 0;
    if (!select_resource(r,target,index)) return 0;
    u64 model=call4(0x3e62e0,r,0,0,0),tex=call4(0x3e6310,r,0,0,0);
    if (!model || !tex || rd64(model)!=rd64(old_model)) goto rollback;
    if (model!=old_model) {
        size_t slot=(rd64(actor+0x5c0)-data_at(0x2a17290))/0x278;
        if (slot>=N(idle) || (idle[slot].owner && idle[slot].owner!=actor)) goto rollback;
        u64 *spares=idle[slot].spare;
        int j=0;
        while (j<LOOKS-1 && !(spares[j] && rd64(spares[j]+32)==model)) j++;   /* a spare of this model anywhere first (review) */
        if (j==LOOKS-1) {j=0;while (j<LOOKS-1 && spares[j]) j++;}
        if (j==LOOKS-1) {   /* T103 validation: every place holds another model -- free a settled one (was: refused) */
            for (j=0;j<LOOKS-1 && !free_spare(&spares[j]);j++) {}
            if (j==LOOKS-1) {bind_failure=WAIT_TEXT;goto rollback;}
        }
        u64 next=spares[j];
        if (!next) {
            u64 allocator=call4(0x152590,0,0,0,0);
            if (!instance_room(model,allocator,actor)) goto rollback;
            look_note("build target=%d model=%llx",target,(unsigned long long)model);
            next=((Fn4)rd64(rd64(model)+0x40))(model,allocator,0,0);
            if (!next) goto rollback;
            call4(0x1a4bb0,next,tex,0,0);
            call4(0x1a4e30,next,0,0,0);
        }
        spares[j]=inst; idle[slot].owner=actor; spare_retired(inst);
        inst=next;
        wr64(actor+0x7b0,inst);wr64(actor+0xa88,model);wr64(actor+0x7e0,tex);
    }
    active=actor;active_instance=inst;active_model=model;active_face=rd64(r+24);
    active_mode=target;gauge_pending=1;
    return 1;
rollback:
    wr64(r+16,body);wr64(r+24,face);
    return 0;
}

static int bank_for_path(const char *path) {
    for (size_t i=0;i<N(banks);++i) if (ci_equal(path,banks[i])) return (int)i+1;
    return 0;
}
static int valid_scd(const void *data,int size) {
    return data && size>=80 && size<=32*1024*1024 && !memcmp(data,"SEDBSSCF",8) &&
           rd32((uintptr_t)data+16)==(u32)size;
}
static u64 enqueue(u64 key,u64 b,u64 cb,u64 slot) {
    if (cb==data_at(0x3cddf0) && slot<4) {
        atomic_store(&bank_id[slot],bank_for_path((const char *)key));
        atomic_store(&bank_dirty[slot],0);
        bank_retired[slot]=0;
    }
    return enqueue_original(key,b,cb,slot);
}
/* Capture the game's original bytes, including package-only SCDs. The game's
 * request keeps ownership of its buffer and runs its normal completion. */
static u64 bank_loaded(u64 data,u64 size,u64 slot,u64 d) {
    int id=slot<4?atomic_load(&bank_id[slot]):0;
    if (id && valid_scd((void *)data,(int)size)) {
        if (!atomic_load(&bank_cache[0][id-1])) {
            struct scd *copy=malloc(sizeof *copy+(size_t)(int)size);
            if (copy) {
                copy->size=(int)size;
                memcpy(copy->data,(void *)data,(size_t)copy->size);
                struct scd *empty=NULL;
                if (!atomic_compare_exchange_strong(&bank_cache[0][id-1],&empty,copy)) free(copy);
            }
        }
        if (atomic_load(&bank_cache[0][id-1])) atomic_store(&bank_dirty[slot],1);
    }
    return bank_original(data,size,slot,d);
}
static struct scd *voice(int selected,int id) {
    struct scd *copy=atomic_load(&bank_cache[selected][id-1]);
    if (copy || !selected) return copy;
    FILE *f=open_asset(selected==2?AXEL:ready[1]?1:2,banks[id-1]);
    if (!f) return NULL;
    long size=fseek(f,0,SEEK_END)?-1:ftell(f);
    rewind(f);
    if (size<80 || size>32*1024*1024) {fclose(f);return NULL;}
    copy=malloc(sizeof *copy+(size_t)size);
    if (!copy) {fclose(f);return NULL;}
    int ok=fread(copy->data,1,size,f)==(size_t)size && valid_scd(copy->data,(int)size);
    fclose(f);
    if (!ok) {free(copy);return NULL;}
    copy->size=size;
    atomic_store(&bank_cache[selected][id-1],copy);
    return copy;
}
static int update_banks(int selected) {
    int busy=0;
    for (int slot=0;slot<4;slot++) {
        int dirty=atomic_load(&bank_dirty[slot]),id=atomic_load(&bank_id[slot]);
        if (!id || !dirty) continue;
        if (rd64(data_at(0x2a244d8))) {busy=1;continue;}
        if ((rd32(data_at(0x2a244a8)+slot*12)&1) && (selected || dirty==2)) {
            struct scd *bank=voice(selected,id);
            /* A missing or damaged pack must not hold the picker open forever. */
            if (!bank) bank=voice(0,id);
            if (!bank) {busy=1;continue;}
            if (!bank_retired[slot]) {
                call4(0x1de4a0,slot,0,0,0);
                call4(0x1363b0,slot,UINT32_MAX,0,0);
                bank_retired[slot]=1;
            }
            /* f_136060 skips deallocation of +0x58 for ownership mode 2. */
            if ((int)call5(0x13b2e0,slot,bank->data,bank->size,UINT32_MAX,2)<=0) {
                u64 head=rd64(data_at(0x713450));
                if (head && rd64(head+0x58)==(u64)bank->data) call4(0x1363b0,slot,UINT32_MAX,0,0);
                busy=1;continue;
            }
        }
        atomic_store(&bank_dirty[slot],0);bank_retired[slot]=0;
    }
    return busy;
}
static void update_gauge(void) {
    if (!gauge_pending) return;
    u64 g=rd64(data_at(0xabd248));
    if (!active || !g || rd64(g+0x40)!=active) {gauge_pending=0;return;}
    call4(0x17eb30,g+0x50,active,rd32(g+0x20),0);
    gauge_pending=!rd8(g+0x354);
}

static void scene_actor(u32 *id) {
    if (!ready[look_current()]) return;
    if (*id==571) *id=84;
    else if (*id==572 || *id==264 || *id==200) high_scene=1;   /* 200: explicit H_EX500_BTLF (tt28/808) */
}
static u64 scene_preload(u64 self,u64 id,u64 slot,u64 d) {
    u32 actor=(u32)id;
    scene_actor(&actor);
    return preload_original(self,actor,slot,d);
}
static u64 scene_spawn(u32 id,u64 pos,float angle) {
    uintptr_t site=(uintptr_t)__builtin_return_address(0)-(uintptr_t)rmc_base;
    if (site==0x2d21db || site==0x2d2453 || site==0x2d2552) {
        u32 actor=id^0x40000000;
        scene_actor(&actor);
        id=actor^0x40000000;
    }
    return spawn_original(id,pos,angle);
}
static u64 scene_end(u64 a,u64 b,u64 c,u64 d) {
    u64 result=scene_end_original(a,b,c,d);
    high_scene=0;
    return result;
}
void look_reset(void) {
    high_scene=0;
    preference=-1;
    waiting=-1;spare_hold_until=0;memset(spare_recent,0,sizeof spare_recent);
    finishing=gauge_pending=0;
    save_room=-1;
    save_position_valid=0;
}
static const char *field_blocked(int picker) {
    if (!picker && rd8(data_at(0x9006b0))) return "Game menu open";
    if (rd64(data_at(0x2a11268))) return "Special player active";
    if (high_scene || rd64(data_at(0x9ba928)) || rd8(data_at(0x9ba8d1)) ||
        rd64(data_at(0x2a11478))) return "Cutscene active";
    if (rd64(data_at(0x2a244d8)) || rd8(data_at(0x2a11428)) ||
        rd64(data_at(0x2ae9fa8)) || rd32(data_at(0x2a10504))) return "Field transition";
    if (!picker && rd64(data_at(0x2a16310))) return "Waiting for field";
    return NULL;
}
const char *look_reason(int save) {
    if (finishing || gauge_pending) return "Character still loading";
    for (int i=0;i<4;i++)
        if (atomic_load(&bank_dirty[i])) return "Character still loading";
    const char *reason=field_blocked(1);
    if (reason) return reason;
    if (rd16(data_at(0x9acdd4))) return "Drive Form active";
    if (rd32(data_at(0x2a11404))) return "Battle active";
    u64 actor=player();
    if (!actor) return "Player unavailable";
    int i=form_index(actor+0x910);
    if (i<0 || i>=HIGH_SORA) return "Special player active";
    if (forms[i].stem[strlen(forms[i].stem)-1]=='F') return "Drive Form active";
    if (save && !at_save_point(actor)) return "Left save point";
    return NULL;
}
static void commit_look(int target) {
    look_note("committed target=%d",target);
    if (chakrams && (target==AXEL || look_current()==AXEL)) {weapon_dirty=1;weapon_retry=0;}
    campaign_store_look(target);
    preference=target;
    finishing=1;
}
const char *look_request(int target,int save) {
    const char *reason=look_reason(save);
    look_note("request target=%d save=%d current=%d: %s",target,save,look_current(),reason?reason:"accepted");
    if (waiting>=0) look_note("waiting target=%d replaced",waiting);
    waiting=-1;   /* a newer request replaces a waiting one, also when it is refused (review) */
    if (reason) return reason;
    if (!look_available(target)) return "Missing character pack";
    bind_failure=NULL;
    if (!bind_actor(player(),target)) {
        if (bind_failure==WAIT_TEXT) {
            look_note("waits for room: target=%d save=%d",target,save);
            waiting=target;waiting_save=save;waiting_retry=look_frames+WAIT_RETRY;
            return save?WAIT_SAVE_TEXT:WAIT_TEXT;
        }
        look_note("refused: %s",bind_failure?bind_failure:"Character model unavailable");
        return bind_failure?bind_failure:"Character model unavailable";
    }
    commit_look(target);
    return NULL;
}
static void retry_waiting(void) {
    if (waiting<0 || look_frames<waiting_retry) return;
    waiting_retry=look_frames+WAIT_RETRY;
    if (waiting==look_current()) {waiting=-1;return;}
    if (field_blocked(0) || look_reason(waiting_save)) return;   /* a save-point request commits at a save point only */
    int target=waiting;
    bind_failure=NULL;waiting_quiet=1;
    int ok=bind_actor(player(),target);
    waiting_quiet=0;
    if (!ok) {
        if (bind_failure!=WAIT_TEXT) {look_note("waiting target=%d dropped: %s",target,bind_failure?bind_failure:"Character model unavailable");waiting=-1;}
        return;
    }
    look_note("waiting target=%d builds",target);
    waiting=-1;
    commit_look(target);
}
void look_frame(void) {
    int current=look_current(),selected=voice_set(current);
    if (selected!=last_voice) {
        for (int i=0;i<4;i++) {
            int id=atomic_load(&bank_id[i]);
            if (id && atomic_load(&bank_cache[0][id-1])) atomic_store(&bank_dirty[i],2);
        }
        last_voice=selected;
    }
    ++look_frames;
    int busy=update_banks(selected);
    update_gauge();
    finishing=busy || gauge_pending;
    if (weapon_dirty && !finishing && look_frames>=weapon_retry && !look_reason(0)) {
        if (bind_weapons()) weapon_dirty=0;
        else weapon_retry=look_frames+WAIT_RETRY;   /* T103 validation: not every frame (each try walks the heap and logs) */
    }
    if (!finishing) retry_waiting();
    if (finishing || (current==0 && active_mode<=0) || field_blocked(0)) return;
    u64 actor=player();
    if (actor && !(active==actor && active_instance==rd64(actor+0x7b0) && active_mode==current))
        bind_actor(actor,current);
}
static Fn4 pool_original;
static _Alignas(128) u8 camp_preview_pool[2*1024*1024];
static u64 menu_pool(u64 base,u64 size,u64 c,u64 d) {
    if (base==data_at(0x938730) && size==0x68000 && look_current()) {
        base=(u64)camp_preview_pool;
        size=sizeof camp_preview_pool;
    }
    return pool_original(base,size,c,d);
}
/* Camp menu: f_2ff210 (rcx object, rdx out, r8d member) copies the menu model's per-slot scale at slot+0x860 to
 * rdx; the pause (camp) menu draws the player as a separate menu instance the field hooks do not see, so Axel stays short there
 * (owner 2026-11-23).  While the camp menu shell runs ([0x9006b0] on, [0x900724] running id 8) and the look is Axel, scale the
 * 4 floats it returned by the same 1.34 the port's runtime/look_scale.c uses.  No guest state changes. */
#define AXEL_MENU_SCALE 1.34f
static Fn4 menu_scale_original;
static u64 menu_scale(u64 obj,u64 out,u64 member,u64 d) {
    u64 result=menu_scale_original(obj,out,member,d);
    if (rd8(data_at(0x9006b0)) && rd32(data_at(0x900724))==8 && look_current()==AXEL) {
        float *s=(float *)out;
        for (int i=0;i<4;i++) s[i]*=AXEL_MENU_SCALE;
    }
    return result;
}
void look_plan(void) {
    for (int i=0;i<LOOKS;i++) ready[i]=inspect_pack(i);
    weapon_ready=ready[AXEL] && weapon_file("W_EX010") && asset_header(AXEL,"weapons/chakram/hd/-0.dds","DDS ",4);
    for (size_t i=0;i<N(companions);++i) companion_ready[i]=ready[1] && companion_files(i);
    chakrams=rmc_int("character","axel_weapon");
    scene_look=rmc_int("character","scene_look");
    look_reset();
#define HOOK(id,fn,orig) rmc_hook(id,(void *)(fn),(void **)&(orig))
    if (!rmc_int("shop","shopface_fix")) HOOK(0x29efa0,stock_shopface,shop_original);
    HOOK(0x19c3a0,menu_pool,pool_original);
    HOOK(0x2ff210,menu_scale,menu_scale_original);
    HOOK(0x3b57b0,get_face,face_original);
    HOOK(0x3a0b30,enqueue,enqueue_original);
    HOOK(0x3cddf0,bank_loaded,bank_original);
    HOOK(0x3e6120,resource_open,resource_original);
    HOOK(0x3e61e0,resource_end,release_original);
    HOOK(0x3e6370,reopen,reopen_original[0]);
    HOOK(0x3e63d0,reopen_entry,reopen_original[1]);
    HOOK(0x3b43c0,end_actor,end_original[0]);
    HOOK(0x3b4ec0,end_model,end_original[1]);
    HOOK(0x2d0350,scene_preload,preload_original);
    HOOK(0x3df930,scene_spawn,spawn_original);
    HOOK(0x2cbd80,scene_end,scene_end_original);
#undef HOOK
}
