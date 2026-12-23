#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "view.h"

#define SIZE 466
static uint16_t frame[SIZE * SIZE];

static void flush(lv_display_t *display, const lv_area_t *area, uint8_t *pixels)
{
    (void)area;
    (void)pixels;
    lv_display_flush_ready(display);
}

static bool write_image(const char *path)
{
    FILE *file = fopen(path, "wb");
    if (!file) return false;
    fprintf(file, "P6\n%d %d\n255\n", SIZE, SIZE);
    for (int y = 0; y < SIZE; y++) {
        for (int x = 0; x < SIZE; x++) {
            uint16_t pixel = frame[y * SIZE + x];
            int dx = x - SIZE / 2, dy = y - SIZE / 2;
            if (dx * dx + dy * dy > SIZE * SIZE / 4) pixel = 0;
            unsigned char rgb[3] = {
                ((pixel >> 11) & 31) * 255 / 31,
                ((pixel >> 5) & 63) * 255 / 63,
                (pixel & 31) * 255 / 31,
            };
            fwrite(rgb, sizeof(rgb), 1, file);
        }
    }
    return fclose(file) == 0;
}

static bool capture_action(cJSON *action, void *context)
{
    (void)context;
    char *json = cJSON_PrintUnformatted(action);
    if (!json) return false;
    puts(json);
    cJSON_free(json);
    cJSON_Delete(action);
    return true;
}

static lv_obj_t *find_button(lv_obj_t *obj, const cJSON *component)
{
    if (component && lv_obj_get_user_data(obj) == component) return obj;
    uint32_t count = lv_obj_get_child_count(obj);
    for (uint32_t i = 0; i < count; ++i) {
        lv_obj_t *match = find_button(lv_obj_get_child(obj, i), component);
        if (match) return match;
    }
    return NULL;
}

int main(int argc, char **argv)
{
    if (argc != 3 && argc != 4) {
        fprintf(stderr, "Usage: %s <surface.json or -> <output.ppm> [button-id]\n", argv[0]);
        return 2;
    }
    a2ui_surface_t surface = {0};
    if (argv[1][0] != '-') {
        char json[A2UI_MAX_MESSAGE + 2] = {0};
        FILE *file = fopen(argv[1], "rb");
        if (!file) return 1;
        size_t length = fread(json, 1, sizeof(json) - 1, file);
        fclose(file);
        if (length > A2UI_MAX_MESSAGE) return 1;
        const char *error = a2ui_surface_apply(&surface, json);
        if (error) {
            fprintf(stderr, "%s\n", error);
            return 1;
        }
    }
    lv_init();
    lv_display_t *display = lv_display_create(SIZE, SIZE);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, frame, NULL, sizeof(frame), LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(display, flush);
    a2ui_view_t view;
    a2ui_view_init(&view, lv_screen_active(), &surface, capture_action, NULL);
    if (argc == 4) {
        lv_obj_t *button = find_button(lv_screen_active(), a2ui_component(&surface, argv[3]));
        if (!button) {
            fprintf(stderr, "Button not found: %s\n", argv[3]);
            return 1;
        }
        lv_obj_send_event(button, LV_EVENT_CLICKED, NULL);
        if (!view.pending) {
            fprintf(stderr, "Button did not emit an action\n");
            return 1;
        }
    }
    lv_refr_now(display);
    bool written = write_image(argv[2]);
    lv_deinit();
    a2ui_surface_clear(&surface);
    return written ? 0 : 1;
}
