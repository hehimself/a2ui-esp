#include "surface.h"
#include <ctype.h>
#include <stdbool.h>
#include <string.h>

#define GET(o, k) cJSON_GetObjectItemCaseSensitive(o, k)

static bool str(const cJSON *v, size_t max)
{
    return cJSON_IsString(v) && strlen(v->valuestring) <= max;
}

static bool eq(const cJSON *v, const char *s)
{
    return cJSON_IsString(v) && strcmp(v->valuestring, s) == 0;
}

static bool id_valid(const cJSON *v)
{
    if (!str(v, 64) || !*v->valuestring) return false;
    for (const unsigned char *p = (const unsigned char *)v->valuestring; *p; ++p)
        if (!isalnum(*p) && *p != '_') return false;
    return true;
}

static bool keys(const cJSON *obj, const char *allowed)
{
    if (!cJSON_IsObject(obj)) return false;
    const cJSON *item;
    cJSON_ArrayForEach(item, obj) {
        size_t len = strlen(item->string);
        const char *p = allowed;
        bool found = false;
        while (*p) {
            size_t n = strcspn(p, "|");
            if (n == len && strncmp(p, item->string, n) == 0) { found = true; break; }
            p += n + (p[n] == '|');
        }
        if (!found || GET(obj, item->string) != item) return false;
    }
    return true;
}

static bool path(const cJSON *v)
{
    return str(v, 65) && v->valuestring[0] == '/' && v->valuestring[1] &&
        !strpbrk(v->valuestring + 1, "/~");
}

static bool primitive(const cJSON *v)
{
    return str(v, 240) || cJSON_IsNumber(v) || cJSON_IsBool(v) || cJSON_IsNull(v);
}

static bool binding(const cJSON *v)
{
    return keys(v, "@path") && path(GET(v, "@path"));
}

const cJSON *a2ui_resolve(const a2ui_surface_t *s, const cJSON *v)
{
    return binding(v) ? GET(s->data, GET(v, "@path")->valuestring + 1) : v;
}

static bool data_valid(const cJSON *data)
{
    if (!cJSON_IsObject(data) || cJSON_GetArraySize(data) > 24) return false;
    const cJSON *item;
    cJSON_ArrayForEach(item, data)
        if (strlen(item->string) > 64 || !primitive(item) || GET(data, item->string) != item) return false;
    return true;
}

static bool event_valid(const cJSON *action)
{
    const cJSON *event = GET(action, "event"), *context = GET(event, "context");
    if (!keys(action, "event") || !keys(event, "name|context") || !id_valid(GET(event, "name"))) return false;
    if (!context) return true;
    if (!cJSON_IsObject(context) || cJSON_GetArraySize(context) > 8) return false;
    const cJSON *item;
    cJSON_ArrayForEach(item, context)
        if (strlen(item->string) > 64 || GET(context, item->string) != item || (!primitive(item) && !binding(item))) return false;
    return true;
}

static bool component_valid(const cJSON *c)
{
    if (!id_valid(GET(c, "id"))) return false;
    const cJSON *kind = GET(c, "component");
    if (eq(kind, "Text")) {
        const cJSON *text = GET(c, "text"), *variant = GET(c, "variant");
        return keys(c, "id|component|text|variant") && (str(text, 240) || binding(text)) &&
            (!variant || eq(variant, "caption") || eq(variant, "body"));
    }
    if (eq(kind, "Icon")) {
        const cJSON *name = GET(c, "name");
        return keys(c, "id|component|name") &&
            (binding(name) || eq(name, "check") || eq(name, "error") ||
             eq(name, "home") || eq(name, "warning") || eq(name, "mail") ||
             eq(name, "notifications") || eq(name, "play") ||
             eq(name, "pause") || eq(name, "settings") || eq(name, "refresh"));
    }
    if (eq(kind, "Column") || eq(kind, "Row")) {
        const cJSON *children = GET(c, "children");
        if (!keys(c, "id|component|children") || !cJSON_IsArray(children) || cJSON_GetArraySize(children) > 8) return false;
        const cJSON *child;
        cJSON_ArrayForEach(child, children) if (!id_valid(child)) return false;
        return true;
    }
    if (eq(kind, "Card")) return keys(c, "id|component|child") && id_valid(GET(c, "child"));
    if (eq(kind, "Divider")) return keys(c, "id|component");
    if (eq(kind, "Button")) {
        const cJSON *variant = GET(c, "variant");
        return keys(c, "id|component|child|action|variant") && id_valid(GET(c, "child")) &&
            event_valid(GET(c, "action")) && (!variant || eq(variant, "primary") || eq(variant, "borderless"));
    }
    return false;
}

