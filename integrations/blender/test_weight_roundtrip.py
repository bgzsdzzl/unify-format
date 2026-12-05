# SPDX-FileCopyrightText: 2026 bgzsdzzl
# SPDX-License-Identifier: LGPL-3.0-or-later
import bpy

for o in list(bpy.data.objects):
    bpy.data.objects.remove(o, do_unlink=True)
for m in list(bpy.data.meshes):
    bpy.data.meshes.remove(m)
for a in list(bpy.data.armatures):
    bpy.data.armatures.remove(a)

bpy.ops.import_scene.unify(filepath="F:/UNIFY/build/from_blender_rig.unify")
mesh = next((o for o in bpy.data.objects if o.type == "MESH"), None)
print("ROUNDTRIP GROUPS", [g.name for g in mesh.vertex_groups])
for vi in (0, 4, 12, 20):
    v = mesh.data.vertices[vi]
    print("VERT", vi, [(mesh.vertex_groups[g.group].name, round(g.weight, 2)) for g in v.groups])
print("MODS", [(m.type, m.object.name if m.object else None) for m in mesh.modifiers])
