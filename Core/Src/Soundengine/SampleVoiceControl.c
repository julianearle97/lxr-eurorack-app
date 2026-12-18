/* Unofficial custom firmware: sample render dispatcher.
 * DSP state is ONLY modified from the audio-processing context.
 * UI/kit code publishes one atomic 32-bit configuration word per voice.
 * This prevents 64-bit playback cursor mutations from interrupting DMA
 * rendering on the STM32F7 (32-bit ARM).
 *
 * Copyright (C) 2026, GPL-3.0-only.
 */
#include "Soundengine/SampleVoiceControl.h"
#include "Soundengine/SampleVoiceBank.h"
#include "Soundengine/UserSampleBank.h"
#include <stdint.h>
extern const int8_t lxr_old_ride[66150];
static SampleVoiceBank bank;
static uint8_t initialized=0;
static uint8_t active_hat=5;

/* Aligned 32-bit loads/stores are indivisible on Cortex-M7.
 * 0..7 mode, 8..15 sample slot, 16..23 pitch, 24..31 volume.
 * Store a complete voice update in ONE write; never copy a multi-byte
 * structure across a preempting audio interrupt. */
static volatile uint32_t desired[SAMPLE_VOICE_COUNT];
static uint32_t applied[SAMPLE_VOICE_COUNT];
static volatile uint32_t kit_generation;
static uint32_t applied_generation;

static uint32_t pack(uint8_t enabled,uint8_t slot,uint8_t pitch,uint8_t volume){
    return (uint32_t)(enabled?1u:0u) |
        ((uint32_t)slot<<8) |
        ((uint32_t)pitch<<16) |
        ((uint32_t)volume<<24);
}
void SampleVoiceControl_init(void){
    if(initialized)return;
    SampleVoiceBank_init(&bank);
    for(unsigned i=0;i<12;i++)
        if(lxr_custom_sample_lengths[i])
            SampleVoiceBank_assign(&bank,i,
                lxr_custom_samples+lxr_custom_sample_offsets[i],
                lxr_custom_sample_lengths[i]);
    /* Former HT3 slot (6): old full-length ride. */
    SampleVoiceBank_assign(&bank,5,lxr_old_ride,66150);
    for(unsigned i=0;i<SAMPLE_VOICE_COUNT;i++)applied[i]=UINT32_MAX;
    initialized=1;
}
/* Called by UI/kit thread: only publish the requested reset.
 * Do NOT mutate the live sample bank or playback phase here. */
void SampleVoiceControl_beginKit(void){
    /* Publish SYN for every voice before advancing the kit epoch.
     * An audio block interrupting this transition cannot resurrect
     * an enabled sample from the previous kit.
     */
    for(uint8_t voice=0; voice<SAMPLE_VOICE_COUNT; ++voice)
        __atomic_store_n(&desired[voice],0u,__ATOMIC_RELEASE);
    __atomic_add_fetch(&kit_generation,1u,__ATOMIC_RELEASE);
}
void SampleVoiceControl_set(uint8_t voice,uint8_t enabled,uint8_t slot,uint8_t pitch,uint8_t volume){
    if(voice>=SAMPLE_VOICE_COUNT)return;
    __atomic_store_n(&desired[voice],pack(enabled,slot%SAMPLE_SLOT_COUNT,pitch,volume),__ATOMIC_RELEASE);
}
/* This is run exclusively from mixer_calcNextSampleBlock() (or a host test).
 * Note-trigger functions may call it too; they run in the same audio context.
 */
void SampleVoiceControl_sync(void){
    SampleVoiceControl_init();
    const uint32_t generation=__atomic_load_n(&kit_generation,__ATOMIC_ACQUIRE);
    if(generation!=applied_generation){
        for(uint8_t i=0;i<SAMPLE_VOICE_COUNT;i++){
            SampleVoiceBank_stop(&bank,i);
            bank.voices[i].enabled=0u;
            applied[i]=UINT32_MAX;
        }
        active_hat=5;
        applied_generation=generation;
    }
    for(uint8_t i=0;i<SAMPLE_VOICE_COUNT;i++){
        const uint32_t config=__atomic_load_n(&desired[i],__ATOMIC_ACQUIRE);
        if(config==applied[i])continue;
        SampleVoiceBank_setVoice(&bank,i,
            (uint8_t)(config&1u),
            (uint8_t)((config>>8)&255u),
            (uint8_t)((config>>16)&255u),
            (uint8_t)((config>>24)&255u));
        applied[i]=config;
    }
}
uint8_t SampleVoiceControl_isSample(uint8_t voice){
    if(voice>=SAMPLE_VOICE_COUNT)return 0;
    SampleVoiceControl_sync();
    return bank.voices[voice].enabled;
}
void SampleVoiceControl_trigger(uint8_t voice,uint8_t velocity){
    if(voice>=SAMPLE_VOICE_COUNT)return;
    SampleVoiceControl_sync();
    if(voice==5 || voice==6){
        active_hat=voice;
        if(voice==5)SampleVoiceBank_stop(&bank,6);
        else SampleVoiceBank_stop(&bank,5);
    }
    SampleVoiceBank_trigger(&bank,voice,velocity);
}
void SampleVoiceControl_render(uint8_t voice,int16_t *out,uint32_t frames){
    SampleVoiceControl_sync();
    SampleVoiceBank_render(&bank,voice,out,frames);
}
uint8_t SampleVoiceControl_activeHat(void){return active_hat;}
