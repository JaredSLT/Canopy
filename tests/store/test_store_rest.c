#include "support.h"

#include "canopy/db_open.h"

#include <sys/stat.h>
#include <unistd.h>

static const char *k_dir = "/tmp/canopy-store-rest";
static const char *k_path = "/tmp/canopy-store-rest/canopy.db";

static void cleanup(void)
{
    unlink(k_path);
    unlink("/tmp/canopy-store-rest/canopy.db-wal");
    unlink("/tmp/canopy-store-rest/canopy.db-shm");
    rmdir(k_dir);
}

int main(void)
{
    sqlite3 *db = NULL;
    canopy_store store;
    canopy_operator op;
    canopy_room room;
    canopy_zone zone;
    canopy_batch batch;
    canopy_batch listed[4];
    canopy_plant plant;
    canopy_plant found[4];
    canopy_mix_record mix;
    canopy_task task;
    canopy_task due[4];
    canopy_scout scout;
    canopy_harvest harvest;
    canopy_alert alerts[4];
    canopy_entity entity;
    canopy_entity entities[4];
    canopy_package package;
    canopy_sample sample;
    canopy_sample out_sample;
    char setting[64];
    double dry = -1.0;
    int has = 1;
    int count = 0;
    int64_t op_id = 0;
    int64_t room_id = 0;
    int64_t zone_id = 0;
    int64_t other_zone = 0;
    int64_t batch_id = 0;
    int64_t plant_id = 0;
    int64_t id = 0;

    cleanup();
    EXPECT_EQ(canopy_db_open(k_path, &db), CANOPY_OK);
    canopy_sqlite_bind(&store, db);

    canopy_operator_clear(&op);
    canopy_copy(op.name, sizeof op.name, "Bea");
    memset(op.salt, 1, sizeof op.salt);
    memset(op.pin_hash, 2, sizeof op.pin_hash);
    op.role = 3;
    EXPECT_EQ(store.operator_insert(store.ctx, &op, &op_id), CANOPY_OK);
    EXPECT_EQ(store.operator_set_units(store.ctx, op_id, 1), CANOPY_OK);
    EXPECT_EQ(store.operator_by_name(store.ctx, "Bea", &op), CANOPY_OK);
    EXPECT_EQ(op.unit_metric, 1);

    EXPECT_EQ(store.room_insert(store.ctx, "Veg", 0, 0, &room_id), CANOPY_OK);
    EXPECT_EQ(store.room_at(store.ctx, 0, &room), CANOPY_OK);
    EXPECT(strcmp(room.name, "Veg") == 0);
    EXPECT_EQ(store.zone_insert(store.ctx, room_id, "Main", 0, 0, 0, 0, &zone_id), CANOPY_OK);
    EXPECT_EQ(store.zone_insert(store.ctx, room_id, "Side", 12.0, 1, 240.0, 1, &other_zone), CANOPY_OK);
    EXPECT_EQ(store.zone_count_for_room(store.ctx, room_id, &count), CANOPY_OK);
    EXPECT_EQ(count, 2);
    EXPECT_EQ(store.zone_at_for_room(store.ctx, room_id, 1, &zone), CANOPY_OK);
    EXPECT(strcmp(zone.name, "Side") == 0);
    EXPECT_EQ(zone.has_watts, 1);
    EXPECT_NEAR(zone.watts, 240.0, 1e-9);

    canopy_batch_clear(&batch);
    batch.zone_id = zone_id;
    canopy_copy(batch.name, sizeof batch.name, "Run");
    batch.reservoir_gal = 10.0;
    EXPECT_EQ(store.batch_insert(store.ctx, &batch, &batch_id), CANOPY_OK);
    EXPECT_EQ(store.room_set_active_batch(store.ctx, room_id, batch_id), CANOPY_OK);
    EXPECT_EQ(store.room_by_id(store.ctx, room_id, &room), CANOPY_OK);
    EXPECT_EQ(room.has_active_batch, 1);
    EXPECT_EQ(room.active_batch_id, batch_id);
    batch.id = batch_id;
    batch.reservoir_gal = 11.0;
    batch.has_week_override = 1;
    batch.week_override = 3;
    EXPECT_EQ(store.batch_update(store.ctx, &batch), CANOPY_OK);
    EXPECT_EQ(store.batch_for_zone(store.ctx, zone_id, listed, 4, &count), CANOPY_OK);
    EXPECT_EQ(count, 1);
    EXPECT_EQ(listed[0].has_week_override, 1);
    EXPECT_EQ(listed[0].week_override, 3);
    EXPECT_NEAR(listed[0].reservoir_gal, 11.0, 1e-9);

    canopy_plant_clear(&plant);
    plant.batch_id = batch_id;
    canopy_copy(plant.code, sizeof plant.code, "P1");
    EXPECT_EQ(store.plant_insert(store.ctx, &plant, &plant_id), CANOPY_OK);
    plant.id = plant_id;
    canopy_copy(plant.breeder, sizeof plant.breeder, "Bodhi");
    plant.has_dry = 1;
    plant.dry_g = 28.0;
    EXPECT_EQ(store.plant_update(store.ctx, &plant), CANOPY_OK);
    EXPECT_EQ(store.plant_search(store.ctx, "P", found, 4, &count), CANOPY_OK);
    EXPECT_EQ(count, 1);
    EXPECT(strcmp(found[0].breeder, "Bodhi") == 0);
    EXPECT_EQ(store.plant_search(store.ctx, "P%", found, 4, &count), CANOPY_OK);
    EXPECT_EQ(count, 0);
    EXPECT_EQ(store.plant_list_batch(store.ctx, batch_id, found, 4, &count), CANOPY_OK);
    EXPECT_EQ(count, 1);
    EXPECT_EQ(found[0].has_dry, 1);
    EXPECT_NEAR(found[0].dry_g, 28.0, 1e-9);

    memset(&mix, 0, sizeof mix);
    mix.batch_id = batch_id;
    mix.operator_id = op_id;
    mix.gallons = 11.0;
    canopy_copy(mix.lines_text, sizeof mix.lines_text, "micro 18.7");
    EXPECT_EQ(store.mix_insert(store.ctx, &mix, &id), CANOPY_OK);
    EXPECT(id > 0);

    memset(&task, 0, sizeof task);
    task.zone_id = zone_id;
    task.assignee_id = op_id;
    task.due_unix = 10;
    canopy_copy(task.title, sizeof task.title, "Scout");
    EXPECT_EQ(store.task_insert(store.ctx, &task, &task.id), CANOPY_OK);
    EXPECT_EQ(store.task_due(store.ctx, 10, due, 4, &count), CANOPY_OK);
    EXPECT_EQ(count, 1);
    EXPECT_EQ(store.task_complete(store.ctx, task.id), CANOPY_OK);
    EXPECT_EQ(store.task_due(store.ctx, 100, due, 4, &count), CANOPY_OK);
    EXPECT_EQ(count, 0);

    memset(&scout, 0, sizeof scout);
    scout.zone_id = zone_id;
    scout.plant_id = plant_id;
    scout.operator_id = op_id;
    scout.severity = 2;
    canopy_copy(scout.label, sizeof scout.label, "mite");
    canopy_copy(scout.action, sizeof scout.action, "wiped");
    EXPECT_EQ(store.scout_insert(store.ctx, &scout, &id), CANOPY_OK);

    memset(&harvest, 0, sizeof harvest);
    harvest.batch_id = batch_id;
    harvest.has_wet = 1;
    harvest.wet_g = 100.0;
    EXPECT_EQ(store.harvest_insert(store.ctx, &harvest, &id), CANOPY_OK);
    EXPECT_EQ(store.harvest_dry_total(store.ctx, batch_id, &dry, &has), CANOPY_OK);
    EXPECT_EQ(has, 0);
    harvest.has_dry = 1;
    harvest.dry_g = 22.0;
    EXPECT_EQ(store.harvest_insert(store.ctx, &harvest, &id), CANOPY_OK);
    EXPECT_EQ(store.harvest_dry_total(store.ctx, batch_id, &dry, &has), CANOPY_OK);
    EXPECT_EQ(has, 1);
    EXPECT_NEAR(dry, 22.0, 1e-9);

    EXPECT_EQ(store.alert_insert(store.ctx, 7, 99, "sensor.temp out of band", &id), CANOPY_OK);
    EXPECT_EQ(store.alert_open(store.ctx, 0, alerts, 4, &count, NULL), CANOPY_OK);
    EXPECT_EQ(count, 1);
    EXPECT_EQ(store.alert_ack(store.ctx, id), CANOPY_OK);
    EXPECT_EQ(store.alert_open(store.ctx, 0, alerts, 4, &count, NULL), CANOPY_OK);
    EXPECT_EQ(count, 0);

    memset(&entity, 0, sizeof entity);
    canopy_copy(entity.entity_id, sizeof entity.entity_id, "sensor.temp");
    entity.room_id = room_id;
    entity.role = CANOPY_SENSOR_AIR_TEMP;
    entity.writable = 1;
    EXPECT_EQ(store.entity_upsert(store.ctx, &entity, &id), CANOPY_OK);
    entity.writable = 0;
    EXPECT_EQ(store.entity_upsert(store.ctx, &entity, &id), CANOPY_OK);
    EXPECT_EQ(store.entity_by_ha_id(store.ctx, "sensor.temp", &entity), CANOPY_OK);
    EXPECT_EQ(entity.writable, 0);
    EXPECT_EQ(store.entity_list(store.ctx, entities, 4, &count), CANOPY_OK);
    EXPECT_EQ(count, 1);

    canopy_sample_clear(&sample);
    sample.entity_row = 0;
    sample.room_id = room_id;
    sample.role = CANOPY_SENSOR_AIR_TEMP;
    sample.has_value = 1;
    sample.value = 77.0;
    EXPECT_EQ(store.sample_insert(store.ctx, &sample, &id), CANOPY_OK);
    EXPECT_EQ(store.latest_by_entity(store.ctx, 0, &out_sample), CANOPY_ERR_NOT_FOUND);

    memset(&package, 0, sizeof package);
    canopy_copy(package.product_key, sizeof package.product_key, "micro");
    package.size_ml = 1000.0;
    package.remaining_ml = 800.0;
    package.has_price = 0;
    package.price = 40.0;
    EXPECT_EQ(store.package_upsert(store.ctx, &package, &id), CANOPY_OK);
    EXPECT_EQ(store.package_by_product(store.ctx, "micro", &package), CANOPY_OK);
    EXPECT_EQ(package.has_price, 0);
    EXPECT_EQ(store.package_set_remaining(store.ctx, id, 750.0), CANOPY_OK);
    EXPECT_EQ(store.package_by_product(store.ctx, "micro", &package), CANOPY_OK);
    EXPECT_NEAR(package.remaining_ml, 750.0, 1e-9);

    EXPECT_EQ(store.setting_set(store.ctx, "kwh", "0.15"), CANOPY_OK);
    EXPECT_EQ(store.setting_set(store.ctx, "kwh", "0.16"), CANOPY_OK);
    EXPECT_EQ(store.setting_get(store.ctx, "kwh", setting, (int)sizeof setting), CANOPY_OK);
    EXPECT(strcmp(setting, "0.16") == 0);
    EXPECT_EQ(store.command_log_insert(store.ctx, op_id, 50, "number.room_temp", "number", "set_value",
                                      "{\"value\":70}", 200),
              CANOPY_OK);

    sqlite3_close(db);
    cleanup();
    FINISH();
}
