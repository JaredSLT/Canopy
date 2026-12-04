#ifndef CANOPY_ACTIONS_H
#define CANOPY_ACTIONS_H

#include "canopy/clock.h"
#include "canopy/mix_hand.h"
#include "canopy/model.h"
#include "canopy/store.h"
#include "canopy/transport.h"

#define CANOPY_ACT_MSG 192
#define CANOPY_LOCKOUT_FAILS 5
#define CANOPY_LOCKOUT_SECONDS (15 * 60)
#define CANOPY_IDLE_MS (5LL * 60LL * 1000LL)

typedef struct canopy_irrigation_entry {
    int shots;
    int has_vol_out;
    double vol_in_display;
    double vol_out_display;
    int has_runoff;
    double runoff_pct;
    int has_in_ec;
    double in_ec;
    int has_in_ph;
    double in_ph;
    int has_out_ec;
    double out_ec;
    int has_out_ph;
    double out_ph;
} canopy_irrigation_entry;

typedef struct canopy_mix_view {
    canopy_hand_total lines[CANOPY_MIX_LINES];
    int count;
    double display_volume;
    int metric;
    int week;
    int conflict_level;
    char conflict[CANOPY_NOTE];
    char order_note[160];
    int has_cost;
    int blank_cost;
    int shortfall;
    double cost;
} canopy_mix_view;

typedef struct canopy_cost_view {
    int has_cost;
    int blank;
    double amount;
    int has_dry;
    double dry_g;
    int has_per_plant;
    int has_per_ft2;
    int has_per_watt;
    double g_per_plant;
    double g_per_ft2;
    double g_per_watt;
    int week;
    char text[CANOPY_ACT_MSG];
} canopy_cost_view;

typedef struct canopy_climate_view {
    int has_temp;
    int has_rh;
    int has_leaf;
    int has_co2;
    int has_ppfd;
    int has_vpd;
    double temp;
    double rh;
    double leaf;
    double co2;
    double ppfd;
    double vpd;
    int out_of_band;
    int week;
    int metric;
    char text[CANOPY_ACT_MSG];
} canopy_climate_view;

int canopy_act_login(canopy_store *store, canopy_clock *clock, const char *name, const char *pin,
                     const char *pin_again, canopy_operator *out, char *msg, int cap);

int canopy_act_operator_add(canopy_store *store, const canopy_operator *actor, const char *name, const char *pin,
                            int role, char *msg, int cap);
int canopy_act_operator_set_role(canopy_store *store, const canopy_operator *actor, int64_t id, int role, char *msg,
                                 int cap);
int canopy_act_operator_set_pin(canopy_store *store, const canopy_operator *actor, int64_t id, const char *pin,
                                char *msg, int cap);

int canopy_act_room_create(canopy_store *store, const canopy_operator *actor, const char *name, double cubic_feet,
                           int has_volume, int64_t *id, char *msg, int cap);
int canopy_act_room_rename(canopy_store *store, const canopy_operator *actor, int64_t id, const char *name, char *msg,
                           int cap);
int canopy_act_room_set_volume(canopy_store *store, const canopy_operator *actor, int64_t id, double cubic_feet,
                               int has_volume, char *msg, int cap);
int canopy_act_zone_create(canopy_store *store, const canopy_operator *actor, int64_t room_id, const char *name,
                           double area_ft2, int has_area, double watts, int has_watts, int64_t *id, char *msg, int cap);
int canopy_act_zone_rename(canopy_store *store, const canopy_operator *actor, int64_t id, const char *name, char *msg,
                           int cap);
int canopy_act_zone_set_load(canopy_store *store, const canopy_operator *actor, int64_t id, double area_ft2,
                             int has_area, double watts, int has_watts, char *msg, int cap);
int canopy_act_batch_save(canopy_store *store, const canopy_operator *actor, canopy_batch *batch, char *msg, int cap);
int canopy_act_room_set_active(canopy_store *store, const canopy_operator *actor, int64_t room_id, int64_t batch_id,
                               char *msg, int cap);
int canopy_act_plant_save(canopy_store *store, const canopy_operator *actor, canopy_clock *clock, canopy_plant *plant,
                          char *msg, int cap);

int canopy_act_task_add(canopy_store *store, const canopy_operator *actor, canopy_clock *clock, int64_t zone_id,
                        int64_t plant_id, const char *title, int minutes, int64_t due_unix, int64_t *id, char *msg,
                        int cap);
int canopy_act_task_complete(canopy_store *store, const canopy_operator *actor, int64_t id, char *msg, int cap);
int canopy_act_irrigation_save(canopy_store *store, const canopy_operator *actor, canopy_clock *clock, int64_t zone_id,
                               const canopy_irrigation_entry *entry, char *msg, int cap);
int canopy_act_harvest_save(canopy_store *store, const canopy_operator *actor, canopy_clock *clock, int64_t batch_id,
                            int has_wet, double wet_g, int has_dry, double dry_g, int has_waste, double waste_g,
                            char *msg, int cap);
int canopy_act_scout_save(canopy_store *store, const canopy_operator *actor, canopy_clock *clock, int64_t zone_id,
                          int64_t plant_id, const char *label, int severity, const char *action, char *msg, int cap);
int canopy_act_climate_log(canopy_store *store, const canopy_operator *actor, canopy_clock *clock, int64_t room_id,
                           int64_t zone_id, int role, double display_value, char *msg, int cap);

int canopy_act_mix_preview(canopy_store *store, const canopy_operator *actor, canopy_clock *clock, int64_t batch_id,
                           canopy_mix_view *view, char *msg, int cap);
int canopy_act_mix_save(canopy_store *store, const canopy_operator *actor, canopy_clock *clock, int64_t batch_id,
                        canopy_mix_view *view, char *msg, int cap);

int canopy_act_cost(canopy_store *store, const canopy_operator *actor, canopy_clock *clock, int64_t batch_id,
                    canopy_cost_view *view, char *msg, int cap);
int canopy_act_climate(canopy_store *store, canopy_clock *clock, int64_t room_id, int unit_metric,
                       canopy_climate_view *view, char *msg, int cap);
int canopy_act_package_save(canopy_store *store, const canopy_operator *actor, const char *name, double size_ml,
                            double remaining_ml, int has_price, double price, char *msg, int cap);
int canopy_act_units(canopy_store *store, canopy_operator *actor, int unit_metric, char *msg, int cap);
int canopy_act_rates(canopy_store *store, canopy_operator *actor, int has_hourly, double hourly_rate, int has_kwh,
                     double kwh_rate, char *msg, int cap);
int canopy_act_alert_ack(canopy_store *store, const canopy_operator *actor, int64_t id, char *msg, int cap);
int canopy_act_entity_map(canopy_store *store, const canopy_operator *actor, const canopy_entity *entity, char *msg,
                          int cap);
int canopy_act_command(canopy_store *store, const canopy_operator *actor, canopy_clock *clock,
                       canopy_transport *transport, int armed, const char *entity_id, const char *domain,
                       const char *service, const char *value, char *msg, int cap);
int canopy_act_backup(canopy_store *store, const canopy_operator *actor, const char *db_path, char *out_path, int out_cap,
                      char *msg, int cap);

#endif
