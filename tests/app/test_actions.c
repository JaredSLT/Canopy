#include "support.h"

#include "canopy/actions.h"
#include "canopy/gh_week.h"
#include "canopy/pin_verify.h"
#include "canopy/role.h"
#include "fake_clock.h"
#include "fake_store.h"

#include <stdio.h>
#include <unistd.h>

static void bind(fake_store *memory, canopy_store *store, fake_clock *clock_ctx, canopy_clock *clock)
{
    fake_store_init(memory);
    fake_store_bind(memory, store);
    clock_ctx->ms = 1700000000000LL;
    fake_clock_bind(clock, clock_ctx);
}

static void test_enroll_and_lockout(void)
{
    fake_store memory;
    canopy_store store;
    fake_clock clock_ctx;
    canopy_clock clock;
    canopy_operator op;
    canopy_operator second;
    char msg[CANOPY_ACT_MSG];
    int i;
    bind(&memory, &store, &clock_ctx, &clock);
    EXPECT_EQ(canopy_act_login(&store, &clock, "Ada", "123456", NULL, &op, msg, (int)sizeof msg), CANOPY_ERR_ARG);
    EXPECT_EQ(canopy_act_login(&store, &clock, "Ada", "123456", "000000", &op, msg, (int)sizeof msg), CANOPY_ERR_ARG);
    EXPECT_EQ(canopy_act_login(&store, &clock, "Ada", "123456", "123456", &op, msg, (int)sizeof msg), CANOPY_OK);
    EXPECT_EQ(op.role, CANOPY_ROLE_COMMANDER);
    EXPECT(canopy_pin_verify("123456", op.salt, op.pin_hash) == CANOPY_OK);
    for (i = 0; i < 4; i++) {
        EXPECT_EQ(canopy_act_login(&store, &clock, "Ada", "000000", NULL, &second, msg, (int)sizeof msg), CANOPY_ERR_DENIED);
    }
    EXPECT_EQ(canopy_act_login(&store, &clock, "Ada", "000000", NULL, &second, msg, (int)sizeof msg), CANOPY_ERR_DENIED);
    EXPECT(strstr(msg, "locked") != NULL);
    EXPECT_EQ(canopy_act_login(&store, &clock, "Ada", "123456", NULL, &second, msg, (int)sizeof msg), CANOPY_ERR_DENIED);
    clock_ctx.ms += (int64_t)CANOPY_LOCKOUT_SECONDS * 1000 + 1000;
    EXPECT_EQ(canopy_act_login(&store, &clock, "Ada", "123456", NULL, &second, msg, (int)sizeof msg), CANOPY_OK);
}

