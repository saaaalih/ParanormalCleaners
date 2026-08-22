import json, math

CRP = "/Game/Characters/Oyuncu/Animasyonlar/CR_Karakter.CR_Karakter"
CR  = {"refPath": CRP}
SEQ = {"refPath": "/Game/Characters/Oyuncu/Animasyonlar/LS_Yuruyus.LS_Yuruyus"}
CRA = "/Game/Characters/Oyuncu/Animasyonlar/CR_Karakter"
S  = "animation_toolset.toolsets.sequencer.SequencerTools."
CS = "animation_toolset.toolsets.controlrig_sequencer.SequencerControlRigTools."
TS = "animation_toolset.toolsets.controlrig.ControlRigTools."

# ================= YURUYUS AYARLARI =================
FPS         = 24
N           = 24      # tam dongu (0..24; 24 == 0)
BACAK_ACI   = 14.0    # bacak salinim tepe acisi (derece)
KOL_ACI     = 12.0    # kol karsi salinimi (dunya-X)
AYAK_DUZ    = 1.0     # 1 = ayak stance boyunca yere paralel
TOPUK_ACI   = 7.0     # topuk vurusu / parmak itisi accenti
ADIM_KALDIR = 5.0     # salinim bacaginin yerden kalkis yuksekligi (cm)
ZIPLAMA     = 3.0     # kalca dikey bounce (cm, tepeden tepeye)
YALPA       = 1.6     # yanal kalca kaymasi (cm)
KALCA_BUR   = 3.0     # pelvis burulmasi (derece)
GOVDE_BUR   = 4.0     # govde karsi burulmasi
GOGUS_BUR   = 2.0
ONE_YATMA   = 3.0     # sabit one egilme
# ==== rig sabitleri (olculdu) ====
KALCA_Z     = 75.0    # kalca kemiginin dinlenme yuksekligi (cm)
BACAK_UZ    = 0.6654  # ayak kemiginin bacak-yerel Y offseti
BACAK_YAN   = 0.0527  # ... yerel Z offseti
OLCEK       = 100.0
BACAK_ROLL0 = -94.086  # bacagin dinlenme dunya roll'u
YER_Z       = 9.0      # ayak kemiginin yerdeyken yuksekligi

D2R = math.pi / 180.0
R2D = 180.0 / math.pi


def t(name, **kw):
    return execute_tool(name, json.dumps(kw))["returnValue"]


def rot_matrix(pitch, yaw, roll):
    SP, CP = math.sin(pitch*D2R), math.cos(pitch*D2R)
    SY, CY = math.sin(yaw*D2R), math.cos(yaw*D2R)
    SR, CR = math.sin(roll*D2R), math.cos(roll*D2R)
    return [[CP*CY, CP*SY, SP],
            [SR*SP*CY - CR*SY, SR*SP*SY + CR*CY, -SR*CP],
            [-(CR*SP*CY + SR*SY), CY*SR - CR*SP*SY, CR*CP]]


def mmul(A, B):
    return [[sum(A[i][k]*B[k][j] for k in range(3)) for j in range(3)] for i in range(3)]


def mtrans(A):
    return [[A[j][i] for j in range(3)] for i in range(3)]


def mat_to_rot(M):
    x, y, z = M[0], M[1], M[2]
    pitch = math.atan2(x[2], math.sqrt(x[0]*x[0] + x[1]*x[1])) * R2D
    yaw = math.atan2(x[1], x[0]) * R2D
    sy = rot_matrix(pitch, yaw, 0.0)[1]
    dot = lambda a, b: sum(a[i]*b[i] for i in range(3))
    roll = math.atan2(dot(z, sy), dot(y, sy)) * R2D
    return pitch, yaw, roll


def dunya_x(R, aci):
    return mat_to_rot(mmul(mmul(R, rot_matrix(0.0, 0.0, aci)), mtrans(R)))


def ayak_z(theta, s, bob):
    """Bacak delta acisi + boy olcegi + kalca bob'undan ayak kemiginin dunya Z'si."""
    phi = (BACAK_ROLL0 + theta) * D2R
    zl = BACAK_UZ*OLCEK*s*math.sin(phi) - BACAK_YAN*OLCEK*math.cos(phi)
    return KALCA_Z + bob + (-zl if False else zl*-1.0) * -1.0 + 0.0  # asagida acik yazildi


def ayak_z_dogru(theta, s, bob):
    phi = (BACAK_ROLL0 + theta) * D2R
    # v = (0, -UZ*s, -YAN) satir-vektor olarak roll matrisiyle donduruluyor
    y, z = -BACAK_UZ*OLCEK*s, -BACAK_YAN*OLCEK
    CR, SR = math.cos(phi), math.sin(phi)
    zp = -y*SR + z*CR
    yp = y*CR + z*SR
    return KALCA_Z + bob + zp, yp


