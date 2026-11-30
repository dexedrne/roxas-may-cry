#pragma once
#include <stdint.h>

void campaign_plan(void);
int campaign_mode(void);
int campaign_axel(void);
int campaign_saved_look(void);
void campaign_store_look(int look);
const unsigned char *campaign_message(int id);
int title_screen(void);

void campaign_command_done(uint64_t controller, uint64_t actor);
uint64_t campaign_progress_actor(void);
uint64_t campaign_recovery_sheet(uint64_t sheet);
void campaign_frame(void);
void campaign_handback(void);
