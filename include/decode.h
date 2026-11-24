/* decode.h — pure decode API. Dekho decode.c top comment. No SDK/FreeRTOS dep. */
#ifndef GPMON_DECODE_H
#define GPMON_DECODE_H
#include <stdint.h>
#include <stdbool.h>
#include "common.h"
/* Pure, unit-testable. No SDK, no FreeRTOS, no malloc. */
typedef struct {
  bool has_grid, has_ac, has_load, has_spv_v, has_spv_i, has_spv_w;
  bool has_batt_v, has_charge_i, has_charge_w, has_status, has_charging_state;
  float grid_v, ac_v;
  uint32_t load_pct;
  float spv_v, spv_i, spv_w;
  float batt_v, charge_i, charge_w;
  uint8_t status, charging_state;
} gpmon_decoded_t;
void gpmon_decode(const uint8_t *payload, uint16_t len, gpmon_decoded_t *out);
const char *gpmon_status_text(uint8_t status);
#endif
