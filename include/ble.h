/* ble.h — BLE API. Dekho ble.c top comment. Chahiye: common.h + decode.h. */
#ifndef GPMON_BLE_H
#define GPMON_BLE_H
#include "common.h"
#include "decode.h"
int gpmon_ble_start(void);
int gpmon_ble_set_enabled(int on); /* persist */
int gpmon_ble_is_enabled(void);
void gpmon_ble_notify_latest(const gpmon_record_t *r, const gpmon_decoded_t *d);
/* Service UUIDs, see docs/BLE.md */
#define GPMON_BLE_SVC "A1B2C001-5A3F-4E21-9C00-47504D4F4E32"
#define GPMON_BLE_CH_RAW "A1B2C002-5A3F-4E21-9C00-47504D4F4E32"
#define GPMON_BLE_CH_JSON "A1B2C003-5A3F-4E21-9C00-47504D4F4E32"
#endif
