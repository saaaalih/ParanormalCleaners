import bpy, os, sys
from mathutils import Matrix, Vector

OUTDIR = sys.argv[sys.argv.index("--")+1:][0]
os.makedirs(OUTDIR, exist_ok=True)

HEADS = {
    'Kafa_Fanus_': ('SM_Kafa_Fanus.fbx', 'Kafa_Fanus_Fis'),
    'Kafa_Pompa_': ('SM_Kafa_Pompa.fbx', 'Kafa_Pompa_Fis'),
    'Kafa_TV_':    ('SM_Kafa_TV.fbx',    'Kafa_TV_Fis'),
}

# animasyon araligini action'lardan tureterek sahneye yaz
scn = bpy.context.scene
scn.frame_start, scn.frame_end = 1, 120
print(f"### frame range {scn.frame_start}-{scn.frame_end} @ {scn.render.fps} fps  ({(scn.frame_end-scn.frame_start+1)/scn.render.fps:.2f} sn)")

for pre, (fname, rootname) in HEADS.items():
    objs = [o for o in bpy.data.objects if o.name.startswith(pre)]
    root = bpy.data.objects[rootname]
    print(f"### {fname}")

    for o in objs:
        o.hide_viewport = False
        o.hide_set(False)
    bpy.context.view_layer.update()

    # fis'i dunya orijinine tasi (cocuklar takip eder)
    before = root.matrix_world.translation.copy()
    root.matrix_world = Matrix.Translation(-before) @ root.matrix_world
    bpy.context.view_layer.update()
    print(f"   kok {rootname}: {tuple(round(v,4) for v in before)} -> (0,0,0)")

    bpy.ops.object.select_all(action='DESELECT')
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = root
    sel = [o.name for o in bpy.context.view_layer.objects if o.select_get()]
    assert len(sel) == len(objs), f"secim eksik: {len(sel)}/{len(objs)}"

    dg = bpy.context.evaluated_depsgraph_get()
    mn = Vector((1e9,)*3); mx = Vector((-1e9,)*3); tot = 0
    animated = []
    for o in objs:
        if o.animation_data and o.animation_data.action:
            animated.append(f"{o.name}({o.type[:4]})")
        if o.type != 'MESH': continue
        ev = o.evaluated_get(dg); me = ev.to_mesh()
        tot += sum(len(p.vertices)-2 for p in me.polygons); ev.to_mesh_clear()
        for c in o.bound_box:
            w = o.matrix_world @ Vector(c)
            for i in range(3):
                mn[i] = min(mn[i], w[i]); mx[i] = max(mx[i], w[i])
    nmesh = sum(1 for o in objs if o.type=='MESH')
    nempty = sum(1 for o in objs if o.type=='EMPTY')
    print(f"   {nmesh} mesh + {nempty} empty · {tot} ucgen · boy {round((mx[2]-mn[2])*100,1)} cm · taban z={round(mn[2]*100,2)} cm")
    print(f"   animasyonlu: {animated}")

    out = os.path.join(OUTDIR, fname)
    bpy.ops.export_scene.fbx(
        filepath=out,
        use_selection=True,
        object_types={'MESH', 'EMPTY'},
        use_mesh_modifiers=True,
        mesh_smooth_type='FACE',
        add_leaf_bones=False,
        primary_bone_axis='Y', secondary_bone_axis='X',
        bake_anim=True,
        bake_anim_use_all_bones=False,
        bake_anim_use_nla_strips=False,
        bake_anim_use_all_actions=False,
        bake_anim_force_startend_keying=False,
        bake_anim_step=1.0,
        bake_anim_simplify_factor=1.0,
        apply_scale_options='FBX_SCALE_UNITS',
        apply_unit_scale=True,
        global_scale=1.0,
        path_mode='AUTO',
        axis_forward='-Z', axis_up='Y',
    )
    print(f"   -> {out}  {os.path.getsize(out)} bayt")
