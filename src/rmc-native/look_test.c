#include <assert.h>
#include <sys/stat.h>
#include <unistd.h>
#include "look.c"

unsigned char *rmc_base;
const wchar_t *rmc_folder;
static u8 actor[0xc00], point[0xc00], row[64], save_row[64], vtable[96], models[LOOKS][32], instances[LOOKS][64];
static u8 bodies[LOOKS][64], faces[LOOKS][64], texture;
static int mode, destroyed, stops, registrations, attempts, fail_render;
static int saved_look=-1;
static u8 *last_scd;
int campaign_mode(void){return mode==2 || mode==3 ? mode : 0;}
int campaign_axel(void){return mode==6;}   /* Critical with the Axel word */
int campaign_saved_look(void){return saved_look;}
void campaign_store_look(int look){assert(look>=0 && look<LOOKS);}
static int stored_weapon=-1, stored_scene_look=-1;
int rmc_int(const char *s,const char *k){
    if (!strcmp(s,"character")) {
        if (!strcmp(k,"axel_weapon")) return stored_weapon>0;
        if (!strcmp(k,"scene_look")) return stored_scene_look>0;
    }
    assert(!strcmp(s,"shop") && !strcmp(k,"shopface_fix"));
    return 0;
}
int settings_store(const char *s,const char *k,int v){
    assert(!strcmp(s,"character") && !strcmp(k,"axel_weapon"));
    stored_weapon=v;
    return 1;
}
void rmc_hook(unsigned id,void *fn,void **original){(void)id;(void)fn;(void)original;}
static u64 ignore(u64 a,u64 b,u64 c,u64 d){(void)a;(void)b;(void)c;(void)d;return 0;}
static u64 pool_base,pool_size;
static u64 record_pool(u64 base,u64 size,u64 c,u64 d){
    assert(c==42 && d==43);pool_base=base;pool_size=size;return 17;
}
static void test_pool(void){
    int previous=preference;
    pool_original=record_pool;
    u64 base=data_at(0x938730);
    for(preference=0;preference<LOOKS;preference++){
        assert(menu_pool(base,0x68000,42,43)==17);
        assert(pool_base==(preference?(u64)camp_preview_pool:base));
        assert(pool_size==(preference?sizeof camp_preview_pool:0x68000));
        menu_pool(base+16,0x68000,42,43);assert(pool_base==base+16 && pool_size==0x68000);
    }
    preference=previous;
}
static u64 decode(u64 id,u64 b,u64 c,u64 d){(void)b;(void)c;(void)d;return id==0x80000001?(u64)save_row:0;}
/* File-size and read callbacks for the optional installed-pack check. The game
 * loader would additionally register HD textures in the renderer. */
