#include "support.h"

#include "canopy/ha_build_service.h"

static const char *k_allowed[][2] = {
    {"number", "set_value"},
    {"climate", "set_temperature"},
    {"humidifier", "set_humidity"},
    {"light", "turn_on"},
    {"light", "turn_off"},
    {"fan", "set_percentage"},
    {"fan", "turn_on"},
    {"fan", "turn_off"},
    {"switch", "turn_on"},
    {"switch", "turn_off"},
    {"valve", "open_valve"},
    {"valve", "close_valve"},
    {"valve", "set_valve_position"}
};

static void test_allowed(void)
{
    int i;

    for (i = 0; i < (int)(sizeof k_allowed / sizeof k_allowed[0]); i++) {
        EXPECT_EQ(canopy_ha_service_allowed(k_allowed[i][0], k_allowed[i][1]), 1);
    }
    EXPECT_EQ(canopy_ha_service_allowed("climate", "turn_on"), 0);
    EXPECT_EQ(canopy_ha_service_allowed("number", "turn_on"), 0);
    EXPECT_EQ(canopy_ha_service_allowed(NULL, "set_value"), 0);
    EXPECT_EQ(canopy_ha_service_allowed("number", NULL), 0);
    EXPECT_EQ(canopy_ha_service_allowed(NULL, NULL), 0);
}

static void expect_built(const char *domain, const char *service, const char *entity, const char *value,
                         const char *want_path, const char *want_body)
{
    char path[256];
    char body[512];

    memset(path, 0, sizeof path);
    memset(body, 0, sizeof body);
    EXPECT_EQ(canopy_ha_build_service(domain, service, entity, value, path, (int)sizeof path, body,
                                      (int)sizeof body),
              CANOPY_OK);
    EXPECT(strcmp(path, want_path) == 0);
    EXPECT(strcmp(body, want_body) == 0);
    EXPECT(strstr(path, "/api/states") == NULL);
}

static void expect_rejected(const char *domain, const char *service, const char *entity, const char *value)
{
    char path[256];
    char body[512];

    memset(path, 0, sizeof path);
    memset(body, 0, sizeof body);
    EXPECT_EQ(canopy_ha_build_service(domain, service, entity, value, path, (int)sizeof path, body,
                                      (int)sizeof body),
              CANOPY_ERR_ARG);
    EXPECT(strstr(path, "/api/states") == NULL);
}

static void test_bodies(void)
{
    expect_built("number", "set_value", "sensor.room_temp", "72", "/api/services/number/set_value",
                 "{\"entity_id\":\"sensor.room_temp\",\"value\":72}");
    expect_built("climate", "set_temperature", "climate.room", "75", "/api/services/climate/set_temperature",
                 "{\"entity_id\":\"climate.room\",\"temperature\":75}");
    expect_built("humidifier", "set_humidity", "humidifier.tent", "55", "/api/services/humidifier/set_humidity",
                 "{\"entity_id\":\"humidifier.tent\",\"humidity\":55}");
    expect_built("fan", "set_percentage", "fan.exhaust", "40", "/api/services/fan/set_percentage",
                 "{\"entity_id\":\"fan.exhaust\",\"percentage\":40}");
    expect_built("valve", "set_valve_position", "valve.feed", "25", "/api/services/valve/set_valve_position",
                 "{\"entity_id\":\"valve.feed\",\"position\":25}");
    expect_built("light", "turn_on", "light.veg", NULL, "/api/services/light/turn_on",
                 "{\"entity_id\":\"light.veg\"}");
}

static void test_rejects(void)
{
    expect_rejected("number", "set_value", "sensor.room_temp", "");
    expect_rejected("number", "set_value", "sensor.room_temp", NULL);
    expect_rejected("climate", "set_temperature", "climate.room", "");
    expect_rejected("humidifier", "set_humidity", "humidifier.tent", "");
    expect_rejected("fan", "set_percentage", "fan.exhaust", NULL);
    expect_rejected("valve", "set_valve_position", "valve.feed", "");
    expect_rejected("number", "set_value", "sensor.room temp", "72");
    expect_rejected("number", "set_value", "sensor.room\"temp", "72");
    expect_rejected("number", "set_value", "sensor..temp", "72");
    expect_rejected("number", "set_value", "Sensor.temp", "72");
}

int main(void)
{
    test_allowed();
    test_bodies();
    test_rejects();
    FINISH();
}
