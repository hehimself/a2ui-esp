#pragma once

#include <stdbool.h>
#include "lvgl.h"
#include "surface.h"

// A callback owns the action only when it accepts delivery.
typedef bool (*a2ui_send_action_t)(cJSON *action, void *context);

typedef struct {
    const a2ui_surface_t *surface;
    lv_obj_t *screen;
    lv_obj_t *viewport;
    lv_obj_t *status;
    lv_obj_t *status_dot;
    lv_obj_t *footer;
    lv_obj_t *rim;
    a2ui_send_action_t send_action;
    void *context;
    bool pending;
} a2ui_view_t;

void a2ui_view_init(a2ui_view_t *view, lv_obj_t *screen,
                    const a2ui_surface_t *surface,
                    a2ui_send_action_t send_action, void *context);
void a2ui_view_refresh(a2ui_view_t *view);
