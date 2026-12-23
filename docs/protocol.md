# Embedded protocol profile

A2UI v1.0 wire format as documented in the
[official specification](https://a2ui.org/specification/v1.0-a2ui/).
The current implementation uses a restricted subset of the basic catalog
identified by https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json.

| Message | Supported |
| --- | --- |
| createSurface | Single active surface, required catalog ID, optional inline components and dataModel |
| updateComponents | Add or replace full definitions by component ID |
| updateDataModel | Replace the flat root object or update/delete a single /key |
| deleteSurface | Remove the active surface |
| action | Touch event with resolved primitive context, timestamp added by host |

Example inputs are available in the examples directory. The
root component ID is root. Missing children and text bindings display a
placeholder as messages arrive. Buttons require a resolved Text child and
resolved action context.

The host sends one compact JSON object followed by a newline. Firmware replies
with A2UI_OK or A2UI_ERROR and emits A2UI_ACTION: followed by a JSON action body.
This USB transport framing is local to the project. The connector adds version
and a UTC timestamp to build the standard A2UI action envelope.

## Resource limits

- 8 KiB per input message and aggregate retained components plus data.
- 24 components, 8 children per layout, maximum component depth of 6.
- ASCII alphanumeric/underscore IDs of up to 64 bytes.
- Flat model of up to 24 scalar values. Text is capped at 240 UTF-8 bytes.
- Up to eight scalar context entries per action. Flat /key bindings use @path.
- One active surface. Always delete it before creating another.

Text supports literal strings, flat string bindings, caption/body styling, a
large heading (# prefix) or compact heading (## prefix). Icon supports check,
error, warning, home, mail, notifications, play, pause, settings and refresh
as literal names or flat bindings. Column, Row, Card, Button and Divider use
fixed LVGL styles. Buttons support primary, default and borderless styles.
The renderer owns the theme and screen-safe layout. It uses a single in-flight
touch interaction and restores controls on the next accepted surface update.

Unsupported properties, catalogs, component types, function calls, renderer-side
checks and nested state are rejected. The project implements a restricted profile
and does not advertise complete support for the basic catalog.

Each message is validated against a copy of the active surface. Invalid messages
preserve the previous model. Rendering runs under the Waveshare BSP display
lock. Touch callbacks send bounded events to the host, which owns any actual
agent operation.

For a live network transport, add pairing, session ownership, ordered updates,
bounded retries and reliable action acknowledgement. Sensitive agent approvals
need dedicated trusted controls and a backend-issued request identity.
