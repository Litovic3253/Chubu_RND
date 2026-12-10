"""Build the offline gzip-compressed page once, in the PlatformIO build directory."""
from pathlib import Path
import gzip

Import("env")

ui = Path(env.subst("$PROJECT_DIR")) / "wifi-ui"
page = (ui / "index.html").read_text(encoding="utf-8-sig")
thumbs = (ui / "thumbs.json").read_text(encoding="ascii")
page = page.replace("<!--EMOTION_THUMBS-->", "<script>const emotionThumbs=" + thumbs + "</script>")
compressed = gzip.compress(page.encode("utf-8"), compresslevel=9, mtime=0)
header = Path(env.subst("$BUILD_DIR")) / "generated" / "wifi_page.generated.h"
header.parent.mkdir(parents=True, exist_ok=True)
rows = [",".join(map(str, compressed[i:i + 32])) for i in range(0, len(compressed), 32)]
content = "#pragma once\n#include <Arduino.h>\nstatic const unsigned char kWifiPage[] PROGMEM = {\n" + ",\n".join(rows) + "\n};\n"
if not header.exists() or header.read_bytes() != content.encode("ascii"):
    header.write_bytes(content.encode("ascii"))
env.Append(CPPPATH=[str(header.parent)])