static int release_probe;
static u64 identity_handle(u64 address,u64 b,u64 c,u64 d) {
    (void)b;(void)c;(void)d;
    return address;
}
static u64 read_release_file(u64 key,u64 output,u64 c,u64 d) {
    (void)c;(void)d;
    const char *prefix="dll/rmc/looks/roxas-hd/";
    const char *path=(const char *)key;
    assert(!strncmp(path,prefix,strlen(prefix)));
    FILE *file=open_asset(ROXAS_HD,path+strlen(prefix));
    assert(file && !fseek(file,0,SEEK_END));
    long size=ftell(file);
    assert(size>0);
    if (output) {
        rewind(file);
        assert(fread((void *)output,1,(size_t)size,file)==(size_t)size);
    }
    assert(!fclose(file));
    return (u64)size;
}
static u64 model_of(u64 r,u64 b,u64 c,u64 d){
    (void)b;(void)c;(void)d;
    for (int i=0;i<LOOKS;i++) if (rd64(r+16)==(u64)bodies[i]) return (u64)models[i];
    return 0;
}
static u64 texture_of(u64 a,u64 b,u64 c,u64 d){(void)a;(void)b;(void)c;(void)d;return (u64)&texture;}
static u64 instance_of(u64 mdl,u64 b,u64 c,u64 d){
    (void)b;(void)c;(void)d;
    if (fail_render) return 0;
    for(int i=0;i<LOOKS;i++) if (mdl==(u64)models[i]) return (u64)instances[i];
    return 0;
}
static u64 destroy(u64 mdl,u64 alloc,u64 inst,u64 d){
    (void)alloc;(void)d;assert(rd64(inst+32)==mdl);destroyed++;return 0;
}
static u64 stop_voice(u64 slot,u64 b,u64 c,u64 d){assert(slot==0);(void)b;(void)c;(void)d;++stops;return 0;}
static u64 register_voice(u64 slot,u64 bytes,u64 size,u64 flag,u64 ownership){
    assert(slot==0 && size==80 && (u32)flag==UINT32_MAX && ownership==2 && bytes%16==0);
    if (attempts-->0) return 0;
    ++registrations;last_scd=(u8 *)bytes;return 15;
}
/* T103: the native builder f_1c21e0 and a field allocator laid out as f_19c3a0 makes it (gap = end - head - head size). */
static u64 test_allocator;
static int built;
static u64 allocator_of(u64 a,u64 b,u64 c,u64 d){(void)a;(void)b;(void)c;(void)d;return test_allocator;}
static u64 native_builder(u64 mdl,u64 alloc,u64 c,u64 d){assert(alloc==test_allocator);++built;return instance_of(mdl,alloc,c,d);}
unsigned char *rmc_site(unsigned id) {
    switch(id) {
    case 0x1c21e0:return (void *)native_builder;
    case 0x152590:return (void *)allocator_of;
    case 0x4ad270:return release_probe?(void *)identity_handle:(void *)decode;
    case 0x4ad240:return (void *)identity_handle;
    case 0x3a09b0:case 0x3f9850:return (void *)read_release_file;
    case 0x3a64f0:case 0x3a6840:return (void *)ignore;
    case 0x3e62e0:return (void *)model_of;
    case 0x3e6310:return (void *)texture_of;
    case 0x17eb30:case 0x1a4bb0:case 0x1a4e30:case 0x1363b0:return (void *)ignore;
    case 0x1de4a0:return (void *)stop_voice;
    case 0x13b2e0:return (void *)register_voice;
    default:return rmc_base+id;
    }
}
static void set_resource(u64 r) {
    wr64(r+8,(u64)row);wr64(r+16,(u64)bodies[0]);wr64(r+24,(u64)faces[0]);
}
static u64 released(u64 r,u64 b,u64 c,u64 d){
    assert(rd64(r+16)==(u64)bodies[0] && rd64(r+24)==(u64)faces[0]);return ignore(r,b,c,d);
}
static void setup(void) {
    rmc_base=calloc(1,0x3000000);assert(rmc_base);
    u64 a=(u64)actor;
    memcpy(row+8,"P_EX100",8);memcpy(save_row+8,"SAVE_POINT",11);
    wr32((u64)point+8,0x80000001);
    wr64(data_at(0x2a171c8),(u64)point);wr64(data_at(0x2a11100),a);
    wr64(a+0x5c0,data_at(0x2a17290));wr32(data_at(0x2a17290),100);
    set_resource(a+0x910);
    wr64(a+0x7b0,(u64)instances[0]);wr64(a+0xa88,(u64)models[0]);
    wr64((u64)vtable+0x40,(u64)instance_of);
    wr64((u64)vtable+0x48,(u64)destroy);
    for (int i=0;i<LOOKS;i++) {
        ready[i]=i!=ROXAS_HD;
        wr64((u64)models[i],(u64)vtable);
        wr64((u64)instances[i]+32,(u64)models[i]);
        bars[i][0][0]=(u64)bodies[i];bars[i][0][1]=(u64)faces[i];
    }
    resource_original=end_original[0]=enqueue_original=bank_original=ignore;
    release_original=released;
}
static void switch_to(int target) {
    assert(!look_request(target,0));
    assert(look_current()==target && look_request((target+1)%4,0));
    look_frame();
    assert(rd64((u64)actor+0x7b0)==(u64)instances[target]);
    assert(rd64((u64)actor+0x920)==(u64)bodies[target]);
    assert(rd64((u64)actor+0x928)==(u64)faces[target]);
}
static u64 face_probe(u64 actor,u64 texture,u64 animation,u64 d) {
    (void)texture;(void)animation;(void)d;
    return rd64(actor+0x928);
}
static void test_switches(void) {
    setup();
    assert(look_request(4,0) && look_request(-1,0));
    ready[3]=0;                                   /* no Axel pack: not offered, by either picker */
    assert(!look_available(3) && !strcmp(look_request(3,0),"Missing character pack"));
    ready[3]=1;
    assert(look_available(3) && !look_available(ROXAS_HD));
    /* Missing Xion costumes fall back within the same character without editing the save. */
    saved_look=1; ready[1]=0;
    assert(look_current()==2 && saved_look==1);
    saved_look=-1; mode=2;
    assert(look_current()==2);
    ready[2]=0;
    assert(look_current()==0);
    mode=0; saved_look=2; ready[1]=1;
    assert(look_current()==1 && saved_look==2);
    ready[2]=1;
    assert(look_current()==2);
    saved_look=ROXAS_HD;
    assert(look_current()==0);
    ready[ROXAS_HD]=1;
    assert(look_current()==ROXAS_HD);
    saved_look=-1;
    assert(look_current()==0);
    switch_to(ROXAS_HD);
    switch_to(0);
    ready[ROXAS_HD]=0;
    /* A loaded actor can become available after the native save list was built. */
    wr64(data_at(0x2a11100),0);
    look_save_open();
    wr64(data_at(0x2a11100),(u64)actor);
    assert(!look_reason(1));
    look_reset();
    assert(!strcmp(look_reason(1),"Left save point"));
    float x=72;
    memcpy(point+0x670,&x,sizeof x);
    look_save_open();
    wr8(data_at(0x9006b0),1);
    assert(!look_request(1,1));look_frame();
    wr16(data_at(0x717008),2);
    assert(!strcmp(look_reason(1),"Left save point"));
    x=200;memcpy(point+0x670,&x,sizeof x);
    switch_to(0);
    fail_render=1;
    assert(!strcmp(look_request(2,0),"Character model unavailable"));
    assert(look_current()==0 && rd64((u64)actor+0x920)==(u64)bodies[0]);
    fail_render=0;
    for (mode=0;mode<4;mode++) {
        for (int repeat=0;repeat<2;repeat++) {
            look_reset();assert(look_current()==(mode>=2));
            /* Roxas -> Xion -> Xion (hooded) -> Axel, the 21-switch loop over four looks, then over the three of before. */
            for (int n=0;n<21;n++) switch_to(n%4);
            for (int n=0;n<21;n++) switch_to((21-n)%4);
            for (int n=0;n<21;n++) switch_to(n%3);
        }
    }
    /* Axel Won't Cry: the mode default is Axel, and Roxas when the pack is not installed; never Xion's actor. */
    mode=6;look_reset();
    assert(look_current()==3 && !campaign_mode());
    ready[3]=0;assert(look_current()==0);ready[3]=1;
    switch_to(1);look_reset();assert(look_current()==3);
    switch_to(3);
    char axel_shop[260]="menu/shopface/p_ex100.bin";
    look_shopface(axel_shop,sizeof axel_shop);
    assert(!strcmp(axel_shop,"dll/rmc/looks/axel/menu/shopface/p_ex100.bin"));
    switch_to(2);
    mode=0;
    const struct {unsigned site;const char *reason;} blocks[]={
        {0x9acdd4,"Drive Form active"},{0x2a11404,"Battle active"},
        {0x9ba8d1,"Cutscene active"},{0x2a11428,"Field transition"},
        {0x2a11268,"Special player active"}};
    for (size_t i=0;i<N(blocks);i++) {
        wr8(data_at(blocks[i].site),1);
        assert(!strcmp(look_request(0,0),blocks[i].reason) && look_current()==2);
        wr8(data_at(blocks[i].site),0);
    }
    strcpy((char *)row+8,"P_EX100_BTLF");
    assert(!strcmp(look_reason(0),"Drive Form active"));
    strcpy((char *)row+8,"P_EX100");
    u8 gauge[0x360]={0};
    wr64(data_at(0xabd248),(u64)gauge);
    wr64((u64)gauge+0x40,(u64)actor);
    assert(!look_request(1,0));look_frame();
    assert(!strcmp(look_request(0,0),"Character still loading"));
    wr8((u64)gauge+0x354,1);look_frame();
    assert(look_current()==1);
    bank_dirty[0]=1;
    assert(!strcmp(look_request(2,0),"Character still loading"));
    bank_dirty[0]=0;
    switch_to(2);
    wr64(data_at(0xabd248),0);
    u64 expected=rd64((u64)actor+0x928);
    face_original=face_probe;
    wr64((u64)actor+0x928,(u64)faces[0]);
    assert(get_face((u64)actor,0,0,0)==expected && rd64((u64)actor+0x928)==(u64)faces[0]);
    char shop[260]="menu/shopface/p_ex101.bin";
    look_shopface(shop,sizeof shop);
    assert(!strcmp(shop,"dll/rmc/looks/xion-hooded/menu/shopface/p_ex101.bin"));
    u8 secondary[64]={0};
    set_resource((u64)secondary);
    resource_open((u64)secondary,0,0,0);
    assert(rd64((u64)secondary+16)==(u64)bodies[2]);
    resource_end((u64)secondary,0,0,0);

    end_actor((u64)actor,0,0,0);assert(destroyed==LOOKS-1 && !active);   /* all four spare render instances were used */
    resource_end((u64)actor+0x910,0,0,0);assert(!resources);
}
static void test_voice(void) {
    u8 stock[80]={0};memcpy(stock,"SEDBSSCF",8);wr32((u64)stock+16,sizeof stock);
    int id=bank_for_path("VOICE/US/BATTLE/TT0_SORA.WIN32.SCD");
    assert(id && !bank_for_path("voice/us/battle/tt0_donald.win32.scd"));
    enqueue((u64)banks[id-1],0,data_at(0x3cddf0),0);
    bank_loaded((u64)stock,sizeof stock,0,0);
    assert(bank_cache[0][id-1] && bank_cache[0][id-1]->data!=stock);
    struct scd *xion=malloc(sizeof *xion+sizeof stock);
    assert(xion);xion->size=sizeof stock;memcpy(xion->data,stock,sizeof stock);xion->data[79]=42;
    bank_cache[1][id-1]=xion;
    wr32(data_at(0x2a244a8),1);attempts=4;
    for(int i=0;i<4;i++) assert(update_banks(1));
    assert(!update_banks(1) && stops==1 && registrations==1 && last_scd[79]==42);
    bank_dirty[0]=2;assert(!update_banks(0) && stops==2 && registrations==2 && !last_scd[79]);
    struct scd *axel=malloc(sizeof *axel+sizeof stock);          /* the third voice set */
    assert(axel);axel->size=sizeof stock;memcpy(axel->data,stock,sizeof stock);axel->data[79]=7;
    bank_cache[2][id-1]=axel;
    assert(voice_set(0)==0 && voice_set(1)==1 && voice_set(2)==1 && voice_set(3)==2 && voice_set(ROXAS_HD)==0);
    bank_dirty[0]=2;assert(!update_banks(2) && stops==3 && registrations==3 && last_scd[79]==7);
    bank_dirty[0]=2;assert(!update_banks(voice_set(ROXAS_HD)) && stops==4 && registrations==4 && !last_scd[79]);
    bank_dirty[0]=2;assert(!update_banks(1) && stops==5 && registrations==5 && last_scd[79]==42);
    bank_dirty[0]=2;enqueue((u64)"other",0,data_at(0x3cddf0),0);
    assert(!update_banks(1) && stops==5);
    enqueue((u64)banks[id-1],0,data_at(0x3cddf0),0);
    bank_cache[1][id-1]=NULL;bank_dirty[0]=2;
    assert(!update_banks(1) && !bank_dirty[0] && registrations==6 && !last_scd[79]);
    bank_cache[1][id-1]=xion;
}
static void inspect_installed_bars(void) {
    for (int target=0;target<3;target++) for (size_t i=0;i<N(forms);i++) {
        if (!target && i!=HIGH_SORA) continue;
        for (int face=0;face<=(forms[i].face>=0);face++) {
            char key[128];
            snprintf(key,sizeof key,"obj/%s.%s",forms[i].stem,face?"a.us":"mdlx");
            FILE *f=open_asset(target,key);
            if (!f && i>=THEATER_FIRST) continue;
            assert(f && !fseek(f,0,SEEK_END));
            long size=ftell(f);
            assert(size>=16 && size<=16*1024*1024);
            rewind(f);
            void *bar=malloc(size);
            assert(bar && fread(bar,1,size,f)==(size_t)size && valid_bar((u64)bar,(int)size,face));
            free(bar);fclose(f);
        }
    }
}
static void test_roxas_hd_release(void) {
    setup();
    ready[ROXAS_HD]=inspect_pack(ROXAS_HD);
    assert(ready[ROXAS_HD]);
    preference=ROXAS_HD;
    scene_look=1;                        /* the full HD Roxas look, scenes included (the scene-off default keeps them on Roxas) */
    release_probe=1;
    memset(bars[ROXAS_HD],0,sizeof bars[ROXAS_HD]);
    u32 id=572;
    scene_actor(&id);
    assert(high_scene && id==572);
    u8 record[64]={0};
    u64 r=(u64)record;
    for (size_t i=0;i<N(forms);++i) {
        strcpy((char *)row+8,forms[i].stem);
        set_resource(r);
        assert(form_index(r)==(int)i && swap_wanted((int)i,ROXAS_HD));
        resource_open(r,0,0,0);
        assert(bars[ROXAS_HD][i][0] && rd64(r+16)==bars[ROXAS_HD][i][0]);
        if (forms[i].face>=0)
            assert(bars[ROXAS_HD][i][1] && rd64(r+24)==bars[ROXAS_HD][i][1]);
        else
            assert(rd64(r+24)==(u64)faces[0]);
        resource_end(r,0,0,0);
        assert(!resources);
    }
    strcpy((char *)row+8,"H_EX500_BTLF");
    resource_open(r,0,0,0);
    assert(rd64(r+16)==bars[ROXAS_HD][HIGH_SORA][0]);
    resource_end(r,0,0,0);
    char shop[260]="menu/shopface/p_ex100.bin";
    look_shopface(shop,sizeof shop);
    assert(!strcmp(shop,"menu/shopface/p_ex100.bin") && voice_set(look_current())==0);
    puts("HD Roxas release: 24 installed actor BARs, 15 HUD BARs, high-Drive scene alias, native shop/voice selection and resource release passed");
}
/* The chakram set: a weapon resource gets the chakram BAR only while Axel wears it, the native BAR is back before every native
 * release, and the player's weapon object is rebound live (a spare instance per model, freed when the object ends). */
