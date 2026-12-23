/* Modified LXR firmware, GPL-3.0-only. */
#include "Soundengine/QuadSynth.h"
#include "DualInstrument.h"
#include "buttonHandler.h"
#include "ledHandler.h"
#include "fatfs.h"
#include "lcd.h"
#include <stdio.h>
#include <stddef.h>
#include <string.h>

extern char editDisplayBuffer[2][17];
extern uint8_t display_needs_refresh,visibleCursor;
enum { EDIT, PERFORM, MOD, STORAGE };
enum { OSC, AMP, FENV, FM, FM2, FILT, MIX, FENV2 };
static const int8_t pages[][4]={
 {QS_WAVE,QS_NOTE,QS_OCT,QS_FINE},
 {QS_ATTACK,QS_DECAY,QS_SUSTAIN,QS_RELEASE},
 {QS_FATTACK,QS_FDECAY,QS_FSUSTAIN,QS_FRELEASE},
 {QS_FMWAVE,QS_FMDEPTH,QS_FMSEMI,QS_FMFINE},
 {QS_FMMIX,QS_FMFB,-1,-1},
 {QS_FILTER,QS_CUTOFF,QS_RESONANCE,QS_KEY},
 {QS_LEVEL,QS_DRIVE,QS_OUTPUT,QS_FAMOUNT},
 {QS_FAMOUNT,-1,-1,-1}
};
static const char *notes[]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
static const char *waves[]={"sin","tri","sqr","saw"};
static const char *filters[]={"LP","HP","Nch","BP","Cmb"};
static const char *targets[]={"wav","nte","oct","fin","Fwv","Fam","Fsm","Fdt","Fmx","Ffb","Aat","Adc","Asu","Arl","typ","cut","res","key","Fat","Fdc","Fsu","Frl","env","vol","drv","out"};
static uint8_t mode,selected,page,slot,drum,shift,lastbtn,saveSlot,action;
static char storageStatus[17];
static uint8_t activeSlot,dirty;
static uint32_t dirtyAt,workSeq;
static void restore_work(void);
static void changed(void){dirty=1;dirtyAt=HAL_GetTick();}

