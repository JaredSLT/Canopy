#include "canopy/db_open.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int g_fails;

#define CHECK(cond) \
    do { \
        if (!(cond)) { \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            g_fails++; \
        } \
    } while (0)

static const char *k_dir = "/tmp/canopy-store-roundtrip";
static const char *k_path = "/tmp/canopy-store-roundtrip/canopy.db";

static void cleanup(void)
{
    char side[256];
    unlink(k_path);
    snprintf(side, sizeof side, "%s-wal", k_path);
    unlink(side);
    snprintf(side, sizeof side, "%s-shm", k_path);
    unlink(side);
    snprintf(side, sizeof side, "%s-journal", k_path);
    unlink(side);
    rmdir(k_dir);
}

static void require_store(const canopy_store *store)
{
    CHECK(store->operator_count != NULL);
    CHECK(store->operator_by_name != NULL);
    CHECK(store->operator_insert != NULL);
    CHECK(store->operator_set_units != NULL);
    CHECK(store->operator_set_rates != NULL);
    CHECK(store->room_insert != NULL);
    CHECK(store->room_count != NULL);
    CHECK(store->room_at != NULL);
    CHECK(store->room_by_id != NULL);
    CHECK(store->room_set_active_batch != NULL);
    CHECK(store->zone_insert != NULL);
    CHECK(store->zone_count_for_room != NULL);
    CHECK(store->zone_at_for_room != NULL);
    CHECK(store->zone_by_id != NULL);
    CHECK(store->zone_set_load != NULL);
    CHECK(store->batch_insert != NULL);
    CHECK(store->batch_by_id != NULL);
    CHECK(store->batch_for_zone != NULL);
    CHECK(store->batch_update != NULL);
    CHECK(store->plant_insert != NULL);
    CHECK(store->plant_by_code != NULL);
    CHECK(store->plant_search != NULL);
    CHECK(store->plant_update != NULL);
    CHECK(store->plant_list_batch != NULL);
    CHECK(store->mix_insert != NULL);
    CHECK(store->mix_for_batch != NULL);
    CHECK(store->irrigation_insert != NULL);
    CHECK(store->irrigation_last != NULL);
    CHECK(store->sample_insert != NULL);
    CHECK(store->sample_latest_room != NULL);
    CHECK(store->latest_by_entity != NULL);
    CHECK(store->task_insert != NULL);
    CHECK(store->task_due != NULL);
    CHECK(store->task_complete != NULL);
    CHECK(store->task_for_zone != NULL);
    CHECK(store->scout_insert != NULL);
    CHECK(store->harvest_insert != NULL);
    CHECK(store->harvest_dry_total != NULL);
    CHECK(store->alert_insert != NULL);
    CHECK(store->alert_open != NULL);
    CHECK(store->alert_ack != NULL);
    CHECK(store->entity_upsert != NULL);
    CHECK(store->entity_by_ha_id != NULL);
    CHECK(store->entity_list != NULL);
    CHECK(store->package_upsert != NULL);
    CHECK(store->package_by_product != NULL);
    CHECK(store->package_set_remaining != NULL);
    CHECK(store->setting_get != NULL);
    CHECK(store->setting_set != NULL);
    CHECK(store->command_log_insert != NULL);
}