static u8 weapon_row[64], weapon_res[64], weapon_obj[0xc00];
static int reopened;
static u64 native_reopen(u64 r,u64 b,u64 c,u64 d){
    (void)b;(void)c;(void)d;
    assert(rd64(r+16)==(u64)bodies[0]);++reopened;return 5;
}
/* A 128-byte DXT5 header as the game reads it (bits 0), or as Pillow wrote the KH3 look sheets (bits 32: unreadable). */
static void write_dds(const char *path,unsigned bits) {
    unsigned char h[128]={0};
    u32 v[8]={32,4,0,bits,0,0,0,0};
    memcpy(h,"DDS ",4);memcpy(&v[2],"DXT5",4);memcpy(h+0x4c,v,sizeof v);
    FILE *f=fopen(path,"wb");assert(f && fwrite(h,1,sizeof h,f)==sizeof h && !fclose(f));
}
static void test_dds(void) {
    unsigned char h[128]={0};
    u32 v[8]={32,4,0,0,0,0,0,0};
    memcpy(h,"DDS ",4);
#define ROW(fl,cc,bits,r,g,b,a) (v[1]=(fl),memcpy(&v[2],(cc),4),v[3]=(bits),v[4]=(r),v[5]=(g),v[6]=(b),v[7]=(a),memcpy(h+0x4c,v,sizeof v),look_dds_game_format(h,sizeof h))
    assert(ROW(4,"DXT5",0,0,0,0,0)==77 && ROW(4,"DXT3",0,0,0,0,0)==74 && ROW(4,"DXT1",0,0,0,0,0)==71);
    assert(ROW(0x41,"\0\0\0\0",32,0xff0000,0xff00,0xff,0xff000000u)==87);
    assert(ROW(0x41,"\0\0\0\0",16,0x7c00,0x3e0,0x1f,0x8000)==-1);
    assert(ROW(4,"DXT5",32,0,0,0,0)==0 && ROW(4,"DX10",0,0,0,0,0)==0 && ROW(0x41,"\0\0\0\0",32,0xff,0xff00,0xff0000,0xff000000u)==0);
    assert(look_dds_game_format(h,64)==-2);
#undef ROW
    /* a pack body whose HD sheet the game cannot read turns the look off instead of crashing the game at the switch */
    char root[]="/tmp/khnmc-dll-dds-XXXXXX";  /* selftest scratch, removed below */
    assert(mkdtemp(root));
    char path[512];
    const char *const dirs[]={"dll","dll/rmc","dll/rmc/looks","dll/rmc/looks/xion","dll/rmc/looks/xion/remastered",
                              "dll/rmc/looks/xion/remastered/obj","dll/rmc/looks/xion/remastered/obj/P_EX100.mdlx"};
    for (size_t i=0;i<N(dirs);i++) {snprintf(path,sizeof path,"%s/%s",root,dirs[i]);assert(!mkdir(path,0700));}
    wchar_t folder[600];
    assert(mbstowcs(folder,root,N(folder))<N(folder));
    const wchar_t *saved_folder=rmc_folder;
    rmc_folder=folder;
    assert(body_sheets_ok(1,"P_EX100"));                                      /* no HD sheets: embedded textures */
    snprintf(path,sizeof path,"%s/dll/rmc/looks/xion/remastered/obj/P_EX100.mdlx/-0.dds",root);write_dds(path,0);
    snprintf(path,sizeof path,"%s/dll/rmc/looks/xion/remastered/obj/P_EX100.mdlx/-1.dds",root);write_dds(path,32);
    assert(body_sheets_ok(1,"P_EX100")==0);                                   /* -1 as Pillow wrote it */
    assert(!asset_header(1,"remastered/obj/P_EX100.mdlx/-1.dds","DDS ",4) && asset_header(1,"remastered/obj/P_EX100.mdlx/-0.dds","DDS ",4));
    write_dds(path,0);
    assert(body_sheets_ok(1,"P_EX100"));                                      /* repaired header */
    rmc_folder=saved_folder;
    snprintf(path,sizeof path,"rm -rf '%s'",root);
    assert(!system(path));
}
static void test_weapons(void) {
    char root[]="/tmp/khnmc-dll-weapon-XXXXXX";  /* selftest scratch, removed below */
    assert(mkdtemp(root));
    char path[512];
    const char *const files[]={"weapons","weapons/chakram","weapons/chakram/obj","weapons/chakram/hd"};
    snprintf(path,sizeof path,"%s/dll",root);mkdir(path,0700);
    snprintf(path,sizeof path,"%s/dll/rmc",root);mkdir(path,0700);
    snprintf(path,sizeof path,"%s/dll/rmc/looks",root);mkdir(path,0700);
    snprintf(path,sizeof path,"%s/dll/rmc/looks/axel",root);mkdir(path,0700);
    for (int i=0;i<4;i++) {snprintf(path,sizeof path,"%s/dll/rmc/looks/axel/%s",root,files[i]);mkdir(path,0700);}
    snprintf(path,sizeof path,"%s/dll/rmc/looks/axel/weapons/chakram/obj/W_EX010.mdlx",root);
    FILE *f=fopen(path,"wb");assert(f && fwrite("BAR\1................",1,20,f)==20 && !fclose(f));
    snprintf(path,sizeof path,"%s/dll/rmc/looks/axel/weapons/chakram/hd/-0.dds",root);
    write_dds(path,0);
    wchar_t folder[600];
    assert(mbstowcs(folder,root,N(folder))<N(folder));
    const wchar_t *saved_folder=rmc_folder;
    rmc_folder=folder;
    /* the face slot: 45, with the -39 of packs made before it */
    assert(!strcmp(forms[13].stem,"P_EX100_WI_KH1F") && forms[13].face==45 && legacy_face(13)==39 && legacy_face(12)<0);
    weapon_ready=ready[AXEL] && weapon_file("W_EX010") && asset_header(AXEL,"weapons/chakram/hd/-0.dds","DDS ",4);
    assert(weapon_ready && weapon_file("W_EX010") && !weapon_file("W_EX010_20") && !weapon_file("W_EX010_ROXAS_LIGHT"));
    memset(weapon_bars,0,sizeof weapon_bars);
    snprintf(weapon_bars[0].stem,sizeof weapon_bars[0].stem,"W_EX010");weapon_bars[0].bar=(u64)bodies[1];
    memcpy(weapon_row+8,"W_EX010",8);
    u64 r=(u64)weapon_res;
    wr64(r+8,(u64)weapon_row);wr64(r+16,(u64)bodies[0]);wr64(r+24,0);
    int saved_pref=preference;
    chakrams=0;preference=AXEL;
    resource_open(r,0,0,0);assert(rd64(r+16)==(u64)bodies[0]);              /* Keyblade chosen */
    chakrams=1;preference=0;
    resource_open(r,0,0,0);assert(rd64(r+16)==(u64)bodies[0]);              /* another look */
    preference=AXEL;
    resource_open(r,0,0,0);assert(rd64(r+16)==(u64)bodies[1] && *find_resource(r));
    reopen_original[0]=reopen_original[1]=native_reopen;
    assert(reopen(r,0,0,0)==5 && reopened==1 && !*find_resource(r));          /* native BAR back before the native release */
    resource_open(r,0,0,0);assert(rd64(r+16)==(u64)bodies[1]);
    assert(reopen_entry(r,0,0,0)==5 && reopened==2 && rd64(r+16)==(u64)bodies[0]);
    resource_open(r,0,0,0);assert(rd64(r+16)==(u64)bodies[1]);
    preference=0;
    resource_open(r,0,0,0);assert(rd64(r+16)==(u64)bodies[0] && !*find_resource(r));
    memcpy(weapon_row+8,"W_EX010_20",11);preference=AXEL;
    resource_open(r,0,0,0);assert(rd64(r+16)==(u64)bodies[0]);              /* a keyblade the set lacks */
    memcpy(weapon_row+8,"W_EX010\0\0\0\0",11);
    /* the live rebind of a weapon object */
    u64 w=(u64)weapon_obj;
    memset(weapon_idle,0,sizeof weapon_idle);
    wr64(w+0x910+8,(u64)weapon_row);wr64(w+0x910+16,(u64)bodies[0]);wr64(w+0x910+24,0);
    wr64(w+0x7b0,(u64)instances[0]);wr64(w+0xa88,(u64)models[0]);
    chakrams=1;preference=AXEL;
    assert(bind_weapon(w) && rd64(w+0x7b0)==(u64)instances[1] && rd64(w+0xa88)==(u64)models[1] && weapon_idle[0].owner==w &&
           weapon_idle[0].spare[0]==(u64)instances[0]);
    assert(bind_weapon(w) && rd64(w+0x7b0)==(u64)instances[1]);             /* nothing to change */
    preference=0;
    assert(bind_weapon(w) && rd64(w+0x7b0)==(u64)instances[0] && rd64(w+0x910+16)==(u64)bodies[0] &&
           weapon_idle[0].spare[0]==(u64)instances[1]);
    int before=destroyed;
    end_actor(w,0,0,0);
    assert(destroyed==before+1 && !weapon_idle[0].owner);
    /* the setting: same gates as a switch, stored in rmc.ini, marks the weapons for a rebind */
    weapon_dirty=0;chakrams=0;
    assert(!look_weapon_set(1,0) && chakrams==1 && stored_weapon==1 && weapon_dirty && look_weapon()==1);
    weapon_ready=0;
    assert(!strcmp(look_weapon_set(0,0),"Chakram files missing") && chakrams==1);
    weapon_ready=0;chakrams=0;weapon_dirty=0;preference=saved_pref;
    rmc_folder=saved_folder;
    snprintf(path,sizeof path,"rm -rf '%s'",root);
    assert(!system(path));
}
/* The Holo-Mission companion takes the Xion pack's body with any look and mode, only with its model + sheet -0, and the
 * native BAR is back before every native release. */
