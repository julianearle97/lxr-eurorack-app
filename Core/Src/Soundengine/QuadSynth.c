/* Modified LXR firmware, GPL-3.0-only. Uses the stock LXR oscillator wavetables. */
#include "Soundengine/QuadSynth.h"
#include <math.h>
#include <string.h>
#ifndef QS_HOST_TEST
#include "Soundengine/DSPAudio/wavetable.h"
#include "Soundengine/config.h"
#else
#define REAL_FS 44140.f
extern const int16_t sine_table[4097],triTable[11][1024],recTable[11][1024],sawTable[11][1024];
#endif
#define COMB_SIZE 4096u
#define PI 3.14159265358979323846f
const QSParamInfo qs_info[QS_COUNT] = {
 {"wav",0,3,0},{"nte",0,11,0},{"oct",-3,3,0},{"fin",-50,50,0},
 {"wav",0,3,0},{"amt",0,100,0},{"semi",-36,36,0},{"det",-100,100,0},
 {"mix",0,100,0},{"fdb",0,100,0},
 {"atk",0,100,5},{"dec",0,100,35},{"sus",0,100,80},{"rel",0,100,30},
 {"typ",0,4,0},{"cut",0,100,100},{"res",0,100,0},{"key",0,100,0},
 {"atk",0,100,5},{"dec",0,100,35},{"sus",0,100,0},{"rel",0,100,30},
 {"env",0,100,0},{"vol",0,100,80},{"drv",0,100,0},{"out",1,4,1}
};
QSPatch qs_patch[4];
volatile uint8_t qs_manual[4];
typedef struct { float v,step; uint8_t stage; } Env;
typedef struct {
 uint32_t phase,modphase; float fb,ic1,ic2;
 Env amp,filter; uint16_t write, minGate; uint8_t gate;
 float comb[COMB_SIZE];
} Voice;
static Voice voice[4];
static float clamp(float x,float lo,float hi){return x<lo?lo:x>hi?hi:x;}
static uint32_t phase_inc(float f){return (uint32_t)(clamp(f,0,REAL_FS*.45f)*(4294967296.f/REAL_FS));}
static float wave(unsigned type,uint32_t phase,unsigned band){
 if(type==0){unsigned i=phase>>20; float f=(phase&0xfffffu)*(1.f/1048576.f);
 return (sine_table[i]+f*(sine_table[i+1]-sine_table[i]))*(1.f/32768.f);}
 const int16_t *t=type==1?triTable[band]:type==2?recTable[band]:sawTable[band];
 unsigned i=phase>>22;float f=(phase&0x3fffffu)*(1.f/4194304.f);
 return (t[i]+f*(t[(i+1u)&1023u]-t[i]))*(1.f/32768.f);
}
static unsigned band(float f){return (unsigned)clamp(log2f(f/8.1758f)+1.f,0,10);}
void qs_init(void){
 memset(voice,0,sizeof voice);
 for(unsigned i=0;i<4;i++)qs_manual[i]=0;
 for(unsigned i=0;i<4;i++){
  for(unsigned j=0;j<QS_COUNT;j++)qs_patch[i].p[j]=qs_info[j].def;
  qs_patch[i].p[QS_OUTPUT]=i+1;
  memset(qs_patch[i].mod,0,sizeof qs_patch[i].mod);
 }
}
void qs_tune(void){for(unsigned i=0;i<4;i++){qs_patch[i].p[QS_NOTE]=0;qs_patch[i].p[QS_FINE]=0;}}
/* Factory CV calibration points from MIDI parser; no shared lastInput state. */
float qs_cv_octaves(float x){
 static const float c[]={.0039f,.2031f,.403320f,.601074f,.798340f,.982421f};
 x=clamp(x,c[0],c[5]);
 unsigned i=0;while(i<4 && x>c[i+1])i++;
 return i+(x-c[i])/(c[i+1]-c[i]);
}
static float seconds(float value){return .001f*exp2f(value*.13287712f);} /* 1ms..10s */
static void envelope_edge(Env *e,int gate,float attack,float release){
 if(gate){e->stage=1;e->step=(1-e->v)/(attack*REAL_FS);}
 else {e->stage=4;e->step=e->v/(release*REAL_FS);}
}
static float envelope(Env *e,float decay,float sustain){
 switch(e->stage){
 case 1:e->v+=e->step;if(e->v>=.999999f){e->v=1;e->stage=2;}break;
 case 2:e->v-= (1-sustain)/(decay*REAL_FS);if(e->v<=sustain){e->v=sustain;e->stage=3;}break;
 case 3:e->v=sustain;break;
 case 4:e->v-=e->step;if(e->v<=.000001f){e->v=0;e->stage=0;}break;
 default:e->v=0;
 }
 return e->v;
}
static float filtered(Voice *v,float x,int type,float g,float k,float delay,float res){
 if(type==4){
  unsigned d=(unsigned)delay;
  unsigned a=(v->write+COMB_SIZE-d)&(COMB_SIZE-1u);
  unsigned b=(a+COMB_SIZE-1u)&(COMB_SIZE-1u);
  float y=v->comb[a]+(delay-d)*(v->comb[b]-v->comb[a]);
  v->comb[v->write]=clamp(x+y*res,-4,4);v->write=(v->write+1)&(COMB_SIZE-1u);
  return .5f*(x+y);
 }
 float a1=1.f/(1.f+g*(g+k));
 float vp=x-v->ic2, bp=a1*(v->ic1+g*vp), lp=v->ic2+g*bp;
 v->ic1=2*bp-v->ic1; v->ic2=2*lp-v->ic2;
 float hp=x-k*bp-lp;
 switch(type){case 1:return hp;case 2:return hp+lp;case 3:return bp;default:return lp;}
}
void qs_render(int16_t *out,int16_t *out2,unsigned n,const float cv[4],uint8_t gates,uint8_t edges,uint8_t accents){
 memset(out,0,n*2*sizeof *out);memset(out2,0,n*2*sizeof *out2);
 for(unsigned i=0;i<4;i++){
  Voice *v=&voice[i];float p[QS_COUNT];QSPatch *s=&qs_patch[i];
  for(unsigned j=0;j<QS_COUNT;j++)p[j]=s->p[j];
  for(unsigned j=0;j<QS_MODS;j++){
   int src=s->mod[j].source,t=s->mod[j].target;
   if(src>=1&&src<=6&&t>=0&&t<QS_COUNT&&(accents&(1u<<(src-1))))
    p[t]+=(qs_info[t].max-qs_info[t].min)*s->mod[j].amount*.01f;
  }
  for(unsigned j=0;j<QS_COUNT;j++)p[j]=clamp(p[j],qs_info[j].min,qs_info[j].max);
  float pitch=qs_cv_octaves(cv[i])+p[QS_OCT]+p[QS_NOTE]/12.f+p[QS_FINE]/1200.f;
  float hz=clamp(130.81278265f*exp2f(pitch),1,REAL_FS*.45f);
  float mhz=clamp(hz*exp2f(p[QS_FMSEMI]/12.f+p[QS_FMFINE]/1200.f),1,REAL_FS*.45f);
  unsigned b=band(hz),mb=band(mhz);
  uint32_t inc=phase_inc(hz),minc=phase_inc(mhz);
  float ad=seconds(p[QS_DECAY]),fd=seconds(p[QS_FDECAY]);
  float as=p[QS_SUSTAIN]*.01f,fs=p[QS_FSUSTAIN]*.01f;
  int physical=!!(gates&(1u<<i))||qs_manual[i];
  if((edges&(1u<<i))||(physical&&!v->gate))v->minGate=(uint16_t)(REAL_FS*.005f);
  int gate=physical||v->minGate;
  v->minGate=v->minGate>n?v->minGate-n:0;
  if(gate!=v->gate||(edges&(1u<<i))){
   envelope_edge(&v->amp,gate,seconds(p[QS_ATTACK]),seconds(p[QS_RELEASE]));
   envelope_edge(&v->filter,gate,seconds(p[QS_FATTACK]),seconds(p[QS_FRELEASE]));
   v->gate=gate;
  }
  if(!gate && !v->amp.stage)continue; /* No processing for silent voices. */
  int type=(int)(p[QS_FILTER]+.5f),dest=(int)(p[QS_OUTPUT]+.5f)-1;
  /* Follow the stock mixer: DAC1 L/R are the second DMA buffer. */
  int16_t *dst=dest<2?out2:out;dst+=dest&1;
  float fm=p[QS_FMDEPTH]*.04f,fb=p[QS_FMFB]*.009f,mix=p[QS_FMMIX]*.01f;
  float base=20.f*exp2f(p[QS_CUTOFF]*.09965784f + pitch*p[QS_KEY]*.01f);
  float envamt=p[QS_FAMOUNT]*.06f,k=2.f-1.92f*p[QS_RESONANCE]*.01f;
  float gain=p[QS_LEVEL]*.008f,drive=1.f+p[QS_DRIVE]*.09f;
  float g=0,delay=1;
  for(unsigned j=0;j<n;j++){
   float a=envelope(&v->amp,ad,as),e=envelope(&v->filter,fd,fs);
   /* Filter coefficients update every four samples, bounded for stability. */
   if(!(j&3)){
    float cutoff=clamp(base*exp2f(e*envamt),20,REAL_FS*.42f);
    g=tanf(PI*cutoff/REAL_FS);delay=clamp(REAL_FS/cutoff,1,COMB_SIZE-2);
   }
   v->modphase+=minc;v->phase+=inc;
   float mod=wave((unsigned)(p[QS_FMWAVE]+.5f),v->modphase+(uint32_t)(int32_t)(v->fb*fb*1073741824.f),mb);
   v->fb=mod;
   /* Phase modulation, like the original LXR FM oscillator. */
   float shift=mod*fm*(1.f/(2.f*PI));shift=clamp(shift-floorf(shift+.5f),-.4999999f,.4999999f);
   uint32_t ph=v->phase+(uint32_t)(int32_t)(shift*4294967296.f);
   float x=wave((unsigned)(p[QS_WAVE]+.5f),ph,b)*(1-mix)+mod*mix;
   x=filtered(v,x,type,g,k,delay,p[QS_RESONANCE]*.0095f);
   x*=drive; if(drive>1)x=x/(1+fabsf(x)); x*=a*gain;
   float sum=dst[j*2]+clamp(x,-1,1)*32767.f;
   dst[j*2]=(int16_t)clamp(sum,-32768,32767);
  }
 }
}
