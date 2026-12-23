#include <stdio.h>
#include <string.h>
#include "bsp/esp32_s3_touch_amoled_1_75c.h"
#include "bsp/display.h"
#include "driver/usb_serial_jtag.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "surface.h"
#include "lvgl.h"

#include "view.h"

static a2ui_surface_t surface;
static a2ui_view_t view;
static QueueHandle_t actions;
static char input[A2UI_MAX_MESSAGE + 1];

static bool send_action(cJSON *action, void *context)
{
    (void)context;
    char *json = cJSON_PrintUnformatted(action);
    if (!json) return false;
    if (xQueueSend(actions, &json, 0) != pdTRUE) {
        cJSON_free(json);
        return false;
    }
    cJSON_Delete(action);
    return true;
}

static void receive(const char *json)
{
    if (bsp_display_lock(1000) != ESP_OK) {
        puts("A2UI_ERROR: display busy");
        return;
    }
    const char *error = a2ui_surface_apply(&surface, json);
    if (!error) a2ui_view_refresh(&view);
    bsp_display_unlock();
    if (error) printf("A2UI_ERROR: %s\n", error);
    else puts("A2UI_OK");
}

void app_main(void)
{
    actions = xQueueCreate(8, sizeof(char *));
    ESP_ERROR_CHECK(actions ? ESP_OK : ESP_ERR_NO_MEM);
    lv_display_t *display = bsp_display_start();
    ESP_ERROR_CHECK(display ? ESP_OK : ESP_FAIL);
    ESP_ERROR_CHECK(bsp_display_brightness_set(65));
    ESP_ERROR_CHECK(bsp_display_lock(1000));
    a2ui_view_init(&view, lv_screen_active(), &surface, send_action, NULL);
    bsp_display_unlock();
    usb_serial_jtag_driver_config_t usb = {.rx_buffer_size = 2048, .tx_buffer_size = 2048};
    ESP_ERROR_CHECK(usb_serial_jtag_driver_install(&usb));
    puts("A2UI_READY");
    size_t length = 0;
    bool overflow = false;
    while (true) {
        char *action;
        while (xQueueReceive(actions, &action, 0) == pdTRUE) {
            printf("A2UI_ACTION:%s\n", action);
            cJSON_free(action);
        }
        char bytes[128];
        int n = usb_serial_jtag_read_bytes(bytes, sizeof(bytes), pdMS_TO_TICKS(50));
        for (int i = 0; i < n; i++) {
            if (bytes[i] == '\n') {
                input[length] = '\0';
                if (overflow) puts("A2UI_ERROR: oversized or invalid line");
                else if (length) receive(input);
                length = 0;
                overflow = false;
            } else if (bytes[i] != '\r') {
                if (length == A2UI_MAX_MESSAGE || bytes[i] == '\0') overflow = true;
                else if (!overflow) input[length++] = bytes[i];
            }
        }
        fflush(stdout);
    }
}
