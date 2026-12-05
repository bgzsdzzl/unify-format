# SPDX-FileCopyrightText: 2026 bgzsdzzl
# SPDX-License-Identifier: LGPL-3.0-or-later
import bpy
import sys

sys.path.insert(0, "F:/UNIFY/integrations/blender")
import unify_export as ue
import importlib
ue = importlib.reload(ue)

bpy.ops.mesh.primitive_cube_add()
obj = bpy.context.active_object
mat = bpy.data.materials.new("TestRed")
mat.use_nodes = True
bsdf = next((n for n in mat.node_tree.nodes if n.type == "BSDF_PRINCIPLED"), None)
bsdf.inputs["Base Color"].default_value = (0.9, 0.1, 0.1, 1.0)
bsdf.inputs["Roughness"].default_value = 0.3
bsdf.inputs["Metallic"].default_value = 0.1
obj.data.materials.append(mat)

out = "F:/UNIFY/build/from_blender.unify"
cli = "F:/UNIFY/build/unify.exe"
try:
    ue.export_unify(out, cli)
    print("UNIFY EXPORT OK ->", out)
except Exception as e:
    import traceback
    traceback.print_exc()
    print("UNIFY EXPORT FAILED:", repr(e))
