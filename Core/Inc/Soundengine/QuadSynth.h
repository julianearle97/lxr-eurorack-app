/* Modified LXR firmware, GPL-3.0-only. See NOTICE.md. */
#ifndef QUAD_SYNTH_H
#define QUAD_SYNTH_H
#include <stdint.h>
#define QS_VOICES 4
#define QS_MODS 3
enum QSParam { QS_WAVE, QS_NOTE, QS_OCT, QS_FINE, QS_FMWAVE, QS_FMDEPTH,
 QS_FMSEMI, QS_FMFINE, QS_FMMIX, QS_FMFB, QS_ATTACK, QS_DECAY, QS_SUSTAIN,
 QS_RELEASE, QS_FILTER, QS_CUTOFF, QS_RESONANCE, QS_KEY, QS_FATTACK,
 QS_FDECAY, QS_FSUSTAIN, QS_FRELEASE, QS_FAMOUNT, QS_LEVEL, QS_DRIVE,
 QS_OUTPUT, QS_COUNT };
typedef struct { int16_t source, target, amount; } QSMod;
typedef struct { int16_t p[QS_COUNT]; QSMod mod[QS_MODS]; } QSPatch;
typedef struct { const char *label; int16_t min,max,def; } QSParamInfo;
extern const QSParamInfo qs_info[QS_COUNT];
extern QSPatch qs_patch[QS_VOICES];
extern volatile uint8_t qs_manual[QS_VOICES];
void qs_init(void);
void qs_tune(void);
float qs_cv_octaves(float normalized);
void qs_render(int16_t *out, int16_t *out2, unsigned n,
               const float cv[4], uint8_t gates, uint8_t edges, uint8_t accents);
void qs_hardware_render(int16_t *out,int16_t *out2);
void qs_ui_init(void);
void qs_ui_button(uint8_t b,uint8_t down);
uint8_t qs_ui_knob(uint8_t knob,int16_t delta);
void qs_ui_encoder(int8_t delta,uint8_t button);
void qs_ui_paint(void);
void qs_ui_service(void);
#endif
