#include "test_dual_stubs.h"
#include "DualInstrument.h"
#include "Soundengine/QuadSynth.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
typedef struct {char name[128];uint8_t data[1024];unsigned size,dir;} Node;
static Node files[40];static unsigned used,mounted=1,fail_write,ticks,reset_count,shift,pressed,drum_saves,settings;
FakeGPIO testGPIO;
unsigned testRawEncoder=1;
FATFS SDFatFS;
char SDPath[4]="0:";
char currentFolder[128]="/DRUM/proj00";
char editDisplayBuffer[2][17];
uint8_t display_needs_refresh,visibleCursor;
static int find(const char *p){
 for(unsigned i=0;i<used;i++)if(!strcmp(files[i].name,p))return (int)i;
 return -1;
}
static int add(const char *p,unsigned dir){
 int x=find(p);if(x>=0)return x;
 assert(used<40);x=used++;strcpy(files[x].name,p);files[x].dir=dir;return x;
}
FRESULT f_mount(FATFS *f,const char *p,uint8_t m){(void)p;(void)m;mounted=!!f;return FR_OK;}
FRESULT f_stat(const char *p,FILINFO *f){int x=find(p);if(!mounted)return FR_DISK_ERR;if(x<0)return FR_NO_FILE;f->fattrib=files[x].dir?AM_DIR:0;return FR_OK;}
FRESULT f_chdir(const char *p){return mounted&&find(p)>=0?FR_OK:FR_NO_FILE;}
FRESULT f_mkdir(const char *p){if(!mounted)return FR_DISK_ERR;if(find(p)>=0)return FR_EXIST;add(p,1);return FR_OK;}
FRESULT f_open(FIL *f,const char *p,uint8_t flags){
 if(!mounted)return FR_DISK_ERR;
 int x=find(p);
 if(flags&FA_CREATE_ALWAYS){if(fail_write)return FR_DISK_ERR;x=add(p,0);files[x].size=0;}
 if(x<0)return FR_NO_FILE;
 f->index=x;f->offset=0;return FR_OK;
}
FRESULT f_read(FIL *f,void *p,UINT n,UINT *got){
 Node *a=&files[f->index];if(n>a->size-f->offset)n=a->size-f->offset;
 memcpy(p,a->data+f->offset,n);f->offset+=n;*got=n;return FR_OK;
}
FRESULT f_write(FIL *f,const void *p,UINT n,UINT *got){
 if(fail_write)return FR_DISK_ERR;
 Node *a=&files[f->index];assert(f->offset+n<=sizeof a->data);
 memcpy(a->data+f->offset,p,n);f->offset+=n;a->size=f->offset;*got=n;return FR_OK;
}
FRESULT f_sync(FIL *f){(void)f;return fail_write?FR_DISK_ERR:FR_OK;}
FRESULT f_close(FIL *f){(void)f;return FR_OK;}
FRESULT preset_saveTmpKit(void){drum_saves++;return fail_write?FR_DISK_ERR:FR_OK;}
FRESULT preset_saveGlobals(void){return fail_write?FR_DISK_ERR:FR_OK;}
uint32_t HAL_GetTick(void){return ticks;}
void NVIC_SystemReset(void){reset_count++;}
uint8_t buttonHandler_getShiftButton(void){return shift;}
uint8_t buttonHandler_getMode(void){return 0;}
uint8_t encode_readButton(void){return pressed;}
void screensaver_touch(void){}
void led_clearAllBlinkLeds(void){}
void led_setValue(uint8_t a,uint8_t b){(void)a;(void)b;}
void led_clearAll(void){}
void led_setMode2(uint8_t v){(void)v;}
void menu_repaintAll(void){}
void dual_open_drum_settings(void){settings++;}
static void open(void){shift=1;assert(dual_button(BUT_SAVE_LOAD,1));shift=0;assert(dual_overlay_active());}
static void confirm(void){pressed=1;testRawEncoder=0;assert(dual_encoder(0,1));}
static void release(void){pressed=0;testRawEncoder=1;dual_encoder(0,0);dual_service();ticks+=200;dual_service();}
int main(void){
 char path[128];
 dual_boot_read();assert(dual_mode==DUAL_DRUM);
 add("/proj00",1);dual_drum_prepare();dual_drum_project_path(path,0);
 assert(!strcmp(path,"/proj00")&&!strcmp(dual_drum_state_path(),"/state.idx"));
 add("/DRUM",1);add("/DRUM/proj00",1);dual_drum_prepare();dual_drum_project_path(path,0);
 assert(!strcmp(path,"/DRUM/proj00")&&!strcmp(dual_drum_state_path(),"/DRUM/state.idx"));
 /* Original settings still accessible from the new menu. */
 open();dual_encoder(2,0);confirm();assert(settings==1&&!dual_overlay_active());
 pressed=0;testRawEncoder=1;dual_encoder(0,0);
 /* Failed SD write does not reset or alter the selected engine. */
 open();dual_encoder(1,0);confirm();fail_write=1;release();
 assert(reset_count==0&&dual_mode==DUAL_DRUM&&dual_overlay_active());
 fail_write=0;confirm();ticks+=1000;dual_service();assert(reset_count==0);
 release();assert(reset_count==1&&drum_saves>=2&&find("/INST.CFG")>=0);
 /* Simulate application restart by rereading persisted boot state. */
 mounted=1;dual_boot_read();assert(dual_mode==DUAL_SYNTH);
 qs_init();qs_ui_init();assert(find("/SYNTH")>=0);
 /* A named kit and session are stored only under SYNTH (FAT 8.3 names). */
 qs_patch[0].p[QS_NOTE]=7;qs_patch[0].p[QS_OCT]=-2;
 qs_ui_button(BUT_SAVE_LOAD,1);qs_ui_button(BUT_SHIFT,1);
 qs_ui_encoder(0,1);qs_ui_encoder(0,0);qs_ui_button(BUT_SHIFT,0);qs_ui_service();
 assert(find("/SYNTH/PATCH01.QS")>=0&&find("/SYNTH/WORK1.QS")>=0);
 qs_patch[0].p[QS_NOTE]=3;qs_ui_button(BUT_SAVE_LOAD,1);qs_ui_encoder(0,1);qs_ui_encoder(0,0);qs_ui_service();
 assert(qs_patch[0].p[QS_NOTE]==7&&qs_patch[0].p[QS_OCT]==-2&&find("/SYNTH/WORK0.QS")>=0);
 /* Corrupt the latest work record; the previous valid record restores. */
 int x=find("/SYNTH/WORK0.QS");files[x].data[0]^=1;
 qs_init();qs_ui_init();assert(qs_patch[0].p[QS_NOTE]==7&&qs_patch[0].p[QS_OCT]==-2);
 /* Physical EDIT recovery always enters drums and leaves saved preference alone. */
 mounted=1;testGPIO.IDR=1;dual_boot_read();assert(dual_mode==DUAL_DRUM&&find("/proj00")>=0);
 testGPIO.IDR=0;dual_boot_read();assert(dual_mode==DUAL_SYNTH);
 /* Switch the other way, from synth to drums, preserving both storage trees. */
 open();dual_encoder(-1,0);confirm();release();
 assert(reset_count==2);
 mounted=1;dual_boot_read();assert(dual_mode==DUAL_DRUM);
 assert(find("/DRUM/proj00")>=0&&find("/SYNTH/PATCH01.QS")>=0);
 puts("PASS: folder isolation, legacy kits, settings menu, SD failure, DATA release before reset, persistent mode, named synth kit, autosave recovery.");
}
