#include "support.h"

#include "canopy/gh_week.h"
#include "canopy/pin_hash.h"
#include "canopy/role.h"
#include "canopy/ui_app.h"
#include "fake_clock.h"
#include "fake_store.h"

static void type_text(canopy_ui *ui, canopy_store *store, canopy_clock *clock, const char *text)
{
    while (*text != '\0') {
        canopy_ui_handle_key(ui, store, clock, NULL, (unsigned char)*text);
        text++;
    }
}

static int press(canopy_ui *ui, canopy_store *store, canopy_clock *clock, int key)
{
    return canopy_ui_handle_key(ui, store, clock, NULL, key);
}

static int line_has(const canopy_ui *ui, const char *text)
{
    int i;
    for (i = 0; i < ui->line_count; i++) {
        if (strstr(ui->lines[i], text) != NULL) {
            return 1;
        }
    }
    return 0;
}

static void login(canopy_ui *ui, canopy_store *store, canopy_clock *clock)
{
    type_text(ui, store, clock, "Ada");
    press(ui, store, clock, CANOPY_KEY_ENTER);
    type_text(ui, store, clock, "123456");
    press(ui, store, clock, CANOPY_KEY_ENTER);
}

int main(void)
{
    fake_store memory;
    canopy_store store;
    fake_clock clock_ctx;
    canopy_clock clock;
    canopy_ui ui;
    canopy_operator op;
    canopy_batch batch;
    canopy_package package;
    unsigned char salt[16];
    fake_store *saved;

    fake_store_init(&memory);
    fake_store_bind(&memory, &store);
    clock_ctx.ms = 1700000000000LL;
    fake_clock_bind(&clock, &clock_ctx);
    memset(salt, 0x11, sizeof salt);
    canopy_operator_clear(&op);
    canopy_copy(op.name, sizeof op.name, "Ada");
    memcpy(op.salt, salt, 16);
    EXPECT_EQ(canopy_pin_hash("123456", salt, op.pin_hash), CANOPY_OK);
    op.role = CANOPY_ROLE_COMMANDER;
    EXPECT_EQ(store.operator_insert(store.ctx, &op, &op.id), CANOPY_OK);

    canopy_ui_init(&ui);
    login(&ui, &store, &clock);
    press(&ui, &store, &clock, CANOPY_KEY_F3);
    type_text(&ui, &store, &clock, "add Tent");
    press(&ui, &store, &clock, CANOPY_KEY_ENTER);
    type_text(&ui, &store, &clock, "batch Blue");
    press(&ui, &store, &clock, CANOPY_KEY_ENTER);
    type_text(&ui, &store, &clock, "gal 11");
    press(&ui, &store, &clock, CANOPY_KEY_ENTER);
    type_text(&ui, &store, &clock, "watts 100");
    press(&ui, &store, &clock, CANOPY_KEY_ENTER);
    type_text(&ui, &store, &clock, "area 10");
    press(&ui, &store, &clock, CANOPY_KEY_ENTER);
    EXPECT_EQ(store.batch_by_id(store.ctx, ui.batch_id, &batch), CANOPY_OK);
    batch.strength = CANOPY_GH_LIGHT;
    batch.has_week_override = 1;
    batch.week_override = 1;
    batch.recipe_source = CANOPY_GH_SOURCE_PDF;
    EXPECT_EQ(store.batch_update(store.ctx, &batch), CANOPY_OK);

    press(&ui, &store, &clock, CANOPY_KEY_F8);
    type_text(&ui, &store, &clock, "pkg FloraMicro 1000 20");
    press(&ui, &store, &clock, CANOPY_KEY_ENTER);
    type_text(&ui, &store, &clock, "wage 20");
    press(&ui, &store, &clock, CANOPY_KEY_ENTER);
    type_text(&ui, &store, &clock, "kwh 0.15");
    press(&ui, &store, &clock, CANOPY_KEY_ENTER);
    EXPECT_EQ(store.package_by_product(store.ctx, "FloraMicro", &package), CANOPY_OK);
    EXPECT_EQ(package.has_price, 1);
    EXPECT_NEAR(package.price, 20.0, 1e-9);
    EXPECT_EQ(ui.op.has_hourly, 1);
    EXPECT_EQ(ui.op.has_kwh, 1);

    press(&ui, &store, &clock, CANOPY_KEY_F5);
    press(&ui, &store, &clock, CANOPY_KEY_ENTER);
    type_text(&ui, &store, &clock, "save");
    EXPECT_EQ(press(&ui, &store, &clock, CANOPY_KEY_ENTER), CANOPY_OK);
    saved = store.ctx;
    EXPECT_EQ(saved->mix_n, 1);
    EXPECT_EQ(saved->mixes[0].has_cost, 1);
    EXPECT_NEAR(saved->mixes[0].cost, 20.0 * 18.7 / 1000.0, 1e-6);
    EXPECT_EQ(store.package_by_product(store.ctx, "FloraMicro", &package), CANOPY_OK);
    EXPECT_NEAR(package.remaining_ml, 1000.0 - 18.7, 1e-6);

    type_text(&ui, &store, &clock, "stock A FloraMicro g 2 100");
    EXPECT_EQ(press(&ui, &store, &clock, CANOPY_KEY_ENTER), CANOPY_OK);
    EXPECT_EQ(ui.stock_count, 1);
    EXPECT_NEAR(ui.stock_out[0].stock_litres, 11.0 * 3.785411784 / 100.0, 1e-6);
    EXPECT_NEAR(ui.stock_out[0].delivered_g, ui.stock_out[0].stock_litres * 2.0, 1e-6);
    EXPECT(strstr(ui.stock_warning, "calcium") != NULL);
    type_text(&ui, &store, &clock, "stock A FloraGro g 1 50");
    EXPECT_EQ(press(&ui, &store, &clock, CANOPY_KEY_ENTER), CANOPY_ERR_CONFLICT);
    EXPECT_EQ(ui.stock_count, 1);
    type_text(&ui, &store, &clock, "stock reason shared calcium note");
    press(&ui, &store, &clock, CANOPY_KEY_ENTER);
    type_text(&ui, &store, &clock, "stock A FloraGro g 1 50");
    EXPECT_EQ(press(&ui, &store, &clock, CANOPY_KEY_ENTER), CANOPY_OK);
    EXPECT_EQ(ui.stock_count, 2);

    press(&ui, &store, &clock, CANOPY_KEY_F2);
    type_text(&ui, &store, &clock, "add 90 Defoliate");
    press(&ui, &store, &clock, CANOPY_KEY_ENTER);
    press(&ui, &store, &clock, CANOPY_KEY_F1);
    EXPECT_EQ(press(&ui, &store, &clock, CANOPY_KEY_ENTER), CANOPY_OK);
    EXPECT_EQ(saved->tasks[0].done, 1);
    EXPECT_EQ(saved->tasks[0].minutes, 90);

    clock_ctx.ms += 7LL * 86400LL * 1000LL;
    press(&ui, &store, &clock, CANOPY_KEY_F3);
    EXPECT(line_has(&ui, "Cost $32.26"));

    press(&ui, &store, &clock, CANOPY_KEY_F4);
    type_text(&ui, &store, &clock, "new P1");
    press(&ui, &store, &clock, CANOPY_KEY_ENTER);
    press(&ui, &store, &clock, CANOPY_KEY_F7);
    type_text(&ui, &store, &clock, "- 100");
    press(&ui, &store, &clock, CANOPY_KEY_ENTER);
    EXPECT(line_has(&ui, "100.00 g/plant"));
    EXPECT(line_has(&ui, "10.00 g/ft2"));
    EXPECT(line_has(&ui, "1.000 g/W"));

    press(&ui, &store, &clock, CANOPY_KEY_F8);
    type_text(&ui, &store, &clock, "pkg FloraGro 500");
    press(&ui, &store, &clock, CANOPY_KEY_ENTER);
    press(&ui, &store, &clock, CANOPY_KEY_F5);
    type_text(&ui, &store, &clock, "save");
    EXPECT_EQ(press(&ui, &store, &clock, CANOPY_KEY_ENTER), CANOPY_OK);
    EXPECT_EQ(saved->mix_n, 2);
    EXPECT(saved->mixes[1].cost < 0.0);
    press(&ui, &store, &clock, CANOPY_KEY_F3);
    EXPECT(line_has(&ui, "Cost blank until every used price is set."));

    ui.op.role = CANOPY_ROLE_VIEWER;
    press(&ui, &store, &clock, CANOPY_KEY_F5);
    type_text(&ui, &store, &clock, "save");
    EXPECT_EQ(press(&ui, &store, &clock, CANOPY_KEY_ENTER), CANOPY_ERR_DENIED);
    EXPECT_EQ(saved->mix_n, 2);
    FINISH();
}
