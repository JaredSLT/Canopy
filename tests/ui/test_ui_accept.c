#include "support.h"

#include "canopy/gh_week.h"
#include "canopy/pin_hash.h"
#include "canopy/role.h"
#include "canopy/ui_app.h"
#include "fake_clock.h"
#include "fake_store.h"
#include "fake_transport.h"

static void type_text(canopy_ui *ui, canopy_store *store, canopy_clock *clock, canopy_transport *transport,
                      const char *text)
{
    while (*text != '\0') {
        canopy_ui_handle_key(ui, store, clock, transport, (unsigned char)*text);
        text++;
    }
}

static int press(canopy_ui *ui, canopy_store *store, canopy_clock *clock, canopy_transport *transport, int key)
{
    return canopy_ui_handle_key(ui, store, clock, transport, key);
}

static void login(canopy_ui *ui, canopy_store *store, canopy_clock *clock)
{
    type_text(ui, store, clock, NULL, "Ada");
    press(ui, store, clock, NULL, CANOPY_KEY_ENTER);
    type_text(ui, store, clock, NULL, "123456");
    press(ui, store, clock, NULL, CANOPY_KEY_ENTER);
}

static int mix_total(const canopy_ui *ui, const char *name, double *total)
{
    int i;
    for (i = 0; i < ui->mix_count; i++) {
        if (strcmp(ui->mix[i].name, name) == 0 && ui->mix[i].ml_per_gal >= 0.0) {
            *total = ui->mix[i].total_ml;
            return 1;
        }
    }
    return 0;
}

