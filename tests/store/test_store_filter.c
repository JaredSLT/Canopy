#include "support.h"

#include "canopy/db_open.h"

#include <unistd.h>

static const char *k_dir = "/tmp/canopy-store-filter";
static const char *k_path = "/tmp/canopy-store-filter/canopy.db";

static void cleanup(void)
{
    unlink(k_path);
    unlink("/tmp/canopy-store-filter/canopy.db-wal");
    unlink("/tmp/canopy-store-filter/canopy.db-shm");
    rmdir(k_dir);
}

int main(void)
{
    sqlite3 *db = NULL;
    canopy_store store;
    canopy_operator op;
    canopy_entity entity;
    canopy_scout note;
    canopy_alert alerts[40];
    int count = 0;
    int truncated = 0;
    int64_t op_id = 0;
    int64_t room_a = 0;
    int64_t room_b = 0;
    int64_t zone_id = 0;
    int64_t id_a = 0;
    int64_t id_b = 0;
    int64_t id_zero = 0;
    int64_t id = 0;
    int i;

    cleanup();
    EXPECT_EQ(canopy_db_open(k_path, &db), CANOPY_OK);
    canopy_sqlite_bind(&store, db);
    canopy_operator_clear(&op);
    snprintf(op.name, sizeof op.name, "Ada");
    op.role = 3;
    EXPECT_EQ(store.operator_insert(store.ctx, &op, &op_id), CANOPY_OK);
    EXPECT_EQ(store.room_insert(store.ctx, "Flower", 0, 0, &room_a), CANOPY_OK);
    EXPECT_EQ(store.room_insert(store.ctx, "Veg", 0, 0, &room_b), CANOPY_OK);
    EXPECT_EQ(store.zone_insert(store.ctx, room_a, "Main", 0, 0, 0, 0, &zone_id), CANOPY_OK);

    memset(&entity, 0, sizeof entity);
    snprintf(entity.entity_id, sizeof entity.entity_id, "sensor.flower");
    entity.room_id = room_a;
    EXPECT_EQ(store.entity_upsert(store.ctx, &entity, &id_a), CANOPY_OK);
    snprintf(entity.entity_id, sizeof entity.entity_id, "sensor.veg");
    entity.room_id = room_b;
    EXPECT_EQ(store.entity_upsert(store.ctx, &entity, &id_b), CANOPY_OK);
    snprintf(entity.entity_id, sizeof entity.entity_id, "sensor.loose");
    entity.room_id = 0;
    EXPECT_EQ(store.entity_upsert(store.ctx, &entity, &id_zero), CANOPY_OK);
    EXPECT_EQ(store.alert_insert(store.ctx, id_a, 10, "flower-hot", &id), CANOPY_OK);
    EXPECT_EQ(store.alert_insert(store.ctx, id_b, 20, "veg-hot", &id), CANOPY_OK);
    EXPECT_EQ(store.alert_insert(store.ctx, id_zero, 30, "loose-hot", &id), CANOPY_OK);
    EXPECT_EQ(store.alert_insert(store.ctx, 0, 40, "bare-hot", &id), CANOPY_OK);
    EXPECT_EQ(store.alert_open(store.ctx, 0, alerts, 8, &count, &truncated), CANOPY_OK);
    EXPECT_EQ(count, 4);
    EXPECT_EQ(truncated, 0);
    EXPECT_EQ(store.alert_open(store.ctx, room_a, alerts, 8, &count, &truncated), CANOPY_OK);
    EXPECT_EQ(count, 1);
    EXPECT_EQ(truncated, 0);
    EXPECT(strcmp(alerts[0].message, "flower-hot") == 0);
    EXPECT_EQ(store.alert_open(store.ctx, room_b, alerts, 8, &count, NULL), CANOPY_OK);
    EXPECT_EQ(count, 1);
    EXPECT(strcmp(alerts[0].message, "veg-hot") == 0);

    for (i = 0; i < 33; i++) {
        char message[16];
        snprintf(message, sizeof message, "cap-%02d", i);
        EXPECT_EQ(store.alert_insert(store.ctx, id_a, 100 + i, message, &id), CANOPY_OK);
    }
    EXPECT_EQ(store.alert_open(store.ctx, room_a, alerts, 32, &count, &truncated), CANOPY_OK);
    EXPECT_EQ(count, 32);
    EXPECT_EQ(truncated, 1);
    EXPECT(strcmp(alerts[0].message, "flower-hot") == 0);
    EXPECT(strcmp(alerts[31].message, "cap-30") == 0);

    memset(&note, 0, sizeof note);
    note.zone_id = zone_id;
    note.operator_id = op_id;
    note.plant_id = 0;
    snprintf(note.label, sizeof note.label, "zone-note");
    EXPECT_EQ(store.scout_insert(store.ctx, &note, &id), CANOPY_OK);
    note.plant_id = 4;
    snprintf(note.label, sizeof note.label, "plant-note");
    EXPECT_EQ(store.scout_insert(store.ctx, &note, &id), CANOPY_OK);
    note.zone_id = zone_id + 50;
    note.plant_id = 0;
    snprintf(note.label, sizeof note.label, "other-zone");
    EXPECT_EQ(store.scout_insert(store.ctx, &note, &id), CANOPY_OK);
    {
        canopy_scout notes[8];
        EXPECT_EQ(store.scout_list(store.ctx, zone_id, 0, 1, notes, 8, &count), CANOPY_OK);
        EXPECT_EQ(count, 1);
        EXPECT(strcmp(notes[0].label, "zone-note") == 0);
        EXPECT_EQ(store.scout_list(store.ctx, zone_id, 4, 0, notes, 8, &count), CANOPY_OK);
        EXPECT_EQ(count, 1);
        EXPECT(strcmp(notes[0].label, "plant-note") == 0);
        EXPECT_EQ(store.scout_list(store.ctx, zone_id, 0, 0, notes, 8, &count), CANOPY_OK);
        EXPECT_EQ(count, 2);
    }

    sqlite3_close(db);
    cleanup();
    FINISH();
}
