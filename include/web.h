/* web.h — web + server-config API. Dekho web.c top comment. Chahiye: capture.h. */
#ifndef GPMON_WEB_H
#define GPMON_WEB_H
#include "common.h"
#include "capture.h"
int gpmon_web_init(void);
void gpmon_web_publish_latest(const gpmon_record_t *r);
void gpmon_web_publish_stats(const gpmon_capture_stats_t *s, uint32_t depth, uint32_t high_water);
/* server config, persisted in LittleFS KV */
typedef struct { char ip[16]; uint16_t port; uint8_t mode; /*0 auto,1 manual*/ } gpmon_server_cfg_t;
int gpmon_server_cfg_get(gpmon_server_cfg_t *out);
int gpmon_server_cfg_set_manual(const char *ip, uint16_t port);
int gpmon_server_cfg_set_auto(void);
#endif
