# SPDX-FileCopyrightText: 2026 bgzsdzzl
# SPDX-License-Identifier: MIT
bl_info = {
    "name": "UNIFY Exporter",
    "blender": (3, 0, 0),
    "version": (0, 1, 0),
    "category": "Import-Export",
    "description": "Export mesh + HLSL BSDF material + skeleton/animation to UNIFY v1 (via C++ CLI)",
}

import bpy
import os
import struct
import shutil
import tempfile
import subprocess
from bpy_extras.io_utils import ExportHelper
from bpy.props import StringProperty


class UnifyAddonPreferences(bpy.types.AddonPreferences):
    bl_idname = "unify_export"

    cli_path: StringProperty(
        name="UNIFY CLI",
        description="Absolute path to unify.exe (override with UNIFY_CLI env var)",
        default=os.environ.get("UNIFY_CLI", "F:/UNIFY/build/unify.exe"),
    )

    def draw(self, context):
        self.layout.prop(self, "cli_path")


def _cli_path():
    env = os.environ.get("UNIFY_CLI")
    if env:
        return env
    addon = bpy.context.preferences.addons.get("unify_export")
    if addon:
        return addon.preferences.cli_path
    return "F:/UNIFY/build/unify.exe"


def _f(v):
    return repr(float(v))


def _write_f32(f, values):
    f.write(struct.pack('<' + 'f' * len(values), *[float(v) for v in values]))


def _write_u16(f, values):
    f.write(struct.pack('<' + 'H' * len(values), *[int(v) for v in values]))


def gather_mesh(obj, depsgraph):
    """Weld by (vertex, normal, UV) so smooth surfaces share vertices,
    while UV seams and hard normals still split. This removes the 3x loop blowup."""
    ev = obj.evaluated_get(depsgraph)
    mesh = ev.to_mesh()
    try:
        mesh.calc_loop_triangles()
        uv_layer = mesh.uv_layers.active.data if mesh.uv_layers.active else None
        positions, normals, uvs, indices, sources = [], [], [], [], []
        cache = {}
        counter = 0
        for tri in mesh.loop_triangles:
            for li in tri.loops:
                vi = mesh.loops[li].vertex_index
                v = mesh.vertices[vi]
                n = (v.normal.x, v.normal.y, v.normal.z)
                uv = (uv_layer[li].uv.x, uv_layer[li].uv.y) if uv_layer else (0.0, 0.0)
                # quantize to merge near-identical loop attributes at shared verts
                key = (vi,
                       round(n[0], 4), round(n[1], 4), round(n[2], 4),
                       round(uv[0], 5), round(uv[1], 5))
                idx = cache.get(key)
                if idx is None:
                    idx = counter
                    cache[key] = idx
                    positions.extend([v.co.x, v.co.y, v.co.z])
                    normals.extend([n[0], n[1], n[2]])
                    uvs.extend([uv[0], uv[1]])
                    sources.append(vi)
                    counter += 1
                indices.append(idx)
        return positions, normals, uvs, indices, counter, sources
    finally:
        ev.to_mesh_clear()


def _input_value(bsdf, name, default):
    sock = bsdf.inputs.get(name)
    if sock is None:
        return default
    try:
        return sock.default_value
    except Exception:
        return default


def _is_linked(bsdf, name):
    sock = bsdf.inputs.get(name)
    if sock is None:
        return False
    return sock.is_linked


