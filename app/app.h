#pragma once
#include "plat.h"

#define APP_NAME "BLACKLANG"
#define APP_SPLASH
#define APP_BLOCK 128u
#define BL_SCREEN_ROWS 120
#define APP_CANVAS_PX (240u * BL_SCREEN_ROWS)
#define APP_TOUCH
#define APP_USB_ROUTE
#define APP_FILES
#define APP_HOST_EXPECT
#define APP_OVERLOAD

enum { OBJ_PANEL, OBJ_PRESET_BANK, OBJ_NOBJ };
#define APP_STORE_MAP {0xDC000u, 0xDE000u}

void app_init(void);
void app_splash(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_overload(void);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);
int app_expect(const char *what, int *got);

int app_file(uint32_t i, plat_file_info_t *f);
int app_file_read(uint32_t i, uint32_t off, void *dst, uint32_t n);
int app_file_begin(uint32_t i, uint32_t size);
int app_file_write(uint32_t i, uint32_t off, const void *src, uint32_t n);
int app_file_commit(uint32_t i, uint32_t size, uint32_t crc);
int app_file_delete(uint32_t i);
int app_file_busy(void);
