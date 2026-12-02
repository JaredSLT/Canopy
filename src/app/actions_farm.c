#include "actions_private.h"

#include "canopy/extras.h"
#include "canopy/gh_week.h"

static int batch_ok(const canopy_batch *batch, char *msg, int cap)
{
    if (batch == NULL || batch->name[0] == '\0' || batch->zone_id <= 0) {
        canopy_act_say(msg, cap, "A batch needs a name and a zone.");
        return CANOPY_ERR_ARG;
    }
    if (batch->calendar_kind < CANOPY_CAL_PHOTOPERIOD || batch->calendar_kind > CANOPY_CAL_CUSTOM) {
        canopy_act_say(msg, cap, "Calendar is photoperiod, autofower, or custom.");
        return CANOPY_ERR_ARG;
    }
    if (batch->week_count < 1 || batch->week_count > 52 || batch->days_per_week < 1 || batch->days_per_week > 14) {
        canopy_act_say(msg, cap, "Week count is 1 to 52, and days per week is 1 to 14.");
        return CANOPY_ERR_ARG;
    }
    if (batch->has_week_override && (batch->week_override < 1 || batch->week_override > batch->week_count)) {
        canopy_act_say(msg, cap, "The week override has to fall inside the batch.");
        return CANOPY_ERR_ARG;
    }
    if (batch->recipe_source != CANOPY_GH_SOURCE_PDF && batch->recipe_source != CANOPY_GH_SOURCE_PROGRAM) {
        canopy_act_say(msg, cap, "Recipe is the printed chart or the program chart.");
        return CANOPY_ERR_ARG;
    }
    if (batch->strength < CANOPY_GH_LIGHT || batch->strength > CANOPY_GH_AGGRESSIVE) {
        canopy_act_say(msg, cap, "Strength is light, medium, or aggressive.");
        return CANOPY_ERR_ARG;
    }
    if (batch->media < CANOPY_MEDIA_HYDRO || batch->media > CANOPY_MEDIA_SOIL) {
        canopy_act_say(msg, cap, "Media is hydro, coco, or soil.");
        return CANOPY_ERR_ARG;
    }
    if ((batch->extras_mask & ~((1 << CANOPY_EXTRA_COUNT) - 1)) != 0) {
        canopy_act_say(msg, cap, "An extra on this batch is not one of the workbook extras.");
        return CANOPY_ERR_ARG;
    }
    if (batch->reservoir_gal < 0.0) {
        canopy_act_say(msg, cap, "Reservoir volume cannot be negative.");
        return CANOPY_ERR_ARG;
    }
    return CANOPY_OK;
}

int canopy_act_room_create(canopy_store *store, const canopy_operator *actor, const char *name, double cubic_feet,
                           int has_volume, int64_t *id, char *msg, int cap)
{
    char stored[CANOPY_NAME];
    int status = canopy_act_need_log(actor, msg, cap);
    if (status != CANOPY_OK) {
        return status;
    }
    if (store == NULL || store->room_insert == NULL || id == NULL || !canopy_act_named(stored, sizeof stored, name)) {
        canopy_act_say(msg, cap, "Room name is required.");
        return CANOPY_ERR_ARG;
    }
    if (has_volume && cubic_feet <= 0.0) {
        canopy_act_say(msg, cap, "Cubic feet must be greater than zero.");
        return CANOPY_ERR_ARG;
    }
    status = store->room_insert(store->ctx, stored, cubic_feet, has_volume, id);
    if (status == CANOPY_ERR_EXISTS) {
        canopy_act_say(msg, cap, "A room with that name already exists.");
        return status;
    }
    if (status != CANOPY_OK) {
        canopy_act_say(msg, cap, "Could not add the room.");
        return status;
    }
    snprintf(msg, (size_t)cap, "Room %s added.", stored);
    return CANOPY_OK;
}

int canopy_act_room_rename(canopy_store *store, const canopy_operator *actor, int64_t id, const char *name, char *msg,
                           int cap)
{
    int status = canopy_act_need_log(actor, msg, cap);
    if (status != CANOPY_OK) {
        return status;
    }
    if (store == NULL || store->room_rename == NULL) {
        return CANOPY_ERR_ARG;
    }
    status = store->room_rename(store->ctx, id, name);
    if (status == CANOPY_ERR_EXISTS) {
        canopy_act_say(msg, cap, "A room with that name already exists.");
        return status;
    }
    if (status != CANOPY_OK) {
        canopy_act_say(msg, cap, "Could not rename the room.");
        return status;
    }
    canopy_act_say(msg, cap, "Room renamed.");
    return CANOPY_OK;
}

