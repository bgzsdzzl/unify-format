# SPDX-FileCopyrightText: 2026 bgzsdzzl
# SPDX-License-Identifier: LGPL-3.0-or-later
bl_info = {
    "name": "UNIFY Importer",
    "blender": (3, 0, 0),
    "version": (0, 1, 0),
    "category": "Import-Export",
    "description": "Import UNIFY v1 (.unify): mesh + BSDF material + skeleton + animation",
}

import bpy
import os
import struct
import shutil
import tempfile
import subprocess
from bpy_extras.io_utils import ImportHelper
from bpy.props import StringProperty


class UnifyImportPreferences(bpy.types.AddonPreferences):
    bl_idname = "unify_import"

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
    addon = bpy.context.preferences.addons.get("unify_import")
    if addon:
        return addon.preferences.cli_path
    return "F:/UNIFY/build/unify.exe"


def _ensure(lst, idx):
    while len(lst) <= idx:
        lst.append({})


def parse_manifest(text):
    doc = {
        "name": "", "accessors": [], "primitives": [], "meshes": [],
        "nodes": [], "materials": [], "joints": [], "skins": [], "animations": [], "resources": [],
    }
    kind = None
    cur = 0
    subkind = None
    subcur = 0
    for line in text.splitlines():
        if not line.strip() or line.strip().startswith("#") or ":" not in line:
            continue
        ind = len(line) - len(line.lstrip())
        k, v = line.split(":", 1)
        k, v = k.strip(), v.strip()
        unq = lambda s: s[1:-1] if len(s) >= 2 and s[0] == '"' and s[-1] == '"' else s

        if ind == 0:
            if k == "name":
                doc["name"] = unq(v)
            elif k == "accessor":
                idx = int(v); _ensure(doc["accessors"], idx); kind, cur = "accessor", idx
            elif k == "primitive":
                idx = int(v); _ensure(doc["primitives"], idx); kind, cur = "primitive", idx
            elif k == "mesh":
                doc["meshes"].append({"name": unq(v), "primitives": []}); kind, cur = "mesh", len(doc["meshes"]) - 1
            elif k == "node":
                doc["nodes"].append({"name": unq(v)}); kind, cur = "node", len(doc["nodes"]) - 1
            elif k == "material":
                doc["materials"].append({"name": unq(v), "params": {}, "textures": [], "lobes": []})
                kind, cur = "material", len(doc["materials"]) - 1
            elif k == "joint":
                idx = int(v); _ensure(doc["joints"], idx); kind, cur = "joint", idx
            elif k == "skin":
                idx = int(v); _ensure(doc["skins"], idx); kind, cur = "skin", idx
            elif k == "animation":
                doc["animations"].append({"name": unq(v), "samplers": [], "channels": []})
                kind, cur = "animation", len(doc["animations"]) - 1
                subkind = None
            elif k == "resource":
                idx = int(v); _ensure(doc["resources"], idx); kind, cur = "resource", idx
            continue

        if kind == "material" and ind >= 4:
            if subkind != "lobe":
                continue
            lobe = _ensure2(doc["materials"][cur]["lobes"], subcur)
            if k == "type":
                lobe["type"] = v
            elif k == "weight":
                lobe["weight"] = float(v)
            elif k == "bind":
                lobe.setdefault("binds", []).append(v)
            continue

        if kind == "animation" and ind >= 4:
            a = doc["animations"][cur]
            if subkind == "sampler":
                s = _ensure2(a["samplers"], subcur)
                if k == "time": s["time"] = int(v)
                elif k == "value": s["value"] = int(v)
                elif k == "interpolation": s["interp"] = v
            elif subkind == "channel":
                c = _ensure2(a["channels"], subcur)
                if k == "target": c["target"] = int(v)
                elif k == "path": c["path"] = v
                elif k == "sampler": c["sampler"] = int(v)
            continue

        if kind == "accessor":
            a = doc["accessors"][cur]
            if k in ("type", "count", "offset"):
                a[k] = int(v) if k != "type" else v
        elif kind == "primitive":
            p = doc["primitives"][cur]
            if k in ("topology", "material", "indices"):
                p[k] = int(v) if k in ("material", "indices") else v
            elif k == "attribute":
                tt = v.split()
                p.setdefault("attributes", {})[tt[0]] = int(tt[1])
        elif kind == "mesh":
            if k == "primitive":
                doc["meshes"][cur]["primitives"].append(int(v))
        elif kind == "node":
            doc["nodes"][cur][k] = v
        elif kind == "material":
            m = doc["materials"][cur]
            if k == "source":
                m["source"] = unq(v)
            elif k == "param":
                tt = v.split()
                if len(tt) >= 3:
                    nums = [float(x) for x in tt[2:]]
                    m["params"][tt[0]] = nums if len(nums) > 1 else nums[0]
            elif k == "texture":
                tt = v.split()
                if len(tt) >= 3:
                    m.setdefault("textures", []).append({
                        "name": tt[0], "semantic": tt[1], "resource": int(tt[2])})
            elif k == "bsdf":
                idx = int(v); _ensure(m["lobes"], idx)
                subkind, subcur = "lobe", idx
        elif kind == "resource":
            r = doc["resources"][cur]
            if k in ("name", "semantic", "file"):
                r[k] = unq(v)
            elif k == "format":
                r["format"] = int(v)
        elif kind == "joint":
            j = doc["joints"][cur]
            if k == "name": j["name"] = unq(v)
            elif k == "parent": j["parent"] = int(v)
            elif k == "inverseBind": j["ib"] = [float(x) for x in v.split()]
        elif kind == "skin":
            s = doc["skins"][cur]
            if k == "name": s["name"] = unq(v)
            elif k == "root": s["root"] = int(v)
            elif k == "joints": s["joints"] = [int(x) for x in v.split()]
            elif k == "jointsAccessor": s["jointsAccessor"] = int(v)
            elif k == "weightsAccessor": s["weightsAccessor"] = int(v)
        elif kind == "animation":
            a = doc["animations"][cur]
            if k == "sampler":
                idx = int(v); _ensure2(a["samplers"], idx); subkind, subcur = "sampler", idx
            elif k == "channel":
                idx = int(v); _ensure2(a["channels"], idx); subkind, subcur = "channel", idx
    return doc


