# Performans / FPS Notu

> Soru: "animasyonu Python'la yaptım, bu FPS'i etkiler mi? Şu anki mimari yüksek FPS'e uygun mu?"
> Tarih: 2026-08-23 · UE 5.8 · Kaynak: kod taraması (35 .cpp), **profil alınmadı** — sayılar tahmin.

---

## 1. Python'un runtime maliyeti: SIFIR

Karıştırılan nokta: Python **oyunda çalışmıyor**, sadece asset üretiyor.

```
yuru2.py  →  LS_Yuruyus (Level Sequence)  →  bake  →  A_Karakter_Yuruyus (AnimSequence)
   ^                   ^                                        ^
 editör              editör                            OYUNA GİDEN TEK ŞEY
```

- Pakete giren tek şey `A_Karakter_Yuruyus`: sıradan, sıkıştırılmış kemik-track asset'i.
  Motor açısından Mixamo/Blender çıktısından **farkı yok**.
- Python eklentisi paketlenmiş build'e zaten dahil edilmiyor.
- `CR_Karakter` (Control Rig) da editör-only: **runtime'da değerlendirilmiyor**, sadece key
  üretip bake ediliyor. (Control Rig ABP içinde canlı çalıştırılsaydı pahalı olurdu —
  o yol seçilmedi, doğrusu yapıldı.)

> Özet: "Python'la animasyon" = "elle keylemek yerine matematikle keyledim". Çıktı aynı formatta.
> Maliyet değil, tasarruf — `yuru2.py` sabitlerini değiştirip yeniden bake edilebildiği için
> iterasyon hızı elle animasyondan yüksek.

---

## 2. Asıl maliyet: prosedürel animasyon katmanı

Bake edilmiş animasyon bedava. FPS sorusunun gerçek muhatabı, her karede C++'tan
kemik/component süren üç component:

| Component | Kime takılı | Her karede ne yapıyor |
|---|---|---|
| `CharacterAnimationComponent` | her oyuncu | 5 kemik salınımı + mesh offset/lean |
| `HeadAnimationComponent` | her oyuncu | ~10 kafa parçasında `SetRelativeRotation/Location/Scale` |
| `GhostAnimationComponent` | her yaratık | hover/bobbing/lean/saldırı koreografisi |

Matematiğin kendisi ucuz: birkaç `sin`/`cos`, **sıfır bellek ayırma, sıfır trace**.
Pahalı olan matematik değil, **component'e transform yazmak** — her `SetRelativeRotation`
çağrısı transform propagation + render state dirty tetikler.

**Kaba tahmin (profil alınmadı):** 4 oyuncu × ~12 component + 2 yaratık ≈ kare başına
**0.05–0.2 ms**. 60 FPS bütçesi 16.6 ms → **%1'in altında.** Bu mimari yüzünden FPS düşmez.

---

## 3. Mimarinin iyi tarafları (korunacak desenler)

- **Tick disiplini:** `HealthComponent`, `ThrowableComponent`, `MeleeComponent`,
  `MissionManagerComponent`, `DamageLedgerComponent`, `RitualReceptacle`, `ExtractionZone`,
  `RitualBindZone`, `PossessableComponent`, `DestructibleProp`, `ParanormalCreature` —
  hepsi `bCanEverTick = false`.
- **Kendini kapatan tick'ler:** `HeadAnimationComponent` hareketli parça yoksa
  `SetComponentTickEnabled(false)` (satır ~396). `StaminaComponent` de dolu/boşken kapanıyor.
- **HUD tamamen event-driven:** can/enerji/nişangâhın hiçbirinde Tick yok, delegate ile
  güncelleniyor. Değişmeyen karede UI'a sıfır dokunuş.
- **Kozmetik katmanlarda sıfır replikasyon**, dedicated server'da hiç açılmıyor —
  sunucu kimsenin görmediği hayalet salınımını hesaplamıyor.
- **AI yalnızca sunucuda** (`HasAuthority()` kapısı); client'lar AI maliyeti ödemiyor.
- **Fizik simüle ederken transform yazmayı bırakıyor** (`CharacterAnimationComponent`
  içindeki `IsSimulatingPhysics()` kontrolü) — ince detay, doğru yakalanmış.

---

## 4. Bulunan pürüzler (hiçbiri kritik değil, hepsi ucuz)

