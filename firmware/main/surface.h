#pragma once
#include "cJSON.h"
#define A2UI_MAX_MESSAGE 8192
#define A2UI_MAX_COMPONENTS 24
#define A2UI_CATALOG "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json"

typedef struct {
    char id[65];
    cJSON *components;
    cJSON *data;
} a2ui_surface_t;

void a2ui_surface_clear(a2ui_surface_t *surface);
// NULL on success; static error description on failure.
const char *a2ui_surface_apply(a2ui_surface_t *surface, const char *json);
const cJSON *a2ui_component(const a2ui_surface_t *surface, const char *id);
const cJSON *a2ui_resolve(const a2ui_surface_t *surface, const cJSON *value);
cJSON *a2ui_action(const a2ui_surface_t *surface, const char *component_id);