def _ensure2(lst, idx):
    while len(lst) <= idx:
        lst.append({})
    return lst[idx]


def acc_size(t):
    return {"float": 4, "float2": 8, "float3": 12, "float4": 16,
            "uint16": 2, "uint32": 4, "uint16x4": 8}.get(t, 0)


def read_acc(blob, acc, i):
    t = acc.get("type", "float")
    off = acc.get("offset", 0) + i * acc_size(t)
    if t.startswith("float"):
        n = 1 if t == "float" else int(t[5:])
        return list(struct.unpack_from("<" + "f" * n, blob, off))
    if t == "uint16":
        return struct.unpack_from("<H", blob, off)[0]
    if t == "uint16x4":
        return list(struct.unpack_from("<4H", blob, off))
    if t == "uint32":
        return struct.unpack_from("<I", blob, off)[0]
    return None


def transcode_ktx2(resources, tex_dir):
    """Blender cannot read KTX2 directly; transcode ETC1S to PNG via ktx.exe."""
    exe = os.environ.get("UNIFY_KTX", "F:/UNIFY/third_party/ktx/bin/ktx.exe")
    if not os.path.isfile(exe):
        return
    for res in resources:
        if res.get("format") != 3:
            continue
        fn = res.get("name") or res.get("file")
        if not fn:
            continue
        src = os.path.join(tex_dir, fn)
        if not os.path.isfile(src):
            continue
        dst = os.path.join(tex_dir, os.path.splitext(fn)[0] + ".png")
        try:
            subprocess.run([exe, "extract", "--transcode", "rgba8", src, dst],
                           check=True, capture_output=True)
            res["name"] = os.path.basename(dst)
            res["file"] = os.path.basename(dst)
            res["format"] = 2
        except Exception:
            pass


