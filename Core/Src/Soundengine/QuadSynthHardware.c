/* Modified LXR firmware, GPL-3.0-only. */
#include "main.h"
#include "IO/adcPots.h"
#include "Soundengine/config.h"
#include "Soundengine/TriggerProcessor.h"
#include "Soundengine/QuadSynth.h"
void qs_hardware_render(int16_t *out,int16_t *out2){
 static const uint16_t gp[]={EXTI15_Trigger_1_Pin,EXT11I_Trigger_2_Pin,EXT10I_Trigger_3_Pin,EXTI14_Trigger_4_Pin};
 static const uint16_t ap[]={Accent_1_Pin,Accent_2_Pin,Accent_3_Pin,Accent_4_Pin,Accent_5_Pin,Accent_6_Pin};
 float cv[4];uint8_t gates=0,edges=0,accents=0; uint32_t pins=GPIOD->IDR;
 for(unsigned i=0;i<4;i++){
  cv[i]=1.f-((adc_buf[8+i]>>4)/4096.f);
  if(!(pins&gp[i]))gates|=1u<<i;
  uint32_t state=__get_PRIMASK();__disable_irq();
  if(Trigger_getVoiceTriggered(i)){edges|=1u<<i;Trigger_resetVoiceTriggered(i);}
  __set_PRIMASK(state);
 }
 for(unsigned i=0;i<6;i++)if(!(pins&ap[i]))accents|=1u<<i;
 qs_render(out,out2,OUTPUT_DMA_SIZE,cv,gates,edges,accents);
}
