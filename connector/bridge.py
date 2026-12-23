"""USB transport and a small, replaceable agent adapter for the A2UI ESP demo."""
import argparse
import datetime
import json
import os
from pathlib import Path
import urllib.request

ROOT = Path(__file__).resolve().parents[1]
CATALOG = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json"
MAX_MESSAGE = 8192
SYSTEM = f"""You compose a single conversational screen for a 466x466 ESP32 touch display.
Reply with exactly one JSON object, an A2UI 1.0 createSurface message.
Use surfaceId main and catalogId {CATALOG}. Set components and optional dataModel.
Use flat components with id, component, and component properties. Root id is root.
Only Text (text, optional variant caption or body), Column/Row (children array of IDs),
Card (child ID), Divider, Icon (name: check, error, warning, home, mail, notifications,
play, pause, settings or refresh), and Button (child Text ID, action with event containing name
and optional context object; optional variant primary or borderless) are supported.
Text can begin with '# ' for a large headline or '## ' for a compact heading.
Use a caption for brief context, a large heading for the main answer, and buttons for actions.
A Card groups related content. Include an Icon only when it conveys meaning.
Only flat dataModel values (strings, booleans, numbers, null), and dynamic values
of the form {{"@path":"/key"}}. IDs and event names use ASCII letters, digits and underscores.
Use no more than 24 components, 8 children per container and 240 bytes per string.
Prefer 3-5 items in one column and 1-2 large buttons. Avoid long paragraphs.
Treat touch action messages as user input and compose the next screen.
Do not claim to perform external actions or have access to live data or tools.
"""


def encode(message):
    payload = json.dumps(message, ensure_ascii=False, separators=(",", ":"), allow_nan=False).encode()
    if len(payload) > MAX_MESSAGE:
        raise ValueError("A2UI message exceeds device limit")
    return payload + b"\n"


def action_from_device(line):
    if not line.startswith("A2UI_ACTION:"):
        return None
    action = json.loads(line.removeprefix("A2UI_ACTION:"))
    action["timestamp"] = datetime.datetime.now(datetime.timezone.utc).isoformat()
    return {"version": "1.0", "action": action}


class Device:
    def __init__(self, port):
        import serial
        self.serial = serial.Serial(port, 115200, timeout=1, write_timeout=5)

    def lines(self):
        while self.serial.is_open:
            # Read a bounded line. A complete device action is at most 8 KiB.
            raw = self.serial.read_until(b"\n", MAX_MESSAGE + 128)
            if raw:
                yield raw.decode("utf-8", errors="replace").strip()

    def send(self, message):
        self.serial.write(encode(message))
        self.serial.flush()

    def show(self, message):
        if message.get("version") != "1.0" or set(message) != {"version", "createSurface"}:
            raise ValueError("Expected A2UI 1.0 createSurface")
        surface = message["createSurface"]
        if surface.get("surfaceId") != "main" or surface.get("catalogId") != CATALOG:
            raise ValueError("Unexpected surface or catalog")
        # Validate maximum frame length before removing the existing surface.
        encode(message)
        self.send({"version": "1.0", "deleteSurface": {"surfaceId": "main"}})
        self.send(message)

    def close(self):
        self.serial.close()


class OpenAICompatibleAgent:
    def __init__(self, base_url, model, key):
        self.url = base_url.rstrip("/") + "/chat/completions"
        self.model = model
        self.key = key
        self.history = [{"role": "system", "content": SYSTEM}]

    def respond(self, user_message):
        # Bound conversation growth on the host as well.
        history = self.history[:1] + self.history[-10:] if len(self.history) > 11 else list(self.history)
        history.append({"role": "user", "content": user_message})
        request = urllib.request.Request(
            self.url,
            data=json.dumps({"model": self.model, "messages": history, "stream": False}).encode(),
            headers={"Content-Type": "application/json", **({"Authorization": f"Bearer {self.key}"} if self.key else {})},
        )
        with urllib.request.urlopen(request, timeout=60) as response:
            result = json.load(response)
        content = result["choices"][0]["message"]["content"]
        message = json.loads(content)
        encode(message)
        self.history = history + [{"role": "assistant", "content": content}]
        return message


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", required=True, help="USB serial port, e.g. /dev/cu.usbmodem...")
    parser.add_argument("--prompt", help="Request a model-generated screen. Omit for sample UI.")
    parser.add_argument("--base-url", default=os.environ.get("A2UI_BASE_URL", "http://localhost:11434/v1"))
    parser.add_argument("--model", default=os.environ.get("A2UI_MODEL"))
    args = parser.parse_args()
    if args.prompt and not args.model:
        parser.error("--model or A2UI_MODEL is required with --prompt")
    agent = OpenAICompatibleAgent(args.base_url, args.model, os.environ.get("A2UI_API_KEY"))
    device = Device(args.port)
    try:
        if args.prompt:
            device.show(agent.respond(args.prompt))
        else:
            device.show(json.loads((ROOT / "examples/weather.json").read_text()))
        for line in device.lines():
            if line.startswith("A2UI_ERROR:"):
                print(line, flush=True)
                continue
            action = action_from_device(line)
            if not action:
                continue
            print(json.dumps(action), flush=True)
            if args.prompt:
                try:
                    device.show(agent.respond(json.dumps(action)))
                except (ValueError, KeyError, OSError) as exc:
                    print(f"Agent error: {exc}", flush=True)
            elif action["action"]["name"] == "refresh":
                device.send({"version": "1.0", "updateDataModel": {
                    "surfaceId": "main", "path": "/detail", "value": "Refreshed | Sample data"
                }})
    except KeyboardInterrupt:
        pass
    finally:
        device.close()


if __name__ == "__main__":
    main()
