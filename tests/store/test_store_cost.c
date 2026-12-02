#include "support.h"

#include "canopy/db_open.h"
#include "canopy/model.h"

#include <sys/stat.h>
#include <unistd.h>

static const char *k_dir = "/tmp/canopy-store-cost";
static const char *k_path = "/tmp/canopy-store-cost/canopy.db";

static void cleanup(void)
{
    unlink(k_path);
    unlink("/tmp/canopy-store-cost/canopy.db-wal");
    unlink("/tmp/canopy-store-cost/canopy.db-shm");
    rmdir(k_dir);
}

int main(void)
{
    sqlite3 *db = NULL;
    canopy_store store;
    canopy_operator op;
    canopy_batch batch;
    canopy_mix_record mix;
    canopy_mix_record listed[4];
    canopy_task task;
    canopy_task tasks[4];
    canopy_zone zone;
    int count = 0;
    int64_t op_id = 0;
    int64_t room_id = 0;
    int64_t zone_id = 0;
    int64_t batch_id = 0;
    int64_t id = 0;

    cleanup();
    EXPECT_EQ(canopy_db_open(k_path, &db), CANOPY_OK);
    canopy_sqlite_bind(&store, db);

    canopy_operator_clear(&op);
    canopy_copy(op.name, sizeof op.name, "Bea");
    memset(op.salt, 3, sizeof op.salt);
    memset(op.pin_hash, 4, sizeof op.pin_hash);
    op.role = 3;
    EXPECT_EQ(store.operator_insert(store.ctx, &op, &op_id), CANOPY_OK);
    EXPECT_EQ(store.operator_set_rates(store.ctx, op_id, 1, 20.0, 1, 0.15), CANOPY_OK);
    EXPECT_EQ(store.operator_by_name(store.ctx, "Bea", &op), CANOPY_OK);
    EXPECT_EQ(op.has_hourly, 1);
    EXPECT_NEAR(op.hourly_rate, 20.0, 1e-9);
    EXPECT_EQ(op.has_kwh, 1);
    EXPECT_NEAR(op.kwh_rate, 0.15, 1e-9);
    EXPECT_EQ(store.operator_set_rates(store.ctx, 999, 1, 1.0, 0, 0.0), CANOPY_ERR_NOT_FOUND);

    EXPECT_EQ(store.room_insert(store.ctx, "Flower", 0, 0, &room_id), CANOPY_OK);
    EXPECT_EQ(store.zone_insert(store.ctx, room_id, "Main", 0, 0, 0, 0, &zone_id), CANOPY_OK);
    EXPECT_EQ(store.zone_set_load(store.ctx, zone_id, 10.0, 1, 100.0, 1), CANOPY_OK);
    EXPECT_EQ(store.zone_by_id(store.ctx, zone_id, &zone), CANOPY_OK);
    EXPECT_EQ(zone.has_area, 1);
    EXPECT_NEAR(zone.area_ft2, 10.0, 1e-9);
    EXPECT_EQ(zone.has_watts, 1);
    EXPECT_NEAR(zone.watts, 100.0, 1e-9);

    canopy_batch_clear(&batch);
    batch.zone_id = zone_id;
    canopy_copy(batch.name, sizeof batch.name, "Blue");
    EXPECT_EQ(store.batch_insert(store.ctx, &batch, &batch_id), CANOPY_OK);
    memset(&mix, 0, sizeof mix);
    mix.batch_id = batch_id;
    mix.operator_id = op_id;
    mix.gallons = 11.0;
    mix.has_cost = 1;
    mix.cost = 0.374;
    canopy_copy(mix.lines_text, sizeof mix.lines_text, "FloraMicro 18.7 ml; ");
    EXPECT_EQ(store.mix_insert(store.ctx, &mix, &id), CANOPY_OK);
    mix.cost = -1.0;
    EXPECT_EQ(store.mix_insert(store.ctx, &mix, &id), CANOPY_OK);
    EXPECT_EQ(store.mix_for_batch(store.ctx, batch_id, listed, 4, &count), CANOPY_OK);
    EXPECT_EQ(count, 2);
    EXPECT_EQ(listed[0].has_cost, 1);
    EXPECT_NEAR(listed[0].cost, 0.374, 1e-9);
    EXPECT_NEAR(listed[1].cost, -1.0, 1e-9);
    EXPECT(strcmp(listed[0].lines_text, "FloraMicro 18.7 ml; ") == 0);

    memset(&task, 0, sizeof task);
    task.zone_id = zone_id;
    task.minutes = 90;
    task.done = 1;
    canopy_copy(task.title, sizeof task.title, "Defoliate");
    EXPECT_EQ(store.task_insert(store.ctx, &task, &id), CANOPY_OK);
    task.zone_id = zone_id + 9;
    task.done = 0;
    EXPECT_EQ(store.task_insert(store.ctx, &task, &id), CANOPY_OK);
    EXPECT_EQ(store.task_for_zone(store.ctx, zone_id, tasks, 4, &count), CANOPY_OK);
    EXPECT_EQ(count, 1);
    EXPECT_EQ(tasks[0].minutes, 90);
    EXPECT_EQ(tasks[0].done, 1);

    sqlite3_close(db);
    cleanup();
    FINISH();
}
