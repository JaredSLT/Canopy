#ifndef CANOPY_MODEL_H
#define CANOPY_MODEL_H

#include <stddef.h>
#include <stdint.h>

#define CANOPY_NAME 64
#define CANOPY_CODE 32
#define CANOPY_NOTE 192
#define CANOPY_ENTITY 128

enum {
    CANOPY_CAL_PHOTOPERIOD = 0,
    CANOPY_CAL_AUTOFLOWER = 1,
    CANOPY_CAL_CUSTOM = 2
};

enum {
    CANOPY_MEDIA_HYDRO = 0,
    CANOPY_MEDIA_COCO = 1,
    CANOPY_MEDIA_SOIL = 2
};

enum {
    CANOPY_EC_NONE = 0,
    CANOPY_EC_BULK = 1,
    CANOPY_EC_PORE = 2
};

enum {
    CANOPY_SENSOR_AIR_TEMP = 1,
    CANOPY_SENSOR_RH = 2,
    CANOPY_SENSOR_LEAF_TEMP = 3,
    CANOPY_SENSOR_CO2 = 4,
    CANOPY_SENSOR_PPFD = 5,
    CANOPY_SENSOR_VWC = 6,
    CANOPY_SENSOR_EC = 7,
    CANOPY_SENSOR_SUBSTRATE_TEMP = 8,
    CANOPY_SENSOR_NOTIFY = 9
};

typedef struct canopy_operator {
    int64_t id;
    char name[CANOPY_NAME];
    unsigned char salt[16];
    unsigned char pin_hash[32];
    int role;
    int unit_metric;
    int has_hourly;
    double hourly_rate;
    double ppm_scale;
    int has_kwh;
    double kwh_rate;
} canopy_operator;

typedef struct canopy_room {
    int64_t id;
    char name[CANOPY_NAME];
    int has_volume;
    double cubic_feet;
    int has_active_batch;
    int64_t active_batch_id;
} canopy_room;

typedef struct canopy_zone {
    int64_t id;
    int64_t room_id;
    char name[CANOPY_NAME];
    int has_area;
    double area_ft2;
    int has_watts;
    double watts;
} canopy_zone;

typedef struct canopy_batch {
    int64_t id;
    int64_t zone_id;
    char name[CANOPY_NAME];
    int calendar_kind;
    int week_count;
    int days_per_week;
    int64_t start_unix;
    int has_week_override;
    int week_override;
    int recipe_source;
    int strength;
    double reservoir_gal;
    int extras_mask;
    int media;
} canopy_batch;

typedef struct canopy_plant {
    int64_t id;
    int64_t batch_id;
    char code[CANOPY_CODE];
    int64_t origin_unix;
    char breeder[CANOPY_NAME];
    char cultivar[CANOPY_NAME];
    char seed_lot[CANOPY_NAME];
    char mother[CANOPY_NAME];
    int clone_generation;
    char phenotype[CANOPY_NAME];
    char disposition[16];
    char notes[CANOPY_NOTE];
    int has_wet;
    int has_dry;
    int has_waste;
    double wet_g;
    double dry_g;
    double waste_g;
} canopy_plant;

typedef struct canopy_mix_record {
    int64_t id;
    int64_t batch_id;
    int64_t operator_id;
    int64_t unix_time;
    double gallons;
    int method;
    char override_reason[CANOPY_NOTE];
    int has_cost;
    /* Negative cost means a drawn package had no price. The batch sum stays blank. */
    double cost;
    char lines_text[512];
} canopy_mix_record;

typedef struct canopy_irrigation {
    int64_t id;
    int64_t zone_id;
    int64_t operator_id;
    int64_t unix_time;
    int has_shots;
    int shots;
    int has_vol_in;
    double vol_in_gal;
    int has_vol_out;
    double vol_out_gal;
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
} canopy_irrigation;

typedef struct canopy_sample {
    int64_t id;
    int64_t entity_row;
    int64_t room_id;
    int64_t zone_id;
    int64_t unix_ms;
    int role;
    int gap;
    int has_value;
    double value;
    int ec_kind;
    int has_temp;
    double temp_f;
    char state_text[256];
} canopy_sample;

typedef struct canopy_task {
    int64_t id;
    int64_t zone_id;
    int64_t plant_id;
    int64_t assignee_id;
    int64_t due_unix;
    int minutes;
    char title[CANOPY_NAME];
    int done;
} canopy_task;

typedef struct canopy_scout {
    int64_t id;
    int64_t zone_id;
    int64_t plant_id;
    int64_t operator_id;
    int64_t unix_time;
    char label[CANOPY_NAME];
    int severity;
    char action[CANOPY_NOTE];
} canopy_scout;

typedef struct canopy_harvest {
    int64_t id;
    int64_t batch_id;
    int64_t unix_time;
    int has_wet;
    double wet_g;
    int has_dry;
    double dry_g;
    int has_waste;
    double waste_g;
} canopy_harvest;

typedef struct canopy_alert {
    int64_t id;
    int64_t entity_row;
    int64_t unix_ms;
    char message[CANOPY_NOTE];
    int acked;
} canopy_alert;

typedef struct canopy_entity {
    int64_t id;
    char entity_id[CANOPY_ENTITY];
    int role;
    int64_t room_id;
    int64_t zone_id;
    int ec_kind;
    int writable;
} canopy_entity;

typedef struct canopy_package {
    int64_t id;
    char product_key[CANOPY_NAME];
    double size_ml;
    double remaining_ml;
    int has_price;
    double price;
} canopy_package;

void canopy_copy(char *dst, size_t cap, const char *src);
void canopy_operator_clear(canopy_operator *row);
void canopy_batch_clear(canopy_batch *row);
void canopy_plant_clear(canopy_plant *row);
void canopy_irrigation_clear(canopy_irrigation *row);
void canopy_sample_clear(canopy_sample *row);

#endif