int main(void)
{
    sqlite3 *db = NULL;
    canopy_store store;
    canopy_operator op;
    canopy_operator op_out;
    canopy_room room;
    canopy_zone zone;
    canopy_batch batch;
    canopy_batch batch_out;
    canopy_plant plant;
    canopy_plant plant_out;
    canopy_irrigation ir;
    canopy_irrigation ir_out;
    canopy_sample sample;
    canopy_sample sample_out;
    struct stat st;
    int status;
    int count = -1;
    int64_t op_id = 0;
    int64_t dup_id = 0;
    int64_t room_id = 0;
    int64_t zone_id = 0;
    int64_t batch_id = 0;
    int64_t plant_id = 0;
    int64_t ir_id = 0;
    int64_t sample_id = 0;

    cleanup();
    status = canopy_db_open(k_path, &db);
    CHECK(status == CANOPY_OK);
    if (status != CANOPY_OK) {
        cleanup();
        return 1;
    }
    canopy_sqlite_bind(&store, db);
    require_store(&store);
    if (g_fails != 0) {
        sqlite3_close(db);
        cleanup();
        return 1;
    }

    memset(&op, 0, sizeof op);
    snprintf(op.name, sizeof op.name, "ada");
    memset(op.salt, 0xab, sizeof op.salt);
    memset(op.pin_hash, 0xcd, sizeof op.pin_hash);
    op.role = 2;
    op.unit_metric = 1;
    op.has_hourly = 1;
    op.hourly_rate = 18.5;
    op.ppm_scale = 650.0;
    op.has_kwh = 0;
    op.kwh_rate = 9.0;
    CHECK(store.operator_insert(store.ctx, &op, &op_id) == CANOPY_OK);
    CHECK(op_id > 0);
    CHECK(store.operator_insert(store.ctx, &op, &dup_id) == CANOPY_ERR_EXISTS);
    CHECK(store.operator_count(store.ctx, &count) == CANOPY_OK);
    CHECK(count == 1);
    CHECK(store.operator_by_name(store.ctx, "missing", &op_out) == CANOPY_ERR_NOT_FOUND);
    CHECK(store.operator_by_name(store.ctx, "ada", &op_out) == CANOPY_OK);
    CHECK(op_out.id == op_id);
    CHECK(strcmp(op_out.name, "ada") == 0);
    CHECK(memcmp(op_out.salt, op.salt, sizeof op.salt) == 0);
    CHECK(memcmp(op_out.pin_hash, op.pin_hash, sizeof op.pin_hash) == 0);
    CHECK(op_out.role == 2);
    CHECK(op_out.unit_metric == 1);
    CHECK(op_out.has_hourly == 1);
    CHECK(op_out.hourly_rate == 18.5);
    CHECK(op_out.ppm_scale == 650.0);
    CHECK(op_out.has_kwh == 0);
    CHECK(op_out.kwh_rate == 0.0);

    CHECK(store.room_insert(store.ctx, "Flower", 320.0, 1, &room_id) == CANOPY_OK);
    CHECK(store.room_by_id(store.ctx, room_id, &room) == CANOPY_OK);
    CHECK(strcmp(room.name, "Flower") == 0);
    CHECK(room.has_volume == 1);
    CHECK(room.cubic_feet == 320.0);
    CHECK(room.has_active_batch == 0);
    CHECK(room.active_batch_id == 0);
    CHECK(store.room_count(store.ctx, &count) == CANOPY_OK);
    CHECK(count == 1);

    CHECK(store.zone_insert(store.ctx, room_id, "Main", 40.0, 1, 0.0, 0, &zone_id) == CANOPY_OK);
    CHECK(store.zone_by_id(store.ctx, zone_id, &zone) == CANOPY_OK);
    CHECK(zone.room_id == room_id);
    CHECK(strcmp(zone.name, "Main") == 0);
    CHECK(zone.has_area == 1);
    CHECK(zone.area_ft2 == 40.0);
    CHECK(zone.has_watts == 0);
    CHECK(zone.watts == 0.0);

    memset(&batch, 0, sizeof batch);
    batch.zone_id = zone_id;
    snprintf(batch.name, sizeof batch.name, "Spring");
    batch.calendar_kind = CANOPY_CAL_AUTOFLOWER;
    batch.week_count = 8;
    batch.days_per_week = 7;
    batch.start_unix = 1700000000;
    batch.has_week_override = 0;
    batch.week_override = 4;
    batch.recipe_source = 2;
    batch.strength = 3;
    batch.reservoir_gal = 12.5;
    batch.extras_mask = 5;
    batch.media = CANOPY_MEDIA_COCO;
    CHECK(store.batch_insert(store.ctx, &batch, &batch_id) == CANOPY_OK);
    CHECK(store.batch_by_id(store.ctx, batch_id, &batch_out) == CANOPY_OK);
    CHECK(batch_out.id == batch_id);
    CHECK(batch_out.zone_id == zone_id);
    CHECK(strcmp(batch_out.name, "Spring") == 0);
    CHECK(batch_out.calendar_kind == CANOPY_CAL_AUTOFLOWER);
    CHECK(batch_out.week_count == 8);
    CHECK(batch_out.days_per_week == 7);
    CHECK(batch_out.start_unix == 1700000000);
    CHECK(batch_out.has_week_override == 0);
    CHECK(batch_out.week_override == 0);
    CHECK(batch_out.recipe_source == 2);
    CHECK(batch_out.strength == 3);
    CHECK(batch_out.reservoir_gal == 12.5);
    CHECK(batch_out.extras_mask == 5);
    CHECK(batch_out.media == CANOPY_MEDIA_COCO);

    memset(&plant, 0, sizeof plant);
    plant.batch_id = batch_id;
    snprintf(plant.code, sizeof plant.code, "PL-01");
    plant.origin_unix = 1700001000;
    snprintf(plant.breeder, sizeof plant.breeder, "Bodhi");
    snprintf(plant.cultivar, sizeof plant.cultivar, "Goji");
    snprintf(plant.seed_lot, sizeof plant.seed_lot, "L4");
    snprintf(plant.mother, sizeof plant.mother, "M1");
    plant.clone_generation = 2;
    snprintf(plant.phenotype, sizeof plant.phenotype, "tall");
    snprintf(plant.disposition, sizeof plant.disposition, "keep");
    snprintf(plant.notes, sizeof plant.notes, "note");
    plant.has_wet = 0;
    plant.wet_g = 10.0;
    CHECK(store.plant_insert(store.ctx, &plant, &plant_id) == CANOPY_OK);
    CHECK(store.plant_by_code(store.ctx, "PL-01", &plant_out) == CANOPY_OK);
    CHECK(plant_out.id == plant_id);
    CHECK(plant_out.batch_id == batch_id);
    CHECK(strcmp(plant_out.code, "PL-01") == 0);
    CHECK(plant_out.origin_unix == 1700001000);
    CHECK(strcmp(plant_out.breeder, "Bodhi") == 0);
    CHECK(strcmp(plant_out.cultivar, "Goji") == 0);
    CHECK(strcmp(plant_out.seed_lot, "L4") == 0);
    CHECK(strcmp(plant_out.mother, "M1") == 0);
    CHECK(plant_out.clone_generation == 2);
    CHECK(strcmp(plant_out.phenotype, "tall") == 0);
    CHECK(strcmp(plant_out.disposition, "keep") == 0);
    CHECK(strcmp(plant_out.notes, "note") == 0);
    CHECK(plant_out.has_wet == 0);
    CHECK(plant_out.wet_g == 0.0);
    CHECK(plant_out.has_dry == 0);
    CHECK(plant_out.has_waste == 0);

    memset(&ir, 0, sizeof ir);
    ir.zone_id = zone_id;
    ir.operator_id = op_id;
    ir.unix_time = 1700002000;
    ir.has_shots = 1;
    ir.shots = 4;
    ir.has_vol_in = 1;
    ir.vol_in_gal = 3.5;
    ir.has_in_ec = 1;
    ir.in_ec = 1.25;
    ir.has_out_ph = 1;
    ir.out_ph = 6.5;
    CHECK(store.irrigation_insert(store.ctx, &ir, &ir_id) == CANOPY_OK);
    CHECK(store.irrigation_last(store.ctx, zone_id, &ir_out) == CANOPY_OK);
    CHECK(ir_out.id == ir_id);
    CHECK(ir_out.zone_id == zone_id);
    CHECK(ir_out.operator_id == op_id);
    CHECK(ir_out.unix_time == 1700002000);
    CHECK(ir_out.has_shots == 1);
    CHECK(ir_out.shots == 4);
    CHECK(ir_out.has_vol_in == 1);
    CHECK(ir_out.vol_in_gal == 3.5);
    CHECK(ir_out.has_vol_out == 0);
    CHECK(ir_out.has_runoff == 0);
    CHECK(ir_out.has_in_ec == 1);
    CHECK(ir_out.in_ec == 1.25);
    CHECK(ir_out.has_in_ph == 0);
    CHECK(ir_out.has_out_ec == 0);
    CHECK(ir_out.has_out_ph == 1);
    CHECK(ir_out.out_ph == 6.5);

    memset(&sample, 0, sizeof sample);
    sample.entity_row = 7;
    sample.room_id = room_id;
    sample.zone_id = zone_id;
    sample.unix_ms = 1700003000000LL;
    sample.role = CANOPY_SENSOR_CO2;
    sample.gap = 1;
    sample.has_value = 1;
    sample.value = 75.5;
    sample.ec_kind = CANOPY_EC_PORE;
    sample.has_temp = 1;
    sample.temp_f = 70.0;
    snprintf(sample.state_text, sizeof sample.state_text, "412");
    CHECK(store.sample_insert(store.ctx, &sample, &sample_id) == CANOPY_OK);
    CHECK(sample_id > 0);
    CHECK(store.sample_latest_room(store.ctx, room_id, CANOPY_SENSOR_CO2, &sample_out) == CANOPY_OK);
    CHECK(sample_out.id == sample_id);
    CHECK(sample_out.entity_row == 7);
    CHECK(sample_out.room_id == room_id);
    CHECK(sample_out.zone_id == zone_id);
    CHECK(sample_out.unix_ms == 1700003000000LL);
    CHECK(sample_out.role == CANOPY_SENSOR_CO2);
    CHECK(sample_out.gap == 1);
    CHECK(sample_out.has_value == 1);
    CHECK(sample_out.value == 75.5);
    CHECK(sample_out.ec_kind == CANOPY_EC_PORE);
    CHECK(sample_out.has_temp == 1);
    CHECK(sample_out.temp_f == 70.0);
    CHECK(strcmp(sample_out.state_text, "412") == 0);
    CHECK(store.latest_by_entity(store.ctx, 7, &sample_out) == CANOPY_OK);
    CHECK(sample_out.entity_row == 7);
    CHECK(sample_out.room_id == room_id);
    CHECK(sample_out.zone_id == zone_id);
    CHECK(sample_out.unix_ms == 1700003000000LL);
    CHECK(sample_out.role == CANOPY_SENSOR_CO2);
    CHECK(sample_out.gap == 1);
    CHECK(sample_out.has_value == 1);
    CHECK(sample_out.value == 75.5);
    CHECK(sample_out.ec_kind == CANOPY_EC_PORE);
    CHECK(sample_out.has_temp == 1);
    CHECK(sample_out.temp_f == 70.0);
    CHECK(strcmp(sample_out.state_text, "412") == 0);
    CHECK(store.latest_by_entity(store.ctx, 8, &sample_out) == CANOPY_ERR_NOT_FOUND);

    CHECK(stat(k_path, &st) == 0);
    CHECK((st.st_mode & 0777) == 0600);

    sqlite3_close(db);
    cleanup();
    if (g_fails != 0) {
        fprintf(stderr, "%d check(s) failed\n", g_fails);
        return 1;
    }
    printf("ok\n");
    return 0;
}
