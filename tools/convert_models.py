#!/usr/bin/env python3
"""FBX (HuskApe / PlushMonster / GorillaPlayer / RobotCitizen / HeroPlayer ...) -> assets/models/*.omdl, plus JPEG textures.
Needs `pip install bpy pillow`. Usage: convert_models.py <folder with the three unzipped folders> <repo assets folder> [preview folder]
.omdl: "OMD1", u32 bones, u32 vertices, u32 indices; bones {char name[24]; i32 parent; f32 head[3]; f32 tail[3]};
vertices {f32 pos[3], normal[3], uv[2]; u8 joints[4]; f32 weights[4]}; u32 indices. Metres, y up, the model faces +z, _L is at +x."""
import bpy, struct, sys, os, math
from PIL import Image, ImageChops
src, out = sys.argv[1], sys.argv[2]
prev = sys.argv[3] if len(sys.argv) > 3 else None
MODELS = [("husk", "husk/HuskApe/HuskApe", ["rust", "moss", "ash"], []),
          ("plush", "plush/PlushMonster/PlushMonster", ["crimson", "black", "mould"], ["normal", "glow"]),
          ("player", "player/GorillaPlayer/GorillaPlayer", ["brown", "charcoal", "blue"], ["normal"]),
          ("plushie", "plushie/MonsterPlushie/MonsterPlushie", ["crimson", "black", "teal", "mould"], ["normal"]),   # no skeleton
          ("needle", "needle/NeedleMonster/NeedleMonster", ["rag", "ash", "rust"], ["normal", "glow"]),
          ("robot", "robot/RobotCitizen/RobotCitizen", [], []),   # flat colours: paint() makes its skins from the palette
          ("hero", "hero/HeroPlayer/HeroPlayer", ["azure", "void", "solar", "azure_glow", "void_glow", "solar_glow"], ["normal"]),
          ("polarity", "polarity/Polarity/PolarityBot", ["verdigris", "graphite", "ivory", "verdigris_glow", "graphite_glow", "ivory_glow"], ["normal"]),
          ("regent", "regent/Regent/Regent", ["crimson", "obsidian", "pearl", "crimson_glow", "obsidian_glow", "pearl_glow"], ["normal"])]
# the robot uses seven cells of its 8 x 8 palette: main, trim, metal, dark, joints, face, and the lights of its eyes
PAINTS = {"amber": None,
          "crimson": ((176, 26, 24), (232, 196, 120), (120, 112, 116), (40, 34, 38), (214, 160, 50), (255, 190, 80)),
          "cobalt": ((28, 74, 190), (220, 228, 240), (126, 138, 160), (30, 36, 52), (190, 40, 44), (110, 200, 255)),
          "jade": ((26, 130, 74), (208, 220, 170), (110, 124, 116), (30, 44, 38), (206, 170, 60), (150, 255, 120)),
          "ghost": ((226, 230, 236), (150, 160, 176), (170, 178, 190), (62, 68, 80), (90, 200, 230), (120, 240, 255)),
          "midnight": ((26, 22, 44), (96, 60, 170), (72, 70, 96), (16, 14, 24), (170, 60, 220), (220, 110, 255))}
def paint(palette):
    cells = {"main": (3, 3), "trim": (2, 3), "metal": (5, 3), "dark": (4, 3), "joint": (6, 3), "eyes": (0, 4)}
    for name, c in PAINTS.items():
        im = Image.open(palette).convert("RGB"); glow = Image.new("RGB", im.size, (0, 0, 0)); u = im.size[0] // 8
        if c:
            for k, col in zip(cells, c): im.paste(col, (cells[k][0] * u, cells[k][1] * u, (cells[k][0] + 1) * u, (cells[k][1] + 1) * u))
        e = cells["eyes"]; box = (e[0] * u, e[1] * u, (e[0] + 1) * u, (e[1] + 1) * u)
        glow.paste(im.getpixel((box[0] + 2, box[1] + 2)), box)
        im.save(os.path.join(out, "tex", "robot_%s.jpg" % name), quality=96, subsampling=0); glow.save(os.path.join(out, "tex", "robot_%s_glow.jpg" % name), quality=96, subsampling=0)