int main(void)
{
    fake_store memory;
    canopy_store store;
    fake_clock clock_ctx;
    canopy_clock clock;
    fake_transport http;
    canopy_transport transport;
    canopy_ui ui;
    canopy_operator op;
    canopy_batch batch;
    canopy_plant plant;
    canopy_entity entity;
    canopy_sample sample;
    unsigned char salt[16];
    double total = 0.0;
    int64_t id = 0;

    fake_store_init(&memory);
    fake_store_bind(&memory, &store);
    clock_ctx.ms = 1700000000000LL;
    fake_clock_bind(&clock, &clock_ctx);
    fake_transport_init(&http);
    http.script_count = 1;
    http.script_http[0] = 200;
    fake_transport_bind(&transport, &http);

    memset(salt, 0x11, sizeof salt);
    canopy_operator_clear(&op);
    canopy_copy(op.name, sizeof op.name, "Ada");
    memcpy(op.salt, salt, 16);
    EXPECT_EQ(canopy_pin_hash("123456", salt, op.pin_hash), CANOPY_OK);
    op.role = CANOPY_ROLE_COMMANDER;
    EXPECT_EQ(store.operator_insert(store.ctx, &op, &op.id), CANOPY_OK);

    canopy_ui_init(&ui);
    login(&ui, &store, &clock);
    EXPECT_EQ(ui.authed, 1);
    EXPECT_EQ(ui.screen, CANOPY_SCREEN_WORKLIST);
    EXPECT_EQ(ui.armed, 0);

    press(&ui, &store, &clock, NULL, CANOPY_KEY_F3);
    type_text(&ui, &store, &clock, NULL, "add Tent");
    press(&ui, &store, &clock, NULL, CANOPY_KEY_ENTER);
    EXPECT_EQ(ui.ask_zone, 0);
    EXPECT(strcmp(ui.zone_name, "Main") == 0);
    EXPECT(ui.zone_id > 0);

    type_text(&ui, &store, &clock, NULL, "batch Blue");
    press(&ui, &store, &clock, NULL, CANOPY_KEY_ENTER);
    type_text(&ui, &store, &clock, NULL, "gal 11");
    press(&ui, &store, &clock, NULL, CANOPY_KEY_ENTER);
    EXPECT_EQ(store.batch_by_id(store.ctx, ui.batch_id, &batch), CANOPY_OK);
    batch.strength = CANOPY_GH_LIGHT;
    batch.has_week_override = 1;
    batch.week_override = 1;
    batch.recipe_source = CANOPY_GH_SOURCE_PDF;
    EXPECT_EQ(store.batch_update(store.ctx, &batch), CANOPY_OK);

    press(&ui, &store, &clock, NULL, CANOPY_KEY_F5);
    press(&ui, &store, &clock, NULL, CANOPY_KEY_ENTER);
    EXPECT(mix_total(&ui, "FloraMicro", &total));
    EXPECT_NEAR(total, 18.7, 1e-6);
    EXPECT_EQ(ui.mix_metric, 0);

    press(&ui, &store, &clock, NULL, CANOPY_KEY_F8);
    press(&ui, &store, &clock, NULL, CANOPY_KEY_ENTER);
    EXPECT_EQ(ui.op.unit_metric, 1);
    press(&ui, &store, &clock, NULL, CANOPY_KEY_F5);
    press(&ui, &store, &clock, NULL, CANOPY_KEY_ENTER);
    EXPECT_EQ(ui.mix_metric, 1);
    EXPECT_NEAR(ui.mix_display_volume, 11.0 * 3.785411784, 1e-6);
    EXPECT(mix_total(&ui, "FloraMicro", &total));
    EXPECT_NEAR(total, 18.7, 1e-6);
    press(&ui, &store, &clock, NULL, CANOPY_KEY_F8);
    press(&ui, &store, &clock, NULL, CANOPY_KEY_ENTER);

    press(&ui, &store, &clock, NULL, CANOPY_KEY_F4);
    type_text(&ui, &store, &clock, NULL, "new P1");
    press(&ui, &store, &clock, NULL, CANOPY_KEY_ENTER);
    EXPECT(strcmp(ui.plant_code, "P1") == 0);
    EXPECT_EQ(ui.ask_zone, 0);
    type_text(&ui, &store, &clock, NULL, "breeder Bodhi");
    press(&ui, &store, &clock, NULL, CANOPY_KEY_ENTER);
    type_text(&ui, &store, &clock, NULL, "cultivar Goji");
    press(&ui, &store, &clock, NULL, CANOPY_KEY_ENTER);
    EXPECT_EQ(store.plant_by_code(store.ctx, "P1", &plant), CANOPY_OK);
    EXPECT(strcmp(plant.breeder, "Bodhi") == 0);
    EXPECT(strcmp(plant.cultivar, "Goji") == 0);

    ui.field[0] = '\0';
    press(&ui, &store, &clock, NULL, CANOPY_KEY_F4);
    type_text(&ui, &store, &clock, NULL, "P1");
    press(&ui, &store, &clock, NULL, CANOPY_KEY_ENTER);
    EXPECT_EQ(ui.plant_id, plant.id);

    press(&ui, &store, &clock, NULL, CANOPY_KEY_F6);
    type_text(&ui, &store, &clock, NULL, "4 1.25");
    press(&ui, &store, &clock, NULL, CANOPY_KEY_ENTER);
    EXPECT_EQ(memory.irrigation_n, 1);
    EXPECT_EQ(memory.irrigations[0].shots, 4);
    EXPECT_NEAR(memory.irrigations[0].vol_in_gal, 1.25, 1e-9);

    ui.op.role = CANOPY_ROLE_VIEWER;
    press(&ui, &store, &clock, NULL, CANOPY_KEY_F6);
    type_text(&ui, &store, &clock, NULL, "1 1");
    EXPECT_EQ(press(&ui, &store, &clock, NULL, CANOPY_KEY_ENTER), CANOPY_ERR_DENIED);
    EXPECT_EQ(memory.irrigation_n, 1);
    ui.op.role = CANOPY_ROLE_COMMANDER;

    memset(&entity, 0, sizeof entity);
    canopy_copy(entity.entity_id, sizeof entity.entity_id, "number.room_temp");
    entity.room_id = ui.room_id;
    entity.role = CANOPY_SENSOR_AIR_TEMP;
    entity.writable = 1;
    EXPECT_EQ(store.entity_upsert(store.ctx, &entity, &id), CANOPY_OK);
    canopy_sample_clear(&sample);
    sample.entity_row = id;
    sample.room_id = ui.room_id;
    sample.role = CANOPY_SENSOR_AIR_TEMP;
    sample.has_value = 1;
    sample.value = 72.0;
    canopy_copy(sample.state_text, sizeof sample.state_text, "72");
    EXPECT_EQ(store.sample_insert(store.ctx, &sample, &sample.id), CANOPY_OK);

    press(&ui, &store, &clock, &transport, CANOPY_KEY_F9);
    type_text(&ui, &store, &clock, &transport, "123456");
    press(&ui, &store, &clock, &transport, CANOPY_KEY_ENTER);
    EXPECT_EQ(ui.armed, 1);
    type_text(&ui, &store, &clock, &transport, "number.room_temp");
    press(&ui, &store, &clock, &transport, CANOPY_KEY_ENTER);
    type_text(&ui, &store, &clock, &transport, "climate");
    press(&ui, &store, &clock, &transport, CANOPY_KEY_ENTER);
    type_text(&ui, &store, &clock, &transport, "set_temperature");
    press(&ui, &store, &clock, &transport, CANOPY_KEY_ENTER);
    type_text(&ui, &store, &clock, &transport, "75");
    press(&ui, &store, &clock, &transport, CANOPY_KEY_ENTER);
    EXPECT_EQ(ui.confirm_dialog, 1);
    EXPECT(strstr(ui.lines[0], "Ada") != NULL);
    EXPECT_EQ(press(&ui, &store, &clock, &transport, CANOPY_KEY_ENTER), CANOPY_ERR_STATE);
    EXPECT_EQ(http.calls, 0);

    EXPECT_EQ(store.room_set_active_batch(store.ctx, ui.room_id, ui.batch_id), CANOPY_OK);
    press(&ui, &store, &clock, &transport, CANOPY_KEY_F9);
    type_text(&ui, &store, &clock, &transport, "123456");
    press(&ui, &store, &clock, &transport, CANOPY_KEY_ENTER);
    type_text(&ui, &store, &clock, &transport, "number.room_temp");
    press(&ui, &store, &clock, &transport, CANOPY_KEY_ENTER);
    type_text(&ui, &store, &clock, &transport, "number");
    press(&ui, &store, &clock, &transport, CANOPY_KEY_ENTER);
    type_text(&ui, &store, &clock, &transport, "set_value");
    press(&ui, &store, &clock, &transport, CANOPY_KEY_ENTER);
    type_text(&ui, &store, &clock, &transport, "70");
    press(&ui, &store, &clock, &transport, CANOPY_KEY_ENTER);
    EXPECT_EQ(press(&ui, &store, &clock, &transport, CANOPY_KEY_ENTER), CANOPY_OK);
    EXPECT_EQ(http.calls, 1);
    EXPECT(strcmp(http.method[0], "POST") == 0);
    EXPECT(strcmp(http.path[0], "/api/services/number/set_value") == 0);
    EXPECT(strstr(http.body[0], "\"value\":70") != NULL);
    EXPECT(strstr(http.path[0], "/api/states") == NULL);
    EXPECT_EQ(ui.armed, 0);

    FINISH();
}
