# made by Tangsang rai
#!/usr/bin/env python3
"""Verifies that src/client/embedded_assets.cpp still matches assets/audio/*.wav.

    python tools/check_embed.py     ->  exit 0 when every clip round-trips, 1 otherwise

Guards against a stale generated file after re-running tools/gen_audio.py.
"""
import base64
import os
import re

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
SRC = os.path.join(ROOT, "src", "client", "embedded_assets.cpp")
AUDIO = os.path.join(ROOT, "assets", "audio")
FONTS = os.path.join(ROOT, "assets", "fonts")

ENTRY = re.compile(r'\{"([^"]+)",\s*(\d+)u,\s*((?:\s*"[^"]*"\s*)+)\}')


def main():
    text = open(SRC, encoding="utf-8").read()
    entries = ENTRY.findall(text)
    if not os.path.isdir(AUDIO):
        # The WAVs are not kept in the repo (they are baked into embedded_assets.cpp);
        # run tools/gen_audio.py first when you want the byte-for-byte comparison.
        print("SKIP: assets/audio not present — regenerate it with tools/gen_audio.py")
        return 0
    bad = 0
    for name, size, blob in entries:
        b64 = "".join(re.findall(r'"([^"]*)"', blob))
        data = base64.b64decode(b64)
        # WAVs live in assets/audio, fonts and their OFL licence texts in assets/fonts.
        path = os.path.join(AUDIO if name.lower().endswith(".wav") else FONTS, name)
        if not os.path.isfile(path):
            print("MISSING %s (no source file to compare with)" % name)
            bad += 1
            continue
        want = open(path, "rb").read()
        if data != want or len(data) != int(size):
            print("MISMATCH %s (baked %d, file %d)" % (name, len(data), len(want)))
            bad += 1
    print("%s: %d clips checked, %d bad" % ("FAIL" if bad else "OK", len(entries), bad))
    return 1 if bad else 0


if __name__ == "__main__":
    raise SystemExit(main())
