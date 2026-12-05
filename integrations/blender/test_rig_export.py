# SPDX-FileCopyrightText: 2026 bgzsdzzl
# SPDX-License-Identifier: LGPL-3.0-or-later
import bpy
import sys
import importlib

sys.path.insert(0, "F:/UNIFY/integrations/blender")
import unify_export as ue
ue = importlib.reload(ue)

bpy.ops.mesh.primitive_cube_add()
cube = bpy.context.active_object
cube.name = "RiggedCube"

mat = bpy.data.materials.new("GreenMat")
mat.use_nodes = True
bsdf = next((n for n in mat.node_tree.nodes if n.type == "BSDF_PRINCIPLED"), None)
bsdf.inputs["Base Color"].default_value = (0.1, 0.8, 0.2, 1.0)
bsdf.inputs["Roughness"].default_value = 0.4
cube.data.materials.append(mat)

bpy.ops.object.armature_add()
arm = bpy.context.active_object
arm.name = "TestArmature"
bpy.ops.object.mode_set(mode="EDIT")
b0 = arm.data.edit_bones.new("Hips")
b0.head = (0, 0, 0)
b0.tail = (0, 1, 0)
b1 = arm.data.edit_bones.new("Spine")
b1.parent = b0
b1.head = (0, 1, 0)
b1.tail = (0, 2, 0)
bpy.ops.object.mode_set(mode="OBJECT")

mod = cube.modifiers.new("Armature", "ARMATURE")
mod.object = arm

g0 = cube.vertex_groups.new(name="Hips")
g1 = cube.vertex_groups.new(name="Spine")
for v in cube.data.vertices:
    g0.add([v.index], 0.8, 'REPLACE')
    g1.add([v.index], 0.2, 'REPLACE')

pb = arm.pose.bones["Hips"]
for frame, z in ((1, 0.0), (20, 0.5), (40, 0.0)):
    pb.location = (0, 0, z)
    pb.keyframe_insert(data_path="location", frame=frame)

bpy.context.view_layer.objects.active = cube
cube.select_set(True)

out = "F:/UNIFY/build/from_blender_rig.unify"
cli = "F:/UNIFY/build/unify.exe"
try:
    ue.export_unify(out, cli)
    print("RIG EXPORT OK ->", out)
except Exception as e:
    import traceback
    traceback.print_exc()
    print("RIG EXPORT FAILED:", repr(e))
