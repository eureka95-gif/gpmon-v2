/* common.c — CRC32 IEEE, v2 frame + ACK share karte hain.
   Kya karta hai: gpmon_crc32() pure function.
   Chahiye: kuch nahi. Dusre project me jaisa hai waisa copy karo. */
#include "common.h"
uint32_t gpmon_crc32(const uint8_t *data, size_t len) {
  uint32_t crc = 0xFFFFFFFFu;
  if (!data) return 0;
  for (size_t i = 0; i < len; i++) {
    crc ^= data[i];
    for (unsigned b = 0; b < 8; b++)
      crc = (crc & 1u) ? ((crc >> 1) ^ 0xEDB88320u) : (crc >> 1);
  }
  return ~crc;
}
