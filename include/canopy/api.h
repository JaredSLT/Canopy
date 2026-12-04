#ifndef CANOPY_API_H
#define CANOPY_API_H

#include "canopy/actions.h"
#include "canopy/client_link.h"

typedef struct canopy_api {
    canopy_link *link;
    char token[65];
    char fingerprint[65];
    char host[128];
    int port;
    char client_path[512];
    int64_t operator_id;
    char name[CANOPY_NAME];
    int role;
    int unit_metric;
    int has_hourly;
    double hourly_rate;
    int has_kwh;
    double kwh_rate;
    int armed;
    char message[CANOPY_ACT_MSG];
    int64_t touch_ms;
} canopy_api;

typedef struct canopy_connect {
    const char *argv0;
    const char *db_path;
    const char *host_config;
    const char *host;
    int port; /* <0 uses the client file or 8741 */
} canopy_connect;

typedef struct canopy_irrigation_row {
    int64_t id;
    int64_t unix_time;
    int shots;
    double vol_in;
    int has_vol_out;
    double vol_out;
    double runoff_pct;
    double in_ec;
    double in_ph;
    double out_ec;
    double out_ph;
} canopy_irrigation_row;

void canopy_api_init(canopy_api *api);
void canopy_api_close(canopy_api *api);

/* needs_accept is 1 when the operator must confirm the fingerprint before login. */
int canopy_api_connect(canopy_api *api, const canopy_connect *opts, int *needs_accept);
int canopy_api_accept_fingerprint(canopy_api *api);
void canopy_api_reject_fingerprint(canopy_api *api);

int canopy_api_parse_date(const char *text, int64_t *unix_out);
void canopy_api_format_date(int64_t unix_time, char *buf, int cap);

int canopy_api_login(canopy_api *api, const char *name, const char *pin, const char *pin_again);
int canopy_api_logout(canopy_api *api);
int canopy_api_touch(canopy_api *api, int64_t now_ms);
int canopy_api_disarm(canopy_api *api);

int canopy_api_rooms(canopy_api *api, canopy_room *out, int cap, int *count);
int canopy_api_room_create(canopy_api *api, const char *name, double cubic_feet, int has_volume, int64_t *id);
int canopy_api_room_rename(canopy_api *api, int64_t id, const char *name);
int canopy_api_room_volume(canopy_api *api, int64_t id, double cubic_feet, int has_volume);
int canopy_api_room_active(canopy_api *api, int64_t room_id, int64_t batch_id);

int canopy_api_zones(canopy_api *api, int64_t room_id, canopy_zone *out, int cap, int *count);
int canopy_api_zone_create(canopy_api *api, int64_t room_id, const char *name, double area_ft2, int has_area,
                           double watts, int has_watts, int64_t *id);
int canopy_api_zone_rename(canopy_api *api, int64_t id, const char *name);
int canopy_api_zone_load(canopy_api *api, int64_t id, double area_ft2, int has_area, double watts, int has_watts);

int canopy_api_batches(canopy_api *api, int64_t zone_id, canopy_batch *out, int cap, int *count);
int canopy_api_batch_save(canopy_api *api, canopy_batch *batch);

int canopy_api_plants(canopy_api *api, int64_t batch_id, const char *prefix, canopy_plant *out, int cap, int *count);
int canopy_api_plant_save(canopy_api *api, canopy_plant *plant);

int canopy_api_tasks(canopy_api *api, int64_t room_id, canopy_task *out, int cap, int *count);
int canopy_api_task_add(canopy_api *api, int64_t zone_id, const char *title, int minutes, int64_t due_unix, int64_t *id);
int canopy_api_task_complete(canopy_api *api, int64_t id);

int canopy_api_mix_preview(canopy_api *api, int64_t batch_id, canopy_mix_view *view);
int canopy_api_mix_save(canopy_api *api, int64_t batch_id);
int canopy_api_mixes(canopy_api *api, int64_t batch_id, canopy_mix_record *out, int cap, int *count);

int canopy_api_irrigation_save(canopy_api *api, int64_t zone_id, const canopy_irrigation_entry *entry);
int canopy_api_irrigations(canopy_api *api, int64_t zone_id, canopy_irrigation_row *out, int cap, int *count);

int canopy_api_harvest_save(canopy_api *api, int64_t batch_id, int has_wet, double wet_g, int has_dry, double dry_g,
                            int has_waste, double waste_g);
int canopy_api_harvests(canopy_api *api, int64_t batch_id, canopy_harvest *out, int cap, int *count);

int canopy_api_scout_save(canopy_api *api, int64_t zone_id, int64_t plant_id, const char *label, int severity,
                          const char *action);
int canopy_api_scouts(canopy_api *api, int64_t zone_id, int64_t plant_id, int zone_only, canopy_scout *out, int cap,
                     int *count);

int canopy_api_climate(canopy_api *api, int64_t room_id, canopy_climate_view *view);
int canopy_api_climate_log(canopy_api *api, int64_t room_id, int64_t zone_id, int role, double display_value);

int canopy_api_packages(canopy_api *api, canopy_package *out, int cap, int *count);
int canopy_api_package_save(canopy_api *api, const char *name, double size_ml, double remaining_ml, int has_price,
                           double price);

int canopy_api_cost(canopy_api *api, int64_t batch_id, canopy_cost_view *view);
int canopy_api_units(canopy_api *api, int unit_metric);
int canopy_api_rates(canopy_api *api, int has_hourly, double hourly_rate, int has_kwh, double kwh_rate);

int canopy_api_operators(canopy_api *api, canopy_operator *out, int cap, int *count);
int canopy_api_operator_add(canopy_api *api, const char *name, const char *pin, int role);
int canopy_api_operator_role(canopy_api *api, int64_t id, int role);
int canopy_api_operator_pin(canopy_api *api, int64_t id, const char *pin);

int canopy_api_alerts(canopy_api *api, int64_t room_id, canopy_alert *out, int cap, int *count, int *truncated);
int canopy_api_alert_ack(canopy_api *api, int64_t id);
int canopy_api_entities(canopy_api *api, canopy_entity *out, int cap, int *count);
int canopy_api_entity_state(canopy_api *api, int64_t entity_id, char *state, int cap);
int canopy_api_entity_map(canopy_api *api, const canopy_entity *entity);
int canopy_api_arm(canopy_api *api, const char *pin);
int canopy_api_command(canopy_api *api, const char *entity_id, const char *domain, const char *service,
                       const char *value);
int canopy_api_backup(canopy_api *api, char *path, int cap);

#endif
