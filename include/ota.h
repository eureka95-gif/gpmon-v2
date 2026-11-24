/* ota.h — OTA API. Dekho ota.c top comment. Chahiye: kuch nahi. */
#ifndef GPMON_OTA_H
#define GPMON_OTA_H
#include <stdint.h>
/* Returns 0 on success. All OTA state in LittleFS KV `gpmon/ota_*`. */
int gpmon_ota_begin(const char *sha256_hex); /* validate hash, pick inactive slot */
int gpmon_ota_write(const uint8_t *data, uint32_t len); /* stream, update SHA256 */
int gpmon_ota_finish(void); /* compare hash, mark valid, 0=ok */
void gpmon_ota_mark_boot_ok(void); /* call after 30s healthy */
int gpmon_ota_check_rollback(void); /* 0 ok, 1 rollback needed */
#endif
