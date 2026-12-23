/* Unofficial LXR dual-mode application, GPL-3.0-only. */
#ifndef DUAL_INSTRUMENT_H
#define DUAL_INSTRUMENT_H
#include <stdint.h>
#define DUAL_DRUM 0
#define DUAL_SYNTH 1
extern uint8_t dual_mode;
void dual_boot_read(void); /* mounted SD, defaults to drums */
void dual_drum_prepare(void); /* choose legacy or dedicated drum folder */
void dual_drum_project_path(char *path,unsigned nr);
const char *dual_drum_state_path(void);
uint8_t dual_overlay_active(void);
uint8_t dual_button(uint8_t button,uint8_t down);
uint8_t dual_encoder(int8_t delta,uint8_t down);
uint8_t dual_knob(uint8_t knob,int16_t delta);
void dual_paint(void);
void dual_service(void);
void dual_open_drum_settings(void);
int dual_synth_mount(void); /* synth-only storage mount */
#endif
