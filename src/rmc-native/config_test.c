#define _GNU_SOURCE
#include "config.h"
#include <assert.h>
#include <string.h>

static int from_memory(const char *text, size_t length, char *error)
{
    FILE *file = fmemopen((void *)text, length, "r");
    assert(file);
    int result = rmc_config_load(file, error, 256);
    assert(fclose(file) == 0);
    return result;
}

static void edit_round_trip(void)
{
    const char original[]="\xef\xbb\xbf; old profile\r\n[Cheats]\r\n cheat_EXP_mult = 3\r\ncheat_exp_mult=5\r\n[debug]\r\ndebug_on=1";
    FILE *a=fmemopen((void *)original,sizeof original-1,"r"), *b=tmpfile(), *c=tmpfile();
    char result[256]={0},error[256];
    assert(a && b && c && rmc_config_edit(a,b,"cheats","cheat_exp_mult",10));
    rewind(b);
    assert(rmc_config_edit(b,c,"display","title_logo",5));
    rewind(c);
    assert(fread(result,1,sizeof result-1,c)>0);
    assert(strstr(result,"; old profile\r\n[Cheats]\r\ncheat_exp_mult=10\r\ncheat_exp_mult=5"));
    assert(strstr(result,"debug_on=1\r\n[display]\r\ntitle_logo=5\r\n"));
    rewind(c);
    assert(rmc_config_load(c,error,sizeof error) && rmc_int("cheats","cheat_exp_mult")==10);
    assert(rmc_int("debug","debug_on")==1 && rmc_int("display","title_logo")==5);
    rewind(a);
    assert(!rmc_config_edit(a,b,"cheats","cheat_exp_mult",4));
    assert(!rmc_config_edit(a,b,"bad","key",4));
    fclose(a);fclose(b);fclose(c);
}

int main(void)
{
    edit_round_trip();
    /* Appending a missing option terminates the last comment with CRLF. */
    char ini[1030] = ";\r\n;";
    memset(ini+4, 'x', sizeof ini-4);
    char reason[256];
    assert(from_memory(ini, 1026, reason));
    FILE *src = fmemopen(ini, 1026, "r"), *out = tmpfile();
    assert(src && out && rmc_config_edit(src, out, "character", "look", 1));
    rewind(out);
    assert(rmc_config_load(out, reason, sizeof reason) && rmc_int("character","look")==1);
    fclose(src);
    fclose(out);
    assert(!from_memory(ini, 1027, reason));
    char error[256];
    assert(rmc_config_load(NULL, error, sizeof error));
    assert(rmc_int("display","title_credit")==1);
    const char show[]="[display]\ntitle_credit=show";
    assert(from_memory(show,sizeof show-1,error) && !rmc_int("display","title_credit"));
    assert(rmc_int("kh2.cache", "size") == 524288);
    assert(rmc_int("gameplay", "axel_mode") == 1 && rmc_int("gameplay", "xion_modes") == 1 && rmc_int("character", "look") == 0);
    const char axel[]="[gameplay]\naxel_mode=off\n[character]\nlook=3";
    assert(from_memory(axel,sizeof axel-1,error) && !rmc_int("gameplay","axel_mode") && rmc_int("character","look")==3);
    const char four[]="[character]\nlook=4";
    assert(from_memory(four,sizeof four-1,error) && rmc_int("character","look")==4);
    assert(rmc_config_load(NULL, error, sizeof error) && rmc_int("gameplay","axel_mode")==1);
    assert(rmc_int("character", "axel_weapon") == 0);                      /* Keyblade by default */
    const char chakrams[]="[character]\naxel_weapon=1";
    assert(from_memory(chakrams,sizeof chakrams-1,error) && rmc_int("character","axel_weapon")==1);
    const char weapon2[]="[character]\naxel_weapon=2";
    assert(!from_memory(weapon2,sizeof weapon2-1,error) && rmc_int("character","axel_weapon")==1);
    assert(rmc_config_load(NULL, error, sizeof error) && rmc_int("character","axel_weapon")==0);
    assert(rmc_int("character", "scene_look") == 0);                        /* off by default: a picked look stays out of scenes */
    const char scene_look[]="[character]\nscene_look=1";
    assert(from_memory(scene_look,sizeof scene_look-1,error) && rmc_int("character","scene_look")==1);
    assert(rmc_config_load(NULL, error, sizeof error) && rmc_int("character","scene_look")==0);
    assert(rmc_int("worlds", "worldpoint_amount") == 54);
    assert(!rmc_int("antiform", "disable_random_anti"));
    assert(rmc_int("combat", "proud_party_dmg") == 125);
    assert(rmc_value("combat", "CursorRemain", 18) == 18);
    assert(rmc_value("camera", "camera_patches_indoors", 5) == 0.004999999888);

    FILE *preset = fopen("../../dll/rmc.ini", "rb");
    assert(preset && rmc_config_load(preset, error, sizeof error));
    assert(rmc_int("display","title_credit"));
    assert(rmc_int("gameplay","axel_mode") == 1);   /* the shipped rmc.ini names the key */
    assert(fclose(preset) == 0);
    const char valid[] = "\xef\xbb\xbf[Combat]\r\n beginner_HP_mult = 3.5\n"
        "begginer_hp_mult=4\n beginner_hp_mult=2\n[worlds]\nsymbol_di=1000, 1,2,3,255\n"
        "[retry]\nretry=TrUe";
    assert(from_memory(valid, sizeof valid - 1, error));
    assert(rmc_value("combat", "beginner_hp_mult", 0) == 3.5);
    assert(rmc_value("worlds", "symbol_di", 4) == 255);
    assert(rmc_int("retry", "retry") == 1);

    const char *bad[] = {
        "[cheats]\ncheat_drop_mult=4", "[cheats]\ncheat_exp_mult=1.5",
        "[forms]\nvalor_growth=0,1,2,3", "[worlds]\nsymbol_di=12,1,2,3,256",
        "[forms]\nvalor_growth=0,1.5,2,3,4", "[forms]\nvalor_growth=0,1,2,3,4,",
        "[display]\ntitle_credit=maybe", "[debug]\nturbo_speed=nan", "[combat]\nblow_gravity=1junk", "[oops]",
        "[debug]\nunknown_key=0", "[retry]\nretry=maybe", "[kh2.cache]\nplayer=-1"
    };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        assert(!from_memory(bad[i], strlen(bad[i]), error));
        assert(strstr(error, "rmc.ini line"));
        assert(rmc_value("combat", "beginner_hp_mult", 0) == 3.5);
    }
    const char screen_ok[] = "[display]\ntitle_screen=2";
    assert(from_memory(screen_ok, sizeof screen_ok - 1, error) && rmc_int("display", "title_screen") == 2);
    const char screen_range[] = "[display]\ntitle_screen=3";              /* a bad title screen reads as Roxas, never a failed load */
    assert(from_memory(screen_range, sizeof screen_range - 1, error) && rmc_int("display", "title_screen") == 0);
    const char screen_word[] = "[display]\ntitle_screen=xion";
    assert(from_memory(screen_word, sizeof screen_word - 1, error) && rmc_int("display", "title_screen") == 0);
    const char nul[] = "[combat]\nblow_gravity=1\0junk";
    assert(!from_memory(nul, sizeof nul - 1, error));
    assert(strstr(error, "NUL"));
    puts("config: shipped defaults, tuples, legacy keys, predicates and invalid input passed");
    return 0;
}
