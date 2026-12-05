# SPDX-FileCopyrightText: 2026 bgzsdzzl
# SPDX-License-Identifier: LGPL-3.0-or-later
import sys
import os
import importlib

sys.path.insert(0, "F:/UNIFY/integrations/blender")
import unify_import as ui
ui = importlib.reload(ui)

tex_dir = "F:/UNIFY/build/ktx_unpacked/textures"
res = [{
    "name": "tiles.ktx2",
    "semantic": "Albedo",
    "file": "tiles.ktx2",
    "format": 3,
}]
try:
    ui.transcode_ktx2(res, tex_dir)
    print("TRANSCODED", res)
    for f in os.listdir(tex_dir):
        print("FILE", f, os.path.getsize(os.path.join(tex_dir, f)))
except Exception as e:
    import traceback
    traceback.print_exc()
    print("TRANSCODE FAILED", repr(e))
