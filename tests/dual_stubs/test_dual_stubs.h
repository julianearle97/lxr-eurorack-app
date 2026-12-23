#ifndef TEST_DUAL_STUBS_H
#define TEST_DUAL_STUBS_H
#include <stdint.h>
#include <stddef.h>
typedef struct {uint32_t IDR;} FakeGPIO;
extern FakeGPIO testGPIO;
#define Button_1_GPIO_Port (&testGPIO)
#define Button_1_Pin 1u
extern unsigned testRawEncoder;
#define ENCODER_BUTTON testRawEncoder
typedef unsigned UINT;
typedef int FRESULT;
typedef struct {int index;unsigned offset;} FIL;
typedef struct {uint8_t fattrib;} FILINFO;
typedef int FATFS;
extern FATFS SDFatFS;
extern char SDPath[4];
enum {FR_OK,FR_DISK_ERR,FR_NO_FILE,FR_EXIST};
enum {AM_DIR=16,FA_READ=1,FA_WRITE=2,FA_CREATE_ALWAYS=8};
FRESULT f_mount(FATFS*,const char*,uint8_t);
FRESULT f_open(FIL*,const char*,uint8_t);
FRESULT f_read(FIL*,void*,UINT,UINT*);
FRESULT f_write(FIL*,const void*,UINT,UINT*);
FRESULT f_sync(FIL*);
FRESULT f_close(FIL*);
FRESULT f_stat(const char*,FILINFO*);
FRESULT f_mkdir(const char*);
FRESULT f_chdir(const char*);
extern char currentFolder[128];
FRESULT preset_saveTmpKit(void);
FRESULT preset_saveGlobals(void);
uint32_t HAL_GetTick(void);
void NVIC_SystemReset(void);
static inline uint32_t __get_PRIMASK(void){return 0;}
static inline void __disable_irq(void){}
static inline void __set_PRIMASK(uint32_t x){(void)x;}
enum {BUT_EDIT,BUT_PERF,BUT_MOD,BUT_FX,BUT_1,BUT_2,BUT_3,BUT_4,BUT_5,BUT_6,BUT_7,BUT_8,BUT_SHIFT,BUT_SAVE_LOAD};
enum {LED_EDIT,LED_PERF,LED_MOD,LED_FX,LED_1,LED_2,LED_3,LED_4,LED_5,LED_6,LED_7,LED_8,LED_SHIFT,LED_SAVE_LOAD};
uint8_t buttonHandler_getShiftButton(void);
uint8_t buttonHandler_getMode(void);
uint8_t encode_readButton(void);
void screensaver_touch(void);
void led_clearAllBlinkLeds(void);
void led_setValue(uint8_t,uint8_t);
void led_clearAll(void);
void led_setMode2(uint8_t);
void menu_repaintAll(void);
#endif
