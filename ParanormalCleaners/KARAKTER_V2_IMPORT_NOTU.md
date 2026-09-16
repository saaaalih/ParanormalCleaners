# Karakter v2 — yeni gövde + kafalar (import notu)

> Arkadaşının `karakter_v2` modelinin eskisinin yerine geçirilmesi.
> FBX tarafı **bitti ve doğrulandı**; editör adımları §4'te, senin elinle.
> Tarih: 2026-08-26 · UE 5.8 · Kaynak: `Masaüstü/karakter2/karakter_v2.blend`

---

## 1. Durum

`Masaüstü/UE_Export/` altındaki dört FBX **kullanılamaz** durumdaydı. Kaynak `.blend`
sağlamdı, hata sadece export ayarlarındaydı. Export yeniden alındı:

| | Arkadaşının export'u (`UE_Export/`) | Düzeltilmiş (`UE_Export_v2/`) |
|---|---|---|
| Gövde iskeleti | **yok** (12 serbest static mesh) | `Karakter_Iskelet` + 8 kemik |
| Gövde ağırlıkları | yok | 7 vertex group |
| Morph target | yok | `GobekSallan_Asagi`, `GobekSallan_Yana` |
| Gövde üçgen | 158.910 | **40.284** |
| Kafa parçaları | 3 kafa da tek birleşik mesh | Fanus 13, Pompa 7+1, TV 11 parça |
| Kafa animasyonu | yok | Fanus 1, Pompa 2, TV 2 animasyonlu obje |

**Kullanılacak dosyalar: `Masaüstü/UE_Export_v2/`.** Eski klasöre dokunulmadı.

Üç export hatasının teşhisi ve tekrar alma yöntemi: **`Tools/BlenderExport/OKU.md`**.
En sinsisi: armature'ün `hide_viewport`'u kapalı olduğu için Blender onu sessizce
seçemiyor ve iskelet dosyaya hiç yazılmıyordu.

---

## 2. Yeni karakterin ölçüleri

Yeni rig eskinin **%75'i** (omuzlar ayrıca daraltılmış: ±55 cm → ±30 cm).
`character.md`'deki 3 numaralı açık uç ("karakter kapsülden ~60 cm uzun") **kapandı**.

| | Eski | Yeni |
|---|---|---|
| Gövde boyu | 157,5 cm | **117,5 cm** |
| Kol açıklığı | 209 cm | **153,9 cm** |
| `Kok` kemiği | 55 cm | **41,25 cm** |
| `KafaSoketi` kemiği | 152 cm | **114 cm** |

