#ifndef CANOPY_API_PRIV_H
#define CANOPY_API_PRIV_H

#include "canopy/api.h"

#include "cJSON.h"

void canopy_api_say(canopy_api *api, const char *text);
const char *canopy_api_jstr(cJSON *obj, const char *key);
int canopy_api_jhas(cJSON *obj, const char *key, double *out);
int64_t canopy_api_ji64(cJSON *obj, const char *key);
int canopy_api_jint(cJSON *obj, const char *key);
int canopy_api_round(canopy_api *api, cJSON *req, cJSON **out);
int canopy_api_list(canopy_api *api, cJSON *req, void *base, int stride, int cap, int *count,
                    void (*parse)(cJSON *, void *));
void canopy_api_parse_scout(cJSON *item, void *slot);
void canopy_api_parse_alert(cJSON *item, void *slot);

#endif
