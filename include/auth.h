/* auth.h — setup token API. Dekho auth.c top comment. Chahiye: kuch nahi. */
#ifndef GPMON_AUTH_H
#define GPMON_AUTH_H
#include <stdbool.h>
/* Setup token: 32 hex chars, first boot random, LittleFS KV `gpmon/setup_token`. */
int gpmon_auth_init(void); /* load or generate */
bool gpmon_auth_check(const char *token); /* constant-time compare, NULL-safe */
bool gpmon_auth_is_configured(void); /* Wi-Fi configured yet? token shown only until then */
const char *gpmon_auth_token_for_setup_page(void); /* NULL after Wi-Fi configured */
#endif
