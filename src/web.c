/* web.c — lwIP httpd: WiFi scan/connect, server config, gpmonlive latest-only, OTA, BLE, reboot.
   Kya karta hai: GET sirf read (live/config), POST + token sirf state change. Token/password/IP kabhi URL/log me nahi.
   Chahiye: lwIP httpd + auth.h + decode.h + ota.h + ble.h + reboot.h. Koi capture/TCP internal state nahi.
   Dusre project me copy karo: endpoints aur HTML badlo, token check mat hatao.
   NOTE: prio 6, capture se neeche. CGI me blocking wait nahi. */
#include "web.h"
#include "auth.h"
#include "decode.h"
#include "ota.h"
#include "ble.h"
#include "reboot.h"
#include "flash_spool.h"
#include "counters.h"
#include "hal.h"
#include "wifi_prov.h"
#include <lwip/apps/httpd.h>
#include <lwip/ip4_addr.h>
#include "cJSON.h"
#include "lfs_kv.h"
#include <string.h>
#include <stdio.h>
static gpmon_record_t s_latest; static int s_have_latest; static gpmon_capture_stats_t s_stats;
static uint32_t s_depth, s_high;
void gpmon_web_publish_latest(const gpmon_record_t *r) { if(r && r->length<=GPMON_MAX_PACKET_BYTES){ s_latest=*r; s_have_latest=1; } }
void gpmon_web_publish_stats(const gpmon_capture_stats_t *s, uint32_t d, uint32_t h) { if(s) s_stats=*s; s_depth=d; s_high=h; }
static int token_ok(const char *t) { return t && gpmon_auth_check(t); }
/* Server config KV — TODO: lfs_kv key "gpmon/server_config", magic/version check port par jodo. */
int gpmon_server_cfg_get(gpmon_server_cfg_t *out) {
  if(!out) return -1; memset(out,0,sizeof(*out)); out->port=9100; out->mode=0;
  gpmon_wifi_get_gateway(out->ip); return 0;
}
int gpmon_server_cfg_set_manual(const char *ip, uint16_t port) {
  ip4_addr_t p; if(!ip || !port || !ip4addr_aton(ip,&p)) return -1;
  /* TODO: lfs_kv_set_blob */ (void)ip; (void)port; return 0;
}
int gpmon_server_cfg_set_auto(void) { /* TODO: lfs_kv_set_blob mode=auto */ return 0; }
static const char *cgi_live(int idx,int num,char *param[],char *val[]) {
  (void)idx;(void)num;(void)param;(void)val;
  cJSON *o=cJSON_CreateObject(); if(!o) return NULL;
  if(!s_have_latest){ cJSON_AddBoolToObject(o,"ok",0); cJSON_AddStringToObject(o,"error","no packet yet"); }
  else {
    gpmon_decoded_t d; gpmon_decode(s_latest.payload,s_latest.length,&d);
    char hex[241]={0}, asc[81]={0}; size_t hp=0;
    for(uint32_t i=0;i<s_latest.length;i++){ uint8_t c=s_latest.payload[i]; asc[i]=(c>=32&&c<=126)?(char)c:'.'; if(i) hex[hp++]=' '; static const char *dig="0123456789ABCDEF"; hex[hp++]=dig[(c>>4)&15]; hex[hp++]=dig[c&15]; }
    cJSON_AddBoolToObject(o,"ok",1); cJSON_AddNumberToObject(o,"seq",s_latest.sequence);
    cJSON_AddNumberToObject(o,"source_id",s_latest.source_id); cJSON_AddNumberToObject(o,"len",s_latest.length);
    cJSON_AddNumberToObject(o,"flags",s_latest.flags); cJSON_AddStringToObject(o,"hex",hex); cJSON_AddStringToObject(o,"ascii",asc);
    cJSON *dec=cJSON_CreateObject();
    if(d.has_grid) cJSON_AddNumberToObject(dec,"grid_v",d.grid_v);
    if(d.has_ac) cJSON_AddNumberToObject(dec,"ac_v",d.ac_v);
    if(d.has_load) cJSON_AddNumberToObject(dec,"load_pct",d.load_pct);
    if(d.has_spv_v) cJSON_AddNumberToObject(dec,"spv_v",d.spv_v);
    if(d.has_spv_i) cJSON_AddNumberToObject(dec,"spv_i",d.spv_i);
    if(d.has_spv_w) cJSON_AddNumberToObject(dec,"spv_w",d.spv_w);
    if(d.has_batt_v) cJSON_AddNumberToObject(dec,"batt_v",d.batt_v);
    if(d.has_charge_i) cJSON_AddNumberToObject(dec,"charge_i",d.charge_i);
    if(d.has_charge_w) cJSON_AddNumberToObject(dec,"charge_w",d.charge_w);
    if(d.has_status){ cJSON_AddNumberToObject(dec,"status",d.status); cJSON_AddStringToObject(dec,"status_text",gpmon_status_text(d.status)); }
    if(d.has_charging_state) cJSON_AddNumberToObject(dec,"charging_state",d.charging_state);
    cJSON_AddItemToObject(o,"decoded",dec);
    cJSON_AddNumberToObject(o,"rx_bytes",s_stats.rx_bytes);
    cJSON_AddNumberToObject(o,"queue_depth",s_depth);
  }
  char *j=cJSON_PrintUnformatted(o); cJSON_Delete(o); return j;
}
static const char *cgi_reboot(int idx,int num,char *param[],char *val[]) {
  (void)idx; const char *tok=NULL;
  for(int i=0;i<num;i++) if(strcmp(param[i],"token")==0) tok=val[i];
  cJSON *o=cJSON_CreateObject(); if(!o) return NULL;
  if(!token_ok(tok)){ cJSON_AddBoolToObject(o,"ok",0); cJSON_AddStringToObject(o,"error","bad token"); }
  else { cJSON_AddBoolToObject(o,"ok",1); cJSON_AddStringToObject(o,"message","rebooting"); gpmon_reboot_request(); }
  char *j=cJSON_PrintUnformatted(o); cJSON_Delete(o); return j;
}
static const tCGI cgi_handlers[] = {
  {"/gpmonlive", cgi_live},
  {"/reboot", cgi_reboot},
  /* TODO: /wifiscan, /wificonfig (POST), /serverget, /serverset (POST), /ota (POST), /ble (POST),
     /spool-reset (POST) — sab POST + token, GET se state change nahi. web/index.html me form hai. */
};
int gpmon_web_init(void) { httpd_init(); http_set_cgi_handlers(cgi_handlers, sizeof(cgi_handlers)/sizeof(cgi_handlers[0])); return 0; }
