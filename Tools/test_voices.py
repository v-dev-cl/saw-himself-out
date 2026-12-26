"""Every line somebody says has been recorded, and says what the subtitle says. Run with the other plan tests."""
import json
import os
import re
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
SOURCE = os.path.join(HERE, "..", "Source", "SawHimselfOut")
ART = os.path.join(HERE, "..", "Art", "Voices", "Lines")
SPEECH = os.path.join(HERE, "..", "Content", "Speech")

with open(os.path.join(HERE, "voices", "lines.json"), encoding="utf-8") as f:
    LINES = {line["name"]: line for line in json.load(f)["lines"]}


def texts():
    """Every text in the game that is a line of the script: numbered, or with a recording of its own."""
    found = []
    for folder, _, files in os.walk(SOURCE):
        for name in files:
            if name.endswith(".cpp") and "Checks" not in folder:
                with open(os.path.join(folder, name), encoding="utf-8") as f:
                    for key, text in re.findall(r'LOCTEXT\("([^"]+)", "((?:[^"\\]|\\.)*)"\)', f.read()):
                        if re.fullmatch(r"\d\.\d\d", key) or key in LINES:
                            found.append((name, key, text.replace('\\"', '"')))
    return found


class VoiceTests(unittest.TestCase):
    def test_every_line_in_the_game_is_recorded(self):
        for name, key, text in texts():
            with self.subTest(file=name, line=key):
                self.assertIn(key, LINES)
                self.assertEqual(text, LINES[key]["text"])

    def test_every_recording_is_used(self):
        used = {key for _, key, _ in texts()}
        self.assertEqual([n for n in LINES if n.removesuffix("_w") not in used], [])

    def test_whispered_twins_say_the_same(self):
        for name, line in LINES.items():
            if name.endswith("_w"):
                self.assertEqual(line["text"], LINES[name[:-2]]["text"])

    def test_every_line_has_its_sound(self):
        self.assertEqual([n for n in LINES if not os.path.exists(os.path.join(ART, n + ".wav"))], [])

    @unittest.skipUnless(os.path.isdir(SPEECH), "Tools/setup.ps1 has not made the faces yet")
    def test_mouths_move_for_every_line_said_face_to_face(self):
        for person, who in (("Ruiz", "ruiz"), ("Deputy", "partner")):
            with open(os.path.join(SPEECH, person + ".talk.json"), encoding="utf-8") as f:
                talk = f.read()
            for name, line in LINES.items():
                if line["who"] == who and line.get("sound") != "radio":
                    with self.subTest(line=name):
                        self.assertIn('"' + name.replace(".", "_") + '"', talk)


if __name__ == "__main__":
    unittest.main()
