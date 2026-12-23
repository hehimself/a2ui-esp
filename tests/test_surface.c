#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "surface.h"

int main(void)
{
    a2ui_surface_t s = {0};
    char fixture[A2UI_MAX_MESSAGE + 1] = {0};
    FILE *f = fopen("examples/weather.json", "r");
    assert(f);
    size_t read = fread(fixture, 1, sizeof(fixture) - 1, f);
    fclose(f);
    assert(read > 0);
    assert(!a2ui_surface_apply(&s, fixture));
    assert(strcmp(s.id, "main") == 0);
    assert(a2ui_surface_apply(&s, fixture)); // duplicate create
    assert(!a2ui_surface_apply(&s,
        "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"main\",\"path\":\"/temperature\",\"value\":\"# 9 C\"}}"));
    const cJSON *temperature = a2ui_component(&s, "temperature");
    const cJSON *value = a2ui_resolve(&s, cJSON_GetObjectItemCaseSensitive(temperature, "text"));
    assert(strcmp(value->valuestring, "# 9 C") == 0);
    assert(a2ui_surface_apply(&s,
        "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"main\",\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"root\"]}]}}"));
    assert(a2ui_component(&s, "temperature"));
    assert(!a2ui_surface_apply(&s,
        "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"main\",\"components\":[{\"id\":\"icon\",\"component\":\"Icon\",\"name\":\"check\"}]}}"));
    assert(a2ui_component(&s, "icon"));
    assert(a2ui_surface_apply(&s,
        "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"main\",\"components\":[{\"id\":\"bad_icon\",\"component\":\"Icon\",\"name\":\"unknown\"}]}}"));

    assert(a2ui_surface_apply(&s,
        "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"main\",\"components\":[{\"id\":\"bad\",\"component\":\"Button\",\"child\":\"refresh_label\",\"action\":{\"event\":{\"name\":\"execute\"}},\"@checks\":[]}]}}"));
    assert(!a2ui_component(&s, "bad"));
    cJSON *action = a2ui_action(&s, "refresh");
    assert(action);
    assert(strcmp(cJSON_GetObjectItemCaseSensitive(action, "name")->valuestring, "refresh") == 0);
    cJSON_Delete(action);
    assert(!a2ui_surface_apply(&s, "{\"version\":\"1.0\",\"deleteSurface\":{\"surfaceId\":\"main\"}}"));
    assert(!*s.id);
    assert(!a2ui_surface_apply(&s, fixture));
    a2ui_surface_clear(&s);
    puts("A2UI surface tests passed");
}