static u8 comp_row[64], comp_res[64];
static void test_companion(void) {
    char root[]="/tmp/khnmc-dll-companion-XXXXXX";  /* selftest scratch, removed below */
    assert(mkdtemp(root));
    char path[512];
    const char *const dirs[]={"dll","dll/rmc","dll/rmc/looks","dll/rmc/looks/xion","dll/rmc/looks/xion/obj","dll/rmc/looks/xion/remastered",
                              "dll/rmc/looks/xion/remastered/obj","dll/rmc/looks/xion/remastered/obj/N_PO010_BTL.mdlx"};
    for (size_t i=0;i<N(dirs);i++) {snprintf(path,sizeof path,"%s/%s",root,dirs[i]);assert(!mkdir(path,0700));}
    snprintf(path,sizeof path,"%s/dll/rmc/looks/xion/obj/N_PO010_BTL.mdlx",root);
    FILE *f=fopen(path,"wb");assert(f && fwrite("BAR\1................",1,20,f)==20 && !fclose(f));
    snprintf(path,sizeof path,"%s/dll/rmc/looks/xion/obj/N_PO010_RTN.mdlx",root);       /* RTN without its sheet */
    f=fopen(path,"wb");assert(f && fwrite("BAR\1................",1,20,f)==20 && !fclose(f));
    wchar_t folder[600];
    assert(mbstowcs(folder,root,N(folder))<N(folder));
    const wchar_t *saved_folder=rmc_folder;
    int saved_ready=ready[1],saved_pref=preference,saved_mode=mode;
    rmc_folder=folder;
    assert(!swap_wanted(THEATER_FIRST+1,1));
    snprintf(path,sizeof path,"%s/dll/rmc/looks/xion/obj/P_EX120_NPC_RED.mdlx",root);
    f=fopen(path,"wb");assert(f && fwrite("BAR\1................",1,20,f)==20 && !fclose(f));
    assert(swap_wanted(THEATER_FIRST+1,1) && !swap_wanted(THEATER_FIRST+2,1));
    assert(!swap_wanted(THEATER_FIRST+1,0) && !swap_wanted(THEATER_FIRST+1,ROXAS_HD));
    assert(!companion_files(0) && !companion_files(1));                       /* no HD sheet yet: NMC's own companion */
    snprintf(path,sizeof path,"%s/dll/rmc/looks/xion/remastered/obj/N_PO010_BTL.mdlx/-0.dds",root);
    write_dds(path,0);
    assert(companion_files(0) && !companion_files(1));
    u64 r=(u64)comp_res;
    wr64(r+8,(u64)comp_row);wr64(r+16,(u64)bodies[0]);wr64(r+24,(u64)faces[0]);
    memcpy(comp_row+8,"N_PO010_BTL",12);
    assert(companion_index(r)==0);
    memcpy(comp_row+8,"N_PO010_SIT_RTN",16);assert(companion_index(r)==-1);    /* her keyblade object stays NMC's */
    memcpy(comp_row+8,"N_PO010_BTL\0\0\0\0",16);
    companion_bars[0]=(u64)bodies[1];companion_bars[1]=0;
    for (size_t i=0;i<N(companions);++i) companion_ready[i]=0;
    resource_open(r,0,0,0);assert(rd64(r+16)==(u64)bodies[0] && !*find_resource(r));   /* not ready: stock */
    ready[1]=1;
    for (size_t i=0;i<N(companions);++i) companion_ready[i]=ready[1] && companion_files(i);
    assert(companion_ready[0] && !companion_ready[1]);
    for (int look=0;look<LOOKS;look++) for (int m=0;m<=6;m+=3) {                 /* any look, any campaign */
        preference=look;mode=m;
        resource_open(r,0,0,0);
        assert(rd64(r+16)==(u64)bodies[1] && rd64(r+24)==(u64)faces[0] && *find_resource(r) && (*find_resource(r))->body==(u64)bodies[0]);
    }
    reopen_original[0]=reopen_original[1]=native_reopen;
    int before=reopened;
    assert(reopen(r,0,0,0)==5 && reopened==before+1 && !*find_resource(r));    /* native BAR back before the native release */
    resource_open(r,0,0,0);assert(rd64(r+16)==(u64)bodies[1]);
    release_original=ignore;
    resource_end(r,0,0,0);assert(rd64(r+16)==(u64)bodies[0] && !*find_resource(r));
    memcpy(comp_row+8,"N_PO010_RTN",12);
    resource_open(r,0,0,0);assert(rd64(r+16)==(u64)bodies[0] && !*find_resource(r));   /* RTN lacks its sheet */
    ready[1]=0;
    for (size_t i=0;i<N(companions);++i) companion_ready[i]=ready[1] && companion_files(i);
    assert(!companion_ready[0]);                                               /* no complete Xion pack: stock */
    for (size_t i=0;i<N(companions);++i) {companion_ready[i]=0;companion_bars[i]=0;}
    ready[1]=saved_ready;preference=saved_pref;mode=saved_mode;rmc_folder=saved_folder;
    snprintf(path,sizeof path,"rm -rf '%s'",root);
    assert(!system(path));
}

