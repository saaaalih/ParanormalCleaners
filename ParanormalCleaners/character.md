# Karakter Modeli + Değiştirilebilir Kafa Sistemi

> Blender'da tasarlanan yeni oyuncu karakterinin oyuna alınması, kafa seçimi (kişiselleştirme)
> ve ana menü akışı. Kod tarafı bitti; **editör adımları §5'te** ve senin elinle yapılacak.
> Tarih: 2026-08-20 · UE 5.8 · Modül: `ParanormalCleaners`

---

## 0. KALINAN YER (2026-08-21)

> Bu bölüm her oturum sonunda güncellenir. Detaylar aşağıdaki bölümlerde.

### Bugün çözülen: kafa YATAY ve 100 KAT BÜYÜK ✔

F8 ile dışarıdan bakınca kafa yan yatmış ve devasa görünüyordu. Sebep **rig'in
referans pozunda**, kafada veya import'ta değil:

| Kemik | Referans poz |
|---|---|
| `Karakter_Iskelet` (kök) | **Scale = (100, 100, 100)** |
| `Kok` | Roll = **-90°** |
| `Govde` / `Gogus` / `KafaSoketi` | dönüş yok, her biri parent'ının **-Y**'sinde |

Blender'ın iki alışkanlığı: model metre biriminde yazılmış, armature'e ×100 ölçek
verilmiş; ve kemikler "boy ekseni = +Y" kuralıyla dizilmiş. Bunlar **gövdede
görünmez**, çünkü skinning matrisi bind pose'un tersiyle çarpılınca sadeleşirler.
Ama kemiğe **sonradan takılan** bir component o sadeleşmeyi görmez: ham kemik
uzayına düşer → 100 kat büyür ve 90° yan yatar. Kafa tam olarak bunu yapıyordu.

**Çözüm** (`UHeadAnimationComponent::ComputeSocketCorrection`, kod tarafı bitti,
Live Coding ile derlendi ve Simulate'te gözle doğrulandı): kafa takılmadan önce
kemiğin **referans pozdaki** component-space transform'u zincir çarpımıyla bulunur,
dönüşünün ve ölçeğinin **tersi** kafanın kök transform'una konur. Konuma dokunulmaz
(kafa kemiğin durduğu yerde kalmalı). `SocketOffset` bunun ÜSTÜNE biner, yani
DataAsset'teki ince ayar alanı eskisi gibi çalışır.

Referans poz kullanılmasının sebebi: kafa kemiği ileride animasyonla dönerse kafa
o dönüşü **normal şekilde takip etsin**; sadece rig'in sabit eğriliği silinsin.
Rig'den bağımsızdır — düzgün hizalanmış bir iskelette düzeltme kimlik çıkar.

### ~~⚠ Aynı tuzağın ikinci kurbanı: `HoldSocket`~~ ✔ ÇÖZÜLDÜ (2026-08-23)

`AInteractableItem::Interact` eşyayı `Interactor->GetMesh()` üzerindeki
**`HoldSocket`**'e takıyor. O soket eski `SK_Mannequin`'de vardı, `karakter_UE5`'te
YOKTU (`GetSocketNames` boş döndü) → eşyalar mesh'in köküne, yani karakterin
**ayaklarının dibine** takılıyordu.

**2026-08-23'te çözüldü:** soket `Kol_R` kemiğine eklendi (ölçek 0.01 ile ×100
götürülüyor). Detay + tüm ölçümler: **`FPS_GOVDE_DEGISIKLIK_NOTU.md`**.

> ⚠ **Yukarıdaki paragrafın eski hâlinde YANLIŞ bir bilgi vardı:** "`Karakter_El_Sag/Sol`
> kemikleri de o 100 ölçeği taşıyor" deniyordu. Ölçüldü — el kemikleri **(13, 12, 15)**
> taşıyor ve bu **non-uniform**, yani shear riski var. Bu yüzden soket ELE değil bir üst
> kemiğe (`Kol_R`, uniform 100) takıldı. Aynı sorun ayak kemiklerinde de var (17, 27, 10).
> **Kural: uç kemiklere (`Karakter_El_*`, `Karakter_Ayak_*`) hiçbir şey takma.**

### Biten ✔

- **Kod**: 9 yeni sınıf + 3 değişen dosya, temiz derleniyor. Kafa sistemi, kalıcılık,
  replikasyon, ana menü widget'ı, ölüm→menü politikası, prosedürel gövde animasyonu.
- **Gövde import**: `Content/Characters/Oyuncu/karakter_UE5` — 8 kemik, 2 morph target,
  4 materyal, ölçek doğru (209×185×205 cm, ×100 gerekmedi).
