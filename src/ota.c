/* ota.c — dual-slot OTA, SHA256 ke bina NO OTA.
   Kya karta hai: begin (hash validate, inactive slot chuno), write (4 KiB chunks, hash update),
   finish (hash compare, slot valid mark), boot-ok / rollback check.
   Chahiye: flash partition info + SHA256 (TODO: SDK mbedtls / tiny-sha256 — fake hash mat likho).
   Dusre project me copy karo: slot addresses badlo. NOTE: OTA web task (prio 6) me chunks me
   chalta hai, capture (12) se neeche — OTA capture ko block nahi karta. */
#include "ota.h"
#include "counters.h"
#include <string.h>
#include <stdio.h>
static char s_want_sha[65]; static int s_active, s_bytes;
int gpmon_ota_begin(const char *sha256_hex) {
  if(!sha256_hex || strlen(sha256_hex)!=64) return -1;
  for(int i=0;i<64;i++){ char c=sha256_hex[i]; if(!((c>='0'&&c<='9')||(c>='a'&&c<='f')||(c>='A'&&c<='F'))) return -1; }
  strncpy(s_want_sha,sha256_hex,64); s_want_sha[64]='\0'; s_bytes=0; g_counters.ota_attempts++;
  printf("OTA begin, inactive slot\r\n"); return 0;
}
int gpmon_ota_write(const uint8_t *data, uint32_t len) {
  if(!data || len==0 || len>4096u) return -1; /* 4 KiB chunks only — capture ko time do */
  /* TODO: inactive slot me flash write + SHA256 update (mbedtls). */
  s_bytes += (int)len; return 0;
}
int gpmon_ota_finish(void) {
  /* TODO: computed SHA256 vs s_want_sha compare. Mismatch -> slot invalid, return -1, no reboot. */
  printf("OTA finish: TODO hash compare\r\n"); g_counters.ota_failures++; return -1;
}
void gpmon_ota_mark_boot_ok(void) { /* TODO: KV gpmon/ota_boot_ok=1, boot-count=0 */ }
int gpmon_ota_check_rollback(void) { /* TODO: boot-count>=2 ho to purani slot active mark karo, return 1 */ return 0; }
