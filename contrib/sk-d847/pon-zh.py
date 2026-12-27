import json
from pathlib import Path
import re
import sys

po, root = map(Path, sys.argv[1:])
labels = {json.loads(k): json.loads(v) for k, v in
          re.findall(r'^msgid (".+")\nmsgstr (".+")', po.read_text(), re.M)}
labels["PON Tag"] = "PON 参数标签"

def translate(match):
    label = labels[match[1].replace("\\'", "'")]
    return json.dumps(label.replace("Registration ID", "注册标识").replace(
        "PLOAM Key_Report", "PLOAM 密钥报告"), ensure_ascii=False)

for view in (root / "www/luci-static/resources").glob("**/zx279131-pon/*.js"):
    source = view.read_text()
    view.write_text(re.sub(r"(?<!\w)_\('((?:[^'\\]|\\.)*)'\)", translate, source))
menu = root / "usr/share/luci/menu.d/luci-app-zx279131-pon.json"
entries = json.loads(menu.read_text())
for entry in entries.values():
    if "title" in entry:
        entry["title"] = labels[entry["title"]]
menu.write_text(json.dumps(entries, ensure_ascii=False, indent=2) + "\n")
