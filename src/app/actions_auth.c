#include "actions_private.h"

#include "canopy/pin_hash.h"
#include "canopy/pin_verify.h"

#include <openssl/rand.h>

static int record_failure(canopy_store *store, const char *name, int fails, int64_t now, char *msg, int cap)
{
    int next = fails + 1;
    int64_t until = 0;
    if (next >= CANOPY_LOCKOUT_FAILS) {
        next = CANOPY_LOCKOUT_FAILS;
        until = now + CANOPY_LOCKOUT_SECONDS;
        canopy_act_say(msg, cap, "This name is locked for 15 minutes.");
    } else {
        snprintf(msg, (size_t)cap, "Wrong PIN. %d tries left.", CANOPY_LOCKOUT_FAILS - next);
    }
    if (store->login_guard_set != NULL) {
        store->login_guard_set(store->ctx, name, next, until);
    }
    return CANOPY_ERR_DENIED;
}

static int enroll(canopy_store *store, const char *name, const char *pin, const char *pin_again, canopy_operator *out,
                  char *msg, int cap)
{
    unsigned char salt[16];
    unsigned char hash[32];
    canopy_operator row;
    if (pin_again == NULL || pin_again[0] == '\0') {
        canopy_act_say(msg, cap, "Enter the 6-digit PIN a second time.");
        return CANOPY_ERR_ARG;
    }
    if (!canopy_pin_format_ok(pin) || strcmp(pin, pin_again) != 0) {
        canopy_act_say(msg, cap, "PIN is 6 digits, and the two entries must match.");
        return CANOPY_ERR_ARG;
    }
    if (RAND_bytes(salt, 16) != 1 || canopy_pin_hash(pin, salt, hash) != CANOPY_OK) {
        canopy_act_say(msg, cap, "Could not store the PIN.");
        return CANOPY_ERR_IO;
    }
    canopy_operator_clear(&row);
    canopy_copy(row.name, sizeof row.name, name);
    memcpy(row.salt, salt, 16);
    memcpy(row.pin_hash, hash, 32);
    row.role = CANOPY_ROLE_COMMANDER;
    if (store->operator_insert(store->ctx, &row, &row.id) != CANOPY_OK) {
        canopy_act_say(msg, cap, "Could not create the first operator.");
        return CANOPY_ERR_IO;
    }
    *out = row;
    snprintf(msg, (size_t)cap, "Welcome, %s. You are the commander.", row.name);
    return CANOPY_OK;
}

int canopy_act_login(canopy_store *store, canopy_clock *clock, const char *name, const char *pin,
                     const char *pin_again, canopy_operator *out, char *msg, int cap)
{
    int count = 0;
    int fails = 0;
    int64_t locked_until = 0;
    int64_t now;
    canopy_operator found;
    char stored[CANOPY_NAME];
    if (store == NULL || store->operator_count == NULL || store->operator_by_name == NULL || out == NULL) {
        canopy_act_say(msg, cap, "Login is not available.");
        return CANOPY_ERR_ARG;
    }
    if (!canopy_act_named(stored, sizeof stored, name)) {
        canopy_act_say(msg, cap, "Name is required.");
        return CANOPY_ERR_ARG;
    }
    now = canopy_act_now(clock);
    if (store->operator_count(store->ctx, &count) != CANOPY_OK) {
        canopy_act_say(msg, cap, "Could not read operators.");
        return CANOPY_ERR_IO;
    }
    if (count == 0) {
        return enroll(store, stored, pin, pin_again, out, msg, cap);
    }
    if (store->login_guard_get != NULL && store->login_guard_get(store->ctx, stored, &fails, &locked_until) == CANOPY_OK
        && locked_until > now) {
        snprintf(msg, (size_t)cap, "This name is locked. Try again in %d minutes.",
                 (int)((locked_until - now + 59) / 60));
        return CANOPY_ERR_DENIED;
    }
    if (!canopy_pin_format_ok(pin)) {
        canopy_act_say(msg, cap, "PIN is 6 digits.");
        return CANOPY_ERR_ARG;
    }
    if (store->operator_by_name(store->ctx, stored, &found) != CANOPY_OK) {
        return record_failure(store, stored, fails, now, msg, cap);
    }
    if (canopy_pin_verify(pin, found.salt, found.pin_hash) != CANOPY_OK) {
        return record_failure(store, stored, fails, now, msg, cap);
    }
    if (store->login_guard_set != NULL) {
        store->login_guard_set(store->ctx, stored, 0, 0);
    }
    *out = found;
    snprintf(msg, (size_t)cap, "Welcome, %s.", found.name);
    return CANOPY_OK;
}

