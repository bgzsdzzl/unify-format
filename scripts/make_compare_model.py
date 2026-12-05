# SPDX-FileCopyrightText: 2026 bgzsdzzl
# SPDX-License-Identifier: LGPL-3.0-or-later
import bpy
import math
import os
import random

OUT = "F:/UNIFY/build/compare"
os.makedirs(OUT, exist_ok=True)

# ---------- 1. generate texture images ----------
def make_texture(name, size, fn):
    img = bpy.data.images.new(name, width=size, height=size, alpha=True)
    px = [0.0] * (size * size * 4)
    for y in range(size):
        for x in range(size):
            r, g, b, a = fn(x / size, y / size)
            i = (y * size + x) * 4
            px[i] = r; px[i+1] = g; px[i+2] = b; px[i+3] = a
    img.pixels.foreach_set(px)
    img.filepath_raw = os.path.join(OUT, name + ".png")
    img.file_format = 'PNG'
    img.save()
    return img

random.seed(42)
def albedo_fn(u, v):
    tile = 8
    c = 1 if (int(u*tile) + int(v*tile)) % 2 == 0 else 0
    n = random.uniform(-0.08, 0.08)
    return (min(1, 0.7*c+0.1+n), min(1, 0.15*c+0.25+n), min(1, 0.1*c+0.1+n), 1.0)

def rough_fn(u, v):
    n = 0.3 + 0.4 * (0.5 + 0.5 * math.sin(u*30) * math.cos(v*30))
    return (n, n, n, 1.0)

def normal_fn(u, v):
    nx = 0.5 + 0.18 * math.sin(u*20)
    ny = 0.5 + 0.18 * math.cos(v*20)
    return (nx, ny, 1.0, 1.0)

tex_albedo = make_texture("albedo", 512, albedo_fn)
tex_rough = make_texture("roughness", 512, rough_fn)
tex_normal = make_texture("normal", 512, normal_fn)

# ---------- 2. build model ----------
bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete(use_global=False)
bpy.ops.mesh.primitive_monkey_add(size=1.0, location=(0, 0, 0.8))
obj = bpy.context.active_object
obj.name = "AdvancedMaterialTest"
sub = obj.modifiers.new("Subdiv", 'SUBSURF')
sub.levels = 2
bpy.ops.object.modifier_apply(modifier="Subdiv")

mat = bpy.data.materials.new("AdvancedPBR")
mat.use_nodes = True
nodes = mat.node_tree.nodes
links = mat.node_tree.links
bsdf = next(n for n in nodes if n.type == 'BSDF_PRINCIPLED')
bsdf.location = (200, 0)

def add_image(img, x, y, label):
    n = nodes.new("ShaderNodeTexImage")
    n.image = img
    n.location = (x, y)
    n.label = label
    return n

a = add_image(tex_albedo, -500, 200, "BaseColor")
r = add_image(tex_rough, -500, -50, "Roughness")
n = add_image(tex_normal, -500, -300, "Normal")
nm = nodes.new("ShaderNodeNormalMap")
nm.location = (-150, -300)

links.new(a.outputs["Color"], bsdf.inputs["Base Color"])
links.new(r.outputs["Color"], bsdf.inputs["Roughness"])
links.new(n.outputs["Color"], nm.inputs["Color"])
links.new(nm.outputs["Normal"], bsdf.inputs["Normal"])

bsdf.inputs["Metallic"].default_value = 0.6
bsdf.inputs["Coat Weight"].default_value = 0.8
bsdf.inputs["Coat Roughness"].default_value = 0.12
bsdf.inputs["Emission Color"].default_value = (0.9, 0.25, 0.1, 1.0)
bsdf.inputs["Emission Strength"].default_value = 0.35
bsdf.inputs["Subsurface Weight"].default_value = 0.4
bsdf.inputs["Sheen Weight"].default_value = 0.6
bsdf.inputs["Sheen Roughness"].default_value = 0.25
bsdf.inputs["Anisotropic"].default_value = 0.7
bsdf.inputs["IOR"].default_value = 1.7
bsdf.inputs["Thin Film Thickness"].default_value = 420.0
bsdf.inputs["Thin Film IOR"].default_value = 1.4
bsdf.inputs["Specular IOR Level"].default_value = 0.8
obj.data.materials.append(mat)

# ---------- 3. export both ----------
bpy.ops.export_scene.gltf(filepath=os.path.join(OUT, "model.glb"), export_format='GLB')

import sys
sys.path.insert(0, "F:/UNIFY/integrations/blender")
import unify_export as ue
ue.export_unify(os.path.join(OUT, "model.unify"), "F:/UNIFY/build/unify.exe")

print("COMPARE_MODEL_DONE",
      "verts", len(obj.data.vertices),
      "tris", len(obj.data.polygons))
for f in ("model.glb", "model.unify", "albedo.png", "roughness.png", "normal.png"):
    p = os.path.join(OUT, f)
    print("COMPARE_SIZE", f, os.path.getsize(p))
