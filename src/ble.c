/* ble.c — BLE peripheral, latest packet + decoded JSON notify. TCP ko replace NAHI karta.
   Kya karta hai: advertise GPMon_<MAC last 4>, GATT service (docs/BLE.md UUIDs), notify on new packet.
   Chahiye: decode.h + hal.h. BLE stack API TODO — exact Bouffalo BLE API SDK version par check karo.
   Dusre project me copy karo: UUIDs aur naam badlo. NOTE: prio 7, capture se neeche. */
#include "ble.h"
#include <stdio.h>
static int s_enabled=1;
int gpmon_ble_start(void) { /* TODO: BLE stack init + advertise + GATT register */ printf("BLE: TODO stack init\r\n"); return 0; }
int gpmon_ble_set_enabled(int on) { s_enabled=on?1:0; /* TODO: persist KV + start/stop advertise */ return 0; }
int gpmon_ble_is_enabled(void) { return s_enabled; }
void gpmon_ble_notify_latest(const gpmon_record_t *r, const gpmon_decoded_t *d) {
  (void)r; (void)d; if(!s_enabled) return; /* TODO: notify raw (seq+payload) + JSON (<=512B) */ }
