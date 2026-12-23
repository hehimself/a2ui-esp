#include "view.h"
#include <string.h>

#define GET(o,k) cJSON_GetObjectItemCaseSensitive(o,k)

enum {
    INK = 0xfff5e9,
    MUTED = 0xa2b0bc,
    ACCENT = 0xffb36b,
    DARK_INK = 0x231509,
    PANEL = 0x161e26,
    CONTROL = 0x202c37,
    BORDER = 0x303e48,
    RIM = 0x1f292f,
};

static const char *field(const cJSON *object, const char *key)
{
    const cJSON *value = GET(object, key);
    return cJSON_IsString(value) ? value->valuestring : "";
}

static lv_obj_t *box(lv_obj_t *parent)
{
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_set_scrollable(obj, false);
    return obj;
}

static lv_obj_t *text_label(lv_obj_t *parent, const char *text, const lv_font_t *font,
                            uint32_t color)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_obj_remove_style_all(label);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_line_space(label, 3, 0);
    lv_obj_set_width(label, lv_pct(100));
    lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
    lv_label_set_text(label, text);
    return label;
}

static lv_obj_t *ring(lv_obj_t *parent, int diameter, int width, uint32_t color)
{
    lv_obj_t *obj = box(parent);
    lv_obj_set_size(obj, diameter, diameter);
    lv_obj_set_style_radius(obj, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(obj, width, 0);
    lv_obj_set_style_border_color(obj, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_TRANSP, 0);
    lv_obj_set_clickable(obj, false);
    return obj;
}

static void pulse_dot(void *object, int32_t opacity)
{
    lv_obj_set_style_bg_opa(object, (lv_opa_t)opacity, 0);
}

static void set_status(a2ui_view_t *view)
{
    const char *text = view->pending ? "Waiting for agent" :
                       *view->surface->id ? "Agent interface" : "Standby";
    lv_label_set_text(view->status, text);
    lv_obj_set_style_bg_color(view->status_dot,
        lv_color_hex(view->pending ? ACCENT : *view->surface->id ? 0x8cddcb : MUTED), 0);
    lv_obj_set_style_border_color(view->rim,
        lv_color_hex(view->pending ? 0x9b6036 : RIM), 0);
    lv_anim_delete(view->status_dot, pulse_dot);
    pulse_dot(view->status_dot, LV_OPA_COVER);
    if (view->pending) {
        lv_anim_t animation;
        lv_anim_init(&animation);
        lv_anim_set_var(&animation, view->status_dot);
        lv_anim_set_exec_cb(&animation, pulse_dot);
        lv_anim_set_values(&animation, LV_OPA_COVER, LV_OPA_30);
        lv_anim_set_duration(&animation, 750);
        lv_anim_set_reverse_duration(&animation, 750);
        lv_anim_set_repeat_count(&animation, LV_ANIM_REPEAT_INFINITE);
        lv_anim_start(&animation);
    }
}

static void disable_actions(lv_obj_t *obj)
{
    if (lv_obj_get_user_data(obj)) lv_obj_add_state(obj, LV_STATE_DISABLED);
    uint32_t count = lv_obj_get_child_count(obj);
    for (uint32_t i = 0; i < count; ++i) disable_actions(lv_obj_get_child(obj, i));
}

static void clicked(lv_event_t *event)
{
    a2ui_view_t *view = lv_event_get_user_data(event);
    if (view->pending) return;
    lv_obj_t *button = lv_event_get_target_obj(event);
    const cJSON *component = lv_obj_get_user_data(button);
    cJSON *action = a2ui_action(view->surface, field(component, "id"));
    if (!action) return;
    if (view->send_action && view->send_action(action, view->context)) {
        view->pending = true;
        disable_actions(view->viewport);
        lv_obj_set_style_border_color(button, lv_color_hex(ACCENT), LV_STATE_DISABLED);
        set_status(view);
    } else cJSON_Delete(action);
}

static lv_obj_t *layout(lv_obj_t *parent, bool row, bool card)
{
    lv_obj_t *obj = box(parent);
    lv_obj_set_size(obj, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(obj, row ? LV_FLEX_FLOW_ROW : LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(obj, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(obj, card ? 14 : 0, 0);
    lv_obj_set_style_pad_gap(obj, row ? 8 : 10, 0);
    if (card) {
        lv_obj_set_style_radius(obj, 24, 0);
        lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(obj, lv_color_hex(PANEL), 0);
        lv_obj_set_style_border_color(obj, lv_color_hex(BORDER), 0);
        lv_obj_set_style_border_width(obj, 1, 0);
    }
    return obj;
}

static lv_obj_t *render(a2ui_view_t *view, lv_obj_t *parent, const char *id);

static lv_obj_t *render_button(a2ui_view_t *view, lv_obj_t *parent, const cJSON *component)
{
    lv_obj_t *button = lv_button_create(parent);
    lv_obj_remove_style_all(button);
    lv_obj_set_size(button, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_style_min_height(button, 58, 0);
    lv_obj_set_style_pad_ver(button, 13, 0);
    lv_obj_set_style_pad_hor(button, 14, 0);
    lv_obj_set_style_radius(button, 29, 0);
    lv_obj_set_style_border_width(button, 1, 0);
    lv_obj_set_style_bg_opa(button, LV_OPA_COVER, 0);
    bool primary = strcmp(field(component, "variant"), "primary") == 0;
    bool borderless = strcmp(field(component, "variant"), "borderless") == 0;
    lv_obj_set_style_bg_color(button, lv_color_hex(primary ? ACCENT : CONTROL), 0);
    lv_obj_set_style_border_color(button, lv_color_hex(primary ? ACCENT : BORDER), 0);
    if (borderless) {
        lv_obj_set_style_bg_opa(button, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_opa(button, LV_OPA_TRANSP, 0);
    }
    lv_obj_set_style_bg_color(button, lv_color_hex(primary ? 0xffd0a6 : 0x364651), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(button, LV_OPA_70, LV_STATE_DISABLED);
    lv_obj_set_flex_flow(button, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(button, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    const cJSON *child = a2ui_component(view->surface, field(component, "child"));
    const cJSON *label = a2ui_resolve(view->surface, GET(child, "text"));
    text_label(button, cJSON_IsString(label) ? label->valuestring : "...",
               &lv_font_montserrat_20, primary ? DARK_INK : borderless ? ACCENT : INK);
    // Render a disabled control while references are missing.
    cJSON *action = a2ui_action(view->surface, field(component, "id"));
    if (cJSON_IsString(label) && action) {
        lv_obj_set_user_data(button, (void *)component);
        lv_obj_add_event_cb(button, clicked, LV_EVENT_CLICKED, view);
    } else lv_obj_add_state(button, LV_STATE_DISABLED);
    cJSON_Delete(action);
    return button;
}

static lv_obj_t *render_icon(a2ui_view_t *view, lv_obj_t *parent, const cJSON *component)
{
    const cJSON *name = a2ui_resolve(view->surface, GET(component, "name"));
    const char *value = cJSON_IsString(name) ? name->valuestring : "";
    const char *glyph = "?";
    uint32_t color = ACCENT;
    if (strcmp(value, "check") == 0) { glyph = LV_SYMBOL_OK; color = 0x8cddcb; }
    else if (strcmp(value, "error") == 0) glyph = LV_SYMBOL_WARNING;
    else if (strcmp(value, "home") == 0) glyph = LV_SYMBOL_HOME;
    else if (strcmp(value, "warning") == 0) glyph = LV_SYMBOL_WARNING;
    else if (strcmp(value, "mail") == 0) glyph = LV_SYMBOL_ENVELOPE;
    else if (strcmp(value, "notifications") == 0) glyph = LV_SYMBOL_BELL;
    else if (strcmp(value, "play") == 0) glyph = LV_SYMBOL_PLAY;
    else if (strcmp(value, "pause") == 0) glyph = LV_SYMBOL_PAUSE;
    else if (strcmp(value, "settings") == 0) glyph = LV_SYMBOL_SETTINGS;
    else if (strcmp(value, "refresh") == 0) glyph = LV_SYMBOL_REFRESH;
    lv_obj_t *icon = box(parent);
    lv_obj_set_size(icon, 64, 64);
    lv_obj_set_style_radius(icon, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(icon, 1, 0);
    lv_obj_set_style_border_color(icon, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(icon, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(icon, lv_color_hex(PANEL), 0);
    lv_obj_center(text_label(icon, glyph, &lv_font_montserrat_28, color));
    return icon;
}

static lv_obj_t *render(a2ui_view_t *view, lv_obj_t *parent, const char *id)
{
    const cJSON *component = a2ui_component(view->surface, id);
    if (!component) return text_label(parent, "...", &lv_font_montserrat_16, MUTED);
    const char *kind = field(component, "component");
    if (strcmp(kind, "Text") == 0) {
        const cJSON *value = a2ui_resolve(view->surface, GET(component, "text"));
        const char *text = cJSON_IsString(value) ? value->valuestring : "...";
        bool caption = strcmp(field(component, "variant"), "caption") == 0;
        if (strncmp(text, "# ", 2) == 0)
            return text_label(parent, text + 2, &lv_font_montserrat_40, INK);
        if (strncmp(text, "## ", 3) == 0)
            return text_label(parent, text + 3, &lv_font_montserrat_28, INK);
        return text_label(parent, text, caption ? &lv_font_montserrat_16 :
                          &lv_font_montserrat_20, caption ? MUTED : INK);
    }
    if (strcmp(kind, "Icon") == 0) return render_icon(view, parent, component);
    if (strcmp(kind, "Button") == 0) return render_button(view, parent, component);
    if (strcmp(kind, "Divider") == 0) {
        lv_obj_t *line = box(parent);
        lv_obj_set_size(line, lv_pct(100), 1);
        lv_obj_set_style_bg_opa(line, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(line, lv_color_hex(BORDER), 0);
        return line;
    }
    bool row = strcmp(kind, "Row") == 0;
    lv_obj_t *obj = layout(parent, row, strcmp(kind, "Card") == 0);
    const cJSON *child = GET(component, "child");
    if (child) render(view, obj, child->valuestring);
    cJSON_ArrayForEach(child, GET(component, "children")) {
        lv_obj_t *widget = render(view, obj, child->valuestring);
        if (row) {
            lv_obj_set_width(widget, 0);
            lv_obj_set_flex_grow(widget, 1);
        }
    }
    return obj;
}

static void move_satellite(void *object, int32_t angle)
{
    const int center = 60;
    const int radius = 51;
    lv_obj_set_pos(object,
        center + radius * lv_trigo_cos(angle) / LV_TRIGO_SIN_MAX,
        center + radius * lv_trigo_sin(angle) / LV_TRIGO_SIN_MAX);
}

static lv_obj_t *idle(a2ui_view_t *view)
{
    lv_obj_t *root = layout(view->viewport, false, false);
    lv_obj_set_style_pad_gap(root, 12, 0);

    // A compact orbital mark, rendered using native LVGL primitives.
    lv_obj_t *mark = box(root);
    lv_obj_set_size(mark, 130, 130);
    lv_obj_center(ring(mark, 126, 1, 0x3e3027));
    lv_obj_center(ring(mark, 102, 2, 0x98633e));
    lv_obj_center(ring(mark, 78, 3, ACCENT));
    lv_obj_t *core = box(mark);
    lv_obj_set_size(core, 44, 44);
    lv_obj_center(core);
    lv_obj_set_style_radius(core, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(core, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(core, lv_color_hex(ACCENT), 0);
    lv_obj_set_style_bg_grad_color(core, lv_color_hex(0xea7540), 0);
    lv_obj_set_style_bg_grad_dir(core, LV_GRAD_DIR_VER, 0);
    lv_obj_t *satellite = box(mark);
    lv_obj_set_size(satellite, 10, 10);
    lv_obj_set_style_radius(satellite, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(satellite, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(satellite, lv_color_hex(INK), 0);
    lv_anim_t orbit;
    lv_anim_init(&orbit);
    lv_anim_set_var(&orbit, satellite);
    lv_anim_set_exec_cb(&orbit, move_satellite);
    lv_anim_set_values(&orbit, -45, 315);
    lv_anim_set_duration(&orbit, 12000);
    lv_anim_set_repeat_count(&orbit, LV_ANIM_REPEAT_INFINITE);
    lv_anim_start(&orbit);

    text_label(root, "A2UI ESP", &lv_font_montserrat_32, INK);
    text_label(root, "Connect your agent over USB.", &lv_font_montserrat_20, MUTED);
    return root;
}

void a2ui_view_refresh(a2ui_view_t *view)
{
    lv_obj_clean(view->viewport);
    view->pending = false;
    lv_obj_t *root = *view->surface->id ? render(view, view->viewport, "root") : idle(view);
    lv_obj_update_layout(view->viewport);
    int available = lv_obj_get_content_height(view->viewport);
    int height = lv_obj_get_height(root);
    bool scroll = height > available;
    lv_obj_set_y(root, scroll ? 0 : (available - height) / 2);
    lv_obj_scroll_to_y(view->viewport, 0, LV_ANIM_OFF);
    lv_label_set_text(view->footer, scroll ? "Swipe for more" : "");
    set_status(view);
}

void a2ui_view_init(a2ui_view_t *view, lv_obj_t *screen,
                    const a2ui_surface_t *surface,
                    a2ui_send_action_t send_action, void *context)
{
    *view = (a2ui_view_t){.surface = surface, .screen = screen,
                         .send_action = send_action, .context = context};
    lv_obj_set_style_bg_color(screen, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_set_scrollable(screen, false);
    view->rim = ring(screen, 452, 2, RIM);
    lv_obj_center(view->rim);

    lv_obj_t *status_pill = box(screen);
    lv_obj_set_size(status_pill, LV_SIZE_CONTENT, 34);
    lv_obj_align(status_pill, LV_ALIGN_TOP_MID, 0, 31);
    lv_obj_set_flex_flow(status_pill, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(status_pill, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_hor(status_pill, 12, 0);
    lv_obj_set_style_pad_column(status_pill, 7, 0);
    lv_obj_set_style_radius(status_pill, 17, 0);
    lv_obj_set_style_bg_opa(status_pill, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(status_pill, lv_color_hex(PANEL), 0);
    view->status_dot = box(status_pill);
    lv_obj_set_size(view->status_dot, 8, 8);
    lv_obj_set_style_radius(view->status_dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(view->status_dot, LV_OPA_COVER, 0);
    view->status = text_label(status_pill, "", &lv_font_montserrat_16, MUTED);
    lv_obj_set_width(view->status, LV_SIZE_CONTENT);

    view->viewport = box(screen);
    lv_obj_set_size(view->viewport, 320, 314);
    lv_obj_align(view->viewport, LV_ALIGN_TOP_MID, 0, 78);
    lv_obj_set_scrollable(view->viewport, true);
    lv_obj_set_scroll_dir(view->viewport, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(view->viewport, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_style_bg_color(view->viewport, lv_color_hex(ACCENT), LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(view->viewport, LV_OPA_80, LV_PART_SCROLLBAR);
    lv_obj_set_style_width(view->viewport, 3, LV_PART_SCROLLBAR);
    lv_obj_set_style_radius(view->viewport, 4, LV_PART_SCROLLBAR);

    view->footer = text_label(screen, "", &lv_font_montserrat_16, MUTED);
    lv_obj_set_width(view->footer, 208);
    lv_obj_align(view->footer, LV_ALIGN_BOTTOM_MID, 0, -31);
    a2ui_view_refresh(view);
}