Kafalar (taban = fişin altı, z = 0'da):

| Kafa | Kafa boyu | Ayaktan toplam | Göz hizası (ayaktan) | Üçgen |
|---|---|---|---|---|
| Fanus | 51,2 cm | **165,2 cm** | 146,3 cm | 7.882 |
| Pompa | 59,7 cm | **173,7 cm** | 128,9 cm | 2.996 |
| TV | 83,0 cm | **197,0 cm** (antenlerle) | 159,0 cm | 2.124 |

Kapsül 176 cm. Fanus ve Pompa rahat sığıyor, TV sadece antenleriyle taşıyor.

### İskelet

```
Kok (z=41,25)
 ├── Govde (67,5) ── Gogus (97,5) ── KafaSoketi (114)
 │                    ├── Kol_L (-30, -3,75, 96)
 │                    └── Kol_R (+30, -3,75, 96)
 ├── Bacak_L (-21, 0, 56,25)
 └── Bacak_R (+21, 0, 56,25)
```

`Karakter_Govde` gerçek skinning ile bağlı (7 grup). Kalan 11 parça **kemiğe parent**:
el/kol → `Kol_L/R`, ayak/bacak → `Bacak_L/R`, üç soket parçası → `KafaSoketi`.
Eski boru hattıyla birebir aynı yapı, yani UE bunları yine ek kemik olarak alacak
(`Karakter_El_Sag` vb.) — **ayak/el kemiklerinin ayrı dönebilmesi bilerek korundu**,
`CR_Karakter`'deki `Karakter_Ayak_Sol/Sag_Ctrl` kontrolleri buna dayanıyor.

### ⚠ Ölçek: ×100 HÂLÂ DURUYOR (2026-08-26'da ölçülerek düzeltildi)

> **Bu bölümün ilk hâli YANLIŞTI.** "`FBX_SCALE_UNITS` ile aldık, artık kök kemiğe
> ×100 binmiyor" diye yazmıştım. Tahmindi ve **yanlış çıktı** — UE 5.8'in Interchange
> importer'ı `UnitScaleFactor`'ı sahneyi dönüştürerek değil, **kök kemiğe ölçek olarak**
> uyguluyor. Yani eski rig'deki durumun aynısı.

**Nasıl ölçüldü:** PIE'de oyuncu bir şişe aldı, MCP'den iki aktörün dünya konumu okundu:

```
karakter : (5185.5,   584.8,   510.1)
sise     : (4473.1, -3759.8,  3275.5)
mesafe   : 51.98 metre
```

`HoldSocket`'in konumu `(0, -52, 0)` idi. 52 × 100 = 5200 cm = 52 m — birebir tuttu.
Yani kemik ölçeği **100**.

Doğru değerler (eski rig'le aynı mantık):

| Alan | Değer |
|---|---|
| `HoldSocket` Location | **(0, −0.52, 0)** — metre biriminde, ×100 ile 52 cm olur |
| `HoldSocket` Scale | **0.01** — kemiğin ×100'ünü götürür, dünya ölçeği 1.0 |

`UHeadAnimationComponent::ComputeSocketCorrection` **kimlik döndürmüyor**, gerçekten
0.01 ölçek uyguluyor — kafaların doğru boyutta görünmesinin sebebi o. Kod rig'den
bağımsız yazıldığı için kendiliğinden doğru çalıştı.

> **Kural:** kemiğe sonradan takılan HER ŞEY için ölçek 0.01 ve konum metre biriminde.
> `DA_Kafalar`'daki `SocketOffset` de öyle — §4.3'te "Z = −5,53 cm" yazan değer
> aslında **−0.0553** girilmeli.

Import'tan sonra ölçeği gözle doğrula: karakter 117,5 cm gelmeliydi. 100 kat küçük
gelirse `Import Uniform Scale = 100` yap.

---

## 3. Ölçülen kafa hareketleri

Yeni döngü **120 kare @ 24 fps = 5,00 sn** (eski 250 kare / 10,38 sn idi).
Animasyonlar FBX'e girdiği için bu değerlere normalde **gerek yok** — prosedürel
yedek plana (`character.md` §6) düşülürse diye kayıtta:

| Kafa | Obje | Hareket | Pivot ofseti (kafa tabanından) |
|---|---|---|---|
| Fanus | `YuzmePivot` (Empty) | Z'de 0→360°, yani **72 °/sn** | (0, 0, 27,3) cm |
| Pompa | `SapPivot` (Empty) | X ±6°, Y ±4° | (0, 0, 24,8) cm |
| Pompa | `TakmaGozBebek` | X ±3,5 cm, Z ±3,5 cm | (3,5, −32,5, 24) cm |
| TV | `DijitalGoz_Sag` | X ±5 cm + Z ölçek 0,06→0,0036 (**kırpma**) | (13, −35, 45) cm |
| TV | `DijitalGoz_Sol` | aynısı | (−13, −35, 45) cm |

---

## 4. EDİTÖR ADIMLARI (senin yapacakların)

### 4.1 Gövdeyi import et

`Content/Characters/Oyuncu/` altına `UE_Export_v2/SK_Karakter_Govde.fbx`:

- **Skeletal Mesh** = AÇIK, **Skeleton** = **BOŞ BIRAK**

  > ⚠ Eski `SKEL_karakter_UE5`'i seçme. Kemik adları aynı ama dinlenme pozu %75
  > farklı — mesh eski kemik konumlarına göre deforme olur, karakter dağılır.

- **Import Morph Targets** = **AÇIK** (`GobekSallan_*` var)
- **Combine Meshes** = AÇIK (12 parça tek mesh olsun)
- **Import Meshes In Bone Hierarchy** = **AÇIK** (11 parça kemiğe parent, yoksa gelmezler)
- **Import Materials** = AÇIK · **Import Animations** = KAPALI (gövdede animasyon yok)

Sonra adlandır: `SK_Karakter_v2`, `SKEL_Karakter_v2`. Eskileri **henüz silme** —
yürüyüş animasyonu onlara bağlı (§5).

Kontrol: iskelette 8 kemik + parçalardan gelen ek kemikler görünmeli,
mesh 117,5 cm olmalı, `Morph Target Previewer`'da iki hedef listelenmeli.

### 4.2 Kafaları import et

Her biri `Content/Characters/Kafalar_v2/<ad>/` altına:

- **Combine Meshes** = **KAPALI** ← her parça ayrı kalmalı
- **Import Meshes In Bone Hierarchy** = **AÇIK**

  > ⚠ `character.md` §5.2'deki tuzak: `YuzmePivot` ve `SapPivot` **animasyonlu boş
  > (Null) objeler**. Bu kapalıysa Interchange onların altındaki mesh'leri atlar —
  > fanusta balık/göz/kuyruk, pompada sap/topuz hiç gelmez.

- **Import Animations** = **AÇIK**

Beklenen parça sayısı: **Fanus 13** (+1 pivot), **Pompa 7** (+1 pivot), **TV 11**.
Animasyonlu parçalar skeletal mesh + AnimSequence olarak gelir, gerisi static mesh.

### 4.3 `DA_Kafalar`'ı güncelle

Üç kafanın `PartsFolder` / `SkeletalParts` alanlarını yeni klasörlere çevir.
`HeadId` değerlerine **dokunma** (`Fanus` / `Pompa` / `TV`) — diskteki kayıtlara
ve replikasyona giriyorlar.

`SocketOffset` sıfırla başla. Kafa yüksek durursa: Blender'da fanus tam oturduğu
yerde fişin tabanı `KafaSoketi`'nin **5,53 cm altında** — yani `SocketOffset Z = −5,53`.

### 4.4 `MyParanormalCharacter`

1. **Mesh** → `SK_Karakter_v2`
2. **Anim Class** = boş (prosedürel yürüyüş devreye girsin)
3. **Mesh Location Z = −88**, **Rotation Z = −90** (eskisiyle aynı; PIE'de doğrula)
4. `CharacterMesh0 > bOwnerNoSee` = **kapalı** kalsın (`FPS_GOVDE_DEGISIKLIK_NOTU.md` §1)
5. `SKEL_Karakter_v2` üzerinde **`HoldSocket`**'i `Kol_L` kemiğine ekle
   (`Kol_R` DEĞİL — §9 sağ/sol tuzağı), Location (0, −0.52, 0), **ölçek 0.01**

---

## 4.5 İlk import sonucu (2026-08-26, MCP ile denetlendi)

**Gövde tam ✔** — `SK_Karakter_v2`:

- 20 kemik: `Karakter_Iskelet` kökü + 8 gerçek kemik + parçalardan türeyen 11 kemik
  (`Karakter_El_Sag`, `Karakter_Ayak_Sol`, `Karakter_Soket_Halka` …) — beklenen yapı
- bounds Z −0,7 … 116,8 cm → **117,5 cm**, X 153,9 cm · ölçek doğru, `×100` gerekmedi
- morph target: `GobekSallan_Asagi`, `GobekSallan_Yana` ✔
- 8 materyal slotu tam ✔ · soket listesi boş (`HoldSocket` eklenecek)

**Kafalarda iki bulgu:**

1. ~~**Üç `_Fis` parçası da gelmemişti**~~ ✔ ÇÖZÜLDÜ — sebebi ve düzeltmesi
   `Tools/BlenderExport/OKU.md` §4. FBX'ler yeniden alındı, kafalar yeniden import
   edildi. Üçü de doğru ölçüde geldi (Fanus 22,4×22,4×6,2 · Pompa 18×18×6,2 ·
   TV 33,5×33,5×9,3 cm), materyal `M_SoketMetal`, taban z = 0.

2. ~~**Nanite açık geliyor.**~~ ✔ ÇÖZÜLDÜ — import bütün static mesh'leri Nanite'lı
   getiriyordu. 100–700 üçgenlik parçalar için Nanite saf ek yük olduğundan
   **23 asset'te de kapatıldı** ve kaydedildi (MCP `ProgrammaticToolset` ile toplu).
   Kapatınca üçgen sayıları FBX'le birebir tuttu (Cam 720, Halka 560, Fiş 92) —
   Nanite'lıyken düşük görünmelerinin sebebi fallback mesh'in ölçülmesiydi.
   Üç kafanın static geometrisi toplam **9.976 üçgen**.

   > Yeni parça import edilirse Nanite yine açık gelir. Proje ayarı:
   > *Project Settings > Engine > Rendering > Nanite > Generate Mesh Distance Fields /
   > Default: Enable Nanite on Imported Meshes*.

**Animasyonlu parçalar doğru toplanmış** (beklenen davranış):

| Kafa | Skeletal asset | İçindekiler |
|---|---|---|
| Fanus | `Kafa_Fanus_Balik` | Balik + BalikGoz + BalikKuyruk |
| Pompa | `Kafa_Pompa_Sap` | Sap + Topuz + TakmaGozBebek |
| TV | `Kafa_TV_DijitalGoz_Sag` | DijitalGoz_Sag + Sol |

Her birinin yanında `SM_Kafa_*_Anim` AnimSequence'i duruyor. Skeletal mesh'ler
kafanın **tüm** hiyerarşisini kemik olarak taşıyor (fiş dahil), geometri olarak
sadece hareketli parçaları içeriyor.

---

## 4.6 Kurulum adımları — durum (2026-08-26)

| Adım | Durum |
|---|---|
| Gövde import | ✔ `SK_Karakter_v2`, 20 kemik, 40.284 üçgen |
| Kafa import (3 kafa) | ✔ fişler dahil, animasyonlar oynuyor |
| Nanite kapatma (23 static mesh) | ✔ |
| `DA_Kafalar` → `Kafalar_v2` | ✔ üç kafanın `PartsFolder` + `SkeletalParts` + anim yolları |
| `MyParanormalCharacter` mesh/rotasyon | ✔ (kullanıcı) mesh, Z −88, Yaw −90, AnimClass boş, `bOwnerNoSee` kapalı |
| `HoldSocket` | ✔ `Kol_L` kemiğinde, Location (0, −52, 0), Scale **1** |
| Kamera yüksekliği | ✔ 82 → 58 (kod + BP) |
| **Gerçek derleme** | ✔ Succeeded, 0 hata (2026-08-26 14:20) |

### `HoldSocket` neden `Kol_L` ve neden bu değerler

- **`Kol_L`**, çünkü mesh Yaw −90 ile döndüğü için Blender'ın `_R`'si oyunda **sol**
  kola denk geliyor (`FPS_GOVDE_DEGISIKLIK_NOTU.md` §9). Kemik adına değil, mesh X'in
  işaretine bakılır.
- **Location (0, −52, 0)**: yerel −Y kemiğin boy ekseni; yeni `Kol` uzunluğu kaynak
  `.blend`'den 52,0 cm ölçüldü (eski 46 cm → eski değer −0,46 idi çünkü o rig metre
  biriminde + ×100 ölçekliydi).
- **Scale 1** (eski 0,01 değil): export `FBX_SCALE_UNITS` ile alındığı için kemikte
  ×100 yok. **PIE'de doğrulanacak** — eşya devasa gelirse ölçek 0,01'dir.
- **Rotation eskisinden kopyalandı** (37,0297 / −82,9417 / −91,5160). Kol doğrultusu
  eski rig'e göre yalnızca **~7°** değişti (omuz daralması yüzünden), o yüzden bu iyi
  bir başlangıç; eşya elde yamuk durursa Skeleton editöründe soket gizmo'sundan
  gözle düzeltilir.

---

## 4.7 PIE sonrası çıkan sorunlar ve çözümleri (2026-08-26)

### A. Eşyalar görünmüyordu — **Nanite + saydam materyal**

Logdan çıktı:

```
LogStaticMesh: Warning: Invalid material [M_SiseCamYeni] used on Nanite static mesh
[esya_sise_UE5]. Only opaque or masked blend modes are currently supported,
[BLEND_TranslucentGreyTransmittance] blend mode was specified.
```

Nanite saydam materyali render etmiyor → şişe ve şırınga (ikisinde de cam) hiç
çizilmiyordu. **Beş eşyanın da Nanite'ı kapatıldı** (`esya_sise/tava/hancer/kepce/siringa`).

Ayrıca iki eşyanın materyali kayıptı — `/Game/modeller/eşyalar/M_SoketMetal` diye
var olmayan bir pakete bakıyorlardı (o klasör projede hiç yok). `esya_hancer_UE5` ve
`esya_kepce_UE5`'in `M_SoketMetal` slotu `/Game/eşyalar/M_SoketMetal`'e bağlandı.

### B. Pompa'nın gözü dışarda dönüyordu — **kaynak model hatası**

Ölçüldü (kafa-yerel, cm):

| Parça | Neredeydi | Olması gereken |
|---|---|---|
| `Kafa_Pompa_TakmaGozBebek` | y = −32,5 · z ≈ 22,3 | göz akı y = −18,3 · z = 14,9 |
| `Kafa_TV_DijitalGoz_Sag/Sol` | y = −35,0 | ekran ön yüzü y = −17,2 |

Pompa'nın bebeği kafanın ön yüzünden (−18,65) **14 cm dışarıda**, TV'nin gözleri
ekrandan **18 cm dışarıda** havada duruyordu. **Fanus temiz** — göz akı/bebek/parlama
cam yüzeyine düzgün oturuyor.

**Ortak nokta: bozuk olan parçaların hepsi konumu ANİMASYONLU olanlar.** Arkadaşın
kafaları küçültürken animasyon eğrilerindeki konumlar küçülmemiş.

**Çözüm:** `Tools/BlenderExport/export_kafalar.py` içindeki `DUZELTMELER` sözlüğü.
`delta_location` kullanılıyor — animasyon eğrilerine dokunmaz, üzerine biner; yani
parçanın gezinme hareketi aynen korunur, sadece merkezi yerine oturur.

```python
"Kafa_Pompa_TakmaGozBebek": (0.0,  0.1198, -0.0736),
"Kafa_TV_DijitalGoz_Sag":   (0.0,  0.1747,  0.0),
"Kafa_TV_DijitalGoz_Sol":   (0.0,  0.1747,  0.0),
```

> ⚠ **Bu bir yamadır.** Kalıcı çözüm arkadaşının `.blend`'de parçaları doğru yere
> koyması; o zaman `DUZELTMELER` satırları **silinmeli**, yoksa çift düzeltme olur.

### C. Kol eksenleri 10,15° kaymıştı

Eski ve yeni FBX'in `bone.matrix_local`'leri Blender'da karşılaştırıldı:

| Kemik | Eski ↔ yeni çerçeve farkı |
|---|---|
| `Kol_L` / `Kol_R` | **10,15°** (omuz 55 → 30 cm daraldı) |
| `Bacak_L` / `Bacak_R` | **0,00°** |
| `KafaSoketi` | **0,00°** |

Bacaklar ve kafa soketi hiç değişmediği için onlara dokunulmadı — kafaların doğru
oturmasının sebebi de bu. Kol eksenleri `D = M_yeni⁻¹ · M_eski` ile taşındı
(`CharacterAnimationComponent.h`):

| Alan | Eski | Yeni |
|---|---|---|
| `LeftArmSwingAxis` | (0,6000, 0, −0,8000) | (0,6938, 0,1199, −0,7101) |
| `RightArmSwingAxis` | (0,6000, 0, 0,8000) | (0,6938, −0,1199, 0,7101) |
| `CarrySwingAxis` | (0,5883, 0, −0,8087) | (0,6833, 0,1199, −0,7202) |

Bunlar **header'da** olduğu için Live Coding yamalayamaz — tam derleme yapıldı
(2026-08-26 14:52, `Result: Succeeded`, 36 sn, 0 hata 0 uyarı).

### D. Kamera 58 → 52

Kullanıcı biraz daha alçak istedi. Kod + BP birlikte güncellendi.

### E. Karakter sola yatık koşuyordu — `LeanAxis` yanlış eksende

Oyuncu bildirdi: "yürürken ve koşarken sola yatık duruyor, sanki karakterin sağından
bakıyormuşum gibi". FPS'te aşağı bakınca çok rahatsız edici.

`CharacterAnimationComponent.cpp:209` — lean bir KEMİĞE değil, **mesh component'ine**
uygulanıyor:

```cpp
const FQuat LeanDelta(LeanAxis.GetSafeNormal(), FMath::DegreesToRadians(MaxLeanAngle * MoveAlpha));
MeshComp->SetRelativeRotation(BaseMeshRelative.GetRotation() * LeanDelta);
```

Sağdan çarpım = **mesh-yerel** eksen. UE mesh uzayında karakterin **önü +Y**'dir
(Blender'da −Y idi; FBX eksen çevirisi Y'nin işaretini ters çeviriyor). Yani
`LeanAxis = (0,1,0)` ileri eksen etrafında dönmek demek = **yana yatma (roll)**.

Hesap: +Y etrafında pozitif dönüş üst ekseni mesh +X'e yatırır; mesh +X = dünya −Y =
karakterin **SOLU** (`FPS_GOVDE_DEGISIKLIK_NOTU.md` §9'daki tablo). Şikâyetle birebir.

**Doğrusu sol-sağ ekseni = mesh X.** İşaret: +X etrafında pozitif dönüş üst ekseni
−Y'ye, yani GERİYE yatırır — öne yatmak için **−X** gerekir.

`LeanAxis = (0, 1, 0)` → **`(-1, 0, 0)`**

> Bu hata karakter v2'yle gelmedi, **eskiden beri vardı** —
> `FPS_GOVDE_DEGISIKLIK_NOTU.md` "PIE'de test edilmedi" diyordu, hiç denenmemiş.

### ✖ Açık kalan: TV gözlerinin yanlara taşması

Gözler X'te ±5 cm geziniyor ve başlangıç konumları ±13,0. Ekran yarı genişliği
14,9, gözün yarı genişliği 3,5 → tepe noktada göz **ekranın kenarından taşıyor**
(13,0 + 5,0 + 3,5 = 21,5 > 14,9). Derinlik düzeltildi ama bu YATAY yayılma
düzeltilmedi, çünkü genliği küçültmek bir zevk kararı. İstenirse aynı script'te
`location` X eğrisi ~0,55 ile ölçeklenir.

---

## 4.8 `HoldOffset` — eşyaların elde duruşu (2026-08-31, PIE'de onaylandı ✔)

`HoldSocket` tek, ama her mesh'in pivotu ve doğal ekseni başka. Ofset olmadan tava
kepçesinden, hançer bıçağının ortasından tutuluyordu — üstelik hepsi yamuk açılarda.
`AInteractableItem`'a `HoldOffset` (`FTransform`, `EditAnywhere`) eklendi; `Interact()`
sokete `Snap` ettikten sonra bu ofseti uyguluyor, **ölçeğe dokunmuyor**.

### Yöntem — tahmin değil, ölçüm + çözüm

Bu bölümün asıl değeri sayılar değil, **sayıları yeniden üretme yolu**:

1. **Kavrama noktası**: mesh sınırları `StaticMeshTools.get_bounds` ile ölçülüp her
   eşyanın elde tutulacağı yer (mesh-yerel, cm) belirlendi.
2. **Soketin dünya dönüşü S**: bir eşya PIE'de elde tutulurken dünya dönüşü okundu.
   `HoldOffset` dönüşü identity'ken eşyanın dünya dönüşü = soketin dünya dönüşü.
   **S karaktere göre RİJİT** — iki ayrı ölçümde de aradaki yaw farkı **19.924°** çıktı
   (karakter yaw 28.03 → eşya 47.95; karakter 124.13 → eşya 144.05).
   Ölçülen S = **pitch 19.226 / yaw 144.049 / roll 14.732** (karakter yaw 124.125 iken).
3. **Çözüm**: her eşya için hedef duruş D kuruldu ("şu yerel eksen şu dünya yönüne baksın"),
   sonra:

   ```
   R = S⁻¹ · D          → HoldOffset.Rotation
   T = −R · kavrama     → HoldOffset.Location
   ```

   Doğrulama her seferinde yapıldı: hedef eksen hizalaması nokta çarpımda 1.000,
   kavrama noktasının sokete uzaklığı 0.

> ⚠ **T ile R birbirine bağlı.** Dönüşü elle oynatırsan konumu da yeniden hesaplamalısın,
> yoksa kavrama noktası soketten kayar. Hesap betiği: `Tools/AnimasyonMCP/` deseniyle
> yazılmıştı (scratchpad'de `hesapla2.py`); yöntem yukarıda, yeniden yazması 10 dakika.

### Son değerler (diskte, 2026-08-31 16:44)

| eşya | BP | kavrama | duruş | Location | Rotation (P/Y/R) |
|---|---|---|---|---|---|
| tava | `BP_Pan` | (38, 0, 4) | sap elde, kepçe **yukarı** | (12.58, −9.17, 34.89) | −60.20 / 147.77 / −164.77 |
| kepçe | `BP_Scoop` | (19, 0, 34.5) | sap elde, kâse **yukarıda** | (12.97, −9.46, 35.97) | −5.87 / 160.29 / −172.46 |
| şişe | `BP_Bottle` | (0, 0, −9) | **en dipten** kavrar, dik | (2.96, −2.16, 8.22) | −22.71 / −15.78 / −8.14 |
| hançer | `MyThrowableItem` | (0, 0, −5) | kabza elde, bıçak **yukarı** | (1.65, −1.20, 4.57) | 7.50 / 71.06 / −22.92 |

Ölçülen mesh sınırları (mesh-yerel, cm): tava X −16..47.9 · Y ±16 · Z −2.5..8.7 ·
hançer X ±5.5 · Y ±3.2 · Z −9.9..34.5 · kepçe X −9.9..23.6 · Y ±9.9 · Z −6..42.3 ·
şişe X ±5.8 · Y −5.8..6.1 · Z −10.5..30.2 · şırınga X ±5.8 · Y ±5.8 · Z −26..27.1.
**Şırıngayı kullanan BP yok**, `BP_CursedItem` hâlâ placeholder silindir.

### Ölçek tuzağı burada YOK

`get_socket_transform` ile doğrulandı: `HoldSocket` = `Kol_L`, konum (0, −0.52, 0),
**ölçek 0.01**. Kemiğin ×100'ü ile çarpılınca soketin dünya ölçeği **1.0** oluyor, yani
`HoldOffset` düz cm. §2'deki "kemiğe takılan her şey 0.01" kuralı soketin KENDİSİ için,
sokete takılan eşya için değil.

### ⚠ İki tuzak (ikisi de saatler yedi)

**1. Yeni `UPROPERTY` Live Coding ile yamalanmaz.** Editör kapatılıp gerçek derleme
yapıldı (2026-08-31 15:48, `Result: Succeeded`, 0 hata).

**2. CDO'ya yazmak YÜKLÜ SEVİYE KOPYALARINA YAYILMAZ.** Değerler MCP'den BP'nin sınıf
varsayılanına yazıldı; seviye o sırada zaten bellekteydi ve yerleştirilmiş eşyalar **eski
değeri (0) taşımaya devam etti**. BP'de doğru, diskte doğru, oyunda sıfır → "hiçbir şey
değişmedi". Details panelinden yapılan değişiklik archetype propagation çalıştırır, ham
property yazması çalıştırmaz.
- **Teşhis**: aynı property'yi hem `Default__BP_X_C` hem `...PersistentLevel.BP_X_C_UAID_...`
  üzerinden oku, farklıysa yayılma olmamıştır.
- **Çözüm**: her yerleştirilmiş aktörde `ObjectTools.reset_properties(instance, ["holdOffset"])`
  → arketip değerini çeker, override bırakmaz. Sonra **PIE yeniden başlatılmalı**.
- **Tehlike**: o hâlde seviye kaydedilseydi, sıfır değeri her eşyaya açık override olarak
  yazılır ve hata kalıcılaşırdı.

### ⚠ Kolun pozuna bağımlı

Bütün bu dönüşler kolun **dinlenme pozuna** göre. Karakterin `AnimClass`'ı hâlâ `None`,
yani `UCharacterAnimationComponent::UpdateBoneSwings` ilk satırda dönüyor — kol salınımı da
taşıma pozu da (`CarrySwingAngle`) **hiç çalışmıyor**. ABP bağlanınca `Kol_L` dönecek,
S değişecek ve dört dönüşün de yukarıdaki yöntemle yeniden ölçülmesi gerekecek.

---

## 5. Kalan işler ✖

### 5.0 ~~GERÇEK DERLEME~~ ✔ İKİ KEZ YAPILDI

| Saat | Kapsam | Sonuç |
|---|---|---|
| 14:20 | kamera 82 → 58 | Succeeded, 25 sn |
| 14:52 | kamera 58 → 52 + üç kol ekseni (`CharacterAnimationComponent.h`) | Succeeded, 36 sn |

İkisi de 0 hata 0 uyarı, Live Coding yaması değil gerçek derleme.

> **Küçük borç:** kamera değeri hem C++'ta hem BP'de 52. İkisi aynı olduğu için sorun
> yok ama BP override'ı duruyor — ileride C++'taki sayıyı değiştirirsen BP onu ezer.
> Temizlemek istersen `MyParanormalCharacter > CameraComp > Location` ve `BaseEyeHeight`
> üzerinde "Reset to Default" (sarı ok) yeter; C++ değeri devralınır.

1. ~~**Kamera yüksekliği**~~ ✔ YAPILDI (2026-08-26) — `CameraComp` Z ve
   `BaseEyeHeight` **82 → 58**. Gerekçe: kapsül yarı-yüksekliği 88, Fanus'un göz
   hizası ayaktan 146 cm → 146 − 88 = 58. Eskisi kamerayı 170 cm'ye, yani karakterin
   (165 cm) **kafasının üstüne** koyuyordu. `X = 10` bilerek değişmedi — taşıma pozu
   ve `HoldSocket` ile olan üçlü bağı kırmamak için.

   > ⚠ **İki yerde birden duruyor:** kod (`ParanormalCharacter.cpp`) değiştirildi ama
   > **henüz derlenmedi**; hemen test edilebilsin diye aynı değerler `MyParanormalCharacter`
   > BP'sine de yazıldı. Yani BP artık C++ varsayılanını **eziyor**. Derlemeden sonra
   > ikisi de 58 olduğu için sorun çıkmaz, ama ileride C++'taki sayıyı değiştirirsen
   > BP'deki override'ı da güncellemeyi unutma.

   Bilinen yan etki: el kameradan 86 cm aşağıda kaldı (eskiden 72,5 cm), yani taşınan
   eşya kadrajın altına kaçabilir. Olursa `BodyAnimComp > CarrySwingAngle` ile yukarı
   alınır. Yeni rig'de hareket alanı daha geniş: omuz 55 → 30 cm, kol 46 → 52 cm, yani
   el artık merkez hattını **geçebiliyor** (eski rig'de 9 cm kala duruyordu).

2. **Yürüyüş animasyonu** — `A_Karakter_Yuruyus` eski rig'in oranlarına göre
   elle kurulmuştu (`YURUYUS_ANIMASYONU_NOTU.md` §4: kalça 75 cm, bacak 66,5 cm,
   `Bacak` roll −94,086°). Yeni rig'de kalça **41,25 cm**, bacak **52,6 cm**.
   Animasyon olduğu gibi çalışmaz; `CR_Karakter` + `LS_Yuruyus` yeni iskelete
   bağlanıp sabitler güncellenerek yeniden bake edilmeli.
   O bitene kadar prosedürel `BodyAnimComp` yürüyüşü kullanılır.

3. **Uzuv salınım eksenleri** — `BodyAnimComp`'taki dört eksen eski rig'de tek tek
   ölçülmüştü (`FPS_GOVDE_DEGISIKLIK_NOTU.md` §5). Yeni rig'in kemik yönleri
   birebir aynı düzende ama uzunlukları farklı; PIE'de uzuvların büküldüğü
   görülürse eksenler yeniden ölçülmeli.

4. **Morph target'lar** hâlâ kullanılmıyor (materyalde "Used with Morph Targets" kapalı).

5. **Eski asset'lerin temizliği** — yeni karakter doğrulandıktan sonra
   `karakter_UE5`, `SKEL_karakter_UE5` ve eski `Kafalar/` klasörü silinebilir.