def make_material(m, resources, tex_dir):
    mat = bpy.data.materials.new(m["name"])
    mat.use_nodes = True
    bsdf = next((n for n in mat.node_tree.nodes if n.type == "BSDF_PRINCIPLED"), None)
    params = m.get("params", {})
    if bsdf:
        bc = params.get("BaseColor", [0.8, 0.8, 0.8, 1.0])
        bsdf.inputs["Base Color"].default_value = tuple(bc[:4])
        if "Roughness" in params:
            bsdf.inputs["Roughness"].default_value = float(params["Roughness"])
        if "Metallic" in params:
            bsdf.inputs["Metallic"].default_value = float(params["Metallic"])

        for t in m.get("textures", []):
            ri = t.get("resource", -1)
            if not (0 <= ri < len(resources)):
                continue
            res = resources[ri]
            fn = res.get("name") or res.get("file")
            path = os.path.join(tex_dir, fn)
            if not fn or not os.path.isfile(path):
                continue
            img = bpy.data.images.load(path, check_existing=True)
            node = mat.node_tree.nodes.new("ShaderNodeTexImage")
            node.image = img
            node.location = (-320, 0)
            sem = t.get("semantic") or res.get("semantic", "")
            if sem == "Normal" and "Normal" in bsdf.inputs:
                nmap = mat.node_tree.nodes.new("ShaderNodeNormalMap")
                nmap.location = (-100, -220)
                mat.node_tree.links.new(node.outputs["Color"], nmap.inputs["Color"])
                mat.node_tree.links.new(nmap.outputs["Normal"], bsdf.inputs["Normal"])
            else:
                target = {"Albedo": "Base Color", "Roughness": "Roughness",
                          "Metallic": "Metallic"}.get(sem)
                if target and target in bsdf.inputs:
                    mat.node_tree.links.new(node.outputs["Color"], bsdf.inputs[target])

    lobes = m.get("lobes", [])
    if lobes:
        mat["unify_bsdf"] = "+".join(
            "%s(%s)" % (l.get("type", "?"), l.get("weight", 1.0)) for l in lobes)
    return mat


def make_mesh(doc, geom, prim, materials):
    attrs = prim.get("attributes", {})
    pos_acc = doc["accessors"][attrs.get("POSITION", 0)]
    n = pos_acc.get("count", 0)
    verts = [tuple(read_acc(geom, pos_acc, i)) for i in range(n)]
    faces = []
    if "indices" in prim:
        idx_acc = doc["accessors"][prim["indices"]]
        ids = [read_acc(geom, idx_acc, i) for i in range(idx_acc.get("count", 0))]
        faces = [tuple(ids[i:i + 3]) for i in range(0, len(ids) - 2, 3)]

    mesh = bpy.data.meshes.new("UnifyMesh")
    mesh.from_pydata(verts, [], faces)
    mesh.update()

    if "NORMAL" in attrs:
        na = doc["accessors"][attrs["NORMAL"]]
        normals = [tuple(read_acc(geom, na, i)) for i in range(na.get("count", 0))]
        try:
            mesh.normals_split_custom_set(normals)
        except Exception:
            pass

    if "TEXCOORD_0" in attrs:
        ua = doc["accessors"][attrs["TEXCOORD_0"]]
        uv = mesh.uv_layers.new(name="UVMap")
        vals = [read_acc(geom, ua, i) for i in range(ua.get("count", 0))]
        for i, loop in enumerate(mesh.loops):
            if i < len(vals):
                uv.data[i].uv = vals[loop.vertex_index]

    obj = bpy.data.objects.new("UnifyMesh", mesh)
    bpy.context.collection.objects.link(obj)
    mi = prim.get("material", 0)
    if mi < len(materials):
        mesh.materials.append(materials[mi])
    return obj


def make_armature(doc):
    joints = doc["joints"]
    if not joints:
        return None
    arm_data = bpy.data.armatures.new("UnifyArmature")
    arm_obj = bpy.data.objects.new("UnifyArmature", arm_data)
    bpy.context.collection.objects.link(arm_obj)
    bpy.context.view_layer.objects.active = arm_obj
    arm_obj.select_set(True)
    bpy.ops.object.mode_set(mode="EDIT")
    heads = []
    for j in joints:
        ib = j.get("ib", [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1])
        head = (ib[12], ib[13], ib[14])
        heads.append(head)
        eb = arm_data.edit_bones.new(j.get("name", "Bone"))
        eb.head = head
        eb.tail = (head[0], head[1] + 0.2, head[2])
    for i, j in enumerate(joints):
        p = j.get("parent", -1)
        if p >= 0 and p < len(arm_data.edit_bones):
            arm_data.edit_bones[i].parent = arm_data.edit_bones[p]
    bpy.ops.object.mode_set(mode="OBJECT")
    return arm_obj, heads


