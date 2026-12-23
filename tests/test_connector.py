import json
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "connector"))
from bridge import action_from_device, encode


class TransportTests(unittest.TestCase):
    def test_action(self):
        event = action_from_device('A2UI_ACTION:{"name":"refresh","surfaceId":"main","sourceComponentId":"refresh","context":{}}')
        self.assertEqual(event["version"], "1.0")
        self.assertTrue(event["action"]["timestamp"].endswith("+00:00"))

    def test_size(self):
        self.assertRaises(ValueError, encode, {"text": "a" * 8192})
        self.assertEqual(json.loads(encode({"hello": "world"})), {"hello": "world"})


if __name__ == "__main__":
    unittest.main()
