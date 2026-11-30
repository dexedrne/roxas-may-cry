#pragma once
#include <stddef.h>
void look_plan(void);
void look_frame(void);
const char *look_request(int target,int save);
const char *look_reason(int save);
void look_reset(void);
int look_current(void);
int look_available(int target);
void look_save_open(void);
void look_shopface(char *path,size_t cap);
/* The Axel look's weapon: the chakram set is installed; the setting (0 Keyblade, 1 Chakrams); change it (NULL, or why not). */
int look_weapon_ready(void);
int look_weapon(void);
const char *look_weapon_set(int value,int save);
int look_dds_game_format(const unsigned char *b,size_t n);   /* see look.c */
