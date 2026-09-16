import bpy, os, sys
from mathutils import Matrix, Vector

OUT = sys.argv[sys.argv.index("--")+1:][0]
os.makedirs(os.path.dirname(OUT), exist_ok=True)

ARM = 'Karakter_Iskelet'
# Dengeli butce: govde ham kafes, uzuvlar 1 seviye subdiv, soketler ham
LEVELS = {
    'Karakter_Govde': 0,
    'Karakter_El_Sag': 1, 'Karakter_El_Sol': 1,
    'Karakter_Ayak_Sag': 1, 'Karakter_Ayak_Sol': 1,
    'Karakter_Bacak_Sag': 1, 'Karakter_Bacak_Sol': 1,
    'Karakter_Kol_Sag': 1, 'Karakter_Kol_Sol': 1,
    'Karakter_Soket_Govde': 0, 'Karakter_Soket_Halka': 0, 'Karakter_Soket_Ic': 0,
}

arm = bpy.data.objects[ARM]
meshes = [bpy.data.objects[n] for n in LEVELS]

print("### 1. Subsurf ayarlaniyor")
for name, lvl in LEVELS.items():
    ob = bpy.data.objects[name]
    ss = next((m for m in ob.modifiers if m.type == 'SUBSURF'), None)
    if not ss:
        print(f"   {name}: subsurf yok, atlandi"); continue
    if lvl == 0:
        ob.modifiers.remove(ss); print(f"   {name}: subsurf kaldirildi")
    else:
        ss.levels = ss.render_levels = lvl
        # shape key yoksa modifier'i pisir, boylece export'ta 'apply modifiers' gerekmesin
        if ob.data.shape_keys:
            print(f"   {name}: shape key var, subsurf lvl={lvl} birakildi (export uygular)")
        else:
            bpy.context.view_layer.objects.active = ob
            bpy.ops.object.modifier_apply(modifier=ss.name)
            print(f"   {name}: subsurf lvl={lvl} pisirildi -> {len(ob.data.vertices)} vertex")

print("### 2. Armature dunya orijinine tasiniyor")
before = arm.matrix_world.translation.copy()
arm.matrix_world = Matrix.Translation(-before) @ arm.matrix_world
bpy.context.view_layer.update()
print(f"   {tuple(round(v,3) for v in before)} -> {tuple(round(v,3) for v in arm.matrix_world.translation)}")

# dunya sinirlarini olc
dg = bpy.context.evaluated_depsgraph_get()
mn = Vector((1e9,)*3); mx = Vector((-1e9,)*3); tot = 0
for ob in meshes:
    ev = ob.evaluated_get(dg); me = ev.to_mesh()
    tot += sum(len(p.vertices)-2 for p in me.polygons)
    ev.to_mesh_clear()
    for c in ob.bound_box:
        w = ob.matrix_world @ Vector(c)
        for i in range(3):
            mn[i] = min(mn[i], w[i]); mx[i] = max(mx[i], w[i])
print(f"   dunya min={tuple(round(v,4) for v in mn)} max={tuple(round(v,4) for v in mx)}")
print(f"   boy={round((mx[2]-mn[2])*100,1)} cm  genislik={round((mx[0]-mn[0])*100,1)} cm")
print(f"   TOPLAM UCGEN = {tot}")

print("### 3. Secim")
# KRITIK: armature hide_viewport=True ise select_set sessizce basarisiz olur -> iskelet export'a girmez
for ob in meshes + [arm]:
    ob.hide_viewport = False
    ob.hide_set(False)
bpy.context.view_layer.update()
bpy.ops.object.select_all(action='DESELECT')
for ob in meshes + [arm]:
    ob.select_set(True)
bpy.context.view_layer.objects.active = arm
sel = [o.name for o in bpy.context.view_layer.objects if o.select_get()]
print(f"   gercekten secilen ({len(sel)}): {sel}")
assert arm.select_get(), "ARMATURE SECILEMEDI"


g = bpy.data.objects['Karakter_Govde']
print(f"   Govde: vgroup={len(g.vertex_groups)} shapekey={[k.name for k in g.data.shape_keys.key_blocks] if g.data.shape_keys else []} mods={[m.type for m in g.modifiers]}")

print("### 4. Export ->", OUT)
bpy.ops.export_scene.fbx(
    filepath=OUT,
    use_selection=True,
    object_types={'ARMATURE', 'MESH'},
    use_mesh_modifiers=True,
    mesh_smooth_type='FACE',
    add_leaf_bones=False,
    primary_bone_axis='Y', secondary_bone_axis='X',
    bake_anim=False,
    apply_scale_options='FBX_SCALE_UNITS',
    apply_unit_scale=True,
    global_scale=1.0,
    path_mode='AUTO',
    axis_forward='-Z', axis_up='Y',
)
print("### bitti:", os.path.getsize(OUT), "bayt")
