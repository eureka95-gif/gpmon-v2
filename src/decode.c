/* decode.c — payload bytes se solar/battery/load values nikalta hai (config.json formulas).
   Kya karta hai: gpmon_decode() pure function hai, chhota packet ho to missing field = has_* false.
   Chahiye: kuch nahi — no SDK, no FreeRTOS, no WiFi, no flash. Plain gcc se syntax-check hota hai.
   Dusre project me copy karo: jaisa hai waisa copy karo, sirf formulas badlo. */
#include "decode.h"
#include <string.h>
/* byte(n) is 1-indexed: payload[n-1], only if len >= n. */
static int byte_at(const uint8_t *p, uint16_t len, uint16_t n, uint8_t *out) {
  if (!p || n == 0 || len < n) return 0;
  *out = p[n - 1];
  return 1;
}
void gpmon_decode(const uint8_t *payload, uint16_t len, gpmon_decoded_t *out) {
  uint8_t b2, b9, b10, b11, b12, b15, b16, b17, b19, b20, b21, b22, b26;
  memset(out, 0, sizeof(*out));
  if (!payload || len == 0) return;
  if (byte_at(payload, len, 2, &b2)) { out->has_grid = true; out->grid_v = (float)b2; }
  if (byte_at(payload, len, 9, &b9)) { out->has_ac = true; out->ac_v = (float)b9; }
  if (byte_at(payload, len, 10, &b10) && byte_at(payload, len, 11, &b11)) {
    out->has_load = true; out->load_pct = (uint32_t)b10 * 256u + b11;
  }
  if (byte_at(payload, len, 12, &b12)) { out->has_status = true; out->status = b12; }
  if (byte_at(payload, len, 19, &b19)) { out->has_charging_state = true; out->charging_state = b19; }
  /* SPV needs 15,16,17,26 */
  if (byte_at(payload, len, 15, &b15) && byte_at(payload, len, 16, &b16) &&
      byte_at(payload, len, 26, &b26)) {
    float v = (float)((uint32_t)b16 * 256u + b15) * (float)b26 / 10.0f;
    out->has_spv_v = true; out->spv_v = v;
    if (byte_at(payload, len, 17, &b17)) {
      out->has_spv_i = true; out->spv_i = (float)b17 / 10.0f;
      out->has_spv_w = true; out->spv_w = v * out->spv_i;
    }
  } else if (byte_at(payload, len, 17, &b17)) {
    out->has_spv_i = true; out->spv_i = (float)b17 / 10.0f;
  }
  /* Battery needs 20,21,26 */
  if (byte_at(payload, len, 20, &b20) && byte_at(payload, len, 21, &b21) &&
      byte_at(payload, len, 26, &b26)) {
    float v = (float)((uint32_t)b21 * 256u + b20) * (float)b26 / 100.0f;
    out->has_batt_v = true; out->batt_v = v;
    if (byte_at(payload, len, 22, &b22)) {
      out->has_charge_i = true; out->charge_i = (float)b22 / 10.0f;
      out->has_charge_w = true; out->charge_w = v * out->charge_i;
    }
  } else if (byte_at(payload, len, 22, &b22)) {
    out->has_charge_i = true; out->charge_i = (float)b22 / 10.0f;
  }
}
const char *gpmon_status_text(uint8_t s) {
  if (s == 8) return "mains";
  if (s == 9) return "battery";
  if (s == 13) return "battery_low";
  return "unknown";
}