def olcek_coz(theta, bob, hedef_z):
    """Ayak kemigini hedef_z'ye getiren bacak boyu olcegi."""
    phi = (BACAK_ROLL0 + theta) * D2R
    CR, SR = math.cos(phi), math.sin(phi)
    # hedef_z = KALCA_Z + bob + (BACAK_UZ*OLCEK*s)*SR + (-BACAK_YAN*OLCEK)*CR
    pay = hedef_z - KALCA_Z - bob + BACAK_YAN*OLCEK*CR
    return pay / (BACAK_UZ*OLCEK*SR)


def key(ctrl, frame, p=0.0, y=0.0, r=0.0, lx=0.0, ly=0.0, lz=0.0, sy=1.0):
    t(CS + "set_euler_transform", sequence=SEQ, control_rig_asset_path=CRA, control_name=ctrl,
      frame=frame, location_x=lx, location_y=ly, location_z=lz,
      rotation_pitch=p, rotation_yaw=y, rotation_roll=r,
      scale_x=1.0, scale_y=sy, scale_z=1.0, set_key=True)


def run():
    t(S + "open_sequence", sequence=SEQ)
    t(S + "set_display_rate", sequence=SEQ, numerator=FPS, denominator=1)
    t(S + "set_playback_range", sequence=SEQ, start_frame=0, end_frame=N)

    kolR = {}
    for b in ("Kol_L", "Kol_R"):
        g = t(TS + "get_global_transform", control_rig=CR, item={"type": "Bone", "name": b}, initial=True)
        kolR[b] = rot_matrix(g["rotation"]["pitch"], g["rotation"]["yaw"], g["rotation"]["roll"])

    rapor = []
    for f in range(N + 1):
        u = f / float(N)
        ph = 2.0 * math.pi * u
        c, s2 = math.cos(ph), math.sin(ph)
        bob = -ZIPLAMA / 2.0 * math.cos(2.0 * ph)

        # --- bacak acilari: negatif = ileri ---
        th = {"L": -BACAK_ACI * c, "R": +BACAK_ACI * c}
        # --- basma / salinim fazi: sol bacak ph[0,pi] basiyor ---
        faz = {"L": ph, "R": (ph + math.pi) % (2.0 * math.pi)}

        olc, ayak_r = {}, {}
        for k in ("L", "R"):
            p = faz[k]
            if p <= math.pi:                      # BASMA: ayak yerde
                hedef = YER_Z
                accent = -TOPUK_ACI * math.cos(p)  # basta topuk, sonda parmak
            else:                                  # SALINIM: ayak havada
                hedef = YER_Z + ADIM_KALDIR * math.sin(p - math.pi)
                accent = TOPUK_ACI * 0.4
            olc[k] = olcek_coz(th[k], bob, hedef)
            ayak_r[k] = -AYAK_DUZ * th[k] + accent

        key("Bacak_L_Ctrl", f, r=th["L"], sy=olc["L"])
        key("Bacak_R_Ctrl", f, r=th["R"], sy=olc["R"])
        key("Karakter_Ayak_Sol_Ctrl", f, r=ayak_r["L"])
        key("Karakter_Ayak_Sag_Ctrl", f, r=ayak_r["R"])

        key("Kok_Ctrl", f, ly=bob/100.0, lx=(YALPA*s2)/100.0, p=KALCA_BUR*c)
        key("Govde_Ctrl", f, p=-GOVDE_BUR*c, r=-ONE_YATMA)
        key("Gogus_Ctrl", f, p=-GOGUS_BUR*c)

        pl, yl, rl = dunya_x(kolR["Kol_L"], +KOL_ACI*c)
        pr, yr, rr = dunya_x(kolR["Kol_R"], -KOL_ACI*c)
        key("Kol_L_Ctrl", f, p=pl, y=yl, r=rl)
        key("Kol_R_Ctrl", f, p=pr, y=yr, r=rr)

        if f % 3 == 0:
            zl, yl2 = ayak_z_dogru(th["L"], olc["L"], bob)
            zr, yr2 = ayak_z_dogru(th["R"], olc["R"], bob)
            rapor.append({"f": f, "solZ": round(zl, 2), "solY": round(yl2, 1),
                          "sagZ": round(zr, 2), "sagY": round(yr2, 1),
                          "olcekL": round(olc["L"], 3), "olcekR": round(olc["R"], 3)})
    return {"rapor": rapor}
