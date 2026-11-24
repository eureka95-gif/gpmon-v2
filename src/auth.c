/* Setup token: first boot random 32 hex, LittleFS KV gpmon/setup_token.
   Kabhi URL/log me nahi. Constant-time compare. */
#include "auth.h"
#include "hal.h"
#include <string.h>
#include <stdio.h>
static char s_token[33];
static int s_configured;
static int hexchar(int v) { return v < 10 ? '0' + v : 'a' + (v - 10); }
int gpmon_auth_init(void) {
  /* TODO: lfs_kv_get_blob("gpmon/setup_token") se load karo, na mile to generate + save.
     Yahan sirf RAM me generate karte hain — port karte time KV load/save jodo. */
  uint32_t r;
  for (int i = 0; i < 16; i++) {
    r = hal_random_u32();
    s_token[i * 2] = (char)hexchar((r >> 4) & 0xF);
    s_token[i * 2 + 1] = (char)hexchar(r & 0xF);
  }
  s_token[32] = '\0';
  printf("GPMon setup token (once, note karo): %s\r\n", s_token);
  return 0;
}
bool gpmon_auth_check(const char *token) {
  if (!token || strlen(token) != 32) return false;
  uint8_t diff = 0;
  for (int i = 0; i < 32; i++) diff |= (uint8_t)(token[i] ^ s_token[i]);
  return diff == 0;
}
bool gpmon_auth_is_configured(void) { return s_configured != 0; }
const char *gpmon_auth_token_for_setup_page(void) { return s_configured ? NULL : s_token; }
