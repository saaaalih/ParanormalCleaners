# Oyuncu Yürüyüş Animasyonu — Control Rig + Sequencer boru hattı

> Ana karakterin (`karakter_UE5`) yürüyüş döngüsü. Eski yarım kalan animasyon denemeleri
> silindi, her şey sıfırdan kuruldu. Tarih: 2026-08-22 · UE 5.8

---

## 1. Silinenler (2026-08-22)

| Asset | Neydi |
|---|---|
| `Content/Characters/Oyuncu/NewLevelSequence` | 923 KB'lık yarım kalmış Sequencer denemesi (FK Control Rig track'i) |
| `Content/Characters/Oyuncu/karakter_UE5_CtrlRig` | İçi doldurulmamış Control Rig |

Yedekleri oturum scratchpad'ine alındı ama **git'e girmemişlerdi**, kalıcı kayıt yok.
Hayalet tarafına (`GhostAnimationComponent`) dokunulmadı.

## 2. Yeni kurulan

`Content/Characters/Oyuncu/Animasyonlar/` altında:

| Asset | Görev |
|---|---|
| `CR_Karakter` | FK Control Rig — 9 kontrol, 37 düğüm |
| `LS_Yuruyus` | **Düzenlenebilir kaynak**: yürüyüşün keyleri burada (24 fps, 0-23 kare) |
| `A_Karakter_Yuruyus` | Oyunun kullanacağı **AnimSequence** (LS_Yuruyus'tan bake edildi) |

Ayrıca `Content/Maps/Lvl_AnimStudyo` — animasyon tezgâhı haritası. İçinde
`Anim_Karakter` adlı `SkeletalMeshActor` var, `LS_Yuruyus` ona bağlı. Oyun haritalarına
hiç dokunulmuyor.

## 3. Rig tasarımı — neden böyle

Rig'in dinlenme pozu tuzaklı (bkz. `character.md` §0): kök kemik ×100 ölçekli, kemikler
Blender'ın "+Y boyunca" kuralıyla dizili. Kemiğe **ham** değer yazmak bu yüzden işe yaramaz.

`CR_Karakter` her kemik için şu zinciri kuruyor:

```
GetTransform(kemik, Local, Initial=true)  ──► Parent ┐
                                                     ├─► MakeAbsolute ──► SetTransform(kemik, Local)
GetTransform(kontrol, Local)              ──► Local  ┘
```

Yani **kontrolün değeri dinlenme pozunun üstüne binen bir delta**. Sonuç: bütün kontroller
sıfırdayken karakter doğal pozunda durur, animatör sıfırdan başlar, rig'in eğriliği
görünmez. Kontroller: `Kok_Ctrl`, `Govde_Ctrl`, `Gogus_Ctrl`, `Kol_L/R_Ctrl`,
`Bacak_L/R_Ctrl`, `Karakter_Ayak_Sol/Sag_Ctrl` (hepsi EulerTransform).

> Rig'de kullanılmayan bir `TEST_CTRL` duruyor — MCP'de hiyerarşi elemanı silme aracı yok,
> zararsız. Control Rig editöründe elle silinebilir.

### Ölçülen rig gerçekleri (bunlar olmadan eksenler bulunamaz)

| Konu | Değer |
|---|---|
| Karakterin doğal önü | **+Y** (oyunda BP'de Yaw -90 ile +X'e çevriliyor) |
| Kalça (`Kok`) dinlenme yüksekliği | 75 cm · ayak kemiği yerdeyken **Z = 9 cm** |
| Bacak uzunluğu (kalça→ayak) | yerel 0.6654 × 100 = **66.5 cm** |
| `Bacak_L/R` dinlenme dünya roll'u | **-94.086°** |
| Bacak salınım ekseni | **roll** — negatif = ileri (pitch kemiğin kendi ekseni, görünmez) |
| `Kok/Govde/Gogus` yerel eksenleri | X = dünya X · **Y = dünya Z (yukarı)** · Z = dünya -Y |
| → yani | `pitch` = dikey eksende burulma, `roll` = öne yatma, `location Y` = zıplama |
| `Kok` öteleme birimi | yerel **0.01 = 1 cm** |
| Ayak kemikleri | dinlenme dünya dönüşü kimlik → `roll` doğrudan topuk/parmak açısı |
| Kollar | omuz eğik durduğu için tek kanal yetmez; **dünya-X dönüşü** rig eksenine çevriliyor (`Delta = R · Rx(θ) · Rᵀ`) |

## 4. Yürüyüşün modeli

Sarkaç bacak problemi: uzuvlar tek kemik (diz yok). Bacak düz sallanınca ayak salınımın
uçlarında **havada kalır**, geçiş anında **yere gömülür**. Çözüm: bacak kemiğinin
**boyu (scale Y) animasyonlu** — her karede ayağı hedef yüksekliğe getiren ölçek
analitik olarak çözülüyor:

```
hedef_z = KALCA_Z + bob + (BACAK_UZ·100·s)·sin(φ) − BACAK_YAN·100·cos(φ),   φ = -94.086° + θ
```

- **Basma fazı** (yarım döngü): hedef = 9 cm → ayak yere çivilenir, kayma yok
- **Salınım fazı**: hedef = 9 + 5·sin(...) → ayak 5 cm kalkıp iner

Ölçülen sonuç: basan ayak tam 9.00 cm'de sabit, salınan ayak 14 cm'e çıkıyor,
adım boyu **32 cm**, bacak boyu oynaması sadece **±%5** (karakter zaten balon gövdeli,
hafif squash yakışıyor).

### Ayar düğmeleri — `scratchpad/yuru2.py` başındaki sabitler

| Sabit | Değer | Ne yapar |
|---|---|---|
| `N` / `FPS` | 24 / 24 | tam döngü 1 saniye (2 adım) |
| `BACAK_ACI` | 14° | adım boyu (büyütünce kalça daha çok çömelir) |
| `KOL_ACI` | 12° | kolların karşı salınımı |
| `AYAK_DUZ` / `TOPUK_ACI` | 1.0 / 7° | ayak yere paralel kalsın + topuk-parmak accenti |
| `ADIM_KALDIR` | 5 cm | salınan ayağın yerden kalkışı |
| `ZIPLAMA` / `YALPA` | 3 / 1.6 cm | kalçanın dikey bounce'u ve yanal yalpası |
| `KALCA_BUR` / `GOVDE_BUR` / `GOGUS_BUR` | 3 / 4 / 2° | pelvis burulması ve gövdenin karşı burulması |
| `ONE_YATMA` | 3° | sabit öne eğilme |

## 5. Yeniden pişirme (bake) sırası

1. `yuru2.py` sabitlerini değiştir → editörde çalıştır (keyler `LS_Yuruyus`'a yazılır)
2. `LS_Yuruyus` playback range = **0..23** (24. kare 0'ın kopyası; dışarıda kalmalı yoksa döngüde takılma olur)
3. `SequencerImportExportTools.export_anim_sequence(world, sequence, A_Karakter_Yuruyus, binding)`
4. Asset'i kaydet

> **Tuzak:** `export_anim_sequence` hedef olarak **var olan** bir AnimSequence ister ve
> MCP'de AnimSequence yaratan araç yok. İlk kap şöyle üretildi: sequence → `export_fbx` →
> `SkeletalMeshTools.import_file(..., import_animations=True)`. Import iki asset üretir
> (`<ad>` SkeletalMesh + `<ad>_Anim` AnimSequence); mesh silinip anim asıl adına taşındı.
> FBX gidiş-dönüşü kemik ölçeği izlerini törpülediği için **nihai pişirme doğrudan
> `export_anim_sequence` ile** yapıldı — FBX sadece kabı yaratmak içindi.
>
> Bir başka tuzak: başka bir iskeletin animasyonunu çoğaltıp `Skeleton` alanını
> değiştirmek **yetmiyor** (eski kemik izleri kalıyor, "Failed to add Bone control" hatası).

## 6. Açık uçlar

1. **ABP yok.** `A_Karakter_Yuruyus` henüz karaktere bağlı değil. Bağlanınca
   `MyParanormalCharacter > Mesh > Anim Class` dolacak.
2. **Prosedürel yürüyüş hâlâ açık.** `UCharacterAnimationComponent` (BodyAnimComp), mesh'e
   ABP atanmamışsa kemikleri kendisi sürüyor; ABP atansa bile **bob/lean katmanı** mesh
   component'i üzerinden çalışmaya devam eder. ABP'ye geçerken BP'de
   `BobAmplitude = 0`, `IdleBreathAmplitude = 0`, `MaxLeanAngle = 0` yapılmalı
   (kod değişikliği ve derleme gerekmez, geri alınabilir).
3. **Idle / koşu yok.** Aynı kalıptan türetilecek: `yuru2.py`'yi kopyala, genlikleri
   değiştir, yeni bir `LS_*` + `A_*` çıkar.
4. Ayak kemiklerinin ölçeği düzgün değil (17, 27, 10 — düzgün olmayan ölçek). Büyük ayak
   bileği açılarında shear (eğrilme) riski var; şu anki 7-14° güvenli.
