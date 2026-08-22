import json

CRP = "/Game/Characters/Oyuncu/Animasyonlar/CR_Karakter.CR_Karakter"
CR = {"refPath": CRP}
G  = {"refPath": CRP + ":RigVMModel"}
TS = "animation_toolset.toolsets.controlrig.ControlRigTools."

# Yurume icin surulecek kemikler (rig sirasi: kok -> govde -> uzuvlar)
BONES = ["Kok", "Govde", "Gogus", "Kol_L", "Kol_R", "Bacak_L", "Bacak_R",
         "Karakter_Ayak_Sol", "Karakter_Ayak_Sag"]

IDENT = {"location": {"x": 0.0, "y": 0.0, "z": 0.0},
         "rotation": {"pitch": 0.0, "yaw": 0.0, "roll": 0.0},
         "scale": {"x": 1.0, "y": 1.0, "z": 1.0}}


def call(n, **kw):
    return execute_tool(TS + n, json.dumps(kw))["returnValue"]


def pin(node, name):
    return {"refPath": node["refPath"] + "." + name}


def set_pin(node, name, value):
    call("set_pin_value", control_rig=CR, graph=G, pin=pin(node, name), value=value)


def set_item(node, etype, ename):
    # struct pin: once tek parca dene, olmazsa alt pinlere yaz
    try:
        set_pin(node, "Item", '(Type=%s,Name="%s")' % (etype, ename))
    except Exception:
        set_pin(node, "Item.Type", etype)
        set_pin(node, "Item.Name", ename)


def run():
    log = {"controls": [], "errors": []}

    # 1) grafigi sifirla
    for n in call("list_nodes", control_rig=CR, graph=G):
        call("delete_node", control_rig=CR, graph=G, node=n)

    # 2) artik test kontrolunu temizle
    for c in call("get_all_controls", control_rig=CR):
        if c["name"].startswith("TEST"):
            try:
                call("remove_element", control_rig=CR, item=c)
            except Exception as e:
                log["errors"].append("TEST_CTRL silinemedi: " + str(e)[:120])

    # 3) Forward Solve olayi
    ev = call("create_node", control_rig=CR, graph=G, node_type="RigUnit_BeginExecution",
              position={"x": -400.0, "y": 0.0}, node_name="ForwardSolve")
    ev_pins = [p["refPath"].split(".")[-1] for p in call("list_pins", control_rig=CR, node=ev)]
    log["event_pins"] = ev_pins
    exec_out = pin(ev, ev_pins[0])

    existing = set(c["name"] for c in call("get_all_controls", control_rig=CR))

    for i, bone in enumerate(BONES):
        y = i * 260.0
        ctrl_name = bone + "_Ctrl"
        bone_key = {"type": "Bone", "name": bone}

        # 4) kontrol: kemigin EBEVEYNINE bagli, degeri saf delta kalsin diye offset kimlik
        if ctrl_name not in existing:
            parent = call("get_parent", control_rig=CR, item=bone_key)
            call("add_control", control_rig=CR, name=ctrl_name, parent=parent,
                 settings={"animationType": "AnimationControl", "controlType": "EulerTransform",
                           "displayName": ctrl_name})
        ctrl_key = {"type": "Control", "name": ctrl_name}
        # olcek 0 gelmesin: hem baslangic hem guncel kimlik
        call("set_local_transform", control_rig=CR, item=ctrl_key, transform=IDENT, initial=True)
        call("set_local_transform", control_rig=CR, item=ctrl_key, transform=IDENT, initial=False)
        log["controls"].append(ctrl_name)

        # 5) dugumler
        rest = call("create_node", control_rig=CR, graph=G, node_type="RigUnit_GetTransform",
                    position={"x": -100.0, "y": y}, node_name="Rest_" + bone)
        set_item(rest, "Bone", bone)
        set_pin(rest, "Space", "LocalSpace")
        set_pin(rest, "bInitial", "true")

        delta = call("create_node", control_rig=CR, graph=G, node_type="RigUnit_GetTransform",
                     position={"x": -100.0, "y": y + 110.0}, node_name="Delta_" + bone)
        set_item(delta, "Control", ctrl_name)
        set_pin(delta, "Space", "LocalSpace")
        set_pin(delta, "bInitial", "false")

        absn = call("create_node", control_rig=CR, graph=G,
                    node_type="/Script/RigVM.RigVMFunction_MathTransformMakeAbsolute",
                    position={"x": 260.0, "y": y}, node_name="Abs_" + bone)

        setn = call("create_node", control_rig=CR, graph=G, node_type="RigUnit_SetTransform",
                    position={"x": 560.0, "y": y}, node_name="Set_" + bone)
        set_item(setn, "Bone", bone)
        set_pin(setn, "Space", "LocalSpace")
        set_pin(setn, "bPropagateToChildren", "true")

        # 6) baglantilar: rest -> Parent, delta -> Local, Global -> Value
        call("connect_pins", control_rig=CR, graph=G, source_pin=pin(rest, "Transform"),
             target_pin=pin(absn, "Parent"))
        call("connect_pins", control_rig=CR, graph=G, source_pin=pin(delta, "Transform"),
             target_pin=pin(absn, "Local"))
        call("connect_pins", control_rig=CR, graph=G, source_pin=pin(absn, "Global"),
             target_pin=pin(setn, "Value"))
        call("connect_pins", control_rig=CR, graph=G, source_pin=exec_out,
             target_pin=pin(setn, "ExecutePin"))
        exec_out = pin(setn, "ExecutePin")

    execute_tool("editor_toolset.toolsets.asset.AssetTools.save_assets",
                 json.dumps({"asset_paths": [CRP.split(".")[0]]}))

    log["node_count"] = len(call("list_nodes", control_rig=CR, graph=G))
    log["all_controls"] = [c["name"] for c in call("get_all_controls", control_rig=CR)]
    return log