int canopy_act_room_set_volume(canopy_store *store, const canopy_operator *actor, int64_t id, double cubic_feet,
                               int has_volume, char *msg, int cap)
{
    int status = canopy_act_need_log(actor, msg, cap);
    if (status != CANOPY_OK) {
        return status;
    }
    if (has_volume && cubic_feet <= 0.0) {
        canopy_act_say(msg, cap, "Cubic feet must be greater than zero.");
        return CANOPY_ERR_ARG;
    }
    if (store == NULL || store->room_set_volume == NULL
        || store->room_set_volume(store->ctx, id, cubic_feet, has_volume) != CANOPY_OK) {
        canopy_act_say(msg, cap, "Could not store the room volume.");
        return CANOPY_ERR_IO;
    }
    canopy_act_say(msg, cap, "Room volume stored.");
    return CANOPY_OK;
}

int canopy_act_zone_create(canopy_store *store, const canopy_operator *actor, int64_t room_id, const char *name,
                           double area_ft2, int has_area, double watts, int has_watts, int64_t *id, char *msg, int cap)
{
    char stored[CANOPY_NAME];
    int status = canopy_act_need_log(actor, msg, cap);
    if (status != CANOPY_OK) {
        return status;
    }
    if (store == NULL || store->zone_insert == NULL || id == NULL || room_id <= 0
        || !canopy_act_named(stored, sizeof stored, name)) {
        canopy_act_say(msg, cap, "Zone name and room are required.");
        return CANOPY_ERR_ARG;
    }
    if ((has_area && area_ft2 <= 0.0) || (has_watts && watts < 0.0)) {
        canopy_act_say(msg, cap, "Area must be greater than zero.");
        return CANOPY_ERR_ARG;
    }
    status = store->zone_insert(store->ctx, room_id, stored, area_ft2, has_area, watts, has_watts, id);
    if (status == CANOPY_ERR_EXISTS) {
        canopy_act_say(msg, cap, "This room already has a zone with that name.");
        return status;
    }
    if (status != CANOPY_OK) {
        canopy_act_say(msg, cap, "Could not add the zone.");
        return status;
    }
    snprintf(msg, (size_t)cap, "Zone %s added.", stored);
    return CANOPY_OK;
}

int canopy_act_zone_rename(canopy_store *store, const canopy_operator *actor, int64_t id, const char *name, char *msg,
                           int cap)
{
    int status = canopy_act_need_log(actor, msg, cap);
    if (status != CANOPY_OK) {
        return status;
    }
    if (store == NULL || store->zone_rename == NULL) {
        return CANOPY_ERR_ARG;
    }
    status = store->zone_rename(store->ctx, id, name);
    if (status == CANOPY_ERR_EXISTS) {
        canopy_act_say(msg, cap, "This room already has a zone with that name.");
        return status;
    }
    if (status != CANOPY_OK) {
        canopy_act_say(msg, cap, "Could not rename the zone.");
        return status;
    }
    canopy_act_say(msg, cap, "Zone renamed.");
    return CANOPY_OK;
}

int canopy_act_zone_set_load(canopy_store *store, const canopy_operator *actor, int64_t id, double area_ft2,
                             int has_area, double watts, int has_watts, char *msg, int cap)
{
    int status = canopy_act_need_log(actor, msg, cap);
    if (status != CANOPY_OK) {
        return status;
    }
    if ((has_area && area_ft2 <= 0.0) || (has_watts && watts < 0.0)) {
        canopy_act_say(msg, cap, "Area must be greater than zero.");
        return CANOPY_ERR_ARG;
    }
    if (store == NULL || store->zone_set_load == NULL
        || store->zone_set_load(store->ctx, id, area_ft2, has_area, watts, has_watts) != CANOPY_OK) {
        canopy_act_say(msg, cap, "Could not store the zone load.");
        return CANOPY_ERR_IO;
    }
    canopy_act_say(msg, cap, "Zone area and watts stored.");
    return CANOPY_OK;
}

