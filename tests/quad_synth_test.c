#include "Soundengine/QuadSynth.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#define N 16
#define FS 44140
static int16_t a[2*N],b[2*N];
static float cv[4]={.0039f,.0039f,.0039f,.0039f};
static void render(int gate,int edge,int acc){qs_render(a,b,N,cv,gate,edge,acc);}
static int sample(int ch,int j){return ch<2?b[2*j+ch]:a[2*j+ch-2];}
static int peak(int ch){int p=0;for(int j=0;j<N;j++)if(abs(sample(ch,j))>p)p=abs(sample(ch,j));return p;}
static float frequency(int ch,int gates){
 int crossings=0,last=0;for(int k=0;k<FS/N;k++){render(gates,0,0);for(int j=0;j<N;j++){
  int v=sample(ch,j);if(v>0&&last<=0)crossings++;last=v;
 }}return crossings;
}
int main(void){
 qs_init();
 for(int i=0;i<4;i++){assert(qs_patch[i].p[QS_OUTPUT]==i+1);qs_patch[i].p[QS_SUSTAIN]=100;}
 render(0,0,0);for(int i=0;i<4;i++)assert(!peak(i));
 for(int i=0;i<4;i++){
  qs_init();for(int k=0;k<300;k++)render(1<<i,0,0);
  for(int ch=0;ch<4;ch++)assert(ch==i?peak(ch)>100:peak(ch)==0);
 }
 qs_init();qs_patch[0].p[QS_SUSTAIN]=100;qs_patch[1].p[QS_SUSTAIN]=100;
 cv[1]=.2031f;assert(fabsf(qs_cv_octaves(cv[1])-1)<.001f);
 for(int k=0;k<100;k++)render(3,0,0);
 float f0=frequency(0,3), f1=frequency(1,3);
 printf("Measured C3 %.0f Hz, CV +1V %.0f Hz\n",f0,f1);
 assert(fabsf(f0-130.8f)<2 && fabsf(f1-261.6f)<2);
 qs_patch[0].p[QS_NOTE]=7;qs_patch[0].p[QS_OCT]=-2;qs_patch[0].p[QS_FINE]=23;
 qs_patch[1].p[QS_OCT]=3;qs_tune();assert(qs_patch[0].p[QS_NOTE]==0&&qs_patch[0].p[QS_FINE]==0&&qs_patch[0].p[QS_OCT]==-2&&qs_patch[1].p[QS_OCT]==3);
 qs_init();cv[1]=.0039f;qs_patch[0].p[QS_SUSTAIN]=100;qs_patch[0].p[QS_RELEASE]=35;
 for(int k=0;k<300;k++)render(1,0,0);
 assert(peak(0)>100);render(0,0,0);assert(peak(0)>0);
 for(int k=0;k<3000;k++)render(0,0,0);
 assert(peak(0)==0);
 qs_init();qs_patch[0].p[QS_LEVEL]=0;qs_patch[0].mod[0]=(QSMod){1,QS_LEVEL,100};
 for(int k=0;k<100;k++)render(1,0,0);assert(peak(0)==0);
 for(int k=0;k<100;k++)render(1,0,1);assert(peak(0)>0);
 for(int type=0;type<5;type++){
  qs_init();for(int i=0;i<4;i++){
   qs_patch[i].p[QS_FILTER]=type;qs_patch[i].p[QS_CUTOFF]=60;qs_patch[i].p[QS_RESONANCE]=70;
   qs_patch[i].p[QS_WAVE]=i;qs_patch[i].p[QS_FMWAVE]=(i+1)%4;qs_patch[i].p[QS_FMDEPTH]=60;
   qs_patch[i].p[QS_FAMOUNT]=50;qs_patch[i].p[QS_KEY]=50;
  }
  int seen[4]={0};
  for(int k=0;k<2000;k++){render(15,0,0);for(int i=0;i<4;i++)if(peak(i)>100)seen[i]=1;}
  for(int i=0;i<4;i++)assert(seen[i]);
 }
 puts("PASS: four isolated outputs, pitch, octave-preserving tune, ADSR, accent routing, all wave/filter modes.");
}