def gather_material(obj, tex_dir):
    """Extract full Principled BSDF: params, textures, and layered BSDF lobes."""
    result = {
        "name": "Default", "source": "Default.hlsl", "hlsl": "",
        "params": [], "textures": [], "lobes": [],
    }
    if not (obj.material_slots and obj.material_slots[0].material):
        return result
    mat = obj.material_slots[0].material
    result["name"] = mat.name
    result["source"] = "".join(c if c.isalnum() or c in '-_' else '_' for c in mat.name) + ".hlsl"

    bsdf = None
    if mat.use_nodes:
        for node in mat.node_tree.nodes:
            if node.type == 'BSDF_PRINCIPLED':
                bsdf = node
                break

    if not bsdf:
        return result

    links = mat.node_tree.links
    sem_map = {
        'Base Color': 'Albedo', 'Roughness': 'Roughness', 'Metallic': 'Metallic',
        'Emission Color': 'Emission', 'Coat Weight': 'CoatWeight',
        'Coat Roughness': 'CoatRoughness', 'Transmission Weight': 'Transmission',
        'Subsurface Weight': 'Subsurface', 'Sheen Weight': 'Sheen',
    }

    # --- textures: trace Image Texture -> BSDF input (direct or via NormalMap) ---
    for node in mat.node_tree.nodes:
        if node.type != 'TEX_IMAGE' or not node.image:
            continue
        sem = None
        for link in links:
            if link.from_node != node:
                continue
            to = link.to_node
            if to == bsdf and link.to_socket.name in sem_map:
                sem = sem_map[link.to_socket.name]
            elif to.type == 'NORMAL_MAP':
                for l2 in links:
                    if l2.from_node == to and l2.to_node == bsdf and l2.to_socket.name == 'Normal':
                        sem = 'Normal'
            if sem:
                break
        if not sem:
            continue
        img = node.image
        src = bpy.path.abspath(img.filepath)
        fn = os.path.basename(src) if src else (img.name + ".png")
        if not fn.lower().endswith(('.png', '.jpg', '.jpeg', '.bmp', '.tga', '.tif', '.tiff')):
            fn += '.png'
        dst = os.path.join(tex_dir, fn)
        if src and os.path.isfile(src):
            shutil.copyfile(src, dst)
        elif img.size[0] > 0 and img.size[1] > 0:
            img.filepath_raw = dst
            img.file_format = 'PNG'
            img.save()
        else:
            continue
        result["textures"].append((sem, fn))

    tex_sems = {s for s, _ in result["textures"]}
    def val(name, default):
        v = _input_value(bsdf, name, default)
        if hasattr(v, '__len__'):
            return list(v)
        return float(v)

    base = val('Base Color', (0.8, 0.8, 0.8, 1.0))
    if 'Albedo' in tex_sems:
        base = [1.0, 1.0, 1.0, 1.0]
    rough = val('Roughness', 0.5)
    if 'Roughness' in tex_sems:
        rough = 1.0
    metal = val('Metallic', 0.0)
    if 'Metallic' in tex_sems:
        metal = 1.0
    coat = val('Coat Weight', 0.0)
    coat_rough = val('Coat Roughness', 0.0)
    emission = val('Emission Color', (0.0, 0.0, 0.0, 1.0))
    emission_strength = val('Emission Strength', 0.0)
    transmission = val('Transmission Weight', 0.0)
    subsurface = val('Subsurface Weight', 0.0)
    sheen = val('Sheen Weight', 0.0)
    sheen_rough = val('Sheen Roughness', 0.0)
    anisotropic = val('Anisotropic', 0.0)
    ior = val('IOR', 1.5)
    thinfilm = val('Thin Film Thickness', 0.0)
    thinfilm_ior = val('Thin Film IOR', 1.3)
    specular = val('Specular IOR Level', 0.5)

    # --- params ---
    def add_param(name, typ, value):
        result["params"].append((name, typ, value))
    add_param('BaseColor', 'float4', base)
    add_param('Roughness', 'float', rough)
    add_param('Metallic', 'float', metal)
    if coat > 0:
        add_param('CoatWeight', 'float', coat)
        add_param('CoatRoughness', 'float', coat_rough)
    if emission_strength > 0:
        add_param('EmissionColor', 'float4', emission)
        add_param('EmissionStrength', 'float', emission_strength)
    if transmission > 0:
        add_param('Transmission', 'float', transmission)
    if subsurface > 0:
        add_param('Subsurface', 'float', subsurface)
    if sheen > 0:
        add_param('SheenWeight', 'float', sheen)
        add_param('SheenRoughness', 'float', sheen_rough)
    if anisotropic > 0:
        add_param('Anisotropic', 'float', anisotropic)
    if thinfilm > 0:
        add_param('ThinFilmThickness', 'float', thinfilm)
        add_param('ThinFilmIOR', 'float', thinfilm_ior)
    if specular != 0.5 or ior != 1.5:
        add_param('IOR', 'float', ior)
        add_param('Specular', 'float', specular)

    # --- BSDF lobes (layer stack) ---
    def add_lobe(ltype, weight, binds):
        result["lobes"].append((ltype, max(0.0, min(1.0, weight)), binds))

    binds_base = ['BaseColor'] + (['Albedo'] if 'Albedo' in tex_sems else [])
    binds_spec = ['Metallic', 'Roughness'] + (['Normal'] if 'Normal' in tex_sems else [])
    diffuse_w = max(0.0, 1.0 - metal - transmission)
    if diffuse_w > 0.001:
        add_lobe('diffuse', diffuse_w, binds_base)
    if metal > 0.001:
        add_lobe('metal', metal, binds_spec)
    if transmission > 0.001:
        add_lobe('transmission', transmission, ['Transmission'] + binds_base)
    if coat > 0.001:
        add_lobe('coat', coat, ['CoatWeight', 'CoatRoughness'])
    if emission_strength > 0.001:
        add_lobe('emissive', min(1.0, emission_strength), ['EmissionColor', 'EmissionStrength'])
    if subsurface > 0.001:
        add_lobe('subsurface', subsurface, ['Subsurface'] + binds_base)
    if sheen > 0.001:
        add_lobe('sheen', sheen, ['SheenWeight', 'SheenRoughness'])
    if anisotropic > 0.001:
        add_lobe('anisotropic', anisotropic, ['Anisotropic', 'Roughness'])
    if thinfilm > 0.001:
        add_lobe('thinfilm', min(1.0, thinfilm / 1000.0), ['ThinFilmThickness', 'ThinFilmIOR'])
    if specular != 0.5 or ior != 1.5:
        add_lobe('specular', min(1.0, abs(specular - 0.5) * 2.0), ['IOR', 'Specular'])

    # --- HLSL source (verbatim, mirrors the declared layers) ---
    lines = [
        "// UNIFY BSDF material — exported from Blender Principled BSDF",
        "struct SurfaceData { float3 BaseColor; float Roughness; float Metallic; float3 Normal;",
        "                    float CoatWeight; float CoatRoughness; float3 EmissionColor;",
        "                    float EmissionStrength; float Transmission; float Subsurface;",
        "                    float SheenWeight; float SheenRoughness;",
        "                    float Anisotropic; float IOR;",
        "                    float ThinFilmThickness; float ThinFilmIOR; float Specular; };",
        "struct BSDF { float3 Albedo; float Roughness; float Metallic; float3 Normal;",
        "              float CoatWeight; float CoatRoughness; float3 Emission;",
        "              float Transmission; float Subsurface;",
        "              float SheenWeight; float SheenRoughness;",
        "              float Anisotropic; float IOR;",
        "              float ThinFilmThickness; float ThinFilmIOR; float Specular; };",
        "BSDF PrincipledBSDF(in SurfaceData s) {",
        "    BSDF b;",
        "    b.Albedo = s.BaseColor; b.Roughness = s.Roughness; b.Metallic = s.Metallic;",
        "    b.Normal = s.Normal;",
        "    b.CoatWeight = s.CoatWeight; b.CoatRoughness = s.CoatRoughness;",
        "    b.Emission = s.EmissionColor * s.EmissionStrength;",
        "    b.Transmission = s.Transmission; b.Subsurface = s.Subsurface;",
        "    b.SheenWeight = s.SheenWeight; b.SheenRoughness = s.SheenRoughness;",
        "    b.Anisotropic = s.Anisotropic; b.IOR = s.IOR;",
        "    b.ThinFilmThickness = s.ThinFilmThickness; b.ThinFilmIOR = s.ThinFilmIOR;",
        "    b.Specular = s.Specular;",
        "    return b;",
        "}",
        "void EvaluateSurface(in SurfaceData s, out BSDF bsdf) {",
        "    bsdf = PrincipledBSDF(s);",
        "}",
    ]
    result["hlsl"] = "\n".join(lines) + "\n"
    return result


