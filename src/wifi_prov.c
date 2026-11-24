/* wifi_prov.c — WiFi STA + setup AP, simple millis() backoff state machine.
   Kya karta hai: saved WiFi connect, disconnect par backoff 2/4/8...60 s, 5 min offline par AP wapas.
   Chahiye: wifi_mgmr_* + hal_millis + auth (configured flag). Koi TCP/Web dependency nahi.
   Dusre project me copy karo: AP naam/channel aur backoff limits badlo.
   NOTE: ye task prio 7 hai, capture (12) se neeche. */
#include "wifi_prov.h"
#include "hal.h"
#include "wifi_mgmr_ext.h"
#include "auth.h"
#include <lwip/ip4_addr.h>
#include <string.h>
#include <stdio.h>
#define AP_SSID "GPMon_Config"
#define AP_CHANNEL 1
static int s_connected, s_ap_on;
static uint32_t s_last_seen_ms, s_backoff_ms = 2000;
int gpmon_wifi_is_connected(void) { return s_connected; }
void gpmon_wifi_note_connected(void) { s_connected=1; s_last_seen_ms=hal_millis(); s_backoff_ms=2000; }
void gpmon_wifi_note_disconnect(void) { if(s_connected) printf("WiFi disconnected\r\n"); s_connected=0; }
void gpmon_wifi_get_gateway(char ip[16]) {
  uint32_t a=0,g=0,m=0; ip4_addr_t addr;
  if(!ip) return; ip[0]='\0';
  wifi_mgmr_sta_ip_get(&a,&g,&m);
  if(g){ addr.addr=g; const char *t=ip4addr_ntoa(&addr); if(t) strncpy(ip,t,15); }
}
int gpmon_wifi_start(void) {
  /* TODO: board_init ke baad wifi_task_create/fhost_init sequence SDK example se verify karo.
     Yahan sirf AP start + saved STA connect ka skeleton hai. */
  wifi_mgmr_sta_enable();
  wifi_interface_t vif = wifi_mgmr_ap_enable();
  wifi_mgmr_ap_start(vif, AP_SSID, 0, NULL, AP_CHANNEL);
  s_ap_on=1; s_last_seen_ms=hal_millis();
  printf("GPMon AP %s started\r\n", AP_SSID);
  return 0;
}
/* Background task har 1 s bulata hai — blocking nahi, sirf millis check. */
void gpmon_wifi_tick(void) {
  uint32_t now = hal_millis();
  if (s_connected) { s_last_seen_ms=now; return; }
  if (now - s_last_seen_ms > 300000u && !s_ap_on) {
    wifi_interface_t vif = wifi_mgmr_ap_enable();
    wifi_mgmr_ap_start(vif, AP_SSID, 0, NULL, AP_CHANNEL);
    s_ap_on=1; printf("WiFi offline 5 min: AP reopened\r\n");
    return;
  }
  if (now - s_last_seen_ms >= s_backoff_ms) {
    /* TODO: saved SSID/password KV se load karke wifi_mgmr_sta_connect() karo. */
    s_backoff_ms = s_backoff_ms*2 > 60000u ? 60000u : s_backoff_ms*2;
  }
}
