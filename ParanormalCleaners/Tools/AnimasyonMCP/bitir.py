import json
K = "/Game/Characters/Oyuncu/Animasyonlar"
SEQ  = {"refPath": K + "/LS_Yuruyus.LS_Yuruyus"}
ANIM = {"refPath": K + "/A_Karakter_Yuruyus.A_Karakter_Yuruyus"}
WORLD = {"refPath": "/Game/Maps/Lvl_AnimStudyo.Lvl_AnimStudyo"}
S  = "animation_toolset.toolsets.sequencer.SequencerTools."
IE = "animation_toolset.toolsets.import_export.SequencerImportExportTools."
A  = "editor_toolset.toolsets.asset.AssetTools."

def t(n, **kw): return execute_tool(n, json.dumps(kw))["returnValue"]

def run():
    out = {}
    t(S + "open_sequence", sequence=SEQ)
    # dikissiz dongu: 24. kare 0. karenin kopyasi, disarida biraksin
    t(S + "set_playback_range", sequence=SEQ, start_frame=0, end_frame=23)
    b = t(S + "get_bindings", sequence=SEQ)[0]
    out["bake"] = t(IE + "export_anim_sequence", world=WORLD, sequence=SEQ,
                    anim_sequence=ANIM, binding=b, create_link=False)
    out["kaydet"] = t(A + "save_assets", asset_paths=[
        K + "/A_Karakter_Yuruyus", K + "/LS_Yuruyus", K + "/CR_Karakter",
        "/Game/Maps/Lvl_AnimStudyo"])
    return out