def make_animation(doc, geom, arm_obj):
    if not arm_obj or not doc["animations"]:
        return
    joints = doc["joints"]
    for clip in doc["animations"]:
        arm_obj.animation_data_clear()
        for ch in clip.get("channels", []):
            si = ch.get("sampler", 0)
            if si >= len(clip.get("samplers", [])):
                continue
            s = clip["samplers"][si]
            ti, vi = s.get("time"), s.get("value")
            if ti is None or vi is None:
                continue
            tacc = doc["accessors"][ti]
            vacc = doc["accessors"][vi]
            times = [read_acc(geom, tacc, k)[0] for k in range(tacc.get("count", 0))]
            path = ch.get("path", "translation")
            target = ch.get("target", 0)
            if target >= len(arm_obj.pose.bones):
                continue
            pb = arm_obj.pose.bones[target]
            prop = "location" if path == "translation" else ("rotation_quaternion" if path == "rotation" else "scale")
            for k, t in enumerate(times):
                val = read_acc(geom, vacc, k)
                setattr(pb, prop, val)
                pb.keyframe_insert(data_path=prop, frame=int(t * 24) + 1)


def apply_skin_weights(doc, geom, mesh_obj, arm_obj):
    for skin in doc["skins"]:
        ja = skin.get("jointsAccessor")
        wa = skin.get("weightsAccessor")
        if ja is None or wa is None:
            continue
        if ja >= len(doc["accessors"]) or wa >= len(doc["accessors"]):
            continue
        joints_acc = doc["accessors"][ja]
        weights_acc = doc["accessors"][wa]
        count = min(joints_acc.get("count", 0), weights_acc.get("count", 0),
                    len(mesh_obj.data.vertices))
        bones = skin.get("joints", [])
        groups = {}
        for v in range(count):
            js = read_acc(geom, joints_acc, v)
            ws = read_acc(geom, weights_acc, v)
            if not js or not ws:
                continue
            for idx, weight in zip(js, ws):
                if weight <= 0 or idx >= len(bones):
                    continue
                bone_name = doc["joints"][bones[idx]].get("name", "")
                if not bone_name:
                    continue
                if bone_name not in groups:
                    groups[bone_name] = mesh_obj.vertex_groups.new(name=bone_name)
                groups[bone_name].add([v], float(weight), 'REPLACE')


def import_unify(filepath, cli_path=None):
    if not cli_path:
        cli_path = _cli_path()
    if not cli_path or not os.path.isfile(cli_path):
        raise RuntimeError("Set UNIFY CLI path (env UNIFY_CLI or addon preferences)")

    tmp = tempfile.mkdtemp(prefix="unify_import_")
    try:
        subprocess.run([cli_path, "unpack", filepath, tmp], check=True)
        with open(os.path.join(tmp, "manifest.txt"), "r", encoding="utf-8") as f:
            doc = parse_manifest(f.read())
        with open(os.path.join(tmp, "geometry.bin"), "rb") as f:
            geom = f.read()

        tex_dir = os.path.join(tmp, "textures")
        transcode_ktx2(doc["resources"], tex_dir)
        materials = []
        for m in doc["materials"]:
            materials.append(make_material(m, doc["resources"], tex_dir))

        mesh_objs = []
        for p in doc["primitives"]:
            mesh_objs.append(make_mesh(doc, geom, p, materials))

        rig = make_armature(doc)
        if rig:
            arm_obj, _ = rig
            for obj in mesh_objs:
                apply_skin_weights(doc, geom, obj, arm_obj)
                mod = obj.modifiers.new("Armature", "ARMATURE")
                mod.object = arm_obj
            make_animation(doc, geom, arm_obj)

        return len(mesh_objs), len(materials), len(doc["joints"]), len(doc["animations"])
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


class ImportUnify(bpy.types.Operator, ImportHelper):
    bl_idname = "import_scene.unify"
    bl_label = "Import UNIFY (.unify)"
    filename_ext = ".unify"
    filter_glob: StringProperty(default="*.unify", options={'HIDDEN'})

    def execute(self, context):
        try:
            counts = import_unify(self.filepath)
        except Exception as e:
            self.report({'ERROR'}, str(e))
            return {'CANCELLED'}
        self.report({'INFO'}, "Imported %d meshes, %d materials, %d joints, %d animations"
                    % counts)
        return {'FINISHED'}


def menu_func(self, context):
    self.layout.operator(ImportUnify.bl_idname, text="UNIFY (.unify)")


def register():
    bpy.utils.register_class(UnifyImportPreferences)
    bpy.utils.register_class(ImportUnify)
    bpy.types.TOPBAR_MT_file_import.append(menu_func)


def unregister():
    bpy.types.TOPBAR_MT_file_import.remove(menu_func)
    bpy.utils.unregister_class(ImportUnify)
    bpy.utils.unregister_class(UnifyImportPreferences)


if __name__ == "__main__":
    register()
