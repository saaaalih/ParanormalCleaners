# Birinci Şahıs Gövde + Elde Tutma — Değişiklik Günlüğü

> İki şikâyet, tek oturumda çözüldü: (1) alınan eşya karakterin **ayaklarının dibinde**
> duruyordu, (2) birinci şahısta karakterin **hiçbir yeri** görünmüyordu (el, kol, gövde).
> Yol üstünde yürüyüş animasyonunda gerçek bir bug bulundu (§5).
> Tarih: 2026-08-23 · UE 5.8 · Derleme: ✅ 0 hata
>
> **v2 (aynı gün, ilk PIE testinden sonra):** eşya YANLIŞ ELE geliyordu ve kamera
> gövdenin İÇİNDE kalıyordu. İkisi de düzeltildi — bkz. **§9 (sağ/sol tuzağı)** ve
> **§10 (kamera yüksekliği)**. §3/§4'teki değerler v2'ye göre güncellendi.
>
> **v3 (aynı gün, ikinci PIE testinden sonra):** boyun soketi görüntüyü karıştırıyordu
> ve kamera "kafasız" hissi veriyordu — bkz. **§11**.
>
> **v4/v5/v6 (aynı gün):** kamera-eşya kadrajı dengesi (**§12**), soket gizlemesi
> yalnızca İÇ yüzeye indirildi (**§11 uyarısı**), kamera 170 cm'e sabitlendi (**§12.6**).
>
> **v7 (2026-08-24):** kullanıcının iki şikâyeti nihayet ADLANDIRILDI ve ikisi de
> teşhis edildi — "yeri göremiyorum" (**§14**, disk pitch bütçesini yiyor) ve
> "karakterin gözünden bakmıyorum" (**§15**, kamera gövdeyle çelişiyor).
> **Nihai değerler artık §14/§15'tedir.**

---

## 0. KALINAN YER (2026-08-24, oturum sonu)

**Durum: iki şikâyet de teşhis edildi, düzeltildi ve DERLENDİ (0 hata) — PIE testi bekliyor.**

### v7'de yapılan ✔
- **"Yeri iyi göremiyorum"** çözüldü: `M_SoketMetal` sahibinden gizlendi (§14)
- **"Gözünden bakıyormuşum gibi değil"** çözüldü: kamera görüş katmanı eklendi (§15)
- Kamera KONUMU (10, 0, 82) ve FOV 100 **bilerek değiştirilmedi** — §12.3'teki üçlü
  bağımlılık (kamera ↔ CarrySwingAxis/Angle ↔ HoldSocket) kırılmasın diye

### Açık ✖ — buradan devam
1. ~~**DERLENMEDİ.**~~ ✔ 2026-08-24: editör kapatılıp gerçek derleme yapıldı —
   `Build.bat ParanormalCleanersEditor Win64 Development` → **Succeeded, 0 hata.**
   (İlk denemede Live Coding engellemişti; yeni `UPROPERTY` eklendiği için
   Live Coding ile yamalanamıyordu.)
2. **PIE'de test edilmedi.** §16'daki test adımları hiç koşulmadı; kamera katmanının
   genlikleri zevk işi ve BP'den derlemesiz ayarlanabilir.
