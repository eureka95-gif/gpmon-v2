/* Counters: simple struct, RAM me, har 60 s + reboot par LittleFS KV me persist.
   TODO: lfs_kv API naam SDK version par check karo. */
#include "counters.h"
#include <string.h>
gpmon_counters_t g_counters;
void gpmon_counters_init(void) { memset(&g_counters, 0, sizeof(g_counters)); }
void gpmon_counters_inc(uint32_t *field) { if (field) (*field)++; }
void gpmon_counters_persist(void) { /* TODO: lfs_kv_set_blob("gpmon/counters", &g_counters, sizeof(g_counters)) */ }
void gpmon_counters_get(gpmon_counters_t *out) { if (out) *out = g_counters; }