int canopy_act_operator_add(canopy_store *store, const canopy_operator *actor, const char *name, const char *pin,
                            int role, char *msg, int cap)
{
    unsigned char salt[16];
    unsigned char hash[32];
    canopy_operator row;
    char stored[CANOPY_NAME];
    int status = canopy_act_need_arm(actor, msg, cap);
    if (status != CANOPY_OK) {
        return status;
    }
    if (store == NULL || store->operator_insert == NULL || !canopy_act_named(stored, sizeof stored, name)) {
        canopy_act_say(msg, cap, "Name is required.");
        return CANOPY_ERR_ARG;
    }
    if (!canopy_pin_format_ok(pin)) {
        canopy_act_say(msg, cap, "PIN is 6 digits.");
        return CANOPY_ERR_ARG;
    }
    if (role != CANOPY_ROLE_VIEWER && role != CANOPY_ROLE_GROWER && role != CANOPY_ROLE_COMMANDER) {
        canopy_act_say(msg, cap, "Role must be viewer, grower, or commander.");
        return CANOPY_ERR_ARG;
    }
    if (RAND_bytes(salt, 16) != 1 || canopy_pin_hash(pin, salt, hash) != CANOPY_OK) {
        canopy_act_say(msg, cap, "Could not store the PIN.");
        return CANOPY_ERR_IO;
    }
    canopy_operator_clear(&row);
    canopy_copy(row.name, sizeof row.name, stored);
    memcpy(row.salt, salt, 16);
    memcpy(row.pin_hash, hash, 32);
    row.role = role;
    status = store->operator_insert(store->ctx, &row, &row.id);
    if (status == CANOPY_ERR_EXISTS) {
        canopy_act_say(msg, cap, "That name is already in use.");
        return status;
    }
    if (status != CANOPY_OK) {
        canopy_act_say(msg, cap, "Could not add the operator.");
        return status;
    }
    snprintf(msg, (size_t)cap, "Added %s as %s.", stored, canopy_role_name(role));
    return CANOPY_OK;
}

int canopy_act_operator_set_role(canopy_store *store, const canopy_operator *actor, int64_t id, int role, char *msg,
                                 int cap)
{
    int commanders = 0;
    canopy_operator listed[32];
    int n = 0;
    int i;
    int current = 0;
    int status = canopy_act_need_arm(actor, msg, cap);
    if (status != CANOPY_OK) {
        return status;
    }
    if (store == NULL || store->operator_set_role == NULL) {
        return CANOPY_ERR_ARG;
    }
    if (role != CANOPY_ROLE_VIEWER && role != CANOPY_ROLE_GROWER && role != CANOPY_ROLE_COMMANDER) {
        canopy_act_say(msg, cap, "Role must be viewer, grower, or commander.");
        return CANOPY_ERR_ARG;
    }
    if (store->operator_list != NULL) {
        store->operator_list(store->ctx, listed, 32, &n);
        for (i = 0; i < n; i++) {
            if (listed[i].id == id) {
                current = listed[i].role;
            }
        }
    }
    if (current == CANOPY_ROLE_COMMANDER && role != CANOPY_ROLE_COMMANDER && store->operator_commander_count != NULL) {
        store->operator_commander_count(store->ctx, &commanders);
        if (commanders <= 1) {
            canopy_act_say(msg, cap, "The farm needs one commander.");
            return CANOPY_ERR_DENIED;
        }
    }
    status = store->operator_set_role(store->ctx, id, role);
    if (status != CANOPY_OK) {
        canopy_act_say(msg, cap, "Could not change the role.");
        return status;
    }
    snprintf(msg, (size_t)cap, "Role is now %s.", canopy_role_name(role));
    return CANOPY_OK;
}

int canopy_act_operator_set_pin(canopy_store *store, const canopy_operator *actor, int64_t id, const char *pin,
                                char *msg, int cap)
{
    unsigned char salt[16];
    unsigned char hash[32];
    int status = canopy_act_need_arm(actor, msg, cap);
    if (status != CANOPY_OK) {
        return status;
    }
    if (store == NULL || store->operator_set_pin == NULL || !canopy_pin_format_ok(pin)) {
        canopy_act_say(msg, cap, "PIN is 6 digits.");
        return CANOPY_ERR_ARG;
    }
    if (RAND_bytes(salt, 16) != 1 || canopy_pin_hash(pin, salt, hash) != CANOPY_OK) {
        canopy_act_say(msg, cap, "Could not store the PIN.");
        return CANOPY_ERR_IO;
    }
    status = store->operator_set_pin(store->ctx, id, salt, hash);
    if (status != CANOPY_OK) {
        canopy_act_say(msg, cap, "Could not change the PIN.");
        return status;
    }
    canopy_act_say(msg, cap, "PIN updated.");
    return CANOPY_OK;
}
