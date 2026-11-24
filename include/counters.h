/* counters.h — persisted counters. Dekho counters.c top comment. Chahiye: kuch nahi. */
#ifndef GPMON_COUNTERS_H
#define GPMON_COUNTERS_H
#include <stdint.h>
typedef struct {
  uint32_t rx_bytes, ring_overflows, uart_errors, packets_completed, packets_dropped;
  uint32_t packets_truncated, bytes_truncated, tcp_retries, tcp_dead_letter;
  uint32_t wifi_disconnects, wifi_reconnects, flash_write_failures, flash_corrupt;
  uint32_t ota_attempts, ota_failures, ble_notifies;
  uint32_t spool_oldest_dropped; /* full hone par oldest drop — kabhi silent nahi, log + count */
} gpmon_counters_t;
void gpmon_counters_init(void);
void gpmon_counters_inc(uint32_t *field);
void gpmon_counters_persist(void); /* LittleFS KV, called every 60s + on reboot */
void gpmon_counters_get(gpmon_counters_t *out);
extern gpmon_counters_t g_counters;
#endif