### ① `InteractableItem` boşuna tick'liyor  ← en net bulgu
`InteractableItem.cpp` içinde `PrimaryActorTick.bCanEverTick = true` ama `Tick()` gövdesi
**tamamen boş** (sadece `Super::Tick()`).
Şu an sahnede 5 eşya var → önemsiz. Gerçek haritada 50-150 eşya olacak ve her biri
hiçbir şey yapmamak için actor-tick kuyruğunda yer tutacak.
**Düzeltme:** `bCanEverTick = false` (tek satır).

### ② Kafa başına ~11 ayrı draw call
Her kafa parçası ayrı `StaticMeshComponent` (`HeadAnimationComponent::CreateHeadPiece`,
`NewObject<UStaticMeshComponent>` + `RegisterComponent`). Hareket ettikleri için statik
olarak birleştirilemiyorlar. 4 oyuncu = sadece kafalar için ~44 draw call.
Ölümcül değil, israf.
**Düzeltme:** **hareketsiz** parçaları import'ta tek mesh'te birleştir; sadece gerçekten
oynayan parçaları (balık, sap, gözler) ayrı bırak.

### ③ `ShouldFlee()` içinde her karede `GetAllActorsOfClass`
`CreatureAIController.cpp:565` (`FindNearestLivingPlayer`) tüm actor listesini geziyor;
`ShouldFlee()` her Tick'te çağrılıyor.
Şu an `bFleeWhenWeakened` varsayılan **KAPALI** olduğu için uyuyor — ama o bayrak açıldığı
gün her yaratık her karede bunu yapmaya başlayacak. **Uyuyan mayın.**
**Düzeltme:** oyuncu listesini cache'le, ya da 5-10 Hz'lik timer'a al.

### ④ (bilgi) `PossessableComponent.cpp:317` ve `ParanormalCreature.cpp:261`
Bunlarda da `GetAllActorsOfClass` var ama **olay anında** çağrılıyorlar (her karede değil) —
sorun değil, sadece kayıt için.

---

## 5. Bu oyunda FPS'i gerçekten ne düşürecek?

Darboğaz gameplay C++'ında değil. Lethal Company tarzı karanlık ko-op korku oyununda
sıra neredeyse her zaman şöyle:

1. **Dinamik ışık ve gölgeler** — karanlık harita + el feneri = hareketli spotlight =
   gölge haritası her karede yeniden çiziliyor. **En büyük gider kalemi bu olacak.**
2. **Draw call sayısı** — dağınık prop'lu haritalar (kafa parçaları bunun küçük örneği).
3. **Fizik** — possession'la uçan TV'ler, kırılan şişeler, ragdoll'lar; `DestructibleProp`
   çoğaldıkça.
4. **Translucency / VFX üst üste binmesi** — hayalet materyali, Niagara izleri.

Animasyon katmanı bu dördünün yanında gürültü seviyesinde kalır.

---

## 6. Sonuç

- **Python:** oyunda hiç yok, FPS etkisi sıfır, üstelik doğru yaklaşım.
- **Mimari:** yüksek FPS'e uygun. Tick disiplini, event-driven UI, sunucu-only AI,
  kozmetik-only prosedürel katman — hepsi "performansı düşünülmüş" mimarinin işaretleri.
- **Tek uyarı:** prosedürel katman notlarda "geçici köprü" diye yazıldı ama şu an karakterin
  **tek** animasyon kaynağı, çünkü `A_Karakter_Yuruyus` hâlâ mesh'e bağlı değil (ABP yok).
  Bağlanmadıkça geçici çözüm kalıcılaşır. Buradaki mesele performans değil **görsel kalite**:
  bake edilmiş 24 karelik döngü, her karede `sin()` ile sürülen kemiklerden her zaman daha
  iyi görünür. (Bkz. `YURUYUS_ANIMASYONU_NOTU.md` §6 madde 1-2.)

### Yapılacaklar (öncelik sırası)
1. `InteractableItem` → `bCanEverTick = false`  *(tek satır, hemen)*
2. `ShouldFlee` oyuncu aramasını cache/timer'a al  *(bayrak açılmadan önce)*
3. Kafa statik parçalarını import'ta birleştir  *(editör işi, acele yok)*
4. İleride gerekirse: kozmetik component'lere mesafe/görünürlük tabanlı tick aralığı