def _collect_vec(fcurves, suffix, n):
    arrs = [None] * n
    for f in fcurves:
        if f.data_path.endswith(suffix) and 0 <= f.array_index < n:
            arrs[f.array_index] = f
    if not arrs[0]:
        return None
    times = [p.co.x for p in arrs[0].keyframe_points]
    values = []
    for i, t in enumerate(times):
        row = []
        for j in range(n):
            f = arrs[j]
            if f and i < len(f.keyframe_points):
                row.append(f.keyframe_points[i].co.y)
            else:
                row.append(0.0)
        values.append(row)
    return times, values


def _action_fcurves(action):
    """Blender 4.4+/5.x uses layered/slotted actions; older builds expose .fcurves."""
    if hasattr(action, "fcurves"):
        return list(action.fcurves)
    result = []
    for layer in action.layers:
        for strip in layer.strips:
            for bag in strip.channelbags:
                result.extend(bag.fcurves)
    return result


def gather_armature(obj):
    arm = None
    for mod in obj.modifiers:
        if mod.type == 'ARMATURE' and mod.object:
            arm = mod.object
            break
    if not arm:
        return None

    bones = list(arm.data.bones)
    index = {b.name: i for i, b in enumerate(bones)}
    joints = []
    for b in bones:
        parent = index.get(b.parent.name, -1) if b.parent else -1
        ib = b.matrix_local.inverted()
        flat = [ib[r][c] for r in range(4) for c in range(4)]
        joints.append((b.name, parent, flat))
    root = next((i for i, b in enumerate(bones) if b.parent is None), 0)

    anim = None
    action = arm.animation_data.action if arm.animation_data else None
    if action:
        fcurves = _action_fcurves(action)
        loc = _collect_vec(fcurves, '.location', 3)
        rot = _collect_vec(fcurves, '.rotation_quaternion', 4)
        if loc or rot:
            anim = (loc, rot)
    return joints, root, anim