static void test_setup_task_and_commander(void)
{
    fake_store memory;
    canopy_store store;
    fake_clock clock_ctx;
    canopy_clock clock;
    canopy_operator ada;
    canopy_operator viewer;
    canopy_batch batch;
    canopy_task tasks[4];
    char msg[CANOPY_ACT_MSG];
    int64_t room_id = 0;
    int64_t zone_id = 0;
    int64_t other_zone = 0;
    int64_t task_id = 0;
    int count = 0;
    bind(&memory, &store, &clock_ctx, &clock);
    EXPECT_EQ(canopy_act_login(&store, &clock, "Ada", "123456", "123456", &ada, msg, (int)sizeof msg), CANOPY_OK);
    EXPECT_EQ(canopy_act_room_create(&store, &ada, "Flower", 0, 0, &room_id, msg, (int)sizeof msg), CANOPY_OK);
    EXPECT_EQ(canopy_act_zone_create(&store, &ada, room_id, "Left", 20, 1, 480, 1, &zone_id, msg, (int)sizeof msg),
              CANOPY_OK);
    EXPECT_EQ(canopy_act_zone_create(&store, &ada, room_id, "Right", 0, 0, 0, 0, &other_zone, msg, (int)sizeof msg),
              CANOPY_OK);
    EXPECT(zone_id != other_zone);
    canopy_batch_clear(&batch);
    batch.zone_id = zone_id;
    canopy_copy(batch.name, sizeof batch.name, "Blueberry");
    batch.start_unix = clock_ctx.ms / 1000;
    batch.reservoir_gal = 10;
    EXPECT_EQ(canopy_act_batch_save(&store, &ada, &batch, msg, (int)sizeof msg), CANOPY_OK);
    EXPECT(batch.id > 0);
    EXPECT_EQ(canopy_act_room_set_active(&store, &ada, room_id, batch.id, msg, (int)sizeof msg), CANOPY_OK);
    EXPECT_EQ(canopy_act_task_add(&store, &ada, &clock, zone_id, 0, "Water", 15, clock_ctx.ms / 1000, &task_id, msg,
                                  (int)sizeof msg),
              CANOPY_OK);
    EXPECT_EQ(store.task_open(store.ctx, room_id, tasks, 4, &count), CANOPY_OK);
    EXPECT_EQ(count, 1);
    EXPECT_EQ(tasks[0].id, task_id);
    EXPECT_EQ(canopy_act_task_complete(&store, &ada, task_id, msg, (int)sizeof msg), CANOPY_OK);
    EXPECT_EQ(store.task_open(store.ctx, room_id, tasks, 4, &count), CANOPY_OK);
    EXPECT_EQ(count, 0);
    EXPECT_EQ(canopy_act_operator_add(&store, &ada, "Bea", "654321", CANOPY_ROLE_VIEWER, msg, (int)sizeof msg), CANOPY_OK);
    EXPECT_EQ(store.operator_by_name(store.ctx, "Bea", &viewer), CANOPY_OK);
    EXPECT_EQ(canopy_act_room_create(&store, &viewer, "Veg", 0, 0, &room_id, msg, (int)sizeof msg), CANOPY_ERR_DENIED);
    EXPECT_EQ(canopy_act_operator_set_role(&store, &ada, ada.id, CANOPY_ROLE_GROWER, msg, (int)sizeof msg), CANOPY_ERR_DENIED);
    EXPECT(strstr(msg, "commander") != NULL);
}

static void test_mix_and_backup(void)
{
    fake_store memory;
    canopy_store store;
    fake_clock clock_ctx;
    canopy_clock clock;
    canopy_operator ada;
    canopy_batch batch;
    canopy_mix_view view;
    canopy_mix_record mixes[4];
    char msg[CANOPY_ACT_MSG];
    char path[256];
    FILE *file;
    int64_t room_id = 0;
    int64_t zone_id = 0;
    int count = 0;
    bind(&memory, &store, &clock_ctx, &clock);
    EXPECT_EQ(canopy_act_login(&store, &clock, "Ada", "123456", "123456", &ada, msg, (int)sizeof msg), CANOPY_OK);
    EXPECT_EQ(canopy_act_room_create(&store, &ada, "Flower", 0, 0, &room_id, msg, (int)sizeof msg), CANOPY_OK);
    EXPECT_EQ(canopy_act_zone_create(&store, &ada, room_id, "Main", 10, 1, 200, 1, &zone_id, msg, (int)sizeof msg),
              CANOPY_OK);
    canopy_batch_clear(&batch);
    batch.zone_id = zone_id;
    canopy_copy(batch.name, sizeof batch.name, "Run");
    batch.start_unix = clock_ctx.ms / 1000;
    batch.reservoir_gal = 8;
    batch.strength = CANOPY_GH_LIGHT;
    batch.has_week_override = 1;
    batch.week_override = 1;
    EXPECT_EQ(canopy_act_batch_save(&store, &ada, &batch, msg, (int)sizeof msg), CANOPY_OK);
    EXPECT_EQ(canopy_act_mix_preview(&store, &ada, &clock, batch.id, &view, msg, (int)sizeof msg), CANOPY_OK);
    EXPECT(view.count > 0);
    EXPECT_EQ(canopy_act_mix_save(&store, &ada, &clock, batch.id, &view, msg, (int)sizeof msg), CANOPY_OK);
    EXPECT_EQ(store.mix_for_batch(store.ctx, batch.id, mixes, 4, &count), CANOPY_OK);
    EXPECT_EQ(count, 1);
    EXPECT_EQ(canopy_act_backup(&store, &ada, "/tmp/canopy.db", path, (int)sizeof path, msg, (int)sizeof msg), CANOPY_OK);
    file = fopen(path, "r");
    EXPECT(file != NULL);
    if (file != NULL) {
        fclose(file);
        unlink(path);
    }
}

int main(void)
{
    test_enroll_and_lockout();
    test_setup_task_and_commander();
    test_mix_and_backup();
    FINISH();
}
