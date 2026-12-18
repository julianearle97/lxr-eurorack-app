/* Deterministic kit-change and CLP/CYM regression tests.
 * Uses the real SampleVoiceControl and SampleVoiceBank engines, with a small
 * substitute for the compiled sample bank. No hardware-specific dependencies.
 */
#include "Soundengine/SampleVoiceControl.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <pthread.h>
const int8_t lxr_custom_samples[96]={
    [0]=127,[8]=127,[16]=127,[24]=127,[32]=127,[40]=127,
    [48]=127,[56]=127,[64]=127,[72]=127,[80]=127,[88]=127
};
const uint32_t lxr_custom_sample_offsets[12]={
    0,8,16,24,32,40,48,56,64,72,80,88
};
const uint32_t lxr_custom_sample_lengths[12]={
    8,8,8,8,8,8,8,8,8,8,8,8
};
const int8_t lxr_old_ride[66150]={127};
static void apply_kit(uint8_t kit){
    SampleVoiceControl_beginKit();
    for(uint8_t v=0;v<7;v++){
        const uint8_t enabled=(uint8_t)(((v+kit)&1u)==0u);
        SampleVoiceControl_set(v,enabled,(uint8_t)((v+kit)%12),64,127);
    }
}
/* Simulates kit/menu writes preempting audio playback. Only the audio
 * processing thread calls sync/trigger/render; UI only publishes settings.
 */
static void *ui_kit_churn(void *unused){
    (void)unused;
    for(unsigned k=0;k<10000;k++){
        SampleVoiceControl_beginKit();
        for(uint8_t v=0;v<7;v++){
            SampleVoiceControl_set(v,((k+v)&1u)==0u,(uint8_t)((k+v)%12),64,127);
        }
    }
    return 0;
}
int main(void){
    int16_t buffer[16];
    SampleVoiceControl_init();
    /* 128 different kits repeatedly; every one of seven voices is exercised.
       A disabled voice must never inherit its previous kit's playback mode. */
    for(unsigned round=0;round<100;round++){
        for(unsigned kit=0;kit<128;kit++){
            apply_kit((uint8_t)kit);
            for(uint8_t v=0;v<7;v++){
                uint8_t enabled=(uint8_t)(((v+kit)&1u)==0u);
                assert(SampleVoiceControl_isSample(v)==enabled);
                SampleVoiceControl_trigger(v,127);
                SampleVoiceControl_render(v,buffer,8);
                if(enabled){assert(buffer[0]>10000);}
                else for(unsigned k=0;k<8;k++)assert(buffer[k]==0);
            }
        }
    }
    /* The formerly failing CLP/CYM voice is index four. */
    for(unsigned i=0;i<10000;i++){
        SampleVoiceControl_beginKit();
        SampleVoiceControl_set(4,1,4,64,127);
        SampleVoiceControl_set(4,1,4,64,127); /* idempotent trigger reconcile */
        SampleVoiceControl_trigger(4,127);
        SampleVoiceControl_render(4,buffer,8);
        assert(buffer[0]>10000);
        SampleVoiceControl_beginKit();
        assert(!SampleVoiceControl_isSample(4));
    }
    pthread_t updater;
    assert(pthread_create(&updater,0,ui_kit_churn,0)==0);
    for(unsigned k=0;k<10000;k++){
        for(uint8_t v=0;v<7;v++){
            SampleVoiceControl_trigger(v,127);
            SampleVoiceControl_render(v,buffer,8);
        }
    }
    assert(pthread_join(updater,0)==0);
    SampleVoiceControl_beginKit();
    for(uint8_t v=0;v<7;v++)SampleVoiceControl_set(v,1,4,64,127);
    for(uint8_t v=0;v<7;v++){
        assert(SampleVoiceControl_isSample(v));
        SampleVoiceControl_trigger(v,127);
        SampleVoiceControl_render(v,buffer,8);
        assert(buffer[0]>10000);
    }
    puts("sample kit cycling, CLP/CYM, and concurrent UI publication tests passed");
    return 0;
}