- **Kafa import**: üç kafa da `Content/Characters/Kafalar/{Fanus,Pompa,TV}` altında.
  Her kafada static parçalar + animasyonlu kısmın toplandığı BİR skeletal mesh + AnimSequence.
- **`Fis` düzeltmesi**: Pompa ve TV'de fiş parçası hiç import edilemedi (§5.2'deki tuzak).
  Üç fişin geometrisi birebir aynı olduğu için (48 vertex, 144 poligon indeksi, aynı bounds
  ve koordinat toplamı — ölçülerek doğrulandı) `Kafa_Fanus_Fis` kopyalanıp
  `Kafa_Pompa_Fis` / `Kafa_TV_Fis` olarak kullanıldı.
- **`DA_Kafalar`** oluşturuldu ve dolduruldu: üç kafa, `PartsFolder` + `SkeletalParts`.
- **Ayarlar**: `GameInstanceClass = ParanormalGameInstance` (Maps & Modes),
  `DefaultGame.ini`'de `HeadDataAsset = DA_Kafalar`.
- **`MyParanormalCharacter`**: mesh = `karakter_UE5`, Mesh Location Z = `-88`,
  Rotation Z = `-90`, `ABP_Unarmed` kaldırıldı.
- **PIE testi geçti**: kafa takılıyor (`10 klasör parçası + 1 skeletal parça`),
  **arkadaşının balık animasyonu oynuyor** (3 sn arayla iki karede balığın yeri değişti),
  HUD çalışıyor, hata yok.

### Ana menü ✔ (2026-08-21, ikinci oturum)

**`/Game/Maps/Lvl_MainMenu` kuruldu ve baştan sona test edildi.** Motorun
`Template_Default` şablonundan çoğaltıldı (ışık + gökyüzü + zemin hazır gelsin diye),
üstüne şunlar konuldu:

| Aktör | Ayar |
|---|---|
| `Menu_Manken` (`AHeadPreviewActor`) | `(0, 0, -0.5)`, Yaw **90** (kameraya bakar), `BodyMesh = karakter_UE5` |
| `Menu_Kamera` (`CameraActor`) | `(-330, -100, 140)`, dönüşsüz, **`AutoActivateForPlayer = Player0`** |
| `WorldSettings` | **`DefaultGameMode = MainMenuGameMode`** |

Kamera bilerek yana kaçık: menü paneli solda (`PanelHorizontalAnchor = 0.18`),
manken sağda kalıyor, üst üste binmiyorlar.