def gather_skin_weights(obj, sources, joints_info):
    """Return (joint_indices[4], weights[4]) per expanded loop corner."""
    bone_index = {j[0]: i for i, j in enumerate(joints_info)}
    groups = obj.vertex_groups
    result = []
    for vi in sources:
        entries = []
        if vi < len(obj.data.vertices):
            for g in obj.data.vertices[vi].groups:
                if g.group < len(groups):
                    bi = bone_index.get(groups[g.group].name, -1)
                    if bi >= 0 and g.weight > 0:
                        entries.append((bi, g.weight))
        entries.sort(key=lambda e: -e[1])
        entries = entries[:4]
        j = [e[0] for e in entries] + [0] * (4 - len(entries))
        w = [e[1] for e in entries] + [0.0] * (4 - len(entries))
        result.append((j, w))
    return result


def build_manifest(name, counts, mat, acc_entries):
    vcount, offsets = counts
    lines = [
        "# UNIFY manifest — exported from Blender",
        "name: \"%s\"" % name.replace('"', ''),
        "version: 1",
        "",
        "accessor: 0\n  type: float3\n  count: %d\n  offset: %d" % (vcount, offsets[0]),
        "accessor: 1\n  type: float3\n  count: %d\n  offset: %d" % (vcount, offsets[1]),
        "accessor: 2\n  type: float2\n  count: %d\n  offset: %d" % (vcount, offsets[2]),
        "accessor: 3\n  type: uint16\n  count: %d\n  offset: %d" % (vcount, offsets[3]),
    ]
    for idx, typ, cnt in acc_entries:
        lines.append("accessor: %d\n  type: %s\n  count: %d\n  offset: %d" % (idx, typ, cnt, offsets[idx]))
    if acc_entries:
        lines.append("")

    lines += [
        "",
        "primitive: 0\n  topology: triangles\n  material: 0\n  indices: 3",
        "  attribute: POSITION 0\n  attribute: NORMAL 1\n  attribute: TEXCOORD_0 2",
        "",
        "mesh: \"%s\"\n  primitive: 0" % name.replace('"', ''),
        "node: \"%s\"\n  translation: 0 0 0\n  rotation: 0 0 0 1\n  scale: 1 1 1\n  mesh: 0" % name.replace('"', ''),
        "",
        "material: \"%s\"" % mat["name"].replace('"', ''),
        "  source: \"%s\"" % mat["source"],
    ]
    for pname, ptype, pval in mat["params"]:
        if ptype == "float4":
            lines.append("  param: %s float4 %s" % (pname, " ".join(_f(x) for x in pval)))
        else:
            lines.append("  param: %s %s %s" % (pname, ptype, _f(pval)))
    for i, (ltype, weight, binds) in enumerate(mat["lobes"]):
        lines.append("  bsdf: %d" % i)
        lines.append("    type: %s" % ltype)
        lines.append("    weight: %s" % _f(weight))
        lines += ["    bind: %s" % b for b in binds]

    tex_infos = mat["textures"]
    if tex_infos:
        lines.append("")
        for i, (sem, fn) in enumerate(tex_infos):
            lines.append("  texture: Texture%d %s %d" % (i, sem, i))
        lines.append("")
        for i, (sem, fn) in enumerate(tex_infos):
            lines += [
                "resource: %d" % i,
                '  name: "%s"' % fn,
                '  semantic: "%s"' % sem,
                '  file: "%s"' % fn,
                "  format: 1",
                "",
            ]
    return "\n".join(lines) + "\n"


