"""Downloads the free scans and recordings the game is made from. Tools/setup.ps1 runs it with Blender's Python:

    blender --background --factory-startup --python-exit-code 1 --python Tools/download_sources.py -- <folder>

sources.json holds the address and checksum of every file, so everyone gets exactly the files the game was made with.
Files that are already there and correct are not downloaded again. ASSETS.md says who made them.
"""
import concurrent.futures
import hashlib
import json
import os
import re
import shutil
import sys
import time
import urllib.parse
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
ART = os.path.join(HERE, "..", "Art")
HOSTS = {"dl.polyhaven.org", "upload.wikimedia.org"}


def is_right(path, wanted):
    if not os.path.exists(path) or os.path.getsize(path) != wanted["size"]:
        return False
    with open(path, "rb") as f:
        return hashlib.md5(f.read()).hexdigest() == wanted["md5"]


def fetch(folder, name, wanted):
    address = urllib.parse.urlparse(wanted["url"])
    if address.scheme != "https" or address.netloc not in HOSTS or not re.fullmatch(r"[\w./-]+", name) or ".." in name:
        raise RuntimeError(f"sources.json has an unexpected entry: {name}")
    path = os.path.join(folder, *name.split("/"))
    if is_right(path, wanted):
        return 0
    os.makedirs(os.path.dirname(path), exist_ok=True)
    request = urllib.request.Request(wanted["url"], headers={"User-Agent": "game-setup/1.0"})
    for attempt in range(5):
        try:
            with urllib.request.urlopen(request, timeout=60) as answer, open(path + ".part", "wb") as f:
                shutil.copyfileobj(answer, f)
            break
        except OSError as error:
            if attempt == 4:
                raise RuntimeError(f"Couldn't download {wanted['url']}: {error}") from error
            time.sleep(2 ** attempt * 2)
    if not is_right(path + ".part", wanted):
        os.remove(path + ".part")
        raise RuntimeError(f"{wanted['url']} is not the file this game was made with. Its owner may have changed it.")
    os.replace(path + ".part", path)
    return wanted["size"]


def main():
    folder = os.path.abspath(sys.argv[sys.argv.index("--") + 1])
    with open(os.path.join(HERE, "sources.json"), encoding="utf-8") as f:
        sources = json.load(f)
    with concurrent.futures.ThreadPoolExecutor(6) as pool:
        new = sum(pool.map(lambda item: fetch(folder, *item), sources.items()))
    # Unreal imports what is in Art. The normal maps made for Blender stay out.
    for kind, target in (("textures", "Textures"), ("recordings", "Recordings")):
        os.makedirs(os.path.join(ART, target), exist_ok=True)
        for name in sources:
            if name.startswith(kind + "/") and not name.endswith("_nor_gl.jpg"):
                shutil.copyfile(os.path.join(folder, *name.split("/")), os.path.join(ART, target, os.path.basename(name)))
    print(f"SOURCES_OK files={len(sources)} downloaded={new / 1e6:.0f}MB")


if __name__ == "__main__":
    main()
