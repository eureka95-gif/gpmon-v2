/* wifi_prov.h — WiFi STA + setup AP. Dekho wifi_prov.c top comment.
   Chahiye: wifi_mgmr. Dusre project me copy karo: AP naam/channel badlo. */
#ifndef GPMON_WIFI_PROV_H
#define GPMON_WIFI_PROV_H
#include <stdint.h>
void gpmon_wifi_tick(void); /* background task har 1 s — non-blocking backoff/AP reopen */
int gpmon_wifi_start(void);
int gpmon_wifi_is_connected(void);
void gpmon_wifi_get_gateway(char ip[16]); /* "" if none */
void gpmon_wifi_note_disconnect(void);
void gpmon_wifi_note_connected(void);
#endif
