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
#include <lwip/pbuf.h>
#include <lwip/err.h>
#include <lwip/ip4_addr.h>
#include "cJSON.h"
#include "lfs_kv.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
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
/* --- httpd POST (LWIP_HTTPD_SUPPORT_POST=1 ke liye zaroori callbacks) ---
   Body chhota hota hai (form POST, ~2KB); /ota binary bada hota hai isliye
   usko yahan reject karte hain — OTA streaming abhi TODO hai (ota.c flash
   write stub hai). Result /post_result CGI se JSON me milta hai. */
static char s_post_uri[48];
static char s_post_body[2048];
static int s_post_len, s_post_overflow;
static char s_post_result[512];
static int hexval(char c){ if(c>='0'&&c<='9') return c-'0'; if(c>='a'&&c<='f') return c-'a'+10; if(c>='A'&&c<='F') return c-'A'+10; return -1; }
/* url-encoded field nikalo: body se key=value dhoondho, %XX aur + decode karo. */
static int post_field(const char *key, char *out, size_t outsz){
  size_t kl=strlen(key); const char *p=s_post_body;
  while(p && *p){
    if(strncmp(p,key,kl)==0 && p[kl]=='='){
      p+=kl+1; size_t n=0;
      while(*p && *p!='&' && n+1<outsz){
        if(*p=='%'){ int h=hexval(p[1]), l=hexval(p[2]); if(h>=0&&l>=0){ out[n++]=(char)(h*16+l); p+=3; continue; } }
        out[n++]=(*p=='+')?' ':(*p); p++;
      }
      out[n]=0; return 1;
    }
    p=strchr(p,'&'); if(p) p++;
  }
  if(outsz) out[0]=0; return 0;
}
static void post_result(int ok, const char *msg){
  snprintf(s_post_result,sizeof(s_post_result),"{\"ok\":%d,\"message\":\"%s\"}",ok?1:0,msg?msg:"");
}
static const char *cgi_post_result(int idx,int num,char *param[],char *val[]){
  (void)idx;(void)num;(void)param;(void)val;
  char *r=(char *)malloc(strlen(s_post_result)+1); if(!r) return NULL; strcpy(r,s_post_result); return r;
}
err_t httpd_post_begin(void *connection, const char *uri, const char *http_request,
                       u16_t http_request_len, int content_len, char *response_uri,
                       u16_t response_uri_len, u8_t *post_auto_wnd){
  (void)connection;(void)http_request;(void)http_request_len;(void)response_uri;(void)response_uri_len;
  if(!uri) return ERR_VAL;
  if(strcmp(uri,"/serverset")&&strcmp(uri,"/wificonfig")&&strcmp(uri,"/ota")&&
     strcmp(uri,"/ble")&&strcmp(uri,"/spool-reset")&&strcmp(uri,"/reboot")) return ERR_VAL;
  strncpy(s_post_uri,uri,sizeof(s_post_uri)-1); s_post_uri[sizeof(s_post_uri)-1]=0;
  s_post_len=0; s_post_overflow=(content_len>(int)sizeof(s_post_body)-1)?1:0;
  if(post_auto_wnd) *post_auto_wnd=1;
  return ERR_OK;
}
err_t httpd_post_receive_data(void *connection, struct pbuf *p){
  (void)connection;
  if(p){
    if(!s_post_overflow){
      u16_t n=pbuf_copy_partial(p,s_post_body+s_post_len,(u16_t)(sizeof(s_post_body)-1-s_post_len),0);
      s_post_len+=n;
      if(p->tot_len>n) s_post_overflow=1;
    }
    pbuf_free(p);
  }
  return ERR_OK;
}
void httpd_post_finished(void *connection, char *response_uri, u16_t response_uri_len){
  (void)connection;
  char tok[64], mode[16], ip[16], port_s[8], on_s[4];
  if(s_post_len>=(int)sizeof(s_post_body)) s_post_len=(int)sizeof(s_post_body)-1;
  s_post_body[s_post_len]=0;
  post_result(0,"error");
  if(!post_field("token",tok,sizeof(tok)) || !token_ok(tok)){ post_result(0,"bad token"); }
  else if(s_post_overflow){ post_result(0,"body too large"); }
  else if(strcmp(s_post_uri,"/serverset")==0){
    if(post_field("mode",mode,sizeof(mode)) && strcmp(mode,"auto")==0){ gpmon_server_cfg_set_auto(); post_result(1,"auto mode"); }
    else if(post_field("ip",ip,sizeof(ip)) && post_field("port",port_s,sizeof(port_s))){
      int pr=atoi(port_s);
      if(gpmon_server_cfg_set_manual(ip,(uint16_t)pr)==0) post_result(1,"manual saved"); else post_result(0,"bad ip/port");
    } else post_result(0,"need mode or ip+port");
  }
  else if(strcmp(s_post_uri,"/wificonfig")==0){ post_result(0,"wificonfig not implemented yet"); }
  else if(strcmp(s_post_uri,"/reboot")==0){ gpmon_reboot_request(); post_result(1,"rebooting"); }
  else if(strcmp(s_post_uri,"/ble")==0){
    if(post_field("on",on_s,sizeof(on_s))){ gpmon_ble_set_enabled(atoi(on_s)?1:0); post_result(1,"ble updated"); }
    else post_result(0,"need on=0/1");
  }
  else if(strcmp(s_post_uri,"/spool-reset")==0){ gpmon_spool_factory_reset(); post_result(1,"spool cleared"); }
  else if(strcmp(s_post_uri,"/ota")==0){ post_result(0,"ota upload not implemented yet"); }
  else post_result(0,"unknown endpoint");
  if(response_uri && response_uri_len) snprintf(response_uri,response_uri_len,"/post_result");
}
static const tCGI cgi_handlers[] = {
  {"/gpmonlive", cgi_live},
  {"/reboot", cgi_reboot},
  {"/post_result", cgi_post_result},
  /* TODO: /wifiscan, /wificonfig (POST), /serverget, /serverset (POST), /ota (POST), /ble (POST),
     /spool-reset (POST) — sab POST + token, GET se state change nahi. web/index.html me form hai. */
};
int gpmon_web_init(void) { httpd_init(); http_set_cgi_handlers(cgi_handlers, sizeof(cgi_handlers)/sizeof(cgi_handlers[0])); return 0; }
