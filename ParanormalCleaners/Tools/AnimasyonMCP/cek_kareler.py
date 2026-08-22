import json
SEQ = {"refPath": "/Game/Characters/Oyuncu/Animasyonlar/LS_Yuruyus.LS_Yuruyus"}
S = "animation_toolset.toolsets.sequencer.SequencerTools."

def t(name, **kw):
    return execute_tool(name, json.dumps(kw))["returnValue"]

def cap(loc, rot):
    return t("EditorToolset.EditorAppToolset.CaptureViewport",
             captureTransform={"location": loc, "rotation": rot, "scale": {"x":1.0,"y":1.0,"z":1.0}},
             annotations={"gridSpacing": 0, "maxLabelDistance": 0}, bShowUI=False)["image"]

def run():
    t(S + "open_sequence", sequence=SEQ)
    out = {}
    for f in [0, 3, 6, 9, 12, 15, 18, 21]:
        t(S + "set_playhead_frame", frame=f)
        t(S + "set_playhead_frame", frame=f)
        out["k%02d" % f] = cap({"x": 210.0, "y": 0.0, "z": 55.0},
                               {"pitch": -3.0, "yaw": 180.0, "roll": 0.0})
    return out
