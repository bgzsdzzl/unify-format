# SPDX-FileCopyrightText: 2026 bgzsdzzl
# SPDX-License-Identifier: LGPL-3.0-or-later
import sys
import subprocess
import tempfile
import shutil
import os

sys.path.insert(0, "F:/UNIFY/integrations/blender")
import unify_import as ui

tmp = tempfile.mkdtemp(prefix="unify_dbg2_")
try:
    subprocess.run(["F:/UNIFY/build/unify.exe", "unpack",
                    "F:/UNIFY/build/from_blender_rig.unify", tmp], check=True)
    with open(os.path.join(tmp, "manifest.txt"), encoding="utf-8") as f:
        doc = ui.parse_manifest(f.read())
    with open(os.path.join(tmp, "geometry.bin"), "rb") as f:
        geom = f.read()
    print("SKINS", doc["skins"])
    print("JOINTS", [j.get("name") for j in doc["joints"]])
    s = doc["skins"][0]
    ja, wa = s["jointsAccessor"], s["weightsAccessor"]
    for i in (0, 1, 4, 12, 20):
        print("RAW", i, "J", ui.read_acc(geom, doc["accessors"][ja], i),
              "W", ui.read_acc(geom, doc["accessors"][wa], i))
finally:
    shutil.rmtree(tmp, ignore_errors=True)