def export_unify(filepath, cli_path=None):
    if not cli_path:
        cli_path = _cli_path()
    obj = bpy.context.active_object
    if not obj or obj.type != 'MESH':
        raise RuntimeError("Select a MESH object first")

    tmp = tempfile.mkdtemp(prefix="unify_export_")
    depsgraph = bpy.context.evaluated_depsgraph_get()
    positions, normals, uvs, indices, vcount, sources = gather_mesh(obj, depsgraph)
    tex_dir = os.path.join(tmp, "textures")
    os.makedirs(tex_dir, exist_ok=True)
    mat = gather_material(obj, tex_dir)
    arm = gather_armature(obj)

    acc = {}
    acc_descs = []  # (index, type, count, byte_size)
    aidx = 4
    anim_data = arm[2] if arm and arm[2] else None
    if anim_data:
        n = len((anim_data[0] or anim_data[1])[0])
        acc["time"] = aidx
        acc_descs.append((aidx, "float", n, n * 4)); aidx += 1
        if anim_data[0]:
            acc["loc"] = aidx
            acc_descs.append((aidx, "float3", n, n * 12)); aidx += 1
        if anim_data[1]:
            acc["rot"] = aidx
            acc_descs.append((aidx, "float4", n, n * 16)); aidx += 1

    weights_data = None
    if arm:
        weights_data = gather_skin_weights(obj, sources, arm[0])
        if weights_data:
            acc["joints"] = aidx
            acc_descs.append((aidx, "uint16x4", vcount, vcount * 8)); aidx += 1
            acc["weights"] = aidx
            acc_descs.append((aidx, "float4", vcount, vcount * 16)); aidx += 1

    offsets = [0]
    for sz in (len(positions) * 4, len(normals) * 4, len(uvs) * 4, vcount * 2):
        offsets.append(offsets[-1] + sz)
    for _, _, _, sz in acc_descs:
        offsets.append(offsets[-1] + sz)
    acc_entries = [(idx, typ, cnt) for idx, typ, cnt, _ in acc_descs]

    try:
        os.makedirs(os.path.join(tmp, "materials"), exist_ok=True)
        with open(os.path.join(tmp, "geometry.bin"), "wb") as f:
            _write_f32(f, positions)
            _write_f32(f, normals)
            _write_f32(f, uvs)
            _write_u16(f, indices)
            if anim_data:
                loc, rot = anim_data
                times = (loc or rot)[0]
                _write_f32(f, times)
                if loc:
                    for row in loc[1]:
                        _write_f32(f, row)
                if rot:
                    for row in rot[1]:
                        _write_f32(f, row)
            if weights_data:
                for j, _ in weights_data:
                    _write_u16(f, j)
                for _, w in weights_data:
                    _write_f32(f, w)

        manifest = build_manifest(obj.name, (vcount, offsets), mat, acc_entries)
        if arm:
            joints, root, _ = arm
            manifest += "\n"
            for i, (jname, parent, flat) in enumerate(joints):
                manifest += 'joint: %d\n  name: "%s"\n  parent: %d\n  inverseBind: %s\n' % (
                    i, jname, parent, " ".join(_f(x) for x in flat))
            manifest += "\nskin: 0\n  name: \"Skin\"\n  root: %d\n  joints: %s\n" % (
                root, " ".join(str(i) for i in range(len(joints))))
            if "joints" in acc:
                manifest += "  jointsAccessor: %d\n  weightsAccessor: %d\n" % (acc["joints"], acc["weights"])
            if anim_data:
                manifest += '\nanimation: "Action"\n'
                loc, rot = anim_data
                if loc:
                    manifest += '  sampler: 0\n    time: %d\n    value: %d\n    interpolation: linear\n' % (acc["time"], acc["loc"])
                if rot:
                    sid = 1 if loc else 0
                    manifest += '  sampler: %d\n    time: %d\n    value: %d\n    interpolation: linear\n' % (sid, acc["time"], acc["rot"])
                ch = 0
                if loc:
                    manifest += '  channel: %d\n    target: 0\n    path: translation\n    sampler: 0\n' % ch
                    ch += 1
                if rot:
                    manifest += '  channel: %d\n    target: 0\n    path: rotation\n    sampler: %d\n' % (ch, 1 if loc else 0)

        with open(os.path.join(tmp, "manifest.txt"), "w", encoding="utf-8") as f:
            f.write(manifest)
        with open(os.path.join(tmp, "materials", mat["source"]), "w", encoding="utf-8") as f:
            f.write(mat["hlsl"])

        if not cli_path or not os.path.isfile(cli_path):
            raise RuntimeError("Set UNIFY CLI path in addon preferences (unify.exe)")
        subprocess.run([cli_path, "pack", tmp, filepath], check=True)
        # Skinning v2 (UNIFY 0.2/0.2.1): optional N-bone + DQS + repair + compact weights
        if os.environ.get("UNIFY_SKINNING_V2", "").lower() in ("1", "true", "yes", "dqs"):
            mode = "dqs" if os.environ.get("UNIFY_SKINNING_V2", "").lower() == "dqs" or os.environ.get("UNIFY_DQS", "").lower() in ("1","true","yes") else "lbs"
            fmt = "u16" if os.environ.get("UNIFY_SKIN_U16", "").lower() in ("1","true","yes") else "f32"
            n_inf = os.environ.get("UNIFY_MAX_INFLUENCES", "4")
            tmp2 = filepath + ".v2tmp"
            subprocess.run([cli_path, "skin-upgrade", filepath, tmp2, n_inf, mode, fmt], check=True)
            os.replace(tmp2, filepath)
        subprocess.run([cli_path, "validate", filepath], check=True)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


class ExportUnify(bpy.types.Operator, ExportHelper):
    bl_idname = "export_scene.unify"
    bl_label = "Export UNIFY (.unify)"
    filename_ext = ".unify"
    filter_glob: StringProperty(default="*.unify", options={'HIDDEN'})
    cli_path: StringProperty(
        name="UNIFY CLI",
        description="Absolute path to unify.exe",
        default="",
    )

    def execute(self, context):
        try:
            export_unify(self.filepath, self.cli_path)
        except Exception as e:
            self.report({'ERROR'}, str(e))
            return {'CANCELLED'}
        self.report({'INFO'}, "Exported " + self.filepath)
        return {'FINISHED'}


def menu_func(self, context):
    self.layout.operator(ExportUnify.bl_idname, text="UNIFY (.unify)")


def register():
    bpy.utils.register_class(UnifyAddonPreferences)
    bpy.utils.register_class(ExportUnify)
    bpy.types.TOPBAR_MT_file_export.append(menu_func)


def unregister():
    bpy.types.TOPBAR_MT_file_export.remove(menu_func)
    bpy.utils.unregister_class(ExportUnify)
    bpy.utils.unregister_class(UnifyAddonPreferences)


if __name__ == "__main__":
    register()