static cJSON *find(const cJSON *components, const char *id)
{
    cJSON *item;
    cJSON_ArrayForEach(item, components) if (eq(GET(item, "id"), id)) return item;
    return NULL;
}

const cJSON *a2ui_component(const a2ui_surface_t *s, const char *id)
{
    return find(s->components, id);
}

// Unresolved references may arrive in a later message. Reject cycles and
// repeated references, even in components that have not yet been mounted.
static bool visit(const a2ui_surface_t *s, const char *id, const cJSON **seen, int *count, unsigned depth)
{
    const cJSON *c = a2ui_component(s, id);
    if (!c) return true;
    if (depth > 6 || *count >= A2UI_MAX_COMPONENTS) return false;
    for (int i = 0; i < *count; i++) if (seen[i] == c) return false;
    seen[(*count)++] = c;
    const cJSON *child = GET(c, "child");
    if (child) {
        const cJSON *target = a2ui_component(s, child->valuestring);
        if (target && eq(GET(c, "component"), "Button") && !eq(GET(target, "component"), "Text")) return false;
        return visit(s, child->valuestring, seen, count, depth + 1);
    }
    cJSON_ArrayForEach(child, GET(c, "children"))
        if (!visit(s, child->valuestring, seen, count, depth + 1)) return false;
    return true;
}

static bool tree_valid(const a2ui_surface_t *s)
{
    const cJSON *c;
    cJSON_ArrayForEach(c, s->components) {
        const cJSON *seen[A2UI_MAX_COMPONENTS];
        int count = 0;
        if (!visit(s, GET(c, "id")->valuestring, seen, &count, 0)) return false;
    }
    return true;
}

static bool merge(a2ui_surface_t *s, const cJSON *updates)
{
    if (!cJSON_IsArray(updates) || cJSON_GetArraySize(updates) > A2UI_MAX_COMPONENTS) return false;
    const cJSON *item;
    cJSON_ArrayForEach(item, updates) {
        if (!component_valid(item)) return false;
        const char *id = GET(item, "id")->valuestring;
        if (find(updates, id) != item) return false;
        cJSON *old = find(s->components, id), *copy = cJSON_Duplicate(item, true);
        if (!copy) return false;
        if (old) cJSON_Delete(cJSON_DetachItemViaPointer(s->components, old));
        if (!cJSON_AddItemToArray(s->components, copy)) { cJSON_Delete(copy); return false; }
    }
    return cJSON_GetArraySize(s->components) <= A2UI_MAX_COMPONENTS && tree_valid(s);
}

void a2ui_surface_clear(a2ui_surface_t *s)
{
    cJSON_Delete(s->components);
    cJSON_Delete(s->data);
    memset(s, 0, sizeof(*s));
}

static bool bounded_json(const char *json)
{
    if (!json || strlen(json) > A2UI_MAX_MESSAGE) return false;
    unsigned depth = 0;
    bool inside = false, escaped = false;
    for (const char *p = json; *p; ++p) {
        if (inside) {
            if (escaped) { escaped = false; continue; }
            if (*p == '\\') escaped = true;
            else if (*p == '"') inside = false;
        } else if (*p == '"') inside = true;
        else if (*p == '{' || *p == '[') { if (++depth > 12) return false; }
        else if (*p == '}' || *p == ']') { if (depth == 0) return false; --depth; }
    }
    return !inside && depth == 0;
}