def rival(src_dir):   # the other side's hero: the azure one with red where it was blue, a black cape and hot lights
    for part in ("", "_glow"):
        im = Image.open(os.path.join(src_dir, "HeroPlayer_azure%s.png" % part)).convert("RGB").resize((1024, 1024), Image.LANCZOS)
        r, g, b = im.split()
        if part: out_im = Image.merge("RGB", (b, r.point(lambda v: v * 9 // 10 + 20 if v > 40 else v), r.point(lambda v: v // 4)))
        else:
            red = Image.merge("RGB", (b.point(lambda v: min(255, v * 5 // 4)), r.point(lambda v: v * 3 // 5), r.point(lambda v: v * 3 // 5)))
            cape = Image.merge("RGB", (r.point(lambda v: v // 6), g.point(lambda v: v // 3), r.point(lambda v: v // 5)))
            blue = ImageChops.subtract(b, r).point(lambda v: 255 if v > 6 else 0); crimson = ImageChops.subtract(r, ImageChops.add(g, g)).point(lambda v: 255 if v > 12 else 0)
            out_im = Image.composite(red, im, blue); out_im = Image.composite(cape, out_im, crimson)
        out_im.save(os.path.join(out, "tex", "hero_crimson%s.jpg" % part), quality=92)
def yup(v): return (v[0], v[2], -v[1])
for name, path, skins, extra in MODELS:
    if not os.path.exists(os.path.join(src, path + ".fbx")): continue   # only what was handed in is converted again
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=os.path.join(src, path + ".fbx"))
    arm = next((o for o in bpy.data.objects if o.type == "ARMATURE"), None)
    ob = next(o for o in bpy.data.objects if o.type == "MESH")
    bones = list(arm.data.bones) if arm else []
    order = []
    def visit(b):
        order.append(b)
        for c in b.children: visit(c)
    for b in bones:
        if b.parent is None: visit(b)
    idx = {b.name: i for i, b in enumerate(order)}
    me = ob.data
    me.calc_loop_triangles()
    M = ob.matrix_world; N = M.to_3x3().inverted().transposed()
    uv = me.uv_layers[0].data
    gname = {g.index: g.name for g in ob.vertex_groups}
    verts, vmap, ind = [], {}, []
    cn = me.corner_normals
    for t in me.loop_triangles:
        for li in t.loops:
            vi = me.loops[li].vertex_index
            p = yup(M @ me.vertices[vi].co); n = yup((N @ cn[li].vector).normalized()); u = uv[li].uv
            ws = sorted(((g.weight, idx[gname[g.group]]) for g in me.vertices[vi].groups if gname.get(g.group) in idx and g.weight > 0), reverse=True)[:4]
            s = sum(w for w, _ in ws) or 1
            ws = [(w / s, j) for w, j in ws] + [(0.0, 0)] * (4 - len(ws))
            if not order: ws = [(1.0, 0)] + [(0.0, 0)] * 3
            key = (vi, round(n[0], 3), round(n[1], 3), round(n[2], 3), round(u[0], 5), round(u[1], 5))
            if key not in vmap:
                vmap[key] = len(verts)
                verts.append(struct.pack("<8f4B4f", *p, *n, u[0], 1 - u[1], *[j for _, j in ws], *[w for w, _ in ws]))
            ind.append(vmap[key])
    with open(os.path.join(out, "models", name + ".omdl"), "wb") as f:
        f.write(b"OMD1" + struct.pack("<3I", max(1, len(order)), len(verts), len(ind)))
        if not order: f.write(struct.pack("<24si6f", b"root", -1, 0, 0, 0, 0, 1, 0))
        for b in order:
            f.write(struct.pack("<24si6f", b.name.encode(), idx[b.parent.name] if b.parent else -1, *yup(arm.matrix_world @ b.head_local), *yup(arm.matrix_world @ b.tail_local)))
        f.write(b"".join(verts)); f.write(struct.pack("<%dI" % len(ind), *ind))
    print(name, len(order), "bones", len(verts), "verts", len(ind) // 3, "tris")
    if name == "robot": paint(os.path.join(src, "robot/RobotCitizen/RobotPalette.png"))
    if name == "hero": rival(os.path.join(src, "hero/HeroPlayer"))
    for s in skins + extra:
        im = Image.open(os.path.join(src, path + "_" + s + ".png")).convert("RGB")
        if max(im.size) > 1024: im = im.resize((1024, 1024), Image.LANCZOS)
        im.save(os.path.join(out, "tex", "%s_%s.jpg" % (name, s)), quality=93, subsampling=0)
    if prev and skins:
        sc = bpy.context.scene
        cam = bpy.data.objects.new("c", bpy.data.cameras.new("c")); sc.collection.objects.link(cam); sc.camera = cam
        from mathutils import Vector
        cam.location = (1.1, -2.1, 1.1); cam.rotation_euler = (Vector((0, -0.05, 0.55)) - cam.location).to_track_quat("-Z", "Y").to_euler()
        l = bpy.data.objects.new("l", bpy.data.lights.new("l", "SUN")); l.data.energy = 3; l.rotation_euler = (0.7, 0.3, 0.4); sc.collection.objects.link(l)
        w = bpy.data.worlds.new("w"); sc.world = w; w.use_nodes = True; w.node_tree.nodes["Background"].inputs[0].default_value = (.5, .5, .55, 1)
        mat = bpy.data.materials.new("m"); mat.use_nodes = True; nt = mat.node_tree
        tx = nt.nodes.new("ShaderNodeTexImage"); tx.image = bpy.data.images.load(os.path.abspath(os.path.join(src, path + "_" + skins[0] + ".png")))
        nt.links.new(tx.outputs[0], nt.nodes["Principled BSDF"].inputs[0]); me.materials.clear(); me.materials.append(mat)
        sc.render.engine = "CYCLES"; sc.cycles.samples = 12; sc.render.resolution_x = sc.render.resolution_y = 520; sc.view_settings.view_transform = "Standard"
        sc.render.filepath = os.path.join(prev, name + ".png"); bpy.ops.render.render(write_still=True)
