# SPDX-FileCopyrightText: 2026 bgzsdzzl
# SPDX-License-Identifier: LGPL-3.0-or-later
import bpy
import sys

sys.path.insert(0, "F:/UNIFY/integrations/blender")
import unify_import as ui

counts = ui.import_unify("F:/UNIFY/build/rigged.unify")
print("BSDF_IMPORT_COUNTS", counts)
for mat in bpy.data.materials:
    if "unify_bsdf" in mat:
        print("BSDF_PROP", mat.name, mat["unify_bsdf"])