/* T103: a switch whose new instance does not fit the field heap is refused before the native builder runs (it would write
 * through the null block it gets); with room it builds once.  Regular Xion's 4.6 MB body: 12 groups, vf8 190560, 229 bones. */
static u64 groups_of(u64 m,u64 b,u64 c,u64 d){(void)m;(void)b;(void)c;(void)d;return 12;}
static u64 vf8_of(u64 m,u64 b,u64 c,u64 d){(void)m;(void)b;(void)c;(void)d;return 190560;}
static _Alignas(16) u8 heap[0x100],builder_vtable[96],header[32];
static void heap_gap(u64 gap) {
    u64 h=(u64)heap;
    memset(heap,0,sizeof heap);
    wr64(h,data_at(0x5b2bb0));
    wr64(h+0x48,h+0x60+0x20+gap);          /* end */
    wr64(h+0x60,h+0x60+0x20+gap);          /* head block: next = end */
    wr32(h+0x70,0x20);
    test_allocator=h;
}
/* T103 validation: freeing a spare gives its bytes back to the gap (the fake heap has one gap; see heap_gap). */
static u64 grow_to;
static u64 destroy_grow(u64 mdl,u64 alloc,u64 inst,u64 d){
    u64 r=destroy(mdl,alloc,inst,d);
    if (grow_to) heap_gap(grow_to);
    return r;
}
static void test_heap_gate(void) {
    setup();
    char root[]="/tmp/rmc-look-heap-XXXXXX",path[600];
    assert(mkdtemp(root));
    snprintf(path,sizeof path,"%s/dll",root);assert(!mkdir(path,0700));
    wchar_t folder[600];
    assert(mbstowcs(folder,root,N(folder))<N(folder));
    const wchar_t *saved_folder=rmc_folder;
    rmc_folder=folder;note_off=0;
    assert(instance_need(12,190560,229)==437008+0x60+0x4000 && instance_need(3,21568,229)==99024+0x60+0x4000);
    memcpy(builder_vtable,vtable,sizeof builder_vtable);
    wr64((u64)builder_vtable+0x40,(u64)rmc_site(0x1c21e0));
    wr64((u64)builder_vtable+0x48,(u64)destroy_grow);
    wr64((u64)builder_vtable+0x58,(u64)groups_of);wr64((u64)builder_vtable+0x8,(u64)vf8_of);
    wr16((u64)header+0x10,229);
    for (int i=0;i<4;i++) {wr64((u64)models[i],(u64)builder_vtable);wr64((u64)models[i]+8,(u64)header);}   /* one model class */
    u64 a=(u64)actor;
    const u64 need=437008+0x60+0x4000;
    /* 1. one byte short and nothing to free: the switch is NOT refused -- it waits, before the builder, actor untouched */
    heap_gap(need-1);
    assert(!strcmp(look_request(1,0),"Switching at the next area") && waiting==1);
    assert(!built && look_current()==0 && rd64(a+0x7b0)==(u64)instances[0] && rd64(a+0x920)==(u64)bodies[0] &&
           rd64(a+0x928)==(u64)faces[0] && !idle[0].owner);
    for (int i=0;i<WAIT_RETRY+1;i++) look_frame();   /* still no room: still waiting, nothing built */
    assert(!built && waiting==1 && look_current()==0);
    /* 2. room comes (another room's heap, a freed block): the waiting switch builds and commits by itself */
    heap_gap(need);
    for (int i=0;i<WAIT_RETRY+1 && waiting>=0;i++) look_frame();
    assert(waiting<0 && built==1 && look_current()==1 && rd64(a+0x7b0)==(u64)instances[1] && idle[0].spare[0]==(u64)instances[0]);
    /* 3. a newer request replaces a waiting one */
    heap_gap(need-1);
    for (int i=0;i<SPARE_SETTLE;i++) look_frame();
    assert(!strcmp(look_request(2,0),"Switching at the next area") && waiting==2);
    assert(destroyed==1 && !idle[0].spare[0]);   /* the settled Roxas spare was freed while looking for room */
    heap_gap(need);
    assert(!look_request(0,0) && waiting<0 && look_current()==0 && built==2);   /* Roxas: built again */
    for (int i=0;i<3;i++) look_frame();
    /* 4. a spare replaced within SPARE_SETTLE frames is kept; once settled, freeing it makes the room */
    heap_gap(need-1);grow_to=need;
    assert(!strcmp(look_request(2,0),"Switching at the next area") && destroyed==1 && idle[0].spare[0]==(u64)instances[1]);
    for (int i=0;i<SPARE_SETTLE+WAIT_RETRY+1 && waiting>=0;i++) look_frame();
    assert(waiting<0 && destroyed==2 && !idle[0].spare[0] && built==3 && look_current()==2 && rd64(a+0x7b0)==(u64)instances[2]);
    grow_to=0;
    /* 5. the freed place is a hole before the Roxas spare: the Roxas spare is still found and reused (no build, no wait) */
    assert(!idle[0].spare[0] && idle[0].spare[1]==(u64)instances[0]);
    heap_gap(need-1);
    for (int i=0;i<SPARE_SETTLE;i++) look_frame();
    assert(!look_request(0,0) && waiting<0 && built==3 && look_current()==0 && rd64(a+0x7b0)==(u64)instances[0]);
    /* 6. five replacements inside the window: the one the ring dropped is still not freed */
    for (u64 i=1;i<=5;i++) spare_retired(0x1000*i);
    assert(spare_settling(0x1000) && spare_settling(0x9990));
    for (int i=0;i<SPARE_SETTLE;i++) look_frame();
    assert(!spare_settling(0x1000));
    snprintf(path,sizeof path,"%s/dll/rmc-character.log",root);
    FILE *f=fopen(path,"rb");assert(f);
    char text[8192]={0};
    assert(fread(text,1,sizeof text-1,f)>0);fclose(f);
    assert(strstr(text,"request target=1 save=0 current=0: accepted") && strstr(text,"waits for room: target=1") &&
           strstr(text,"need=453488") && strstr(text,"build target=1") && strstr(text,"waiting target=1 builds") &&
           strstr(text,"committed target=1") && strstr(text,"waiting target=2 replaced") &&
           strstr(text,"heap released 1 spares") && !strstr(text,"refused"));
    remove(path);
    snprintf(path,sizeof path,"%s/dll/rmc-character.prev.log",root);remove(path);   /* none before this session: no-op */
    snprintf(path,sizeof path,"%s/dll",root);assert(!rmdir(path));rmdir(root);
    rmc_folder=saved_folder;note_off=1;   /* no step log from the other tests (argc==2: the installed mod folder) */
    /* leave the plugin as the other tests expect it */
    end_actor(a,0,0,0);resource_end(a+0x910,0,0,0);
    look_reset();finishing=gauge_pending=0;test_allocator=0;built=0;destroyed=0;
    for (int i=0;i<4;i++) wr64((u64)models[i],(u64)vtable);
}
static void test_interrupted_scene(void) {
    setup();
    u32 id=572;
    scene_actor(&id);
    assert(high_scene && !strcmp(field_blocked(1),"Cutscene active"));
    finishing=gauge_pending=1;
    look_reset();  /* Loading a save can bypass the scene-end callback. */
    assert(!field_blocked(1));
    assert(!look_reason(0));
    wr8(data_at(0x9ba8d1),1);
    assert(!strcmp(field_blocked(1),"Cutscene active"));
    free(rmc_base);
    rmc_base=NULL;
}

