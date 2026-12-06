#pragma once

#include <stdbool.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

extern int32_t vpn_enabled;
extern int32_t vpn_killswitch;
extern int32_t vpn_route_all;
extern bool vpn_connected;

void vpn_load_config(void);
esp_err_t vpn_apply_form(char *body);
esp_err_t vpn_import_config(const char *text);
esp_err_t vpn_connect(void);
void vpn_disconnect(void);
bool vpn_is_connected(void);
bool vpn_connect_task_start(void);
void vpn_init_ap_hook(void);

#ifdef __cplusplus
}
#endif