3. **Boyunda boşluk göreceksin** (§14'ün kabul edilen bedeli): halka sahibinden
   gizlenince aşağı bakarken boyunda açık bir delik kalır. Yeri gösteren "pencere"
   tam olarak o deliktir. Görsel olarak rahatsız ederse tek çözüm modeli düzeltmek.
4. **Çömelme pozu yok** (v6'dan devir): kapsül çömelince küçülür, mesh küçülmez.
5. **Render ayarları parkta** (v6'dan devir): `r.RayTracing=True` + Lumen + VSM açık.
6. **Yapısal kısıt duruyor** (§12.4): omuz 55 cm / kol 46 cm. v7 bu kısıta HİÇ
   dokunmadı — çünkü iki şikâyetin de sebebi bu değilmiş.

### Commit durumu
**Hiçbiri commit'lenmedi.** v1-v6 + v7 değişikliklerinin tamamı çalışma ağacında.

## 1. Teşhis (ölçüldü, tahmin edilmedi)

Editör MCP köprüsü üzerinden `karakter_UE5` iskeleti ve `MyParanormalCharacter` CDO'su okundu.

| Bulgu | Değer | Sonuç |
|---|---|---|
| `get_socket_names(karakter_UE5)` | `[]` | **`HoldSocket` yok** → `AInteractableItem::Interact` `NAME_None`'a düşüyor → eşya mesh KÖKÜNE takılıyor → mesh kökü ayak hizasında (Z=−88) |
| `CharacterMesh0.bOwnerNoSee` | **`true`** | Tüm gövde sahibinden gizli. Kafa sisteminin kendi `bOwnerNoSee`'si ile karıştırılıp gövdeye de işaretlenmiş |
| `CameraComp.RelativeLocation` | (0, 0, 64) | Kapsül merkezinden +64 → ayaktan **152 cm** = tam `KafaSoketi` hizası. FOV 90 |
| `CollisionCylinder` | half 88, radius 34 | Kapsül 176 cm |
| `CharacterMesh0` | Z −88, Yaw −90, scale 1 | Ayaklar kapsül tabanında ✓ |
| `AnimClass` | `None` | ABP yok — `A_Karakter_Yuruyus` hâlâ bağlı değil (bkz. `YURUYUS_ANIMASYONU_NOTU.md` §6) |

---

## 2. ⚠ character.md'deki YANLIŞ varsayım düzeltildi

character.md §0 şöyle diyordu:

> "Soketi eklerken dikkat: `Karakter_El_Sag/Sol` kemikleri de o 100 ölçeği taşıyor,
> yani sokete takılan eşya da 100 kat büyür."

**Ölçüldü — yanlış.** Gerçek değerler (ControlRig `get_global_transform`, initial):

| Kemik | Konum (cm) | Dönüş | Ölçek |
|---|---|---|---|
| `Gogus` | (0, 0, 130) | roll 90 | **100 uniform** |
| `KafaSoketi` | (0, 0, 152) | roll 90 | **100 uniform** |
| `Kol_R` | (55, 5, 125) | (31.217, 68.822, −44.375) | **100 uniform** |
| `Karakter_El_Sag` | (91.68, 8.67, 97.49) | ~kimlik | **(13, 12, 15)** ⚠ |
| `Bacak_R` | (28, 0, 75) | (0, 0, −94.086) | 100 uniform |
| `Karakter_Ayak_Sag` | (28, 10, 9) | ~kimlik | (17, 27, 10) ⚠ |

El kemiği 100 değil **(13, 12, 15)** taşıyor — ve **non-uniform**. Bu daha kötü bir haber:
non-uniform parent ölçeği + dönen çocuk = **shear**. `FTransform` shear'ı temsil edemez,
eşya elde dönünce çarpılır. Uç kemiklerin (el/ayak) hepsinde bu sorun var.

> **Kural:** bu rig'de uç kemiklere (`Karakter_El_*`, `Karakter_Ayak_*`) hiçbir şey
> takma. Takacaksan bir üst kemiğe tak (`Kol_*`, `Bacak_*`) — onlar uniform 100.

---

## 3. `HoldSocket` — nereye, neden, hangi değerlerle

**Parent kemik: `Kol_L`** (ele DEĞİL — §2'deki shear gerekçesi; ve `Kol_R` değil — §9'daki
sağ/sol tuzağı). Ek fayda: `Kol_L` zaten `UCharacterAnimationComponent`'in salladığı kemik,
yani eşya kolla birlikte hareket eder.

| Alan | Değer | Gerekçe |
|---|---|---|
| Location | (0, −0.4600, 0) | Elin kemiğe göre GERÇEK yeri. Yerel −Y = kemiğin boy ekseni; 0.46 × 100 = 46 cm kol boyu |
| Rotation | (37.0297, −82.9417, −91.5160) | **Taşıma pozu uygulandığında** eşyanın +X'i mesh +Y'ye (karakterin önüne) baksın diye |
| Scale | 0.01 | Kemiğin ×100'ünü tam götürür → soketin dünya ölçeği 1.0 → eşya kendi boyutunda kalır |

**Ölçek matematiği:** `SocketWorld = SocketLocal * BoneWorld`, yani dünya ölçeği =
kemik ölçeği × soket ölçeği = 100 × 0.01 = **1.0**. `AInteractableItem` zaten
`SnapToTargetNotIncludingScale` (ScaleRule = KeepRelative) kullandığı için eşya kendi
yazarlanmış ölçeğini korur.

**Kod değişikliği SIFIR** — `AInteractableItem::Interact` zaten tam bu adı arıyor
(`DoesSocketExist(TEXT("HoldSocket"))`). Soket var olduğu an çalışmaya başlar.

---

## 4. Taşıma pozu (`Body|Carry`)

**Sorun:** gerçek FPS'te kamera kafanın içindedir; kollar yanda dururken oyuncu elini
göremez. Bu karakterde durum daha da kötü — omuz mesh-X'te 55 cm dışarıda (balon gövde),
dinlenme pozunda el 91 cm yanda kalıyor, görüş konisinin çok dışında.

**Çözüm:** eşya alındığında tutan kol öne kaldırılır. Mevcut `BoneSwings` mekanizmasının
üstüne biner — yeni sistem yok, ikinci bir delta girdisi.

| Ayar | Varsayılan | Ne yapar |
|---|---|---|
| `bEnableCarryPose` | true | kapatılırsa kol kalkmaz (eşya yine sokete takılır) |
| `CarryArmBone` | `Kol_L` | eşyayı tutan kol — **`HoldSocket` ile AYNI kemik olmalı** (bkz. §9) |
| `CarrySwingAxis` | (0.8015, 0, **−0.5980**) | kemik-LOCAL dönüş ekseni (ölçüldü) |
| `CarrySwingAngle` | 119.58° | eli mesh (−27.7, 41.4, 131.4) noktasına taşır |
| `CarryBlendSpeed` | 8.0 | alıp bırakırken pozun oturma hızı |
| `CarryArmSwingScale` | 0.25 | taşırken o kolun yürüyüş salınımı bu oranla kısılır |

**Doğrulama (analitik):** poz uygulandığında el hedefe **3.0e−14** hatayla oturuyor;
eşyanın +X ekseni mesh +Y'ye **8.0e−16** hatayla bakıyor. Elin DÜNYA konumu:
ileri +41.4, **yan +27.7 (sağ taraf ✓)**, yükseklik 131.4. Kameraya göre:
yatay **−33.7°** (sınır ±45°), dikey **−22.5°** (sınır ±29.4°) → **görüş alanının içinde**.

> ⚠ **Bağımlılık:** `HoldSocket`'in dönüşü `CarrySwingAngle = 119.58` varsayımıyla
> hesaplandı. Açıyı değiştirirsen eşya artık tam öne bakmaz; soketi de yeniden ayarla.

**Replikasyon:** girdi olarak `AParanormalCharacter::CurrentItem` okunur. O zaten
`UPROPERTY(Replicated)` olduğu için poz sunucuda, sahibinde ve diğer client'larda
aynı anda doğru görünür — **yeni replikasyon eklenmedi**.

---

## 5. 🐛 Yol üstünde bulunan gerçek bug: yürüyüş hiç sallanmıyormuş

`LimbSwingAxis = FVector(0, 1, 0)` idi — tek bir eksen, dört uzva birden.

Ölçüldü: bu rig'de **kemiğin kendi boy ekseni yerel Y'dir** (Blender'ın "kemik +Y boyunca
dizilir" kuralı; `YURUYUS_ANIMASYONU_NOTU.md` §3 bunu zaten yazmış). Yani (0,1,0)
etrafında döndürmek uzvu **sallamıyor**, kendi ekseninde **buruyor**.

**Kanıt:** `Kol_R`'yi (0,1,0) ekseninde 10° döndürünce elin yer değiştirmesi = **0.000 cm**.

Silindir uzuvlarda burulma gözle görünmediği ve gövde birinci şahısta `bOwnerNoSee` ile
gizli olduğu için fark edilmemiş. character.md §0 "Kalan ✖" listesinde
*"Prosedürel yürüyüşü gözle doğrula"* diye asılı duruyordu — sebebi buymuş.

**Düzeltme:** tek eksen dört uzva yetmiyor; her biri ayrı ölçülüp ayrı property yapıldı.
Her değer, +açı verildiğinde uzvun ucunu karakterin ÖNÜNE götüren eksendir:

| Property | Değer | +10° → ucun hareketi |
|---|---|---|
| `RightArmSwingAxis` | (0.6, 0, **+0.8**) | +7.91 cm ileri |
| `LeftArmSwingAxis` | (0.6, 0, **−0.8**) | +7.91 cm ileri |
| `RightLegSwingAxis` | (1, 0, 0) | +11.31 cm ileri |
| `LeftLegSwingAxis` | (1, 0, 0) | +11.31 cm ileri |

> **Kollar Z'de aynalanıyor, bacaklar HİÇ aynalanmıyor.** Simetri varsayılsaydı yanlış olurdu.

`TorsoBone` bilinçli olarak (0,1,0) kullanmaya devam ediyor — gövdede kendi ekseninde
burulma **istenen** etkidir.

---

## 6. Değişen dosyalar

### Asset (MCP ile, diske kaydedildi)
| Asset | Değişiklik |
|---|---|
| `Content/Characters/Oyuncu/karakter_UE5` | `HoldSocket` eklendi — **`Kol_L`**, §3'teki transform (v2'de `Kol_R`'den taşındı, bkz. §9) |
| `Content/Blueprints/anlık/MyParanormalCharacter` | `CharacterMesh0.bOwnerNoSee` → **false** |

### Kod
| Dosya | Değişiklik |
|---|---|
| `CharacterAnimationComponent.h` | `LimbSwingAxis` → 4 ayrı ölçülmüş eksen · `Body\|Carry` bölümü (5 property) · `IsCarryingItem()` · `OwnerParanormal` · `CarryAlphaSmoothed` |
| `CharacterAnimationComponent.cpp` | `ParanormalCharacter.h` include · `OwnerParanormal` cast · taşıma alpha yumuşatma · `AddSwing` artık eksen parametresi alıyor · `BoneSwings.Reset(5)` → `(6)` |

| `ParanormalCharacter.h` | `OwnerHiddenMaterialSlots` · `ApplyFirstPersonBodyVisibility()` (v3) |
| `ParanormalCharacter.cpp` | Kamera (0,0,64) → **(25,0,82)** · `BaseEyeHeight` 64 → 82 · boyun soketi gizleme + iki yaşam döngüsü kancası (v2/v3) |

`AInteractableItem` / `Build.cs` **değişmedi** — elde tutma tarafında kod değişikliği sıfır.

### Uygulama sırası tuzağı (kod yorumunda da var)
`UCharacterAnimInstance::Evaluate` her girdiyi `BoneTM = BoneTM * Delta` diye SAĞDAN
çarpar → **son eklenen İLK uygulanır**. Yürüyüş salınımının ekseni dinlenme pozuna göre
ölçüldüğü için önce O uygulanmalı; bu yüzden taşıma pozu listeye **önce** eklenir.

---

## 7. Test adımları (PIE)

1. **Gövde görünüyor mu:** oyuna gir, aşağı bak → göbek ve bacaklar görünmeli. Kafa
   görünmemeli (kendi kafanı görmezsin, tasarım gereği).
2. **Yürüyüş:** ileri yürü, aşağı bak → bacaklar **sallanmalı** (burulmamalı). Ters yöne
   sallanıyorsa `BodyAnimComp > RightLegSwingAxis` / `LeftLegSwingAxis` işaretini çevir.
3. **Elde tutma:** bir eşya al (E) → sağ kol öne kalkmalı, eşya **elde ve görüş alanında**
   olmalı, ileri bakmalı. Bırak (Q) → kol yumuşakça yana dönmeli.
4. **Boyut:** eşya elde normal boyutta olmalı. 100 kat büyük/küçükse soket ölçeği bozulmuş.
5. **Ko-op:** ikinci oyuncuda da diğer karakterin kolu kalkmış ve eşya elinde görünmeli
   (`CurrentItem` replike).

### Kalan görsel ince ayar
Eşyanın **elin neresinde** durduğu (kabza mı, ortası mı) ve **açısı** zevk işi.
`karakter_UE5` > Skeletal Mesh editörü > `HoldSocket` seçilip Details'ten
Location/Rotation elle nudge edilir — kod derlemesi gerekmez. Ölçek 0.01'de KALMALI.

---

## 9. v2 — 🪤 SAĞ/SOL TUZAĞI: `Kol_R` oyunda SOL koldur

**Belirti:** eşya sağ ele değil **sol ele** geliyordu.

**Kök neden:** `MyParanormalCharacter > CharacterMesh0` BP'de **`Yaw = −90`** ile döndürülüyor.
Bu dönüşüm mesh uzayını dünya uzayına şöyle taşır:

```
(x, y, z)_mesh  ->  (y, −x, z)_dünya
```

Sonuçlar:

| Mesh ekseni | Dünya karşılığı | Karakter açısından |
|---|---|---|
| +Y | +X | **ileri** ✓ |
| +X | **−Y** | **SOL** ⚠ |
| −X | +Y | **SAĞ** |

`Kol_R` mesh X = **+55**'te duruyor → dünya Y = −55 → karakterin **SOLU**.
`Kol_L` mesh X = **−55**'te → dünya Y = +55 → karakterin **SAĞI**.

> **Blender'daki `_R` / `_Sag` adlandırması oyundaki sağ/sol ile TERS.** Aynı şey
> `Karakter_El_Sag` (mesh X +91.7 → dünya solda) ve `Karakter_El_Sol` için de geçerli.
> Kemik adına göre taraf seçme; **mesh X'in işaretine bak.**

**Düzeltme:** `HoldSocket` `Kol_R` → **`Kol_L`**'ye taşındı (dönüş yeniden hesaplandı),
ve yeni bir `CarryArmBone` property'si eklendi ki taşınan kol ile soket **tek yerden**
eşleşsin — ikisi ayrı düşerse eşya bir kolda, kalkan poz öbür kolda olur.

`CarrySwingAxis` de aynalandı: (0.8015, 0, **+**0.5980) → (0.8015, 0, **−**0.5980).

---

## 10. v2 — Kamera gövdenin içinden çıkarıldı

**Belirti:** "göbeğin içindeyim, ayaklar görünüyor ama etrafımda gri halka var, etrafı göremiyorum".

**Kök neden (ölçüldü):**

| Değer | Ölçüm |
|---|---|
| Gövde mesh'inin tepe noktası | **156.5 cm** (bounds: origin Z 77.75 + extent 78.75) |
| Gövdenin genişliği × derinliği | **209 × 129 cm** (balon gövde) |
| Kameranın eski yüksekliği | **152 cm** (kapsül yarı-yüksekliği 88 + relative 64) |

Kamera gövde tepesinin **4.5 cm ALTINDA** ve karakter çok geniş olduğu için kamera
gövde geometrisinin **içinde** kalıyordu. "Gri halka" = kendi göğüs/boyun geometrisi.

**Düzeltme:** `CameraComp` relative Z **64 → 82** → göz hizası **170 cm**:
- Gövde tepesinin **13.5 cm üstünde** → geometri dışında ✓
- Kafa modelinin içinde — ama kafa `bOwnerNoSee` ile gizli ✓ (gerçek FPS'in tanımı)
- Kapsül tepesi 176 cm → kamera hâlâ kapsülün içinde ✓

`BaseEyeHeight` de 82'ye çekildi — sunucu tarafı nişan/algı hesapları kamerayla aynı
yükseklikten yapılsın diye.

**Kamera neden hâlâ kapsüle bağlı:** kafa kemiğine bağlansaydı prosedürel bob/lean'i
miras alır, kamera her adımda sallanırdı (mide bulandırır). Kapsülde sabit durup gövdenin
altında animasyon oynaması standart çözümdür.

> **İnce ayar:** BP > `CameraComp` > Location Z'den ezilebilir, kod derlemesi gerekmez.

---

## 11. v3 — Boyun soketi gizlendi + kamera öne alındı

**Belirti:** "boyun kısmında sürekli karışıp sanki iç içe giriyormuş gibi bir görüntü
karışıklığı var" · "şu anki kamera pozisyonu sanki kafamız yokmuş gibi gösteriyor".

### 12.1 Boyun soketi — sahibinden gizlendi

Materyal slot adları suçluyu doğrudan söylüyordu:

| Slot | Ne olduğu |
|---|---|
| `M_Tulum` | tulum (gövde) |
| **`M_SoketMetal`** | **boyun soketi — gri metal halka** ⬅ |
| **`M_SoketDelik`** | **soketin deliği** ⬅ |
| `M_EldivenBot` | eldiven + bot |

İskelette karşılığı: `Karakter_Soket_Govde` / `Karakter_Soket_Halka` / `Karakter_Soket_Ic`
kemikleri — kafanın oturduğu soket düzeneği. Kamera tam onun üstünde olduğu için
birinci şahısta iç içe geçmiş bir karmaşa görünüyordu.

**Çözüm:** `AParanormalCharacter::ApplyFirstPersonBodyVisibility()` —
`USkinnedMeshComponent::ShowMaterialSection` ile bu section'lar **yalnızca pawn'ı yerel
kontrol eden makinede** kapatılır.

> **⚠ v5 DÜZELTMESİ (aynı gün):** başta İKİSİ de gizlenmişti; bu boyunda gözle görülür
> bir boşluk bıraktı. Kullanıcı kararı: **dış gri halka (`M_SoketMetal`) GÖRÜNSÜN**,
> yalnızca **iç yüzey (`M_SoketDelik`) gizlensin** — o zaten hiçbir bakış açısından
> görülmesi gereken bir yüzey değil. Liste artık tek eleman: `{ M_SoketDelik }`.
>
> Bu değişiklik **ölçülmedi**: iki parçayı birden gizlemek donmayı bitirmişti, tek
> parçanın yetip yetmeyeceği test edilmedi. Donma geri dönerse şüpheli dış halkadır
> (§12.5'teki hazır çözümlere bakılır).

| Kim | Ne görür |
|---|---|
| Oyuncunun kendisi | soket YOK ✓ |
| Diğer oyuncular | gövde eksiksiz (kafa zaten soketin üstünü kapatır) ✓ |
| Gölge | etkilenmez ✓ |

Tasarım notları:
- **Ada göre çözülür, indekse göre değil** (`GetMaterialIndex(FName)`) — materyal slot
  sırası değişirse yanlış parça gizlenmesin. Bulunamayan slot sessizce atlanır.
- **Section ↔ materyal eşleşmesi render verisinden okunur** (`LODRenderData[].RenderSections`),
  çünkü section indeksi materyal indeksiyle aynı olmak ZORUNDA DEĞİL. Tüm LOD'lar taranır.
- **Replike edilmez** — `ShowMaterialSection` yerel görsel durumdur, her makine kendi kararını
  verir. Can barıyla aynı desen (UI kişiseldir).
- Yaşam döngüsü kancaları can barıyla AYNI: `BeginPlay` + `PawnClientRestart` — client'ta
  possession `BeginPlay`'den sonra gelebildiği için ikisi de gerekli.

**Ayar:** BP > `First Person > Owner Hidden Material Slots`. Tulumun yakası da rahatsız
ederse listeye eklenir; kod derlemesi gerekmez.

### 12.2 Kamera öne alındı

`CameraComp` relative konumu: `(0, 0, 82)` → **`(25, 0, 82)`**.

Gerekçe: gözler yüzün ÖNÜNDEDİR. Kamera kapsül ekseninde dururken bakış "kafasız /
gövdenin içinden bakıyor" hissi veriyordu.

> ⚠ **ÜST SINIR = KAPSÜL YARIÇAPI (34 cm).** Kamera kapsülün dışına taşarsa duvara
> yaslanınca duvarın İÇİ görünür — çarpışma kapsülle, görüş kamerayla olur. 25 cm
> 9 cm emniyet payı bırakır. BP'den denerken de bu sınırı aşma.

---

## 12. v4 — Kamera konumu ↔ eşya kadrajı dengesi

**Belirti:** v3'te kamera 25 cm öne alınınca "kol geride kaldı, elde tutulan şey zor görünüyor".

### 12.1 Kısıt: bu bir ayar meselesi değil, geometri

| Ölçüm | Değer |
|---|---|
| Omzun (`Kol_L`) gövde merkezine uzaklığı | **55 cm** |
| Kol uzunluğu | **46 cm** |
| → elin ulaşabildiği en merkezi nokta | merkeze **9 cm** kala |

El merkez hattına ASLA ulaşamıyor. Kamera öne gittikçe omuz arkada kalıyor ve eşya
kadrajdan çıkıyor. Erişim küresi komple tarandı; eşyanın koni kenarına oranı
(**%100 = tam kenar, %85 altı = rahat**):

| kamera | FOV 90 | FOV 95 | FOV 100 | FOV 105 |
|---|---|---|---|---|
| X=25 (v3) | 134% ✗ | 127% ✗ | 120% ✗ | 114% ✗ |
| X=20 | 123% ✗ | 116% ✗ | 110% ✗ | 105% ✗ |
| X=15 | 113% ✗ | 107% ✗ | 101% ✗ | 96% ✓ |
| X=10 | 104% ✗ | 98% ✓ | 93% ✓ | 88% ✓ |
| **X=10 Z=76** | 99% ✓ | 94% ✓ | **89% ✓** | 84% ✓ |
| X=5 Z=76 | 90% ✓ | 85% ✓ | 80% ✓ | 76% ✓ |
| X=0 Z=76 | 82% ✓ | 77% ✓ | 73% ✓ | 69% ✓ |

> **X=25'te HİÇBİR taşıma pozu ve hiçbir makul FOV eşyayı kadraja sokamıyor.**
> v3'teki değer bu yüzden sürdürülemezdi.

### 12.2 Seçilen denge

| Ayar | v3 | v4 |
|---|---|---|
| `CameraComp` Location | (25, 0, 82) | **(10, 0, 76)** — göz 164 cm |
| `CameraComp` FieldOfView | 90 | **100** |
| `BaseEyeHeight` | 82 | **76** |
| `CarrySwingAxis` | (0.8015, 0, −0.5980) | **(0.6726, 0, −0.7400)** |
| `CarrySwingAngle` | 119.58° | **124.65°** |
| `HoldSocket` Rotation | (37.03, −82.94, −91.52) | **(29.54, −62.41, −73.22)** |

Z'nin 82'den 76'ya inebilmesi §11'in yan faydası: boyun soketi artık sahibinden gizli
olduğu için kamera 6 cm alçalabildi, o da kadraj payına gitti.

**Doğrulama:** el mesh (−29.61, 40.47, 139.60) — dünya: ileri +40.5, **sağ +29.6**,
yükseklik 139.6. Kadraj **44.2° / −29.9°**, sınırlar **50° / 33.8°** → **%88 pay**.
Eşyanın +X'i mesh +Y'ye 9.4e−16 hatayla bakıyor. Kameraya mesafe 30 cm.

### 12.3 ⚠ Üçlü bağımlılık

**Kamera konumu + `CarrySwingAxis`/`CarrySwingAngle` + `HoldSocket` dönüşü birbirine
bağlıdır.** Biri elle değiştirilirse diğer ikisi yeniden hesaplanmalı; yoksa eşya ya
kadrajdan çıkar ya da yanlış yöne bakar. Hesap zinciri:

1. Kamerayı mesh uzayına çevir: `actor(x,0,z)` → `mesh(0, x, z+88)`
2. Omuz çevresindeki 46 cm'lik erişim küresini tara, koninin en içindeki noktayı bul
3. Dinlenme yönünden (`kemik-yerel (0,−1,0)`) o noktaya dönüşü çıkar → eksen + açı
4. Soket dönüşü = `inverse(kemik_global × taşıma) × yaw90` (eşya +X = mesh +Y = ileri)

Betikler oturum scratchpad'indeydi; yeniden gerekirse bu dört adım yeterli.

### 12.5 Donma geri dönerse — hazır çözümler

Soket materyalleri ÖLÇÜLDÜ: `M_SoketDelik`, `M_SoketMetal` ve (sorunsuz çalışan)
`M_Tulum` **birebir aynı** — `BLEND_Opaque`, tek taraflı, `MSM_DefaultLit`, hepsi
`FBXLegacyPhongSurfaceMaterial` parent'ından türemiş. Yani sorun materyalde değil,
**geometrinin kameraya olan mesafesinde**. En olası mekanizma: kameraya birkaç cm
mesafedeki yüzey Virtual Shadow Map'te en yüksek çözünürlüklü sayfaları talep ediyor
ve sayfa tahsisi patlıyor — VSM sayfa yönetimi **render thread** işidir, ki ölçülen
`Draw = 81.67 ms` tam olarak buna işaret ediyordu.

> ⚠ **İzole edilmedi:** v3'te aynı anda İKİ şey değişti — soket gizlendi *ve* kamera
> 25 cm öne alındı. Hangisinin düzelttiği ölçülmedi; kamera o günden beri iki kez daha
> değişti (göz 170 → 164). Donma dönerse önce bu izolasyon yapılmalı.

| # | Yaklaşım | Parça dünyada kalır mı | Bedeli |
|---|---|---|---|
| A | Near clip 10 → ~20 cm (`FMinimalViewInfo::PerspectiveNearClipPlane`; negatifse global `GNearClippingPlane` kullanılır) | ✅ tamamen — gölge, diğer oyuncular, üçüncü şahıs normal | duvara yaslanınca duvarın ~20 cm'i saydam görünür |
| B | Kamera Z 76 → 82 (göz 170, gövde tepesine 13.5 cm pay) | ✅ tamamen | eşya kadrajı %89 → %93 (yine rahat) |
| C | Dış halkayı da gizle (v4 öncesi durum) | ⚠ sahibinden gizli | boyunda gözle görülür boşluk |

### 12.6 v6 — NİHAİ değerler: kamera 170 cm

**Belirti (v5 testi):** dış halka geri gelince "ne yeri görebiliyorum ne de önümü".

**Kök neden — ölçüldü.** Karakter dev bir küre ve tepesinde koyu bir disk var
(`M_SoketMetal`). Soket kemikleri: `Karakter_Soket_Govde` 143 · `Karakter_Soket_Ic` 149.5 ·
`Karakter_Soket_Halka` 152 · mesh tepesi **156.5 cm**. Diskin yarıçapı ~22 cm
(asset görüntüsünden ölçüldü) ve karakterin **tam ekseninde**, yani kamerayı çepeçevre
sarıyor. Kamera 164 cm'deyken diskin üstünde sadece 7.5 cm kalıyordu.

Diskin ön kenarının kameraya göre dikey açısı (FOV 100 → koni alt kenarı **−33.8°**):

| göz hizası | diskin açısı | sonuç | eşya kadrajı |
|---|---|---|---|
| 164 (v4/v5) | **−32.0°** | **KAPATIYOR** (1.8° pay) | 89% |
| **170 (v6)** | **−48.4°** | **temiz** (14.6° pay) | **93%** |
| 176 | −58.4° | temiz | 97% (kenarda) |
| 182 | −64.8° | temiz | 102% ✗ + kapsül dışı |

> **v4'ün neden "çalıştığı" da böylece anlaşıldı:** soketi tamamen gizlemek karakterin
> tepesinde bir **pencere** açıyordu; yer o delikten görünüyordu. Halka geri gelince
> pencere kapandı.

**NİHAİ DEĞERLER:**

| Ayar | Değer |
|---|---|
| `CameraComp` Location | **(10, 0, 82)** → göz 170 cm |
| `CameraComp` FieldOfView | **100** |
| `BaseEyeHeight` | **82** |
| `CarryArmBone` | `Kol_L` |
| `CarrySwingAxis` | **(0.5883, 0, −0.8087)** |
| `CarrySwingAngle` | **121.89°** |
| `HoldSocket` (Kol_L) | loc (0, −0.46, 0) · rot **(19.7442, −58.6896, −67.1116)** · scale 0.01 |
| `OwnerHiddenMaterialSlots` | **`{ M_SoketDelik }`** — sadece iç yüzey |

Doğrulama: el mesh (−33.47, 41.99, 141.86) — dünya ileri +42.0, **sağ +33.5**,
yükseklik 141.9. Kadraj **46.3° / −31.3°**, sınırlar 50° / 33.8° → **%93 pay**, 32 cm.

**Donma riski yok — çıkarımla:** v5'te dış halka görünürken kamera ona 7.5 cm
mesafedeydi ve donma yoktu; 13.5 cm'e çıkmak maliyeti yalnızca azaltır. Bu, pahalı
olanın **iç yüzey** (`M_SoketDelik`, kamerayı saran yüzey) olduğunu, dış halkanın
yalnızca **görsel** engel olduğunu gösteriyor.

### 12.4 Yapısal çözüm (uzun vade)

Asıl sorun karakterin oranları: **omuz 55 cm dışarıda, kol 46 cm.** Arkadaşın Blender'da
omuzları içeri alır ya da kolları uzatırsa bu kısıt tamamen kalkar — kamera istenen yere
konulabilir, taşıma pozu da doğal bir açıyla çözülür.

---

## 13. Açık uçlar

- **Boy/kapsül uyumsuzluğu sürüyor** (character.md §0 madde 3): mesh + kafa ~234 cm,
  kapsül 176 cm. Gövde artık görünür olduğu için bu göze çarpabilir.
- **Sol kol** taşımaya katılmıyor — tek elle taşıma. İki elli poz istenirse
  `LeftArmBone` için ikinci bir carry girdisi eklenir (aynı desen).
- **Boyun/göğüs geometrisi** kameraya girerse (kamera 152 cm, mesh tepesi 157.5 cm)
  kamerayı birkaç cm öne almak gerekebilir.
- `A_Karakter_Yuruyus` hâlâ bağlı değil (`AnimClass = None`). ABP'ye geçilirse
  prosedürel katman `MaxLegSwing`/`MaxArmSwing` = 0 ile susturulur.

### ⏳ ÇÖZÜLMEMİŞ: PIE'de donma (2026-08-23)

İlk testte oyun ciddi şekilde donmaya başladı. **Teşhis konulamadı** — elde olanlar:

- Gövde mesh'i **ucuz**: 4705 vertex, 4 section, 1 LOD → geometri sebep değil
- Editör log'unda kare-başına uyarı spam'i, GC hitch'i, streaming uyarısı **yok**
- C++ değişiklikleri kare başına birkaç `sin`/`cos` — CPU sebebi olamaz

**En güçlü hipotez:** kamera gövdenin içindeyken 4 materyalli mesh tüm ekranı kaplıyordu
→ ağır **overdraw**. §10'daki kamera düzeltmesi bunu ortadan kaldırmalı.

**İkinci hipotez:** C++ yeniden derlemesinden sonraki **shader derlemesi** (gövde ilk kez
sahibin ana geçişinde render ediliyor, materyal permütasyonları derleniyor) — geçicidir.

**Sürerse teşhis yolu:** konsola `stat unit` →
**Game** yüksekse CPU/kod · **Draw** yüksekse render thread/draw call · **GPU** yüksekse
overdraw veya ışık/gölge. Ardından `stat gpu` ile kalem kalem dökülür.


---

## 14. v7 — "Yeri iyi göremiyorum": disk pitch bütçesini yiyormuş

**Belirti (2026-08-24):** "beni rahatsız eden şey yeri çok iyi göremiyorum."

### 14.1 §12.6'daki hesabın eksiği

§12.6 diskin açısını doğru ölçtü (**−48.4°**) ve FOV 100'ün koni alt kenarıyla
(−33.8°) karşılaştırıp "temiz, 14.6° pay" dedi. **Hata yorumdaydı:** o 14.6°
bir emniyet payı değil, **PITCH BÜTÇESİDİR.**

Kamera `bUsePawnControlRotation = true` ile oyuncunun bakışını takip ediyor;
**disk ise gövdeyle birlikte kalıyor.** Oyuncu aşağı baktıkça koni aşağı süpürüyor
ve disk kadraja giriyor. Yani §12.6 sadece **düz bakış** durumunu çözmüştü —
"yeri görmek" tanımı gereği düz bakış DEĞİLDİR.

**Ölçüldü** (göz 170 cm, FOV 100, disk yarıçap 22 / üst yüzey 156.5):

| Hedef | Gereken pitch | Sonuç |
|---|---|---|
| 1.0 m ilerideki yer | 25.7° | ✗ disk kapatır |
| 1.5 m ilerideki yer | 14.8° | ✗ disk kapatır |
| 2.0 m ilerideki yer | 6.6° | ✓ |
| **Bütçe** | **14.6°** | bundan fazla aşağı bakılamıyor |

Ayrıca düz bakışta görülebilen en yakın yer noktası `170/tan(33.8°)` = **254 cm**.
Yani ayağının 2.5 metre yakınındaki hiçbir şeyi göremiyordun.

### 14.2 Düzeltme + neden bedava

`OwnerHiddenMaterialSlots` = **`{ M_SoketDelik, M_SoketMetal }`**.

v5'te halka "görünsün" diye listeden çıkarılmıştı. O karar bir yanlış anlamaya
dayanıyordu: `ApplyFirstPersonBodyVisibility` **`IsLocallyControlled()` ile kapılı**,
yani gizleme sadece SENİN ekranında geçerli.

| Kim | Halkayı görür mü |
|---|---|
| Oyuncunun kendisi | hayır — ve yeri görebilir ✓ |
| Diğer oyuncular | **evet, eksiksiz** ✓ |
| Gölgeler / üçüncü şahıs | **evet** ✓ |

Halkayı kendine göstermenin görsel bir kazancı yoktu; karşılığında yer görüşünü
ödüyordun. Takas tek yönlü.

> **Kabul edilen bedel:** aşağı bakınca boyunda açık bir delik göreceksin. §12.6'nın
> tespit ettiği "pencere" tam olarak odur — yeri gösteren şey o delik. Rahatsız
> ederse tek gerçek çözüm modelde soketi küçültmek.

**Donma riski yok:** v5'te halka görünürken kamera ona 7.5 cm mesafedeydi ve donma
yoktu; gizlemek maliyeti yalnızca azaltır (§12.5).

---

## 15. v7 — "Karakterin gözünden bakmıyorum": kamera gövdeyi yalanlıyormuş

**Belirti:** "hiç karakterin gözünden bakıyormuşum gibi de değil, komple rahatsız ediyor."

### 15.1 Kök neden

`ParanormalCharacter.cpp`'deki eski yorum kamerayı kasten kapsüle bağlamıştı:
*"kafa kemiğine bağlansaydı prosedürel bob/lean'i miras alır, kamera her adımda
sallanırdı (mide bulandırır)."*

O gerekçe **doğru ama sonucu eksikti.** Aynı anda `UpdateMeshOffset` gövdeyi her
adımda 3.2 cm zıplatıyor ve 5° öne yatırıyordu. Sonuç:

> **Gövde altında pompalanırken görüş noktası uzayda çakılı duruyordu.**

Bu, hiç bob olmamasından **daha kötüdür** — iki hareket birbirini yalanlar ve beyin
sahneyi "bedenin içindeyim" diye değil, "bir kuklanın üstünde süzülen kamerayım"
diye okur. Şikâyetin birebir tarifi bu.

### 15.2 Çözüm: kamera görüş katmanı

Kamera kafa kemiğine **bağlanmadı** (eski yorum o konuda haklı). Bunun yerine
gövdenin hareketinin **sönümlenmiş bir kesri** kameraya taşındı.

`UCharacterAnimationComponent::UpdateCameraOffset()` — yalnızca yerel oyuncuda çalışır.

| Bileşen | Property | Varsayılan | Ne yapar |
|---|---|---|---|
| Dikey bob | `CameraBobFollow` | 0.35 | gövde bob'unun **oranı** |
| Yanal salınım | `CameraSwayAmplitude` | 1.4 cm | kafanın çizdiği sekizin geniş ekseni |
| Salınım yalpası | `CameraSwayRoll` | 0.5° | salınıma eşlik eden küçük roll |
| Yana kaçma yalpası | `CameraStrafeRoll` | 1.6° | görüş harekete **tepki verir** |
| Nefes | `CameraBreathAmplitude` | 0.35 cm | dururken kamera ölmesin |
| İniş çökmesi | `CameraLandingDip` | 7 cm | + `CameraLandingPitch` 1.8° |
| Süzgeç | `CameraSmoothSpeed` | 14 | alçak geçiren; düşürmek = "ağır kafa" |

**Kritik tasarım kararı — faz kilidi:** `StepBob` artık `TickComponent`'te **tek yerde**
hesaplanıp hem gövdeye hem kameraya veriliyor, ve kameranınki bir **oran**. İki katman
ayrı formül kullansaydı zamanla ayrışır ve düzeltmeye çalıştığımız çelişki geri gelirdi.
`BobAmplitude` değişince kamera kendiliğinden uyar.

### 15.3 ⚠ Neden `AdditiveOffset`, neden `SetRelativeLocation` değil

`CameraComp` `bUsePawnControlRotation = true` kullanıyor. Motor kaynağı okundu
(`Engine/Private/Camera/CameraComponent.cpp`):

- **satır 425-437:** bayrak açıkken her kare `SetWorldRotation(PawnViewRotation)`
  çağrılıyor → component'in relative **dönüşüne** yazmak boşuna, ertesi kare ezilir.
- **satır 448-455:** `bUseAdditiveOffset` açıkken görüş
  `AdditiveOffset * ComponentToWorld` ile hesaplanıyor → kontrol dönüşünden **sonra**,
  kameranın **kendi uzayında**. Bob/sway/roll'un doğru yeri burası.
- **satır 542-546:** `AddAdditiveOffset` **BİRİKTİRİR**
  (`AdditiveOffset = AdditiveOffset * Transform`) → her kare önce `ClearAdditiveOffset()`.

Yan fayda: relative transform'a hiç dokunulmuyor, yani **drift imkânsız** ve BP'deki
kamera konumu yetkili kalıyor.

> Offset kamera-YEREL uzayda olduğu için dik aşağı bakarken "dikey" bob dünya uzayında
> biraz ileri/geri kayar. 1-2 cm genlikte fark edilmez; UE'nin kendi camera shake'leri
> de aynı uzayda çalışır.

### 15.4 Kamera KONUMU neden değiştirilmedi

Cazip görünse de (10, 0, 82) ve FOV 100 **bilerek** korundu: §12.3'teki üçlü bağımlılık
(kamera konumu ↔ `CarrySwingAxis`/`CarrySwingAngle` ↔ `HoldSocket` dönüşü) kırılırsa
elde tutulan eşya kadrajdan çıkar. İki şikâyetin de sebebi kamera konumu **değildi** —
biri disk, öbürü hareket eksikliğiydi. Konum churn'ü bedava değil, yapılmadı.

---

## 16. v7 test adımları (PIE)

> Önce **editörü kapat** ve gerçek derleme yap — yeni `UPROPERTY` eklendiği için
> Live Coding bunu yamalayamaz.

1. **Yer görünüyor mu:** aşağı bak → ayaklarının 1 metre önündeki zemin görünmeli,
   ekranın altını gri disk KAPLAMAMALI. Boyunda delik görmen normal (§14).
2. **Yürüyüş hissi:** yürü → görüş noktası gövdeyle **aynı ritimde** hafifçe inip
   kalkmalı. Fazla geliyorsa `BodyAnimComp > Camera > Camera Bob Follow` düşür.
3. **Yana kaçma:** A/D ile yana kaç → kamera hareket yönüne hafifçe yatmalı.
   **Ters yöne yatıyorsa** `Camera Strafe Roll`'a negatif değer ver (kod gerekmez).
4. **Zıpla ve in:** inişte kamera kısa bir çökme + hafif aşağı bakış yapmalı,
   sonra yumuşakça düzelmeli. Sert geliyorsa `Camera Landing Dip` düşür.
5. **Dur ve bekle:** kamera tamamen ölü olmamalı, çok hafif nefes salınımı olmalı.
6. **Eşya hâlâ kadrajda mı:** E ile eşya al → kadrajda kalmalı. **Kalmıyorsa** kamera
   konumu bir yerde değişmiş demektir (§15.4).
7. **Ko-op:** ikinci oyuncuda diğer karakterin boyun halkası **görünmeli**
   (gizleme yereldir, §14.2).

### Ayarların tamamı BP'de
`MyParanormalCharacter > Components > BodyAnimComp > Details > Camera`.
Hepsi `EditAnywhere` — genlik ayarı için **kod derlemesi gerekmez.**
Katmanı tamamen kapatmak için `bEnableCameraMotion = false` (eski sabit kamera).
