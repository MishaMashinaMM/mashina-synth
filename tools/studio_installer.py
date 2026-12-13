#!/usr/bin/env python3
"""Build an offline STUDIO installer with no module/manifest network requests.
The existing updater and verified candidate bytes are reused unchanged.
"""
import base64
import json
import re
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]

def strip_exports(s):
    # Sources use named declarations, not default or re-export clauses.
    s,n=re.subn(r"^export (?=(?:async )?(?:function|class|const)\b)","",s,flags=re.M)
    assert n and not re.search(r"^export\b",s,re.M)
    return s

def make(out):
    out=Path(out)
    manifest=json.loads((out/"manifest.json").read_text())
    assert manifest["product"]=="FM-1_921" and manifest["status"]=="device-trial"
    raw=(out/manifest["file"]).read_bytes()
    import hashlib
    assert len(raw)==manifest["size"] and hashlib.sha256(raw).hexdigest()==manifest["sha256"]
    src=ROOT/"web/installer"
    pkg=strip_exports((src/"fm1pkg.js").read_text())
    ota=(src/"fm1ota.js").read_text().replace("SYNTH","STUDIO").replace("Synth","Studio").replace("FM-1_918","FM-1_921")
    ota,n=re.subn(r'^import \{productOf,logicalImage\} from "\./fm1pkg\.js";$',"const {productOf,logicalImage}=pkg;",ota,flags=re.M)
    assert n==1 and not re.search(r"^import\b",ota,re.M)
    ota=strip_exports(ota)
    page=(ROOT/"studio/installer.html").read_text()
    values={"__PKG_JS__":pkg,"__OTA_JS__":ota,"__MANIFEST__":json.dumps(manifest,separators=(",",":")),"__PACKAGE__":base64.b64encode(raw).decode("ascii")}
    for key,val in values.items():
        assert page.count(key)==1 and "</script" not in val.lower(),key
        page=page.replace(key,val)
    (out/"index.html").write_text(page,encoding="utf-8")
    print("STUDIO offline installer: embedded verified package, no imports/fetch")

if __name__=="__main__":
    import sys
    make(sys.argv[1])
