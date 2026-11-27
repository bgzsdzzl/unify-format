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
    ev = obj.evaluated_get(depsgraph)
    mesh = ev.to_mesh()
    try:
        mesh.calc_loop_triangles()
        uv_layer = mesh.uv_layers.active.data if mesh.uv_layers.active else None
        positions, normals, uvs, indices = [], [], [], []
        counter = 0
        for tri in mesh.loop_triangles:
            for li in tri.loops:
                vi = mesh.loops[li].vertex_index
                v = mesh.vertices[vi]
                positions.extend([v.co.x, v.co.y, v.co.z])
                normals.extend([v.normal.x, v.normal.y, v.normal.z])
                if uv_layer:
                    uv = uv_layer[li].uv
                    uvs.extend([uv.x, uv.y])
                else:
                    uvs.extend([0.0, 0.0])
                indices.append(counter)
                counter += 1
        return positions, normals, uvs, indices, counter
    finally:
        ev.to_mesh_clear()


def gather_material(obj, tex_dir):
    base = (0.8, 0.8, 0.8, 1.0)
    rough, metal = 0.5, 0.0
    mat_name = "Default"
    tex_infos = []
    if obj.material_slots and obj.material_slots[0].material:
        mat = obj.material_slots[0].material
        mat_name = mat.name
        if mat.use_nodes:
            bsdf = None
            for node in mat.node_tree.nodes:
                if node.type == 'BSDF_PRINCIPLED':
                    bsdf = node
                    base = tuple(node.inputs['Base Color'].default_value)
                    rough = float(node.inputs['Roughness'].default_value)
                    metal = float(node.inputs['Metallic'].default_value)
                    break
            if bsdf:
                sem_map = {'Base Color': 'Albedo', 'Roughness': 'Roughness', 'Metallic': 'Metallic'}
                for node in mat.node_tree.nodes:
                    if node.type != 'TEX_IMAGE' or not node.image:
                        continue
                    sem = None
                    for link in mat.node_tree.links:
                        if link.from_node != node:
                            continue
                        to = link.to_node
                        if to == bsdf and link.to_socket.name in sem_map:
                            sem = sem_map[link.to_socket.name]
                        elif to.type == 'NORMAL_MAP':
                            for l2 in mat.node_tree.links:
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
                        continue  # no file and no pixel data: skip this texture
                    tex_infos.append((sem, fn))
    hlsl = (
        "// UNIFY BSDF material — exported from Blender Principled BSDF\n"
        "struct SurfaceData { float3 BaseColor; float Roughness; float Metallic; float3 Normal; };\n"
        "struct BSDF { float3 Albedo; float Roughness; float Metallic; float3 Normal; };\n"
        "BSDF PrincipledBSDF(float3 c, float r, float m, float3 n) {\n"
        "    BSDF b; b.Albedo=c; b.Roughness=r; b.Metallic=m; b.Normal=n; return b;\n"
        "}\n"
        "void EvaluateSurface(in SurfaceData s, out BSDF bsdf) {\n"
        "    bsdf = PrincipledBSDF(s.BaseColor, s.Roughness, s.Metallic, s.Normal);\n"
        "}\n"
    )
    safe = "".join(c if c.isalnum() or c in '-_' else '_' for c in mat_name) + ".hlsl"
    return mat_name, safe, hlsl, base, rough, metal, tex_infos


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


def build_manifest(name, counts, mat, anim):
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
    aidx = 4
    if anim:
        loc, rot = anim
        src = loc or rot
        n = len(src[0])
        lines += [
            "accessor: %d\n  type: float\n  count: %d\n  offset: %d" % (aidx, n, offsets[aidx]),
        ]
        aidx += 1
        if loc:
            lines.append("accessor: %d\n  type: float3\n  count: %d\n  offset: %d" % (aidx, len(loc[0]), offsets[aidx]))
            aidx += 1
        if rot:
            lines.append("accessor: %d\n  type: float4\n  count: %d\n  offset: %d" % (aidx, len(rot[0]), offsets[aidx]))
            aidx += 1

    lines += [
        "",
        "primitive: 0\n  topology: triangles\n  material: 0\n  indices: 3",
        "  attribute: POSITION 0\n  attribute: NORMAL 1\n  attribute: TEXCOORD_0 2",
        "",
        "mesh: \"%s\"\n  primitive: 0" % name.replace('"', ''),
        "node: \"%s\"\n  translation: 0 0 0\n  rotation: 0 0 0 1\n  scale: 1 1 1\n  mesh: 0" % name.replace('"', ''),
        "",
        "material: \"%s\"" % mat[0].replace('"', ''),
        "  source: \"%s\"" % mat[1],
        "  param: BaseColor float4 %s" % " ".join(_f(x) for x in mat[3]),
        "  param: Roughness float %s" % _f(mat[4]),
        "  param: Metallic float %s" % _f(mat[5]),
    ]
    tex_infos = mat[6]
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
    positions, normals, uvs, indices, vcount = gather_mesh(obj, depsgraph)
    tex_dir = os.path.join(tmp, "textures")
    os.makedirs(tex_dir, exist_ok=True)
    mat = gather_material(obj, tex_dir)
    arm = gather_armature(obj)

    offsets = [0, len(positions) * 4, (len(positions) + len(normals)) * 4,
               (len(positions) + len(normals) + len(uvs)) * 4]
    anim_data = None
    if arm and arm[2]:
        anim_data = arm[2]
        n = len((anim_data[0] or anim_data[1])[0])
        offsets.append(offsets[-1] + vcount * 2)
        offsets.append(offsets[-1] + n * 4)
        if anim_data[0]:
            offsets.append(offsets[-1] + n * 12)
        if anim_data[1]:
            offsets.append(offsets[-1] + n * 16)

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

        manifest = build_manifest(obj.name, (vcount, offsets), mat, anim_data)
        if arm:
            joints, root, _ = arm
            manifest += "\n"
            for i, (jname, parent, flat) in enumerate(joints):
                manifest += 'joint: %d\n  name: "%s"\n  parent: %d\n  inverseBind: %s\n' % (
                    i, jname, parent, " ".join(_f(x) for x in flat))
            manifest += "\nskin: 0\n  name: \"Skin\"\n  root: %d\n  joints: %s\n" % (
                root, " ".join(str(i) for i in range(len(joints))))
            if anim_data:
                manifest += '\nanimation: "Action"\n'
                aidx = 4
                loc, rot = anim_data
                if loc:
                    manifest += '  sampler: 0\n    time: %d\n    value: %d\n    interpolation: linear\n' % (aidx, aidx + 1)
                    aidx += 2
                if rot:
                    manifest += '  sampler: %d\n    time: 4\n    value: %d\n    interpolation: linear\n' % (aidx, aidx + 1)
                    aidx += 2
                ch = 0
                if loc:
                    manifest += '  channel: %d\n    target: 0\n    path: translation\n    sampler: 0\n' % ch
                    ch += 1
                if rot:
                    manifest += '  channel: %d\n    target: 0\n    path: rotation\n    sampler: %d\n' % (ch, 1 if loc else 0)

        with open(os.path.join(tmp, "manifest.txt"), "w", encoding="utf-8") as f:
            f.write(manifest)
        with open(os.path.join(tmp, "materials", mat[1]), "w", encoding="utf-8") as f:
            f.write(mat[2])

        if not cli_path or not os.path.isfile(cli_path):
            raise RuntimeError("Set UNIFY CLI path in addon preferences (unify.exe)")
        subprocess.run([cli_path, "pack", tmp, filepath], check=True)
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
