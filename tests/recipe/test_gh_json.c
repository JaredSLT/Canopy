#include "support.h"

#include "cJSON.h"
#include "canopy/gh_week.h"
#include "canopy/recipe_lookup.h"

/* JSON n is nitrogen_ppm. A JSON null is the absent sentinel -1. */

static const char *k_ml_keys[CANOPY_GH_PRODUCTS] = {
    "micro", "gro", "bloom", "cal", "flor", "kool", "rapid", "armor", "ripen", "kleen"
};

static const struct {
    const char *name;
    int id;
} k_strengths[] = {
    {"light", CANOPY_GH_LIGHT},
    {"medium", CANOPY_GH_MEDIUM},
    {"aggressive", CANOPY_GH_AGGRESSIVE}
};

static void expect_close(const char *path, double got, double want)
{
    if (!(got == got) || !(want == want) || fabs(got - want) > 1e-6) {
        fprintf(stderr, "path %s\n", path);
    }
    EXPECT_NEAR(got, want, 1e-6);
}

static char *read_all(const char *path)
{
    FILE *file;
    long length;
    char *buf;
    size_t got;

    file = fopen(path, "rb");
    if (file == NULL) {
        fprintf(stderr, "FAIL open %s\n", path);
        g_fails++;
        return NULL;
    }
    if (fseek(file, 0, SEEK_END) != 0) {
        fprintf(stderr, "FAIL seek %s\n", path);
        g_fails++;
        fclose(file);
        return NULL;
    }
    length = ftell(file);
    if (length < 0 || fseek(file, 0, SEEK_SET) != 0) {
        fprintf(stderr, "FAIL tell %s\n", path);
        g_fails++;
        fclose(file);
        return NULL;
    }
    buf = malloc((size_t)length + 1u);
    if (buf == NULL) {
        fprintf(stderr, "FAIL malloc %s\n", path);
        g_fails++;
        fclose(file);
        return NULL;
    }
    got = fread(buf, 1, (size_t)length, file);
    fclose(file);
    if (got != (size_t)length) {
        fprintf(stderr, "FAIL read %s\n", path);
        g_fails++;
        free(buf);
        return NULL;
    }
    buf[length] = '\0';
    return buf;
}

static int take_number(const cJSON *obj, const char *key, const char *parent, double *out)
{
    char path[192];
    cJSON *item;
    int wrote;

    wrote = snprintf(path, sizeof path, "%s.%s", parent, key);
    if (wrote < 0 || (size_t)wrote >= sizeof path) {
        fprintf(stderr, "FAIL path %s.%s\n", parent, key);
        g_fails++;
        return 0;
    }
    item = cJSON_GetObjectItemCaseSensitive(obj, key);
    if (item == NULL) {
        fprintf(stderr, "FAIL missing %s\n", path);
        g_fails++;
        return 0;
    }
    if (cJSON_IsNull(item)) {
        *out = -1.0;
        return 1;
    }
    if (!cJSON_IsNumber(item)) {
        fprintf(stderr, "FAIL type %s\n", path);
        g_fails++;
        return 0;
    }
    *out = item->valuedouble;
    return 1;
}

static void compare_number_field(const cJSON *obj, const char *key, const char *parent, double c_value)
{
    char path[192];
    double json_v = 0.0;
    int wrote;

    wrote = snprintf(path, sizeof path, "%s.%s", parent, key);
    if (wrote < 0 || (size_t)wrote >= sizeof path) {
        fprintf(stderr, "FAIL path %s.%s\n", parent, key);
        g_fails++;
        return;
    }
    if (!take_number(obj, key, parent, &json_v)) {
        return;
    }
    expect_close(path, c_value, json_v);
}

static void compare_stage(const cJSON *obj, const char *parent, const char *want)
{
    char path[192];
    cJSON *item;
    int ok;
    int wrote;

    wrote = snprintf(path, sizeof path, "%s.stage", parent);
    if (wrote < 0 || (size_t)wrote >= sizeof path) {
        fprintf(stderr, "FAIL path %s.stage\n", parent);
        g_fails++;
        return;
    }
    item = cJSON_GetObjectItemCaseSensitive(obj, "stage");
    if (item == NULL) {
        fprintf(stderr, "FAIL missing %s\n", path);
        g_fails++;
        return;
    }
    ok = cJSON_IsString(item) && item->valuestring != NULL && strcmp(item->valuestring, want) == 0;
    if (!ok) {
        fprintf(stderr, "path %s\n", path);
    }
    EXPECT(ok);
}