int main(int argc,char **argv) {
    test_interrupted_scene();
#if RMC_TWO_LOOKS
    memset(ready, 1, sizeof ready);
    for (int look=0; look<LOOKS; ++look)
        assert(look_available(look)==(look==0 || look==1));
    saved_look=2;
    assert(look_current()==1);
    saved_look=AXEL;
    assert(look_current()==0);
    saved_look=ROXAS_HD;
    assert(look_current()==0);
    ready[1]=0;
    saved_look=2;
    assert(look_current()==0);
    saved_look=-1;
    setup();
    u64 player=(u64)actor;
    const unsigned combat_offsets[]={0x158,0x930,0xd50,0xd60,0xd68};
    for(size_t i=0;i<N(combat_offsets);++i) wr64(player+combat_offsets[i],i+1);
    switch_to(1);
    switch_to(0);
    for(size_t i=0;i<N(combat_offsets);++i) assert(rd64(player+combat_offsets[i])==i+1);
    free(rmc_base);
    if (argc==2) {
        wchar_t folder[1024];
        assert(mbstowcs(folder,argv[1],N(folder))<N(folder));
        rmc_folder=folder;
        assert(inspect_pack(1));
    }
    puts("Roxas and unhooded Xion only; legacy looks fall back, moveset and weapon pointers are preserved");
    return 0;
#endif
    wchar_t folder[1024];
    if (argc==3 && !strcmp(argv[1],"--roxas-hd")) {
        assert(mbstowcs(folder,argv[2],N(folder))<N(folder));
        rmc_folder=folder;
        test_roxas_hd_release();
        return 0;
    }
    if (argc==2) {
        assert(mbstowcs(folder,argv[1],N(folder))<N(folder));
        rmc_folder=folder;
        for(int i=0;i<3;i++) assert(inspect_pack(i));
        inspect_installed_bars();
        puts("all installed model, face, DDS and SCD pack headers passed");
        puts(inspect_pack(3) ? "the installed Axel pack's headers passed" : "no complete Axel pack installed: the look is not offered");
    }
    u8 bar[64]={0};
    memcpy(bar,"BAR\1",4);wr32((u64)bar+4,2);
    wr16((u64)bar+16,4);wr32((u64)bar+24,48);wr32((u64)bar+28,8);
    wr16((u64)bar+32,7);wr32((u64)bar+40,56);wr32((u64)bar+44,8);
    assert(valid_bar((u64)bar,sizeof bar,0) && !valid_bar((u64)bar,sizeof bar,1));
    wr32((u64)bar+24,UINT32_MAX);
    assert(!valid_bar((u64)bar,sizeof bar,0));
    look_plan();
    note_off=1;
    test_heap_gate();
    test_switches();test_pool();test_voice();test_weapons();test_companion();test_dds();
    u32 id=571;scene_actor(&id);assert(id==84 && !high_scene);
    id=572;scene_actor(&id);assert(id==572 && high_scene);
    ready[2]=0;id=571;scene_actor(&id);assert(id==571);
    {   /* Gated by [character] scene_look, default 0): with 0 the story rigs and high Sora keep Roxas in an
         * ordinary campaign, with 1 they follow the look in any campaign; the campaign modes always follow. */
        int saved_mode=mode;mode=0;
        assert(!campaign_mode() && !campaign_axel());
        for(int sl=0;sl<=1;sl++){
            scene_look=sl;
            assert((swap_wanted(HIGH_SORA+1,1)!=0)==sl && (swap_wanted(HIGH_SORA+4,3)!=0)==sl);
            assert(swap_wanted(0,2) && !swap_wanted(HIGH_SORA+1,0) && !swap_wanted(-1,1));
            high_scene=0;assert(!swap_wanted(HIGH_SORA,1));
            high_scene=1;assert(swap_wanted(HIGH_SORA,0) && (swap_wanted(HIGH_SORA,1)!=0)==sl);
        }
        /* the campaign modes still follow with scene_look=0 (the scene-off default only affects a picked look) */
        scene_look=0;high_scene=1;mode=2;
        assert(campaign_mode() && swap_wanted(HIGH_SORA+1,1) && swap_wanted(HIGH_SORA,1));
        mode=6;
        assert(campaign_axel() && swap_wanted(HIGH_SORA+4,3) && swap_wanted(HIGH_SORA,3));
        high_scene=0;mode=0;
        u8 form_row[64]={0},res[64]={0};
        wr64((u64)res+8,(u64)form_row);
        strcpy((char *)form_row+8,"H_EX500_BTLF");assert(form_index((u64)res)==HIGH_SORA);
        strcpy((char *)form_row+8,"H_EX500_ULTF");assert(form_index((u64)res)==HIGH_SORA);
        strcpy((char *)form_row+8,"H_EX500_NM");assert(form_index((u64)res)==-1);
        strcpy((char *)form_row+8,"P_EX120_NPC_RED");
        assert(form_index((u64)res)==THEATER_FIRST+1);
        assert(!swap_wanted(THEATER_FIRST+1,0));
        strcpy((char *)form_row+8,"H_EX510");assert(form_index((u64)res)==HIGH_SORA+3);
        high_scene=0;ready[2]=1;id=200;scene_actor(&id);assert(id==200 && high_scene);
        high_scene=0;ready[2]=0;mode=saved_mode;scene_look=0;
    }
    puts("T103: an instance without room in the field heap waits (never refused) before the native builder, settled spares are freed for it, the wait builds when room comes; the switch step log passed");
    puts("field model, face, save gating, actor teardown, mode defaults, voice retries and scene selection passed");
    puts("story rigs and high Sora follow the look only with scene_look=1 or in a mode, Drive-form high Sora -> H_EX500 row, explicit H_EX500_BTLF scene passed");
    puts("four looks: Axel pack presence, the 21-switch loops, the Axel Won't Cry default, shop face and voice set passed");
    puts("the Axel look's chakram set: weapon resources, native BARs back before reopen, live weapon rebind, the setting, face slot 45 passed");
    puts("Holo-Mission companion Xion -> Xion pack body with any look/mode, model + sheet -0 required, native BAR back before release passed");
}