static int bound(int x,int lo,int hi){return x<lo?lo:x>hi?hi:x;}
static void cell(char *line,unsigned k,const char *s){
 unsigned j=0;while(j<4 && s[j]){line[4*k+j]=s[j];j++;}
}
static void format(char *s,int id,int v){
 if(id==QS_WAVE||id==QS_FMWAVE)snprintf(s,8,"%s",waves[v]);
 else if(id==QS_FILTER)snprintf(s,8,"%s",filters[v]);
 else if(id==QS_NOTE)snprintf(s,8,"%s",notes[v]);
 else if(id==QS_OCT||id==QS_FINE||id==QS_FMSEMI||id==QS_FMFINE)snprintf(s,8,"%+d",v);
 else snprintf(s,8,"%d",v);
}
void qs_ui_paint(void){
 char l[2][17];memset(l,' ',sizeof l);l[0][16]=l[1][16]=0;
 char s[16];
 if(mode==PERFORM){
  memcpy(l[0],"TUNE: DATA/CLICK",16);
  for(unsigned i=0;i<4;i++){
   snprintf(s,sizeof s,"%s%+d",notes[qs_patch[i].p[QS_NOTE]],qs_patch[i].p[QS_OCT]);
   cell(l[1],i,s);
  }
 }else if(mode==MOD){
  QSMod *m=&qs_patch[selected].mod[slot];
  snprintf(s,sizeof s,"V%dM%d",selected+1,slot+1);cell(l[0],0,s);
  cell(l[0],1,"src");cell(l[0],2,"dst");cell(l[0],3,"amt");
  cell(l[1],0,"slot");
  if(m->source)snprintf(s,sizeof s,"AC%d",m->source);else strcpy(s,"off");
  cell(l[1],1,s);cell(l[1],2,targets[m->target]);
  snprintf(s,sizeof s,"%+d",m->amount);cell(l[1],3,s);
 }else if(mode==STORAGE){
  snprintf(l[0],17,"PATCH %02d %s",saveSlot+1,shift?"SAVE":"LOAD");
  if(storageStatus[0])snprintf(l[1],17,"%-16s",storageStatus);
  else snprintf(l[1],17,"DATA to %s",shift?"save":"load");
  for(unsigned r=0;r<2;r++){size_t n=strlen(l[r]);if(n<16)memset(l[r]+n,' ',16-n);}
 }else if(drum){
  memcpy(l[0],"SELECT VOICE    ",16);l[0][13]=(char)('1'+selected);
  memcpy(l[1],"  1   2   3   4 ",16);
 }else{
  for(unsigned j=0;j<4;j++){
   int id=pages[page][j];if(id<0)continue;
   cell(l[0],j,qs_info[id].label);
   format(s,id,qs_patch[selected].p[id]);cell(l[1],j,s);
  }
 }
 uint32_t mask=__get_PRIMASK();__disable_irq();
 memcpy(editDisplayBuffer,l,sizeof l);visibleCursor=0;display_needs_refresh=1;
 __set_PRIMASK(mask);
}
static void tune(void){uint32_t mask=__get_PRIMASK();__disable_irq();qs_tune();__set_PRIMASK(mask);changed();}
static void leds(void){
 led_clearAll();
 led_setValue(1,mode==EDIT?LED_EDIT:mode==MOD?LED_MOD:mode==PERFORM?LED_PERF:LED_SAVE_LOAD);
 if(mode==EDIT){static const uint8_t b[]={LED_2,LED_3,LED_4,LED_5,LED_6,LED_7,LED_8,LED_4};
  led_setValue(1,drum?LED_2+selected:b[page]);}
 else if(mode==MOD)led_setValue(1,LED_2+selected);
 if(drum)led_setValue(1,LED_1);
 if(shift)led_setValue(1,LED_SHIFT);
}
void qs_ui_init(void){mode=EDIT;selected=page=slot=saveSlot=activeSlot=0;restore_work();leds();qs_ui_paint();}
void qs_ui_button(uint8_t b,uint8_t down){
 if(b==BUT_SHIFT){shift=down;storageStatus[0]=0;}
 else if(b==BUT_1){drum=down;}
 else if(b>=BUT_2&&b<=BUT_5&&mode==PERFORM){
  qs_manual[b-BUT_2]=down;
  if(!down)return;
 }else if(!down)return;
 else if(mode==PERFORM&&b==BUT_6){tune();}
 else if(b==BUT_EDIT){mode=EDIT;}
 else if(b==BUT_PERF){mode=PERFORM;}
 else if(b==BUT_MOD){if(mode==MOD)slot=(slot+1)%QS_MODS;mode=MOD;}
 else if(b==BUT_SAVE_LOAD){mode=STORAGE;saveSlot=activeSlot;storageStatus[0]=0;}
 else if(b>=BUT_2&&b<=BUT_8){
  if((drum||mode==MOD)&&b<=BUT_5)selected=b-BUT_2;
  else if(mode==EDIT){
   uint8_t p=b-BUT_2; /* OSC AEG MOD FM CLICK FILTER MIX */
   if(p==FENV&&page==FENV)p=FENV2;
   page=p;
  }
 }
 if(mode!=PERFORM)for(unsigned i=0;i<4;i++)qs_manual[i]=0;
 leds();qs_ui_paint();
}
uint8_t qs_ui_knob(uint8_t k,int16_t delta){
 if(k>=4||!delta)return 0;
 if(mode==EDIT&&!drum){
  int id=pages[page][k];if(id<0)return 0;
  int16_t *p=&qs_patch[selected].p[id];*p=bound(*p+delta,qs_info[id].min,qs_info[id].max);
 }else if(mode==MOD){
  QSMod *m=&qs_patch[selected].mod[slot];
  if(k==0)slot=bound(slot+delta,0,QS_MODS-1);
  else if(k==1)m->source=bound(m->source+delta,0,6);
  else if(k==2)m->target=bound(m->target+delta,0,QS_COUNT-1);
  else m->amount=bound(m->amount+delta,-100,100);
 }else if(mode==PERFORM){
  int16_t *p=&qs_patch[k].p[QS_NOTE];*p=bound(*p+delta,0,11);
 }else if(mode==STORAGE&&k==0){saveSlot=bound(saveSlot+delta,0,15);storageStatus[0]=0;}
 else return 0;
 if(mode!=STORAGE)changed();
 return 1;
}
void qs_ui_encoder(int8_t delta,uint8_t button){
 if(delta){
  if(mode==EDIT){page=(page+8+delta)%8;}
  else if(mode==MOD)slot=bound(slot+delta,0,QS_MODS-1);
  else if(mode==STORAGE){saveSlot=bound(saveSlot+delta,0,15);storageStatus[0]=0;}
  else if(mode==PERFORM)selected=bound(selected+delta,0,3);
  leds();qs_ui_paint();
 }
 if(button&&!lastbtn){
  if(mode==PERFORM)tune();
  else if(mode==STORAGE)action=shift?2:1;
  else if(mode==EDIT)selected=(selected+1)%4;
  leds();qs_ui_paint();
 }
 lastbtn=button;
}
static int valid(const QSPatch *p){
 for(unsigned i=0;i<4;i++){
  for(unsigned j=0;j<QS_COUNT;j++)if(p[i].p[j]<qs_info[j].min||p[i].p[j]>qs_info[j].max)return 0;
  for(unsigned j=0;j<QS_MODS;j++)if(p[i].mod[j].source<0||p[i].mod[j].source>6||
   p[i].mod[j].target<0||p[i].mod[j].target>=QS_COUNT||p[i].mod[j].amount < -100||p[i].mod[j].amount>100)return 0;
 }
 return 1;
}
/* Two alternating, checksummed session files; interrupted autosave preserves the other. */
typedef struct {
 uint32_t magic,seq;
 uint8_t slot,reserved[3];
 QSPatch p[4];
 uint32_t checksum;
} WorkRecord;
#define WORK_MAGIC 0x3253514cu
static const char *workPath[2]={"/SYNTH/WORK0.QS","/SYNTH/WORK1.QS"};
static uint32_t checksum(const WorkRecord *r){
 const uint8_t *p=(const uint8_t*)r;
 uint32_t h=2166136261u;
 for(unsigned i=0;i<offsetof(WorkRecord,checksum);i++)h=(h^p[i])*16777619u;
 return h;
}
static void apply(const QSPatch p[4]){
 uint32_t mask=__get_PRIMASK();__disable_irq();
 memcpy(qs_patch,p,sizeof qs_patch);__set_PRIMASK(mask);
}
static int read_work(unsigned i,WorkRecord *r){
 FIL f;UINT n=0;
 if(f_open(&f,workPath[i],FA_READ)!=FR_OK)return 0;
 int ok=f_read(&f,r,sizeof *r,&n)==FR_OK&&n==sizeof *r;f_close(&f);
 return ok&&r->magic==WORK_MAGIC&&r->slot<16&&r->checksum==checksum(r)&&valid(r->p);
}
static void restore_work(void){
 WorkRecord a,b;
 if(!dual_synth_mount())return;
 int va=read_work(0,&a),vb=read_work(1,&b);
 const WorkRecord *r=va&&(!vb||(int32_t)(a.seq-b.seq)>0)?&a:vb?&b:0;
 if(r){apply(r->p);workSeq=r->seq;saveSlot=activeSlot=r->slot;}
 f_mount(0,SDPath,0);
}
int qs_ui_flush(void){
 if(!dual_synth_mount())return 0;
 WorkRecord r={0};r.magic=WORK_MAGIC;r.seq=workSeq+1;r.slot=activeSlot;
 memcpy(r.p,qs_patch,sizeof r.p);r.checksum=checksum(&r);
 FIL f;UINT n=0;int ok=0;
 if(f_open(&f,workPath[r.seq&1u],FA_CREATE_ALWAYS|FA_WRITE)==FR_OK){
  ok=f_write(&f,&r,sizeof r,&n)==FR_OK&&n==sizeof r&&f_sync(&f)==FR_OK;
  if(f_close(&f)!=FR_OK)ok=0;
 }
 f_mount(0,SDPath,0);
 if(ok){workSeq=r.seq;dirty=0;}
 return ok;
}
void qs_ui_service(void){
 if(!action){
  if(dirty&&HAL_GetTick()-dirtyAt>=2500){dirtyAt=HAL_GetTick();qs_ui_flush();}
  return;
 }
 uint8_t op=action;action=0;
 QSPatch tmp[4];FIL f;UINT count=0;uint32_t sig=0x3153514cu,readsig=0;
 char path[32];snprintf(path,sizeof path,"/SYNTH/PATCH%02d.QS",saveSlot+1);
 int ok=0;
 if(dual_synth_mount()){
  if(op==2){
   memcpy(tmp,qs_patch,sizeof tmp);
   if(f_open(&f,path,FA_CREATE_ALWAYS|FA_WRITE)==FR_OK){
    ok=f_write(&f,&sig,sizeof sig,&count)==FR_OK&&count==sizeof sig&&
       f_write(&f,tmp,sizeof tmp,&count)==FR_OK&&count==sizeof tmp&&f_sync(&f)==FR_OK;
    if(f_close(&f)!=FR_OK)ok=0;
   }
  }else if(f_open(&f,path,FA_READ)==FR_OK){
   ok=f_read(&f,&readsig,sizeof readsig,&count)==FR_OK&&count==sizeof readsig&&readsig==sig&&
      f_read(&f,tmp,sizeof tmp,&count)==FR_OK&&count==sizeof tmp&&valid(tmp);
   f_close(&f);
   if(ok)apply(tmp);
  }
  f_mount(0,SDPath,0);
 }
 if(ok){activeSlot=saveSlot;changed();qs_ui_flush();}
 snprintf(storageStatus,sizeof storageStatus,"%s",ok?(op==2?"Saved":"Loaded"):"SD / patch error");
 qs_ui_paint();
}