**Project Settings > Maps**: `EditorStartupMap` ve `GameDefaultMap` artık
`/Game/Maps/Lvl_MainMenu`. (Editör açılışında oyun haritasına düşmek istersen
`EditorStartupMap`'i geri al — `GameDefaultMap` oyunun açılışı için gerekli olan.)

**Test edilenler** (PIE, ekran görüntüsüyle doğrulandı): menü açılıyor · KİŞİSELLEŞTİR
paneli açılıyor · oklar üç kafayı da geziyor ve manken **anında** güncelleniyor
(Fanus / Pompa Kafa / Televizyon, üçü de dik ve doğru ölçekte) · seçim diske yazılıyor
ve sonraki oturumda geri geliyor · GERİ menüye dönüyor · OYNA `Lvl_FirstPerson`'ı
açıyor ve karakter **seçilen kafayla** doğuyor.

**⚠ EN ÖNEMLİ TUZAK — menüden çıkınca oyun input'u ölüyordu:**

OYNA'ya basınca harita açılıyor, karakter doğuyor, HUD geliyor ama **hiçbir tuş
işlemiyordu** — ne yürüme ne kamera. Sebep:

`FInputModeUIOnly` yalnızca `PlayerController`'ı değil **`UGameViewportClient`**'ı da
değiştirir: `SetIgnoreInput(true)` + mouse capture kapalı. Viewport client `GameInstance`'a
bağlıdır ve **harita geçişinde YOK OLMAZ** — yok olan `PlayerController`'dır. Yani yeni
harita yepyeni bir controller'la açılır ama viewport hâlâ "input'u yok say" durumundadır
ve bunu kimse kendiliğinden sıfırlamaz.

Çözüm iki katmanlı:

1. `UMainMenuWidget::RestoreGameInput()` — `SetShowMouseCursor(false)` + `FInputModeGameOnly`.
   `HandlePlayClicked`'te `OpenLevel`'dan ÖNCE ve ayrıca `NativeDestruct`'ta çağrılıyor
   (menü hangi yoldan kapanırsa kapansın input geri gelsin).
2. `AParanormalCharacter::PawnClientRestart()` — emniyet kemeri: pawn'ı devraldığımız an
   oyun input modunu garantiye alıyor. Nereden gelirsek gelelim (menü, ölüm sonrası
   menü, doğrudan harita) sonuç aynı.

**Kural:** UI moduna geçen her yer, çıkarken oyun moduna geri döndürmek ZORUNDA.
İleride duraklatma menüsü/envanter eklerken aynı tuzak geçerli.

**Bu oturumda düzeltilen diğer iki pürüz:**

1. `UMainMenuWidget` odaklanabilir değildi → `FInputModeUIOnly` her menü açılışında
   *"Attempting to focus Non-Focusable widget"* hatası basıyordu. `RebuildWidget`
   başına `SetIsFocusable(true)` eklendi (bayrak `Super::RebuildWidget`'tan ÖNCE
   set edilmeli — alttaki `SObjectWidget` orada yaratılıyor).
2. `AParanormalCharacter::BeginPlay` önce `ApplySelectedHead(PS->HeadId)` çağırıyordu;
   seçim daha `PlayerState`'e yazılmadığı için **varsayılan kafa kurulup hemen sökülüyor**,
   sonra doğrusu kuruluyordu (log'da iki `[Kafa] ... kuruldu` satırı). Host'ta boşuna iş,
   client'ta bir karelik yanlış kafa. Sıra ters çevrildi (`PushLocalHeadSelection()` önce)
   ve `ApplySelectedHead`, `HeadId` boşsa + pawn bizimse `GameInstance`'ın seçimini
   kullanacak şekilde güncellendi. Artık log'da **tek** satır çıkıyor.

**Ölüm → menü de doğrulandı** (kazara): oyundayken hayalet öldürdü, log'da
`LoadMap: /Game/FirstPerson/Lvl_FirstPerson` → 20 sn sonra `LoadMap: /Game/Maps/Lvl_MainMenu`.
Yani `bReturnToMenuOnDeath` akışı uçtan uca çalışıyor.

### Kalan ✖

1. ~~**`bOwnerNoSee` kontrolü**~~ ✔ ÇÖZÜLDÜ (2026-08-23): sorun kafada değil GÖVDEDEYDİ —
   `MyParanormalCharacter > CharacterMesh0 > bOwnerNoSee` **true** olduğu için oyuncu
   kendi bedeninin hiçbir yerini göremiyordu. Kapatıldı; kafa parçalarının kendi
   `bOwnerNoSee`'si (doğru şekilde) açık kaldı. Bkz. `FPS_GOVDE_DEGISIKLIK_NOTU.md` §1.
2. ~~**Prosedürel yürüyüşü gözle doğrula**~~ ✔ ÇÖZÜLDÜ (2026-08-23): doğrulandı ve
   **bug çıktı** — `LimbSwingAxis = (0,1,0)` kemiğin KENDİ BOY EKSENİ olduğu için uzuvlar
   sallanmıyor, buruluyordu (ölçülen uç hareketi: 0.000 cm). Dört uzvun ekseni ayrı ayrı
   ölçülüp ayrı property yapıldı. Bkz. `FPS_GOVDE_DEGISIKLIK_NOTU.md` §5.
3. **Boy/kapsül kararı** — ölçüldü: gövde mesh'i **157.5 cm** (bounds Z), `KafaSoketi`
   kemiği **152 cm**'de. Kafa oradan başlıyor: Fanus +82 cm (toplam ~234 cm),
   TV +55 cm (antenlerle +100 cm → ~252 cm). Kapsül 176 cm. Yani karakter kapsülden
   ~60 cm uzun. Ya mesh Scale ≈ 0.75, ya `Capsule Half Height` ≈ 105 + kamera Z,
   ya da kafalar `SocketOffset > Scale` ile küçültülür (kafa başına ayarlanabilir).
4. **Morph target'lar** (`GobekSallan_*`) hâlâ kullanılmıyor; materyalde
   "Used with Morph Targets" kapalı olduğu için uyarı veriyor (şimdilik zararsız).

### Bu oturumda öğrenilen (tekrar etmemek için)

- **MCP bağlantısı kuruldu.** Unreal'in `ModelContextProtocol` eklentisi HTTP sunucusu
  (`localhost:8000/mcp`) üzerinden sürülüyor; `Saved/Config`'e `bAutoStartServer=True`
  yazıldı (kişiye özel, repoya girmez). Böylece asset görüntüsü alma, PIE başlatma,
  log okuma, Project Settings değiştirme mümkün. **Yapılamayan**: FBX import,
  DataAsset oluşturma, harita/aktör yaratma — bunlar hâlâ elle.
- **Derleme editör açıkken yapılamaz** (DLL kilitli). Sıra: editörü kapat → derle → aç.
- UHT bazen eski çıktıyı kullanıyor; `GENERATED_BODY` satır uyuşmazlığı hatası verirse
  `Intermediate/.../UHT/<dosya>.generated.h` silinip yeniden derlenir.

---

## 1. Ne yapıldı (özet)

Eski `SKM_Manny_Simple` yerine arkadaşının modeli geliyor. Karakterin **gövdesi sabit**,
**kafası değişken**: ana menüdeki *Kişiselleştir* ekranından seçilen kafa, gövdenin
iskeletindeki `KafaSoketi` kemiğine takılır, seçim diske kaydedilir ve çok oyunculuda
**herkes birbirinin kafasını doğru görür**.

İstenen akış kuruldu: **ana menü → (Oyna / Kişiselleştir) → oyun → ölüm → tekrar ana menü**.

---

## 2. FBX'lerden çıkan gerçekler (analiz sonucu)

Dosyalar: `OneDrive/Masaüstü/ParanormalCleaners karakter/` · hepsi Blender 5.2 LTS, FBX 7400.

### Gövde — `karakter_UE5.fbx`

| Konu | Bulgu |
|---|---|
| İskelet | `Karakter_Iskelet`, **8 kemik**: `Kok` → `Govde` → `Gogus` → `KafaSoketi`, ayrıca `Kol_L`, `Kol_R`, `Bacak_L`, `Bacak_R` |
| Mesh parçaları | 12 obje (gövde, kol/el, bacak/ayak, `Karakter_Soket_Govde/Halka/Ic`) |
| Morph target | `GobekSallan_Asagi`, `GobekSallan_Yana` — **import'ta "Import Morph Targets" açık olmalı** |
| Materyal | `M_Tulum`, `M_EldivenBot`, `M_SoketMetal` |
| Animasyon | **YOK** (tüm kemiklerde 2 key, hep aynı değer = sadece rest pose) |

Uzuvlar **tek kemik**. Bu yüzden Mannequin animasyonlarını retarget etmek robotik durur;
yürüyüş koddan üretiliyor (hayalet için kullanılan desenin aynısı).

### Kafalar — `kafa_tv / kafa_pompa / kafa_fanus _UE5.fbx`

Armature **yok**, skin **yok** → bunlar Static Mesh. Ama **obje seviyesinde gerçek keyframe
animasyonu var** (arkadaşın haklıydı). Hepsi 10.38 sn'lik döngü (24 fps, 250 kare):

| Kafa | Animasyonlu obje | Ölçülen hareket |
|---|---|---|
| TV | `Kafa_TV_DijitalGoz_Sag` / `_Sol` | X'te konum 0.08↔0.18 (gözler gezinir) + Z ölçek 0.06→0.004 (**göz kırpma**) |
| Pompa | `Kafa_Pompa_SapPivot` | Dönüş X ±6°, Y ±4° (sap sallanır) |
| Pompa | `Kafa_Pompa_TakmaGozBebek` | Konum X ±0.035, Z 0.205↔0.274 (takma göz titrer) |
| Fanus | `Kafa_Fanus_YuzmePivot` | Dönüş Z 0°→360° / 10.38 sn = **34.7 °/sn** (balık yüzer) |

UE iskeletsiz obje animasyonunu içeri alamaz → bu hareketler **prosedürel olarak koddan
yeniden üretiliyor** (`UHeadAnimationComponent`). Ölçülen değerler §6'da, doğrudan
DataAsset'e girilecek hâlde.

### ⚠ Ölçek uyarısı

FBX `UnitScaleFactor = 1.0` (santimetre) beyan ediyor **ama** kemik offsetleri metre
büyüklüğünde (`Kok` Z=0.55, kafa soketi ~1.52). Yani model metre biriminde yazılmış.
Import ederken karakteri kapsülle kıyasla (kapsül ≈ 176 cm): 100 kat küçük gelirse
**Import Uniform Scale = 100** yap. §6'daki cm değerleri bu varsayıma göre hesaplandı.

---

## 3. Mimari

```
[Ana menü haritası]                        [Oyun haritası]
UMainMenuWidget                            AParanormalCharacter
  |  ok tuşlarıyla kafa seç                  |  BeginPlay / PawnClientRestart /
  v                                          |  PossessedBy / OnRep_PlayerState
UParanormalGameInstance ---- diske ---->     v
  SelectedHeadId          UParanormalSaveGame   PushLocalHeadSelection()
  |                                              |
  |  (level travel'ı aşar)                       v
  |                                    AParanormalPlayerState::ServerSetHeadId  (client -> sunucu)
  v                                              |
AHeadPreviewActor (manken)                       v  HeadId replike olur
  UHeadAnimationComponent                 OnRep_HeadId -> ApplyHeadToPawn()
                                                 |
                                                 v
                                    AParanormalCharacter::ApplySelectedHead()
                                                 |
                                                 v
                                    UHeadAnimationComponent::ApplyHead()
                                       kafa parçalarını KafaSoketi kemiğine takar
                                       + Blender animasyonunu prosedürel oynatır
```

Tasarım kararları:

- **Seçim `PlayerState`'te yaşar**, pawn'da değil: pawn her ölümde yok olur, PlayerState kalır.
- **Kafa kozmetiktir**: hiçbir collision/trace kafaya takılmaz, replike edilen tek şey
  `HeadId` (bir `FName`). Mesh'ler her makinede yerel olarak kurulur.
- **Kendi kafanı görmezsin** (`SetOwnerNoSee`): gerçek FPS'te kamera kafanın içindedir.
  Gölgen düşmeye devam eder, diğer oyuncular kafanı normal görür. Menüdeki mankende bu
  kısıt kapalıdır.
- **Sunucu id'yi doğrular**: listede olmayan id varsayılana düşer, kafasız oyuncu doğmaz.

---

## 4. Dosyalar

### Yeni

| Dosya | Görev |
|---|---|
| `PlayerHeadTypes.h/.cpp` | `EHeadPartMotion`, `FHeadPartDefinition`, `FHeadDefinition`, `UPlayerHeadDataAsset` — kafa seçeneklerinin tek kaynağı |
| `HeadAnimationComponent.h/.cpp` | Kafayı kurar (parça component'leri + pivot düğümleri) ve Blender animasyonunu prosedürel oynatır |
| `ParanormalSaveGame.h/.cpp` | Diskteki oyuncu tercihi (şimdilik sadece `SelectedHeadId`) |
| `ParanormalGameInstance.h/.cpp` | Seçimi harita geçişleri boyunca taşır, diske yazar/okur |
| `MainMenuWidget.h/.cpp` | Koddan kurulan ana menü: OYNA / KİŞİSELLEŞTİR / ÇIKIŞ + kafa seçim paneli |
| `MainMenuGameMode.h/.cpp` | Menü haritasının kuralları (pawn yok, widget'ı doğurur) |
| `HeadPreviewActor.h/.cpp` | Menüdeki 3B manken; oyunla **aynı** kafa sistemini kullanır |
| `CharacterAnimInstance.h/.cpp` | ABP'siz animasyon beyni: kemik-LOCAL delta dönüşler |
| `CharacterAnimationComponent.h/.cpp` | Prosedürel yürüyüş: bacak/kol salınımı, gövde burulması, adım zıplaması, öne yatma |

### Değişen

| Dosya | Değişiklik |
|---|---|
| `ParanormalCharacter.h/.cpp` | `HeadAnimComp` + `BodyAnimComp` component'leri, `HeadAttachSocket`, `ApplySelectedHead()`, `PushLocalHeadSelection()`, `PossessedBy()` ve `OnRep_PlayerState()` override'ları |
| `ParanormalPlayerState.h/.cpp` | Replike `HeadId`, `ServerSetHeadId()`, `SetHeadId()`, `ApplyHeadToPawn()`, `OnRep_HeadId()`, `OnHeadChanged` BP kancası |
| `ParanormalGameMode.h/.cpp` | `bReturnToMenuOnDeath` (varsayılan **açık**), `MenuLevelName`, `ReturnToMenuDelay`, `ReturnPlayerToMenu()` |

`Build.cs` değişmedi — `UMG/Slate/SlateCore` zaten can barı için ekliydi, gerisi `Engine`.

---

## 5. EDİTÖR ADIMLARI (senin yapacakların)

### 5.1 Gövdeyi import et

1. `Content/Characters/Oyuncu/` klasörünü aç.
2. `karakter_UE5.fbx` sürükle. Import penceresinde:
   - **Skeletal Mesh** = açık, **Skeleton** = *boş bırak* (yeni iskelet üretilsin)
   - **Import Morph Targets** = **AÇIK** (göbek sallanması shape key'leri var)
   - **Combine Meshes** = açık (12 parça tek mesh olsun)
   - **Import Materials / Textures** = açık
   - **Import Animations** = kapalı (dosyada animasyon yok)
3. Import sonrası **ölçeği kontrol et**: `SK_karakter_UE5`'i sahneye at, kapsül boyu
   ~176 cm ile kıyasla. Minicik geldiyse tekrar import edip **Import Uniform Scale = 100**.
4. İsimlendir: `SK_Karakter`, `SKEL_Karakter` (iskelette `Kok/Govde/Gogus/KafaSoketi/Kol_L,R/Bacak_L,R` görünmeli).

### 5.2 Kafaları import et

> **TUZAK (yaşandı):** `Kafa_Fanus_YuzmePivot` ve `Kafa_Pompa_SapPivot` boş (Null) objeler ve
> ANİMASYONLULAR. Interchange, animasyonlu bir Null'un altındaki mesh'leri "kemik
> hiyerarşisindeki mesh" sayıp **atlar** — fanusta balık/balık gözü/kuyruk, pompada sap/topuz
> hiç gelmez (materyalleri gelir, mesh'leri gelmez). Önlemek için import ayarlarında
> **`Import Meshes In Bone Hierarchy` = AÇIK** olmalı ve `Import Skeletal Meshes` KAPATILMAMALI.
> Hangi parçanın hangi ebeveynde olduğu:
>
> | FBX | Null altındaki (riskli) parçalar | Beklenen toplam mesh |
> |---|---|---|
> | Fanus | `Balik`, `BalikGoz`, `BalikKuyruk` | 13 |
> | Pompa | `Sap`, `Topuz` | 8 |
> | TV | (yok — Null'suz) | 11 |


Her `kafa_*.fbx` için `Content/Characters/Kafalar/<kafa adı>/` klasörüne:

- **Skeletal Mesh** = **KAPALI** (static mesh olarak gelsin)
- **Combine Meshes** = **KAPALI** ← önemli: her parça ayrı mesh olmalı ki hareketliler ayrı sürülebilsin
- **Transform Vertex to Absolute** = açık (varsayılan) — parçalar kendi yerlerinde dursun

Sonuç: her kafa için parça sayısı kadar Static Mesh (TV ~11, Pompa ~8, Fanus ~14).

> **Daha derli toplu istersen:** hareketsiz parçaları bir seviyeye sürükleyip seç →
> `Actor > Merge Actors` ile tek mesh yap, onu `BaseMesh` alanına koy; sadece hareketli
> parçaları `Parts` listesine gir. Draw call azalır. İlk turda gerekmez.

### 5.3 Kafa listesini (DataAsset) oluştur

1. Content Browser sağ tık → **Miscellaneous > Data Asset** → sınıf: `PlayerHeadDataAsset`
   → ad: `DA_Kafalar`.
2. `Heads` dizisine 3 eleman ekle. Her biri için:
   - `HeadId`: `TV` / `Pompa` / `Fanus` (bu id kayda ve replikasyona gider — **sonradan değiştirme**)
   - `DisplayName`: "Televizyon", "Pompa Kafa", "Fanus"
   - `BaseMesh`: (Merge yaptıysan birleşik mesh; yapmadıysan boş bırak)
   - `Parts`: kafanın tüm parçaları. Hareketsizlere `Motion = Sabit`, hareketlilere §6'daki değerler.

### 5.4 GameInstance'ı bağla

- **Project Settings > Project > Maps & Modes > Game Instance Class** = `ParanormalGameInstance`
- Kafa listesini atamak için ya bundan bir BP türet (`BP_ParanormalGameInstance`, `HeadDataAsset` = `DA_Kafalar`) ve onu seç,
  ya da `Config/DefaultGame.ini`'ye:
  ```ini
  [/Script/ParanormalCleaners.ParanormalGameInstance]
  HeadDataAsset=/Game/Characters/Kafalar/DA_Kafalar.DA_Kafalar
  ```

### 5.5 Ana menü haritası ✔ YAPILDI (2026-08-21)

> Harita `/Game/Maps/Lvl_MainMenu` olarak kuruldu, ayarlandı ve test edildi — §0'a bak.
> Aşağıdaki adımlar artık sadece "nasıl kurulduğunun" kaydı.

1. Yeni **Empty Level** → `Content/Maps/Lvl_MainMenu` olarak kaydet
   (kod bu adı bekliyor; başka ad verirsen `MainMenuWidget.GameLevelName` ve
   `ParanormalGameMode.MenuLevelName` alanlarını güncelle).
2. Sahneye:
   - **Camera Actor** → Details > **Auto Player Activation = Player 0**
   - **HeadPreviewActor** (C++ Classes'tan sürükle) → kameranın baktığı yere koy,
     `BodyMesh` = `SK_Karakter`, istersen `TurntableSpeed` = 15
   - Bir ışık (Directional + Sky Light) — manken karanlıkta kalmasın
3. **World Settings > GameMode Override** = `MainMenuGameMode`
4. **Project Settings > Maps & Modes**:
   - `Editor Startup Map` = `Lvl_MainMenu`
   - `Game Default Map` = `Lvl_MainMenu`

### 5.6 Oyun karakterini güncelle

`Content/Blueprints/anlık/MyParanormalCharacter`:

1. **Mesh** component → Skeletal Mesh = `SK_Karakter`
2. **Anim Class** = *boş bırak* (ABP_Unarmed'i kaldır) — boş olursa prosedürel yürüyüş
   devreye girer. ABP atalı kalırsa `BodyAnimComp` ona dokunmaz ve eski animasyon oynar.
3. Mesh'in **Location Z** ve **Rotation Yaw**'ını ayarla: ayaklar kapsülün tabanına otursun,
   yüz +X yönüne baksın.
4. Components listesinde `HeadAnimComp` ve `BodyAnimComp` görünmeli (koddan geliyorlar).
   `HeadAttachSocket` varsayılanı `KafaSoketi` — iskelette kemik adı farklıysa burayı düzelt.

### 5.7 Ölünce menüye dönüş ✔ AYARLAR DOĞRU (2026-08-21)

> CDO okundu: `bReturnToMenuOnDeath=true`, `MenuLevelName=Lvl_MainMenu`, `ReturnToMenuDelay=3`.
> Elle bir şey yapmaya gerek yok; sadece oyunda bir kez ölüp gözle doğrula.

`BP_FirstPersonGameMode` (Content/FirstPerson/Blueprints) > Class Defaults > **Rules**:

- `Return To Menu On Death` = açık (varsayılan)
- `Menu Level Name` = `Lvl_MainMenu`
- `Return To Menu Delay` = 3.0 (ölümü görme süresi)

Ko-op'ta "ölen arkadaşını bekler" davranışını isterseniz bunu kapatın; o zaman eski
`bAllowRespawn` akışı geri gelir.

---

## 6. Kafa hareketleri — DataAsset'e girilecek değerler

> **GÜNCEL DURUM:** Aşağıdaki prosedürel değerlere **gerek kalmadı**. Interchange,
> animasyonlu parçaları skeletal mesh + AnimSequence olarak içeri aldı; arkadaşının çizdiği
> hareket doğrudan oynatılıyor (`FHeadSkeletalPart.PartAnimation`). Bu bölüm **yedek plan**
> olarak duruyor: ileride animasyonu olmayan bir kafa gelirse ya da mevcut animasyon
> beğenilmezse, parçayı `Parts` listesine alıp aşağıdaki değerlerle prosedürel sürebilirsin.

FBX'ten **ölçülen** değerler. Uzunluklar `Import Uniform Scale = 100` varsayımıyla cm'ye
çevrildi; ölçek 1 ile import edilirse 100'e bölünür (bu projede gerekmedi).

> **Önemli:** `..._SapPivot` ve `..._YuzmePivot` objeleri Blender'da **boş (Empty)** —
> UE'ye mesh olarak GELMEZLER. Onlar sadece dönme merkezidir. Hareketi, o boşun
> **çocuğu olan mesh'lere** verip `PivotOffset` alanına boşun konumunu yazıyoruz.
> Kod tam da bunun için pivot düğümü kuruyor (bkz. `UHeadAnimationComponent::CreateAnimatedPart`).

Ayrıca her kafanın `..._Fis` (fiş) parçası **orijinde** duruyor: gövdedeki sokete oturan
mating noktası orası. Bu yüzden `SocketOffset` kimlik (sıfır) başlar; hizalama tutmazsa
oradan ince ayar yapılır.

### Fanus — balık yüzüyor

Dönen boş: `Kafa_Fanus_YuzmePivot`, konum `(0, 0, 0.44)` → **PivotOffset = (0, 0, 44)**.
Onunla dönen mesh'ler: `Kafa_Fanus_Balik`, `Kafa_Fanus_BalikGoz`, `Kafa_Fanus_BalikKuyruk`
— **üçüne de aynı** ayarı ver (aynı pivot etrafında döndükleri için birlik bozulmaz):

| Alan | Değer |
|---|---|
| Motion | `Sürekli dönüş (Spin)` |
| Amplitude | `(0, 0, 34.7)` — Z'de 34.7 °/sn (ölçüm: 360° / 10.38 sn) |
| PivotOffset | `(0, 0, 44)` |

Diğer 10 parça (`Cam`, `Su`, `Halka`, `Fis`, `GozAki/GozBebek/GozParla_Sag,Sol`): `Motion = Sabit`.

### Pompa — sap sallanıyor

Dönen boş: `Kafa_Pompa_SapPivot`, konum `(0, 0, 0.40)` → **PivotOffset = (0, 0, 40)**.
Hareket eden mesh'ler: `Kafa_Pompa_Sap` **ve** `Kafa_Pompa_Topuz` — FBX hiyerarşisinde
ikisi de `SapPivot`'un çocuğu, yani birlikte sallanıyorlar. **İkisine de aynı** ayarı ver.

| Alan | Değer |
|---|---|
| Motion | `Salınım (Wobble)` |
| Amplitude | `(6, 4, 0)` derece (ölçüm: X ±6°, Y ±4°) |
| Frequency | `0.8` başlangıç — gözle ayarla |
| PivotOffset | `(0, 0, 40)` |

Takma göz bebeği — `Kafa_Pompa_TakmaGozBebek`:

| Alan | Değer |
|---|---|
| Motion | `Salınım (Drift)` |
| Amplitude | `(3.5, 0, 3.45)` cm |
| Frequency | `1.2` başlangıç |

Diğerleri (`Fis`, `Lastik`, `LastikAgiz`, `TakmaGozAk`): `Motion = Sabit`.

### TV — gözler geziniyor / kırpıyor

Hareketli mesh'ler: `Kafa_TV_DijitalGoz_Sag` (konum `0.130, -0.350, 0.450`) ve
`Kafa_TV_DijitalGoz_Sol` (`-0.130, -0.350, 0.450`).

Gezinme (ikisine de, **aynı** faz — birlikte baksınlar):

| Alan | Değer |
|---|---|
| Motion | `Salınım (Drift)` |
| Amplitude | `(5, 0, 0)` cm (ölçüm: X'te 0.08↔0.18 = ±5 cm) |
| Frequency | `0.35` (yavaş gezinsin) |

Kırpma isteniyorsa Drift yerine:

| Alan | Değer |
|---|---|
| Motion | `Göz kırpma (Blink)` |
| BlinkScale | `(1, 1, 0.07)` (ölçüm: Z ölçek 0.06 → 0.004) |
| BlinkInterval | `3.2` sn · BlinkDuration `0.14` sn |
| PivotOffset | Sağ göz `(13, -35, 45)`, sol göz `(-13, -35, 45)` — **Y'nin işareti** Blender→UE dönüşümünde ters çıkabilir, gözle doğrula |

Diğer 9 parça (`Govde`, `Ekran`, `Anten0/1`, `AntenUc0/1`, `Dugme0/1`, `Fis`): `Motion = Sabit`.

> **Açık uç:** bir parça şu an aynı anda hem `Drift` hem `Blink` süremiyor. TV gözünde
> ikisini birden istersen `EHeadPartMotion`'a birleşik bir tip eklemek gerekir — küçük iş.

## 7. Gövde yürüyüşü — ayar noktaları

`MyParanormalCharacter > Components > BodyAnimComp > Details`:

| Alan | Varsayılan | Ne işe yarar |
|---|---|---|
| `LimbSwingAxis` | `(0, 1, 0)` | Bacaklar yanlış eksende sallanıyorsa **önce burayı** çevir |
| `MaxLegSwing` | 26° | Tam hızda bacak açısı |
| `MaxArmSwing` | 18° | Kollar bacakların tersine gider |
| `TorsoTwist` | 4° | Gövdenin adımla burulması |
| `ReferenceSpeed` | 680 | Genliklerin tam açıldığı hız (karakterin `SprintSpeed`'i) |
| `BobAmplitude` | 3.2 cm | Adım zıplaması |
| `MaxLeanAngle` | 5° | Hızla öne yatma (`LeanAxis` ile eksen çevrilir) |

Kemik adları da Details'ten değiştirilebilir — rig değişirse C++'a dokunmak gerekmez,
olmayan kemik adları sessizce atlanır.

---

## 8. Bilinen açık uçlar

- **Ölçek**: import sonrası gözle doğrulanmalı (§2 sonu). Kod ölçekten bağımsız çalışır
  ama §6'daki cm değerleri ×100 varsayımına dayanır.
- **Çok oyunculu ölüm**: client için menüye dönmek sunucudan kopmaktır. Tek kişilik/host
  akışında sorun yok; ko-op'ta oturuma yeniden bağlanmak gerekir.
- **Morph target'lar** (`GobekSallan_*`) import ediliyor ama henüz hiçbir şey sürmüyor.
  İstenirse `CharacterAnimationComponent` bunları da adım fazına bağlayabilir.
- **TV gözünde çift hareket** (§6 sonundaki not).
- **Menü haritası ışıklandırması** senin zevkine kalmış; manken karanlıkta kalırsa
  sadece siluet görünür.