static void compare_ml(const cJSON *week, const char *parent, const canopy_gh_week *row)
{
    char path[192];
    cJSON *ml;
    int i;
    int wrote;

    wrote = snprintf(path, sizeof path, "%s.ml", parent);
    if (wrote < 0 || (size_t)wrote >= sizeof path) {
        fprintf(stderr, "FAIL path %s.ml\n", parent);
        g_fails++;
        return;
    }
    ml = cJSON_GetObjectItemCaseSensitive(week, "ml");
    if (ml == NULL || !cJSON_IsObject(ml)) {
        fprintf(stderr, "FAIL missing %s\n", path);
        g_fails++;
        return;
    }
    for (i = 0; i < CANOPY_GH_PRODUCTS; i++) {
        compare_number_field(ml, k_ml_keys[i], path, row->ml[i]);
    }
}

static void compare_week(const cJSON *week, const char *path, int source, int strength, int week_no)
{
    const canopy_gh_week *row = canopy_gh_lookup(source, strength, week_no);

    EXPECT(row != NULL);
    if (row == NULL) {
        return;
    }
    compare_stage(week, path, row->stage);
    compare_number_field(week, "hours", path, (double)row->hours);
    compare_number_field(week, "n", path, row->nitrogen_ppm);
    compare_number_field(week, "ec_lo", path, row->ec_lo);
    compare_number_field(week, "ec_hi", path, row->ec_hi);
    compare_number_field(week, "ppm_lo", path, (double)row->ppm_lo);
    compare_number_field(week, "ppm_hi", path, (double)row->ppm_hi);
    compare_ml(week, path, row);
}

static void compare_file(const char *filename, int source)
{
    char full[512];
    char *text;
    cJSON *root;
    int s;
    int wrote;

    wrote = snprintf(full, sizeof full, "%s/%s", CANOPY_DATA_DIR, filename);
    if (wrote < 0 || (size_t)wrote >= sizeof full) {
        fprintf(stderr, "FAIL path %s\n", filename);
        g_fails++;
        return;
    }
    text = read_all(full);
    if (text == NULL) {
        return;
    }
    root = cJSON_Parse(text);
    free(text);
    if (root == NULL || !cJSON_IsObject(root)) {
        fprintf(stderr, "FAIL parse %s\n", full);
        g_fails++;
        cJSON_Delete(root);
        return;
    }
    for (s = 0; s < 3; s++) {
        cJSON *arr;
        int n;
        int week;

        arr = cJSON_GetObjectItemCaseSensitive(root, k_strengths[s].name);
        if (arr == NULL || !cJSON_IsArray(arr)) {
            fprintf(stderr, "FAIL missing %s %s\n", filename, k_strengths[s].name);
            g_fails++;
            continue;
        }
        n = cJSON_GetArraySize(arr);
        EXPECT_EQ(n, CANOPY_GH_WEEKS);
        if (n != CANOPY_GH_WEEKS) {
            continue;
        }
        for (week = 1; week <= CANOPY_GH_WEEKS; week++) {
            char path[192];
            cJSON *item = cJSON_GetArrayItem(arr, week - 1);

            wrote = snprintf(path, sizeof path, "%s %s[%d]", filename, k_strengths[s].name, week);
            if (wrote < 0 || (size_t)wrote >= sizeof path) {
                fprintf(stderr, "FAIL path %s %s[%d]\n", filename, k_strengths[s].name, week);
                g_fails++;
                continue;
            }
            if (item == NULL || !cJSON_IsObject(item)) {
                fprintf(stderr, "FAIL missing %s\n", path);
                g_fails++;
                continue;
            }
            compare_week(item, path, source, k_strengths[s].id, week);
        }
    }
    cJSON_Delete(root);
}

int main(void)
{
    compare_file("gh_program.json", CANOPY_GH_SOURCE_PROGRAM);
    compare_file("gh_pdf.json", CANOPY_GH_SOURCE_PDF);
    FINISH();
}
