# SPDX-FileCopyrightText: 2026 bgzsdzzl
# SPDX-License-Identifier: LGPL-3.0-or-later
import bpy
import sys

sys.path.insert(0, "F:/UNIFY/integrations/blender")
import unify_export as ue

bpy.ops.object.select_all(action="SELECT")
bpy.ops.object.delete(use_global=False)
bpy.ops.mesh.primitive_cube_add()
mat = bpy.data.materials.new("BSDFMat")
mat.use_nodes = True
bsdf = next(n for n in mat.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
bsdf.inputs["Base Color"].default_value = (0.2, 0.6, 0.9, 1.0)
bsdf.inputs["Metallic"].default_value = 0.3
bsdf.inputs["Roughness"].default_value = 0.25
bpy.context.active_object.data.materials.append(mat)

ue.export_unify("F:/UNIFY/build/blender_bsdf.unify", "F:/UNIFY/build/unify.exe")
print("BSDF_EXPORT_DONE")
