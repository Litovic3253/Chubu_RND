"""Build the offline gzip-compressed page once, in the PlatformIO build directory."""
from pathlib import Path
import gzip
import json
import re

Import("env")

project = Path(env.subst("$PROJECT_DIR"))
ui = project / "wifi-ui"
page = (ui / "index.html").read_text(encoding="utf-8-sig")


face_path = json.loads((ui / "mark.json").read_text(encoding="ascii"))
if not re.fullmatch(r"[MHVZ0-9 ]+", face_path):
    raise ValueError("Invalid logo path")
page = page.replace("__FACE_PATH__", face_path)


def desktop_rows(file, name, pattern):
    source = (project / "app" / "src" / "core" / file).read_text(encoding="utf-8-sig")
    block = re.search(rf"^export const {name}\b.*?= \[\n(.*?)^\]", source, re.M | re.S)
    if block is None:
        raise ValueError(f"Missing desktop catalog {name} in {file}")
    rows = []
    for line in block[1].splitlines():
        line = line.strip()
        if not line or line.startswith("//"):
            continue
        row = re.fullmatch(pattern, line)
        if row is None:
            raise ValueError(f"Unrecognized row in desktop catalog {name}: {line}")
        rows.append(row.groups())
    return rows


presets = desktop_rows(
    "setup.ts", "PRESETS", r"\{ title: '([^']+)', text: '([^']+)', slots: (\[[\d, ]+\]) \},"
)
emotions = desktop_rows("dasai.ts", "DASAI", r"\{ title: '([^']*)', name: '[^']+' \},")
panels = desktop_rows(
    "panels.ts", "PANELS", r"\{ title: '([^']+)', hint: '[^']+', image: '[^']+'(?:, source: '[^']+')? \},"
)
tunes = desktop_rows(
    "setup.ts", "TUNE_SLOTS", r"\{ id: (\d+), title: '([^']+)', hint: '([^']+)'(, simhub: true)? \},"
)
if any(int(row[0]) != i for i, row in enumerate(tunes)):
    raise ValueError("Desktop melody slots must be in firmware order")

catalog = {
    "emotions": [title for title, in emotions],
    "panels": [title for title, in panels],
    "thumbs": json.loads((ui / "thumbs.json").read_text(encoding="ascii")),
    "presets": [{"title": title, "text": text, "slots": json.loads(slots)} for title, text, slots in presets],
    "tunes": [{"title": title, "hint": hint, "simhub": bool(simhub)} for _, title, hint, simhub in tunes],
}
data = json.dumps(catalog, ensure_ascii=False, separators=(",", ":")).replace("<", "\\u003c")
marker = "<!--WIFI_CATALOG-->"
if page.count(marker) != 1:
    raise ValueError("Expected one Wi-Fi catalog marker")
page = page.replace(marker, "<script>const wifiCatalog=" + data + "</script>")
# Keep the offline UI in the existing application partition. Preserve JS line
# boundaries and HTML inline spaces, only compact the stylesheet and indentation.
page = re.sub(r"(?m)^[ \t]+", "", page)
def compact_css(match):
    css = re.sub(r"\s*([{};:,])\s*", r"\1", match[1])
    return "<style>" + css.replace(";}", "}") + "</style>"
page = re.sub(r"<style>(.*?)</style>", compact_css, page, flags=re.S)
compressed = gzip.compress(page.encode("utf-8"), compresslevel=9, mtime=0)
header = Path(env.subst("$BUILD_DIR")) / "generated" / "wifi_page.generated.h"
header.parent.mkdir(parents=True, exist_ok=True)
rows = [",".join(map(str, compressed[i:i + 32])) for i in range(0, len(compressed), 32)]
content = "#pragma once\n#include <Arduino.h>\nstatic const unsigned char kWifiPage[] PROGMEM = {\n" + ",\n".join(rows) + "\n};\n"
if not header.exists() or header.read_bytes() != content.encode("ascii"):
    header.write_bytes(content.encode("ascii"))
env.Append(CPPPATH=[str(header.parent)])
