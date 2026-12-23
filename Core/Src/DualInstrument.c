/* Unofficial LXR dual-mode application, GPL-3.0-only.
 * Application-level selection only: never writes flash or touches the bootloader.
 */
#include "DualInstrument.h"
#include "Soundengine/QuadSynth.h"
#include "Preset/PresetManager.h"
#include "menu/menu.h"
#include "menu/screensaver.h"
#include "buttonHandler.h"
#include "ledHandler.h"
#include "encoder.h"
#include "fatfs.h"
#include <stdio.h>
#include <string.h>
extern char editDisplayBuffer[2][17];
extern uint8_t display_needs_refresh,visibleCursor;
extern FRESULT preset_saveTmpKit(void);
extern int qs_ui_flush(void);
uint8_t dual_mode=DUAL_DRUM;
static uint8_t dedicated_drum;
static uint8_t overlay,choice,previous_button,consume_button,pending;
static uint32_t released_at;
static uint8_t release_seen;
static char error_line[17];
#define MODE_PATH "/INST.CFG"
#define MODE_MAGIC 0x4c584449u /* L X D I */
typedef struct {uint32_t magic;uint8_t version,mode,check,reserved;} ModeRecord;
static int is_dir(const char *path){
 FILINFO f;return f_stat(path,&f)==FR_OK&&(f.fattrib&AM_DIR);
}
void dual_boot_read(void){
 FIL f;UINT n;ModeRecord r;
 dual_mode=DUAL_DRUM;
 overlay=choice=previous_button=consume_button=pending=release_seen=0;error_line[0]=0;
 if(f_open(&f,MODE_PATH,FA_READ)==FR_OK){
  if(f_read(&f,&r,sizeof r,&n)==FR_OK&&n==sizeof r&&
     r.magic==MODE_MAGIC&&r.version==1&&r.mode<=DUAL_SYNTH&&
     r.check==(uint8_t)(r.mode^0xa5))dual_mode=r.mode;
  f_close(&f);
 }
 /* A held EDIT forces drum mode for this boot; does not alter the saved choice. */
 if(Button_1_GPIO_Port->IDR&Button_1_Pin)dual_mode=DUAL_DRUM;
}
void dual_drum_prepare(void){
 /* Preserve legacy kits and state without moving, deleting, or copying any files.
  * New cards and manually migrated cards use the dedicated /DRUM directory. */
 dedicated_drum=0;
 if(is_dir("/DRUM/proj00"))dedicated_drum=1;
 else if(!is_dir("/proj00")){
  FRESULT r=f_mkdir("/DRUM");
  if(r==FR_OK||is_dir("/DRUM"))dedicated_drum=1;
 }
}
void dual_drum_project_path(char *path,unsigned nr){
 snprintf(path,128,"%s/proj%02u",dedicated_drum?"/DRUM":"",nr);
}
const char *dual_drum_state_path(void){return dedicated_drum?"/DRUM/state.idx":"/state.idx";}
int dual_synth_mount(void){
 if(f_mount(&SDFatFS,SDPath,1)!=FR_OK)return 0;
 if(is_dir("/SYNTH"))return 1;
 if(f_mkdir("/SYNTH")==FR_OK)return 1;
 f_mount(0,SDPath,0);return 0;
}
uint8_t dual_overlay_active(void){return overlay;}
static void textline(char *out,const char *in){
 size_t n=strlen(in);if(n>16)n=16;memset(out,' ',16);memcpy(out,in,n);out[16]=0;
}
void dual_paint(void){
 char lines[2][17];
 textline(lines[0],choice==DUAL_DRUM?"MODE: DRUM":choice==DUAL_SYNTH?"MODE: SYNTH":"DRUM SETTINGS");
 textline(lines[1],error_line[0]?error_line:pending?"Release DATA":"DATA to confirm");
 uint32_t mask=__get_PRIMASK();__disable_irq();
 memcpy(editDisplayBuffer,lines,sizeof lines);visibleCursor=0;display_needs_refresh=1;
 __set_PRIMASK(mask);
}
static void open_overlay(void){
 overlay=1;choice=dual_mode;pending=0;previous_button=encode_readButton();error_line[0]=0;
 if(dual_mode==DUAL_DRUM)screensaver_touch();
 else for(unsigned i=0;i<4;i++)qs_manual[i]=0;
 led_clearAllBlinkLeds();led_setValue(1,LED_SAVE_LOAD);
 dual_paint();
}
static void close_overlay(void){
 overlay=0;pending=0;consume_button=previous_button;
 led_setValue(0,LED_SHIFT);
 if(dual_mode==DUAL_SYNTH){qs_ui_button(BUT_SHIFT,0);qs_ui_paint();}
 else {led_setMode2(buttonHandler_getMode());menu_repaintAll();}
}
uint8_t dual_button(uint8_t b,uint8_t down){
 if(!overlay){
  if(down&&b==BUT_SAVE_LOAD&&buttonHandler_getShiftButton()){open_overlay();return 1;}
  return 0;
 }
 if(down&&!pending&&(b==BUT_EDIT||(b==BUT_SAVE_LOAD&&buttonHandler_getShiftButton())))close_overlay();
 return 1;
}
uint8_t dual_knob(uint8_t knob,int16_t delta){
 if(!overlay)return 0;
 if(!pending&&knob==0&&delta){
  int x=(int)choice+delta,max=dual_mode==DUAL_DRUM?2:1;
  choice=(uint8_t)(x<0?0:x>max?max:x);error_line[0]=0;dual_paint();
 }
 return 1;
}
uint8_t dual_encoder(int8_t delta,uint8_t down){
 if(consume_button){if(!down)consume_button=0;return 1;}
 if(!overlay)return 0;
 if(!pending&&delta)dual_knob(0,delta);
 if(down&&!previous_button&&!pending){
  previous_button=down;
  if(choice==2){close_overlay();dual_open_drum_settings();return 1;}
  if(choice==dual_mode){close_overlay();return 1;}
  pending=1;release_seen=0;error_line[0]=0;dual_paint();
 }
 previous_button=down;return 1;
}
static int write_mode(uint8_t requested){
 FIL f;UINT n=0;ModeRecord r={MODE_MAGIC,1,requested,(uint8_t)(requested^0xa5),0};
 if(f_open(&f,MODE_PATH,FA_CREATE_ALWAYS|FA_WRITE)!=FR_OK)return 0;
 int ok=f_write(&f,&r,sizeof r,&n)==FR_OK&&n==sizeof r&&f_sync(&f)==FR_OK;
 if(f_close(&f)!=FR_OK)ok=0;
 return ok;
}
void dual_service(void){
 if(!pending)return;
 /* The stock updater uses DATA held during reset. Never reset while held. */
 if(encode_readButton()||!ENCODER_BUTTON){release_seen=0;return;}
 if(!release_seen){released_at=HAL_GetTick();release_seen=1;return;}
 if(HAL_GetTick()-released_at<150)return;
 int ok=1;
 if(dual_mode==DUAL_SYNTH){
  ok=qs_ui_flush();
  if(ok)ok=f_mount(&SDFatFS,SDPath,1)==FR_OK;
 }else{
  /* Preserve the normal drum autosave, but leave existing named kits untouched. */
  ok=f_chdir(currentFolder)==FR_OK&&preset_saveTmpKit()==FR_OK&&preset_saveGlobals()==FR_OK;
 }
 if(ok)ok=write_mode(choice);
 if(ok){f_mount(0,SDPath,0);NVIC_SystemReset();}
 pending=0;release_seen=0;
 strcpy(error_line,"SD save failed");dual_paint();
}