const char *a2ui_surface_apply(a2ui_surface_t *s, const char *json)
{
    if (!bounded_json(json)) return "Message size or nesting exceeds limit";
    cJSON *message = cJSON_ParseWithOpts(json, NULL, true);
    if (!keys(message, "version|createSurface|updateComponents|updateDataModel|deleteSurface") ||
        !eq(GET(message, "version"), "1.0") || cJSON_GetArraySize(message) != 2) {
        cJSON_Delete(message);
        return "Unsupported message envelope";
    }
    const cJSON *body = GET(message, "createSurface");
    bool create = body != NULL;
    if (!body) body = GET(message, "updateComponents");
    if (!body) body = GET(message, "updateDataModel");
    if (!body) body = GET(message, "deleteSurface");
    const cJSON *id = GET(body, "surfaceId");
    const char *error = "Invalid or unsupported surface update";
    a2ui_surface_t next = {0};
    if (!id_valid(id)) goto done;
    if (body == GET(message, "deleteSurface")) {
        if (!keys(body, "surfaceId")) goto done;
        if (strcmp(s->id, id->valuestring) == 0) a2ui_surface_clear(s);
        error = NULL;
        goto done;
    }
    if (create ? *s->id != '\0' : strcmp(s->id, id->valuestring) != 0) goto done;
    strcpy(next.id, id->valuestring);
    next.components = create ? cJSON_CreateArray() : cJSON_Duplicate(s->components, true);
    next.data = create ? cJSON_CreateObject() : cJSON_Duplicate(s->data, true);
    if (!next.components || !next.data) goto done;
    if (create) {
        const cJSON *data = GET(body, "dataModel"), *components = GET(body, "components");
        if (!keys(body, "surfaceId|catalogId|components|dataModel") || !eq(GET(body, "catalogId"), A2UI_CATALOG)) goto done;
        if (data) {
            if (!data_valid(data)) goto done;
            cJSON_Delete(next.data);
            next.data = cJSON_Duplicate(data, true);
            if (!next.data) goto done;
        }
        if (components && !merge(&next, components)) goto done;
    } else if (body == GET(message, "updateComponents")) {
        if (!keys(body, "surfaceId|components") || !merge(&next, GET(body, "components"))) goto done;
    } else {
        const cJSON *p = GET(body, "path"), *value = GET(body, "value");
        if (!keys(body, "surfaceId|path|value") || !value) goto done;
        if (!p || eq(p, "/")) {
            if (!data_valid(value)) goto done;
            cJSON_Delete(next.data);
            next.data = cJSON_Duplicate(value, true);
            if (!next.data) goto done;
        } else {
            if (!path(p) || !primitive(value)) goto done;
            const char *key = p->valuestring + 1;
            cJSON_DeleteItemFromObjectCaseSensitive(next.data, key);
            if (!cJSON_IsNull(value)) {
                cJSON *copy = cJSON_Duplicate(value, true);
                if (!copy || !cJSON_AddItemToObject(next.data, key, copy)) { cJSON_Delete(copy); goto done; }
            }
            if (!data_valid(next.data)) goto done;
        }
    }
    char *components = cJSON_PrintUnformatted(next.components), *data = cJSON_PrintUnformatted(next.data);
    bool fits = components && data && strlen(components) + strlen(data) <= A2UI_MAX_MESSAGE;
    cJSON_free(components);
    cJSON_free(data);
    if (!fits) goto done;
    a2ui_surface_clear(s);
    *s = next;
    memset(&next, 0, sizeof(next));
    error = NULL;
done:
    a2ui_surface_clear(&next);
    cJSON_Delete(message);
    return error;
}

cJSON *a2ui_action(const a2ui_surface_t *s, const char *id)
{
    const cJSON *c = a2ui_component(s, id), *event = GET(GET(c, "action"), "event");
    if (!eq(GET(c, "component"), "Button") || !event) return NULL;
    cJSON *action = cJSON_CreateObject();
    if (!action) return NULL;
    if (!cJSON_AddStringToObject(action, "name", GET(event, "name")->valuestring) ||
        !cJSON_AddStringToObject(action, "surfaceId", s->id) || !cJSON_AddStringToObject(action, "sourceComponentId", id)) goto fail;
    cJSON *context = cJSON_AddObjectToObject(action, "context");
    if (!context) goto fail;
    const cJSON *item;
    cJSON_ArrayForEach(item, GET(event, "context")) {
        const cJSON *value = a2ui_resolve(s, item);
        if (!primitive(value)) goto fail;
        cJSON *copy = cJSON_Duplicate(value, true);
        if (!copy || !cJSON_AddItemToObject(context, item->string, copy)) { cJSON_Delete(copy); goto fail; }
    }
    return action;
fail:
    cJSON_Delete(action);
    return NULL;
}
