#ifndef CANOPY_ACTIONS_PRIVATE_H
#define CANOPY_ACTIONS_PRIVATE_H

#include "canopy/actions.h"
#include "canopy/role.h"

#include <stdio.h>
#include <string.h>

static inline void canopy_act_say(char *msg, int cap, const char *text)
{
    if (msg == NULL || cap <= 0) {
        return;
    }
    snprintf(msg, (size_t)cap, "%s", text == NULL ? "" : text);
}

static inline int canopy_act_need_log(const canopy_operator *actor, char *msg, int cap)
{
    if (actor == NULL || !canopy_role_can_log(actor->role)) {
        canopy_act_say(msg, cap, "Viewers cannot change the farm.");
        return CANOPY_ERR_DENIED;
    }
    return CANOPY_OK;
}

static inline int canopy_act_need_arm(const canopy_operator *actor, char *msg, int cap)
{
    if (actor == NULL || !canopy_role_can_arm(actor->role)) {
        canopy_act_say(msg, cap, "Only a commander can do that.");
        return CANOPY_ERR_DENIED;
    }
    return CANOPY_OK;
}

static inline int64_t canopy_act_now(canopy_clock *clock)
{
    if (clock == NULL || clock->now_ms == NULL) {
        return 0;
    }
    return clock->now_ms(clock->ctx) / 1000;
}

static inline int canopy_act_named(char *dst, size_t cap, const char *src)
{
    if (src == NULL || src[0] == '\0' || strlen(src) >= cap) {
        return 0;
    }
    memcpy(dst, src, strlen(src) + 1);
    return 1;
}

#endif
