# A2UI ESP

A native, agent-driven interface for ESP32 displays. The project interprets a
bounded subset of Google's [A2UI v1.0](https://a2ui.org/specification/v1.0-a2ui/)
messages and renders them as LVGL widgets. A separate connector can translate
different agent backends into the same device protocol.

The first target is the **Waveshare ESP32-S3-Touch-AMOLED-1.75C** (466 x 466,
CO5300, 8 MB PSRAM, 32 MB flash).

## Native display previews

These 466 × 466 renders use the same LVGL view implementation and fonts as the firmware.

<p align="center">
  <img src="docs/images/idle.png" width="30%" alt="Animated orbital standby screen">
  <img src="docs/images/weather.png" width="30%" alt="Generated weather surface">
  <img src="docs/images/quiz.png" width="30%" alt="Interactive agent quiz">
</p>
<p align="center">
  <img src="docs/images/briefing.png" width="30%" alt="Morning briefing card">
  <img src="docs/images/completion.png" width="30%" alt="Agent completion summary">
  <img src="docs/images/pending.png" width="30%" alt="Waiting for agent after touch">
</p>

The black AMOLED shell has a restrained status indicator, a slow orbital standby
animation, readable typography, large controls and a scrollable circular safe
area. A touch locks the current actions until the connector updates the surface;
the selected action and status ring provide immediate feedback.

## Getting started

Install ESP-IDF 6.1 and activate its environment. With the board connected over USB:

    cd firmware
    idf.py set-target esp32s3
    idf.py build
    idf.py -p /dev/cu.usbmodemXXXX flash

The firmware starts with a local animated standby screen. The host can display A2UI surfaces
through newline-delimited JSON over the USB serial connection.

In a second terminal at the repository root:

    python3 -m venv .venv
    source .venv/bin/activate
    pip install -r connector/requirements.txt
    python connector/bridge.py --port /dev/cu.usbmodemXXXX

The sample weather surface contains clearly marked demo data. Touch Refresh to
send an action to the host, which updates the bound text. Close the IDF serial
monitor before starting the bridge.

### Generate a screen from a model

Use any reachable OpenAI-compatible chat-completions server that can return JSON.
For example, with an installed local Ollama model:

    python connector/bridge.py --port /dev/cu.usbmodemXXXX \
      --base-url http://localhost:11434/v1 --model YOUR_MODEL \
      --prompt "Create an interactive quiz about ESP32 microcontrollers"

For an authenticated provider, set the A2UI_API_KEY environment variable locally.
Each device action becomes input to the chosen model, which can return a new
screen. The connector currently supports model-generated interfaces and
conversational follow-up. External tools, permissions and agent session lifecycle
are future adapter work.

## Architecture

    Agent or model <--> host connector <--> firmware surface model <--> LVGL / touch

- A2UI describes UI structure, data and events. The ESP32 owns its appearance.
- The host keeps model credentials, conversation state and agent integrations.
- USB NDJSON is the first development transport. A paired authenticated WebSocket
  and voice integration are planned for autonomous use.
- The initial native component subset is Text, Icon, Column, Row, Card, Divider and
  Button. It supports initial surfaces, component replacement and flat data
  bindings, as well as action events. See [protocol profile](docs/protocol.md).
- [AG-UI](https://docs.ag-ui.com/concepts/architecture) is the planned event-stream adapter for backend-neutral agent lifecycle, tools and state. A2UI remains the UI description across transports.
- The connector architecture is inspired by [OpenCharm](https://www.opencharm.dev/#how).
  ACP and existing agent frameworks can be added as host-side adapters without
  changing native widgets.

## Project status

| Capability | Status |
| --- | --- |
| A2UI subset and atomic message validation | Implemented |
| Native LVGL renderer and USB transport | Builds with ESP-IDF 6.1 |
| Local sample and OpenAI-compatible bridge | Implemented |
| Full A2UI spec and catalog | Planned |
| AG-UI / ACP / Hermes / Codex / Claude Code adapters | Planned |
| Wi-Fi, push-to-talk, STT and TTS | Planned |
| Other boards and physical display validation | Planned |

This project implements an experimental embedded profile of A2UI. It does not
claim complete A2UI conformance or verified compatibility with every agent.
See [architecture and roadmap](docs/architecture.md).

## Native preview

The headless preview compiles the firmware renderer on your computer and writes
the same RGB565 framebuffer to an image. It also optionally activates a rendered
button to inspect the emitted action and pending UI state.

After ESP-IDF resolves the dependencies, run from the project root:

    cmake -S preview -B preview/build \
      -DLVGL_DIR="$(pwd)/firmware/managed_components/lvgl__lvgl" \
      -DCJSON_DIR="$(pwd)/firmware/managed_components/espressif__cjson/cJSON"
    cmake --build preview/build
    preview/build/a2ui_preview - idle.ppm
    preview/build/a2ui_preview examples/quiz.json quiz.ppm
    preview/build/a2ui_preview examples/quiz.json pending.ppm choice_b

You can also supply standalone LVGL 9.6 and cJSON source directories.

## Verification

Run the protocol and connector tests after the ESP-IDF dependencies have been
resolved:

    ./tests/run.sh

Set CJSON_DIR to an installed cJSON source directory containing cJSON.c and
cJSON.h to run host tests without ESP-IDF. The firmware should also be built
and tested on the physical board before claiming device support.

Initial verification used ESP-IDF 6.1.0, Waveshare BSP 3.0.0, LVGL 9.6.0 and cJSON 1.7.19 from the local component cache. The application image built successfully. The native preview rendered six inspected scenes and emitted the expected quiz action. Physical display, serial and live model interaction remain untested.