int canopy_act_batch_save(canopy_store *store, const canopy_operator *actor, canopy_batch *batch, char *msg, int cap)
{
    canopy_zone zone;
    int status = canopy_act_need_log(actor, msg, cap);
    if (status != CANOPY_OK) {
        return status;
    }
    status = batch_ok(batch, msg, cap);
    if (status != CANOPY_OK) {
        return status;
    }
    if (store == NULL || store->zone_by_id == NULL || store->zone_by_id(store->ctx, batch->zone_id, &zone) != CANOPY_OK) {
        canopy_act_say(msg, cap, "Choose a zone before saving the batch.");
        return CANOPY_ERR_NOT_FOUND;
    }
    if (batch->id <= 0) {
        if (store->batch_insert == NULL || store->batch_insert(store->ctx, batch, &batch->id) != CANOPY_OK) {
            canopy_act_say(msg, cap, "Could not save the batch.");
            return CANOPY_ERR_IO;
        }
    } else if (store->batch_update == NULL || store->batch_update(store->ctx, batch) != CANOPY_OK) {
        canopy_act_say(msg, cap, "Could not update the batch.");
        return CANOPY_ERR_IO;
    }
    snprintf(msg, (size_t)cap, "Batch %s saved.", batch->name);
    return CANOPY_OK;
}

int canopy_act_room_set_active(canopy_store *store, const canopy_operator *actor, int64_t room_id, int64_t batch_id,
                               char *msg, int cap)
{
    canopy_batch batch;
    canopy_zone zone;
    int status = canopy_act_need_log(actor, msg, cap);
    if (status != CANOPY_OK) {
        return status;
    }
    if (store == NULL || store->batch_by_id == NULL || store->zone_by_id == NULL || store->room_set_active_batch == NULL
        || store->batch_by_id(store->ctx, batch_id, &batch) != CANOPY_OK
        || store->zone_by_id(store->ctx, batch.zone_id, &zone) != CANOPY_OK || zone.room_id != room_id) {
        canopy_act_say(msg, cap, "That batch is not in this room.");
        return CANOPY_ERR_NOT_FOUND;
    }
    if (store->room_set_active_batch(store->ctx, room_id, batch_id) != CANOPY_OK) {
        canopy_act_say(msg, cap, "Could not set the climate batch.");
        return CANOPY_ERR_IO;
    }
    canopy_act_say(msg, cap, "This batch is the room's climate target.");
    return CANOPY_OK;
}

int canopy_act_plant_save(canopy_store *store, const canopy_operator *actor, canopy_clock *clock, canopy_plant *plant,
                          char *msg, int cap)
{
    canopy_batch batch;
    int status = canopy_act_need_log(actor, msg, cap);
    if (status != CANOPY_OK) {
        return status;
    }
    if (plant == NULL || plant->code[0] == '\0' || plant->batch_id <= 0) {
        canopy_act_say(msg, cap, "A plant needs a code and a batch.");
        return CANOPY_ERR_ARG;
    }
    if (strcmp(plant->disposition, "") != 0 && strcmp(plant->disposition, "keep") != 0
        && strcmp(plant->disposition, "cut") != 0) {
        canopy_act_say(msg, cap, "Disposition is keep, cut, or blank.");
        return CANOPY_ERR_ARG;
    }
    if (store == NULL || store->batch_by_id == NULL || store->batch_by_id(store->ctx, plant->batch_id, &batch) != CANOPY_OK) {
        canopy_act_say(msg, cap, "Choose a batch before adding a plant.");
        return CANOPY_ERR_NOT_FOUND;
    }
    if (plant->id <= 0) {
        if (plant->origin_unix == 0) {
            plant->origin_unix = canopy_act_now(clock);
        }
        if (store->plant_insert == NULL || store->plant_insert(store->ctx, plant, &plant->id) != CANOPY_OK) {
            canopy_act_say(msg, cap, "Could not add the plant. The code may already be in use.");
            return CANOPY_ERR_IO;
        }
        snprintf(msg, (size_t)cap, "Plant %s added.", plant->code);
        return CANOPY_OK;
    }
    if (store->plant_update == NULL || store->plant_update(store->ctx, plant) != CANOPY_OK) {
        canopy_act_say(msg, cap, "Could not update the plant.");
        return CANOPY_ERR_IO;
    }
    snprintf(msg, (size_t)cap, "Plant %s saved.", plant->code);
    return CANOPY_OK;
}
