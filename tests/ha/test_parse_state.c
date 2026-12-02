#include "support.h"

#include "canopy/ha_parse_state.h"

static int parse(const char *json, canopy_ha_state *out)
{
    memset(out, 0x5a, sizeof(*out));
    return canopy_ha_parse_state(json, out);
}

static void test_number(void)
{
    canopy_ha_state out;
    const char *json =
        "{\"entity_id\":\"sensor.temp\",\"state\":\"72.5\","
        "\"attributes\":{\"unit_of_measurement\":\"°F\"}}";

    EXPECT_EQ(parse(json, &out), CANOPY_OK);
    EXPECT(strcmp(out.entity_id, "sensor.temp") == 0);
    EXPECT(strcmp(out.state, "72.5") == 0);
    EXPECT_EQ(out.gap, 0);
    EXPECT_EQ(out.has_number, 1);
    EXPECT_NEAR(out.number, 72.5, 1e-9);
    EXPECT_EQ(out.has_temperature, 0);
    EXPECT(strcmp(out.unit, "°F") == 0);
}

/* strtod("unavailable") is 0. That must stay a gap, not a zero reading. */
static void test_gap_words(void)
{
    static const char *words[] = {
        "unavailable", "UNAVAILABLE", "UnAvailable", "Unknown", "unknown", "UnKnOwN"
    };
    int i;

    for (i = 0; i < (int)(sizeof words / sizeof words[0]); i++) {
        canopy_ha_state out;
        char json[128];

        snprintf(json, sizeof json, "{\"state\":\"%s\"}", words[i]);
        EXPECT_EQ(parse(json, &out), CANOPY_OK);
        EXPECT_EQ(out.gap, 1);
        EXPECT_EQ(out.has_number, 0);
    }
}

static void test_real_zero_is_not_a_gap(void)
{
    canopy_ha_state out;

    EXPECT_EQ(parse("{\"state\":\"0\"}", &out), CANOPY_OK);
    EXPECT_EQ(out.gap, 0);
    EXPECT_EQ(out.has_number, 1);
    EXPECT_NEAR(out.number, 0.0, 1e-12);
}

static void test_climate_setpoint(void)
{
    canopy_ha_state out;
    const char *json =
        "{\"entity_id\":\"climate.room\",\"state\":\"heat\","
        "\"attributes\":{\"temperature\":75.0}}";

    EXPECT_EQ(parse(json, &out), CANOPY_OK);
    EXPECT(strcmp(out.entity_id, "climate.room") == 0);
    EXPECT(strcmp(out.state, "heat") == 0);
    EXPECT_EQ(out.gap, 0);
    EXPECT_EQ(out.has_number, 0);
    EXPECT_EQ(out.has_temperature, 1);
    EXPECT_NEAR(out.temperature, 75.0, 1e-9);
}

static void test_bad_json(void)
{
    canopy_ha_state out;

    EXPECT_EQ(canopy_ha_parse_state("{", &out), CANOPY_ERR_ARG);
    EXPECT_EQ(canopy_ha_parse_state("not json", &out), CANOPY_ERR_ARG);
    EXPECT_EQ(canopy_ha_parse_state("", &out), CANOPY_ERR_ARG);
    EXPECT_EQ(canopy_ha_parse_state(NULL, &out), CANOPY_ERR_ARG);
    EXPECT_EQ(canopy_ha_parse_state("{\"state\":\"72.5\"}", NULL), CANOPY_ERR_ARG);
    EXPECT_EQ(canopy_ha_parse_state(NULL, NULL), CANOPY_ERR_ARG);
}

int main(void)
{
    test_number();
    test_gap_words();
    test_real_zero_is_not_a_gap();
    test_climate_setpoint();
    test_bad_json();
    FINISH();
}
