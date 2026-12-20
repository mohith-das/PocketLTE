// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif
bool web_start(char password[21]);
typedef struct {
    bool joined, disconnected;
    unsigned received, replied;
} web_status_t;
web_status_t web_status(void);
void web_stop(char password[21]);
#ifdef __cplusplus
}
#endif
