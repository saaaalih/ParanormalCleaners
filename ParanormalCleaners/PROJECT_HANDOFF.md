# ParanormalCleaners — Proje Devir-Teslim Notları

> Bu döküman, projeyi bir sonraki AI oturumuna (veya yeni bir ekip üyesine) sıfırdan anlatmak için hazırlandı.
> Ana mimariyi, iş bölümünü, yapılmış/yapılacak işleri, tasarım vizyonunu ve fikir havuzunu içerir.
> Son güncelleme: 2026-07-31 (yaratık AI davranış ağacı — AI lane'i/Arkadaş 2: Fleeing + taktik possession/pusu + kaçış huyu, CreatureAIController). Bkz. bölüm 5'teki "2026-07-31 oturumu" + YARATIK_AI_DEGISIKLIK_NOTU.txt.
> Önceki: 2026-07-26 (görüş algısı 5.8 regresyonu düzeltildi + possession yalancı-başarı düzeltmesi + possession editörde test edildi).
> Önceki: 2026-07-23 (possession/ele geçirme altyapısı: UPossessableComponent + yaratık EnterPossession/ExitPossession).
> Önceki: 2026-07-22 (throwable temas hasarı + kırılma, melee trace genişletme, throwable+melee aynı item) · 2026-07-21 (UE 5.8 geçişi + hançer atış/pickup iyileştirmeleri + repo temizliği/force-push) · 2026-07-20 (bölüm 7 madde 1-6 kod olarak eklendi) · 2026-07-19 (5 omurga sistemi: güç durumu, gürültü, görev, fatura, ritüel yuvası)

---

## 1. Oyunun Ana Teması

**Tür:** 1-4 kişilik co-op, **gerçek FPS**, **absürt komedi + korku**, hafif cartoony sanat stili.
**Referans his:** Lethal Company / Content Warning tarzı proximity-chat kaosu + Phasmophobia korku atmosferi.

**Backstory:** Oyuncular bir şirketin elemanları. Şirket onları perili/paranormal mekanlara gönderiyor; görevleri mekanı arındırmak, eşya kurtarmak, bilgi toplamak.

**Oyun döngüsü:**
- Harita harita ilerlenir; haritalar zorluk derecesine göre gruplanır.
- Her haritada 1+ yaratık/cin var; her birinin **kendine ait AI davranışı** olacak.
- Ana görev + yan görevler.
- Asıl hedef: yaratığı **mümkün olan en az hasarla** def etmek.
- Birden fazla çözüm yolu: eşyayla saldırı / çevre elementi / büyüyle hapsetme — her birinin farklı işleyişi ve sonucu var.
- Skor + coin sistemi. Verilen hasar oranında kazanılan coin **düşer**. Coin/XP → hız, daha fazla can, kullanılabilir eşyalar, kozmetik.
- **Ritüel mekaniği:** Yaratık bir büyüye bağlı. Büyüyü bul → ritüelle yok et → yaratığın gücü düşer → artık tekme-tokat dövülebilir VEYA karşı büyüyle hapsedilebilir.
- **Etkileşimli + yıkılabilir çevre:** Asa, sandalye, TV vb. — her birinin canı + efekti var.
- **Friendly-fire kaosu (komedi motoru):** Yanlışlıkla arkadaşını hapsedebilirsin, kendi tuzağına kendin düşebilirsin.
- **Proximity voice chat** olacak.
- **Steam** üzerinden online.

---

## 2. Teknik Ortam

- **Unreal Engine 5.8**, `C:\Program Files\Epic Games\UE_5.8` (2026-07-21'de 5.7'den geçildi). Geçiş: `.Target.cs` dosyalarında `BuildSettingsVersion.V7` + `IncludeOrderVersion.Unreal5_8`, `.uproject` `EngineAssociation="5.8"`. **UE 5.7 ile AÇMAYIN** — modül uyumsuzluğu verir.
- Proje yolu: `C:\Users\salih2\OneDrive\Belgeler\GitHub\ParanormalCleaners\ParanormalCleaners` (git repo kökü BİR ÜST klasör: `...\ParanormalCleaners\`)
- **C++ ağırlıklı** mimari; Blueprint içerik (mesh/asset/görsel) ve tasarımcı kancaları için.
- Derleme: `Build.bat` ile (bkz. bölüm 11). **Editör açıkken tam derleme yapılamaz** — üye/fonksiyon eklendiğinde Live Coding engeller, editörü kapatmak gerekir. Editörü kapalıyken derleyip açınca "modules built with a different engine version" sorarsa → **Yes** (dışarıdan derlendiği için çıkar, zararsız).
- **Git + LFS:** `.uasset`/`.umap` → Git LFS (`.gitattributes`). Generated klasörler (`Binaries/Intermediate/Saved/DerivedDataCache`) artık `.gitignore`'da (2026-07-21). Ekip **`git clone`** ile alır (LFS kurulu olmalı: `git lfs install`), pull DEĞİL — geçmiş force-push ile temizlendi.
- **Her şey server-authoritative** yazılıyor: otorite sunucuda, client input'u Server RPC ile devreder, durum replike edilir.

---

## 3. Ana Mimari (Yazılmış C++ Sınıfları)

### Oyuncu
- **`AParanormalCharacter`** (: ACharacter) — Gerçek FPS kamera (SpringArm YOK, kamera göz hizasında Z=64, pawn control rotation). Etkileşim: pickup/throw/use/melee/drop (hepsi Server RPC). Sprint (400/680, replike), crouch (UE yerleşik). 7 Enhanced Input aksiyonu C++'ta bağlı. Fırlatma/melee yönü `GetBaseAimRotation`'dan (multiplayer nişan düzeltmesi). Sunucu tarafı pickup menzil kontrolü. Can → `UHealthComponent`. Ölüm → `HandleDeath` (ragdoll + eşya düşür + GameMode/GameState'e haber + 5sn respawn).
  - **YENİ — `ServerInteract` RPC:** TryPickup'ın line trace'i eşya bulamaz ama `IInteractable` uygulayan bir hedef bulursa (ritüel yuvası, ileride kapı/kol) etkileşim ortak sözleşme üzerinden sunucuya devredilir (client'ta `CanInteract` ön elemesi, sunucuda menzil + `CanInteract` tekrar doğrulanır → `Execute_OnInteract`). Eşya pickup akışı değişmedi.
  - **YENİ — Gürültü kancaları:** sprint ayak sesi (Tick, sunucu, `SprintNoiseLoudness`/`SprintNoiseInterval`), drop sesi (`DropNoiseLoudness` 0.3 — sessiz alternatif). **Dost ateşi tespiti:** `HandleDamagedForLedger` (OnDamaged'a bağlı, sunucu) vuran başka bir PlayerController ise `NotifyFriendlyFire` çağırır.
  - **YENİ — Forgiving pickup (2026-07-21):** `TryPickup` artık ince çizgi yerine `PickupTraceRadius` (vars. 18cm) yarıçaplı küre süpürmesi yapar — küçük eşyalara (hançer) tam nişan almak gerekmez, yakınına bakmak yeter. `PickupTraceRadius=0` eski ince çizgiye döner.

### Eşyalar
- **`IInteractable`** (interface) — `OnInteract` / `CanInteract` / `GetInteractionPrompt` kontratı. Şu an eşyalar, ileride kapı/kol/ritüel objeleri kullanacak.
- **`AInteractableItem`** (: AActor, IInteractable) — temel eşya; pickup/drop/use, replike `bIsPickedUp`.
- **`AUsableItem`** (: AInteractableItem) — aç/kapa eşyalar (el feneri/radyo), `bIsActive`.
- **`UThrowableComponent`** — fırlatma davranışı (impuls, spin/tumble, bölgesel bıçak hasarı, saplanma, Niagara iz). Herhangi bir eşyaya eklenir. Fırlatanın controller'ını EventInstigator olarak geçer (ödül zinciri için).
  - **YENİ — `bAlignToThrowDirection` (2026-07-21):** Açıkken atış anında eşyanın `BladeAxis`'i (uzunluk ekseni) fırlatma yönüne çevrilir — uç, atılan yere bakar. Fizik gövdesi `ETeleportType::TeleportPhysics` ile döndürülür (dönüşten sahte hız türetmez; eskiden kaldırılan "itki patlaması" bug'ının kök çözümü). **DİKKAT — kritik ayar:** `BladeAxis` mesh'in gerçek uzun eksenine ayarlanmalı (hançerde **Z**); yanlışsa uç yana bakar. Bölgesel hasar (`bUseDirectionalDamage`/`HandleZoneLength`) da bu eksene göre ölçer. `bDebugDrawHits` açıkken çarpma noktalarını yeşil(uç)/kırmızı(kabza) çizer.
  - **YENİ — Temas Hasarı ekseni (2026-07-22):** Sorun: `OnComponentHit` HER fiziksel temasta tetikleniyordu, yerde duran şişenin üstünden geçmek bile `ThrowDamage` uyguluyordu. Çözüm — **hıza göre ayrım**: çarpma anındaki fizik hızı `ThrownImpactSpeed`'i (vars. 300 cm/s) aşarsa "fırlatma çarpması" (tam bölgesel hasar), aşmıyorsa "temas/dokunma" sayılır. Temaste: `bDealContactDamage` KAPALI (vars.) → hiç hasar (şişe/tava, sadece atınca vurur); AÇIK → `ContactDamage` kadar AZALTILMIŞ hasar, üstelik `bUseDirectionalDamage` açıksa yalnızca blade (tehlikeli) bölgeye değince (bıçak: dokununca da acıtır ama fırlatma kadar değil).
  - **YENİ — Kırılma (Break On Impact, 2026-07-22):** `bBreakOnImpact` açıkken eşya `BreakImpactSpeed`'i (vars. 250 cm/s) aşan bir çarpmada PARÇALANIR: `MulticastBreak` ile tüm makinelerde mesh gizlenir + collision kapanır + `OnBreak(Location)` BP kancası (kıymık/cam sesi/Niagara) tetiklenir, ardından sunucu 0.2sn sonra actor'u yok eder (güvenilir multicast'in flush olmasına zaman tanır). Çift kırılma `bHasBroken` ile engellenir. Kırılma HASARDAN BAĞIMSIZ — çarpma hasarı yine normal uygulanır, ayrıca kırılır. Bunun için component `SetIsReplicatedByDefault(true)` yapıldı (owner AInteractableItem zaten replike). Şişe/vazo için.
- **`UPossessableComponent`** — **YENİ (2026-07-23):** Bir eşyaya "yaratık tarafından ele geçirilebilir" davranışı kazandırır. BP Components paneline eklemek = "ele geçirilebilir" KUTUCUĞU (parent sınıfa dokunulmaz; TV=`ADestructibleProp`, bıçak=`AInteractableItem`, sandalye — hepsine aynı yolla). `bCanBePossessed` bool'u ile instance bazında kapatılabilir.
  - **İKİ LANE AYRIMI:** Component (bizim lane) ele geçirilmiş eşyanın DAVRANIŞINI taşır; AI (arkadaşın lane) NE ZAMAN/HANGİ eşyayı seçeceğine karar verir. AI sözleşmesi: `FindNearestPossessable(Seeker, Radius)` (static) → aday bul → `CanBePossessed()` → ele → `ServerStartPossession(creature)`. Yaratık karar verir, component uygular (AI/PerformAttack ayrımının aynısı).
  - **Davranış (fizik savurma):** possession'da eşya fiziği canlanır (`SetReplicateMovement(true)`), `LungeInterval` aralıkla en yakın YAŞAYAN oyuncuya `LungeImpulse` (+ yukarı bileşen) impuls uygular — havada süzülüp dalar (sekme/kaos, bilinçli tercih). Yerden kalkış için tek seferlik `InitialRiseImpulse`. Oyuncuya çarpınca `ContactDamage` (cooldown'lu). Her lunge'da gürültü motoruna rapor (uçan eşya gürültülü). Hasar instigator'ı = yaratığın controller'ı → **yaratık saldırısı sayılır, dost ateşi DEĞİL.**
  - **Kap yok olunca (kaçış):** owner'ın `OnDestroyed`'ına bağlı — possessed'ken eşya yok edilirse yaratık uzak bir nav noktasında belirir (savunmasız pencere YOK; kaçışçı/korkutucu his — bilinçli tercih). Süre normal dolarsa yaratık eşyanın konumunda belirir.
  - **Throwable ile birlikte:** aynı eşyada `UThrowableComponent` varsa possession süresince `SetSuspended(true)` ile onun çarpma-hasarı/kırılma/gürültü mantığı susturulur (uçan bıçak çifte hasar vermesin / erken kırılıp possession'ı bozmasın); bitince geri açılır.
  - **Pickup koruması:** `AInteractableItem::CanInteract` possessed'ken `false` döner — oyuncu uçan eşyayı yanlışlıkla alıp possession'ı bozamaz.
  - BP kancaları (multicast, tüm makineler): `OnPossessionStarted` / `OnPossessionEnded` / `OnPossessedLunge(TargetLocation)`. Replike: `bIsPossessed`, `PossessingCreature`.
- **`UMeleeComponent`** — yakın dövüş vuruşu (sphere trace, cooldown, hasar). Herhangi bir eşyaya eklenir. Vuranın controller'ını EventInstigator olarak geçer. **YENİ (2026-07-22):** `Swing` artık tek kanal (eski `ECC_Pawn`) yerine object-type sorgusu kullanır (`Pawn + WorldDynamic + PhysicsBody`) — eskiden sadece yaratık/oyuncuya vurabiliyordu, artık yıkılabilir prop/kapı/yerdeki fiziksel eşyalara da vurur.
- **MİMARİ KURAL:** Yeni eşyalar `UThrowableComponent` (component tabanlı) kullanır, `AThrowableItem` kalıtımı DEĞİL. Eski `AThrowableItem` C++ sınıfı zaten silindi; bıçak (MyThrowableItem BP) component tabanına taşındı.
- **KOMBİNASYON (önemli — sık karışıyor):** "Fırlatılabilir" ve "savrulabilir" PARENT SINIF değil, COMPONENT'tir. Tüm eşyaların parent'ı `AInteractableItem`'dır; davranış BP'nin Components panelinden **eklenerek** kazanılır. Aynı BP'ye `ThrowableComponent` + `MeleeComponent` birlikte eklenirse eşya **hem fırlatılır hem savrulur** (bıçak/sopa/kürek). Karakter dispatch'i `FindComponentByClass` ile tipi bilmeden çalışır; Throw ve Melee ayrı input aksiyonları olduğu için çakışma yok. Sadece throwable (taş), sadece melee (sopa) veya ikisi (bıçak) — istediğin kombinasyon.

### Çevre
- **`ADestructibleProp`** (: AActor, IInteractable) — yıkılabilir çevre objesi; `UHealthComponent` ile can, `OnDestroyedProp` sunucuda yok eder, `OnHealthChanged` BP kancası. Kırılınca (sunucuda, Destroy'dan önce): `PropDisplayName` + `PenaltyCost` (vars. 50) fatura kanalına (`NotifyPropDestroyed`) gider + `DestructionNoiseLoudness` (vars. 2.0) şiddetinde gürültü yayar — "panikleyip kırma"nın çifte cezası (coin gider + yaratık gelir).
- **`AExtractionZone`** (: AActor) — VARIŞ/KAÇIŞ NOKTASI (kayık/minibüs). BoxComponent trigger'ı (yalnızca Pawn overlap) ile "araçta mı" tespiti. Sunucu-yetkili faz döngüsü: **GİRİŞ** — Preparing'de biri bindikten sonra herkes inince (`bStartsMissionOnDisembark`) InProgress; **ÇIKIŞ** — Extraction'da tüm YAŞAYAN oyuncular binince (`bCompletesMissionOnBoard`) Completed (L debug tuşunun kalıcı yerine geçer; faz kilidi bilinçli). BP kancaları (multicast): `OnPlayerBoarded`/`OnPlayerDisembarked`/`OnAllPlayersAboard`/`OnMissionDeparture` (araç animasyonu/scripted sahne).
- **`ARitualBindZone`** (: AActor, IInteractable) — RİTÜEL ZİNCİRLEME NOKTASI (RitualReceptacle'ın kardeşi). BoxComponent hacmiyle "yaratık içeride mi" tespiti. Oyuncu doğru tag'li (`RequiredItemTag`, vars. "RitualItem") eşyayla E basınca bölgedeki yaratığa `ApplyStun(0)` = SÜRESIZ stun + hareket kilidi uygular; `bConsumeItem` ile eşya tüketimi opsiyonel. `ReleaseCreature()` serbest bırakır. Gemi haritasında "topun baktığı noktada zincirle → ForceBanish ile ateşle" akışının ayağı. BP kancaları: `OnCreatureBound`/`OnBindRejected`/`OnCreatureReleased`.
- **`ARitualReceptacle`** (: AActor, IInteractable) — RİTÜEL YUVASI (kazan/fırın/altar). **YENİ:** `PrerequisiteObjectiveID` alanı + kabul öncesi `CanRegisterProgress` kapısı (önkoşul bitmemişse veya hedef doluysa eşya tüketilmeden reddedilir). Oyuncu elindeki eşyayla E basınca: eşyanın `RequiredItemTag` Actor Tag'i var mı bakar (vars. "RitualItem"; kalıtım değil TAG kontrolü — component mimarisiyle tutarlı, her AInteractableItem tag'lenerek ritüel objesi olur), eşyayı elden alıp Destroy eder, MAX gürültü yayar (vars. 5.0 — ritüel yaratığı ayağına çağırır, tasarım gereği riskli), görev sayacını ilerletir. BeginPlay'de hedefini `EnsureObjective` ile kendisi kaydeder (sahneye kazan koymak "Yak 0/3" hedefini yaratmaya yeter). BP kancaları (multicast, tüm makinelerde): `OnRitualItemAccepted` / `OnRitualItemRejected`.

### Gürültü Motoru (Sessizlik Teması)
- **`UParanormalNoiseEmitter`** (: UBlueprintFunctionLibrary) — Küresel gürültü kapısı: `EmitNoise(WorldContext, Source, Location, Loudness, NoiseInstigator, MaxRange=0)`. Yalnızca sunucuda işler (client çağrısı sessizce yok sayılır), `UAISense_Hearing::ReportNoiseEvent`'e rapor eder. Loudness = dinleyicinin HearingRange ÇARPANI (1.0 normal, 5.0 "tüm ev duydu"). Mevcut kancalar: **sprint ayak sesi** (Character Tick, sunucu, 0.7sn aralık, hız eşiği var), **drop** (0.3 — bilinçli sessiz: fırlatmanın sessiz alternatifi), **fırlatma çarpması** (Throwable, 1.5, yuvarlanma spam'ine 0.5sn cooldown), **prop kırılması** (2.0), **ritüel kabul** (5.0).

### Ortak Can Sistemi
- **`UHealthComponent`** — Can/hasar/ölümün TEK kaynağı. Character, Creature, DestructibleProp üçü de kullanır. Sunucuda `OnTakeAnyDamage`'e bağlanır. Delegate'ler: `OnHealthChanged` (tüm makineler, UI), `OnDamaged` (sunucu, oynanış/AI aggro), `OnDeath` (tüm makineler, ölüm politikası). Health + bIsDead replike. `Heal()` metodu var. **YENİ (2026-07-21): `Kill(Instigator)`** — hasar akışını ATLAYIP canı sıfırlar ve `OnDeath`'i tetikler (yaratığın `ForceBanish`'inin temeli: Empowered dokunulmazlığını atlayan scripted def).

### Yaratık (Faz 1-B + Güç Durumu Sözleşmesi)
- **`AParanormalCreature`** (: ACharacter) — Gövde: can (component), `PerformAttack` (hasar/menzil/cooldown), `SetChasing` (hız profili: wander 200 / chase 520), def olma ödülü (def edene coin+skor), ölümde ragdoll. BP kancaları: `OnCreatureHealthChanged` / `OnBanished` / `OnAttackPerformed`. `IsBanished()` = HealthComp ölü mü.
  - **YENİ — `ForceBanish(Banisher)`:** Hasar sisteminden BAĞIMSIZ doğrudan def (scripted top vuruşu, ileride büyüyle hapsetme). `UHealthComponent::Kill` üzerinden Empowered dokunulmazlığını ATLAR; ödül/GameState bildirimi/AI durdurma normal banish'le AYNI yoldan (OnDeath -> HandleBanish) akar.
  - **YENİ — Stun ekseni:** `ApplyStun(Duration)` / `EndStun()` / `IsStunned()`, replike `bIsStunned`. Güç durumundan (ECreatureState) BAĞIMSIZ — Empowered yaratık da stunlanabilir. `Duration <= 0` = SÜRESIZ (RitualBindZone zincirlemesi; yalnızca EndStun/def çözer). Zaten stunluysa süre uzatılır (max alınır), kısaltılmaz. AI controller stunluyken FSM'i duraklatır (State korunur). BP kancaları: `OnStunned` / `OnStunEnded`.
  - **YENİ — Possession ekseni (2026-07-23):** `EnterPossession(VesselLocation)` / `ExitPossession(VesselLocation, bEscape)` / `IsPossessing()`, replike `bIsPossessing` (+ OnRep). Yaratık bir eşyayı ele geçirdiğinde gövde gizlenir + capsule collision/hareket kapanır + AI durur ("bir anda yaratık kayboldu"); `ApplyPossessionVisuals` tüm makinelerde uygular. Çıkışta konum belirlenir (kaçışsa oyunculardan uzak nav noktası, normalse eşyanın konumu) ve gövde geri gelir. Güç durumundan/stun'dan BAĞIMSIZ ayrı eksen (UPossessableComponent ile eşleşen yaratık tarafı). BP kancaları: `OnEnterPossession` / `OnExitPossession` (emilme/maddeleşme efekti).
  - **GÜÇ DURUMU SÖZLEŞMESİ:** `ECreatureState` enum (Empowered/Weakened/Banished), `CreatureState` replike (`DOREPLIFETIME` + OnRep). Ritüel (MissionManager) SET eder, AI/UI `OnCreatureStateChanged` delegate'inden OKUR. **Empowered'ken `TakeDamage` override hasarı kaynağında keser** (HealthComp'a hiç ulaşmaz, component'e dokunulmadı) + saldırana aggro verir + `OnDamageIgnored` FX kancası (tüm makinelerde). `InitialCreatureState` EditAnywhere, **varsayılan Weakened** (test sahnesi attack-only banish bozulmasın diye); ritüelli haritalarda tasarımcı instance'da Empowered seçer. Banish'te durum otomatik Banished olur; Banished'ten geri dönüş yok. BP kancası: `OnCreatureStateVisuals` (zayıflama aurası vb.).
- **`ACreatureAIController`** (: AAIController) — Beyin: C++ durum makinesi (Wandering/Chasing/**Investigating**) + AI Perception **görüş** (14m, 75°) + **işitme** (`UAISenseConfig_Hearing`, 24m, Loudness çarpanlı). NavMesh'te rastgele nokta dolaşma, oyuncuyu görünce kovalama, menzilde saldırı, görüş kaybında 4sn "sabır", görülmeyen açıdan vurulunca "intikam" (`NotifyDamagedBy`). **Gürültü duyunca Investigating:** sesin KONUMUNA gider (oyuncuya değil — wallhack yok), chase hızıyla; görüş her zaman sesten önceliklidir; varınca/10sn timeout'ta Wandering'e döner. StateTree bilinçli ertelendi. **YENİ — algı ayarları BP'ye açıldı:** `SightRadius`/`LoseSightRadius`/`PeripheralVisionAngle` artık UPROPERTY (BeginPlay'de config'e yeniden uygulanır → BP değeri etki eder). Kör-ama-keskin-kulaklı yaratık (kütüphane) vs normal görüşlü (gemi) BP'den ayarlanır. **YENİ — stun duraklatma:** `Creature->IsStunned()` iken Tick'in başında hareketi durdurup FSM'i atlar. **YENİ (2026-07-23) — possession duraklatma:** `Creature->IsPossessing()` iken de FSM tamamen duraklar (kontrol eşyaya geçmiştir; possession bitince State korunarak devam eder).

### Framework
- **`AParanormalGameMode`** (: AGameModeBase) — Kurallar (sadece sunucu): GameState/PlayerState sınıflarını bağlar, `HandlePlayerDeath` (respawn timer / respawn kapalıysa ve herkes öldüyse görev Failed), `RespawnDelay` 5sn, `bAllowRespawn`. **`DamageLedger` subobject'ini taşır** (GameMode replike edilmediği için defter doğal olarak sadece sunucuda).
- **`AParanormalGameState`** (: AGameStateBase) — Ortak durum: `MissionPhase` enum (Preparing/InProgress/Extraction/Completed/Failed), `SetMissionPhase`, `OnMissionPhaseChanged` BP kancası. **`MissionManager` subobject'ini taşır** (`GetMissionManager()`). **Bölüm sonu faturası:** `FinalBill` (`FMissionBill`, tek struct olarak atomik replike) + `SetFinalBill` + `OnFinalBillReady` BP kancası (fatura UI'ı buna bağlanır). **GLOBAL OLAY KANALI (sunucuda):** `OnCreatureBanished`, `OnPlayerDied`, `OnPropDestroyed`, `OnFriendlyFire` delegate'leri + `Notify...` fonksiyonları; `OnMissionPhaseChangedEvent` delegate'i hem sunucu hem client'ta yayınlanır (C++ sistemleri de faz geçişini dinleyebilsin — hasar defteri bunu kullanır).
- **`AParanormalPlayerState`** (: APlayerState) — Kişisel ilerleme: `Coins` (`AddCoins` bakiye korumalı), `AddMissionScore`, `OnCoinsChanged` BP kancası.

### Görev Sistemi (Faz 1-A Omurgası)
- **`UMissionManagerComponent`** (: UActorComponent, GameState üstünde) — Hedef listesi `TArray<FMissionObjective>` replike (ObjectiveID, DisplayText, Current/Target sayaç, bCompleted, bIsRitualObjective). API (hepsi sunucu-yetkili): `EnsureObjective` (idempotent — aynı ID ikinci kez eklenmez; artık `PrerequisiteObjectiveID` parametresi alır), `RegisterObjectiveProgress(ID, Amount)`, `AreAllObjectivesCompleted`. UI kancası: `OnObjectiveUpdated` delegate (tüm makinelerde). **Ritüel hedefi tamamlanınca:** sahnedeki tüm yaratıklar `SetCreatureState(Weakened)` + `MissionPhase = Extraction`.
  - **YENİ — Sıralı hedef zinciri:** `FMissionObjective::PrerequisiteObjectiveID` (None = önkoşul yok). Önkoşul tamamlanmadan `RegisterObjectiveProgress` ilerleme kaydetmez. `CanRegisterProgress(ID)` (var + tamamlanmamış + önkoşulu tamam) ve `IsObjectiveCompleted(ID)` sorguları eklendi. Ritüel yuvası eşyayı TÜKETMEDEN önce `CanRegisterProgress`'e bakar (önkoşul bitmeden eşya boşa gitmez). Çok adımlı ritüellerin (mühimmat→yakıt→ateş) temeli.

### Muhasebe / Fatura ("Şirket Hasar Faturası")
- **`BillingTypes.h`** — `FDamageLedgerEntry` (server-only ham kayıt), `FPlayerBillEntry` (oyuncu başına özet satır), `FMissionBill` (Entries + RewardPool + NetPayout + bIsReady; atomik replike).
- **`UDamageLedgerComponent`** (: UActorComponent, GameMode üstünde) — GameState olay kanalına abone: `OnPropDestroyed` (prop adı + ceza + sorumlu) ve `OnFriendlyFire` (hasar × `FriendlyFireCoinPerDamage`, vars. 1.0) kayıtlarını tutar. FF tespiti Character tarafında: `HealthComp->OnDamaged`'a bağlı `HandleDamagedForLedger`, vuran BAŞKA bir **PlayerController** ise bildirir (yaratık saldırısı FF sayılmaz). Faz **Completed/Failed** olunca otomatik `FinalizeBill`: oyuncu bazında toplar (en suçlu en üstte sıralı), `NetPayout = max(0, MissionRewardPool − toplam ceza)`; **Completed'da** net ödeme oyunculara eşit bölünüp `AddCoins` ile dağıtılır (**Failed'da fatura kesilir ama maaş çıkmaz**). Sorumsuz yıkımlar (yaratık kaynaklı) "Bilinmeyen" satırına gider. `MissionRewardPool` vars. 1000, BP GameMode'dan ayarlanır. Fatura bir kez kesilir (bFinalized kilidi).

---

## 4. İş Bölümü (3 Kişi)

- **Arkadaş 1:** Harita dizaynı, çevre, etkileşimli/yıkılabilir nesneler. `IInteractable` / `ADestructibleProp` / `UHealthComponent` kontratlarına karşı çalışır.
- **Arkadaş 2:** Yaratıkların AI'ı ve davranış biçimleri. `AParanormalCreature` + `ACreatureAIController` API'sine karşı çalışır.
- **Kullanıcı (saaaalih):** Geri kalan HER ŞEY — görev sistemi, ritüel/büyü, tuzaklar, skor, UI/menü, ilerleme/ekonomi. İki lane'i birbirine bağlayan sistemler.

**Bu üç lane temiz kontratlarla ayrılmış durumda — çakışmadan paralel çalışılabilir.**

---

## 5. Durum: Yapılmış / Yapılacak

| Aşama | Durum |
|---|---|
| **Faz 0** (oyuncu temeli) | ✅ Kod + editör TAMAM, test edildi |
| **Faz 1-B** (yaratık AI) | ✅ TAMAM, test edildi (BP_Creature kuruldu) |
| **Mimari refactor** (HealthComponent + olay kanalı) | ✅ TAMAM, regresyon testi geçti |
| **5 Omurga Sistemi** (güç durumu, gürültü, görev, fatura, ritüel yuvası) | ✅ TAMAM, **editörde kuruldu ve TEST EDİLDİ (2026-07-19)** — Empowered dokunulmazlık, ritüel 3/3→Extraction+Weakened, Investigating, fatura/ödeme dahil hepsi çalışıyor |
| **Ana menü + ayarlar** | 💬 Konuşuldu, ASKIDA (solo Play + 4 ayar kategorisi geçici, yaklaşım kararsız) |
| **Faz 1-A** (görev sistemi) | 🟨 OMURGA TAMAM + test edildi. Çıkış bölgesi (AExtractionZone) ve InProgress/Completed tetikleyicileri artık KOD OLARAK VAR (aşağıdaki 2026-07-20 eklemesi) — editörde yerleştirilip test edilmeyi bekliyor |
| **Ana mimari eklemeleri** (bölüm 7 madde 1-6) | 🟨 **KOD TAMAM + derlendi (2026-07-20)**, editörde kurulum + test bekliyor: ExtractionZone, hedef zinciri, stun, ForceBanish, RitualBindZone, algı UPROPERTY'leri |
| **UE 5.8 geçişi** | ✅ TAMAM (2026-07-21): 5.8'de derleniyor, açılıyor, remote temizlendi |
| **Hançer atış + pickup iyileştirme** | ✅ KOD + EDİTÖR TEST EDİLDİ (2026-07-21): uç öne hizalama, saplanma, forgiving pickup çalışıyor. HandleZoneLength ince ayarı oyuncuya kaldı |
| **Throwable temas hasarı + kırılma, melee trace** | 🟨 **KOD TAMAM + derlendi (2026-07-22)**, editör kurulumu bekliyor: şişe BP (contact kapalı + break aç), bıçak BP (contact aç + MeleeComponent ekle), melee item'lara MeleeComponent |
| **Possession (ele geçirme) altyapısı** | ✅ ÇEKİRDEK TEST EDİLDİ (2026-07-26, kepçe ile): gizlenme + fizik savurma + temas hasarı çalışıyor. Kalan: TV (BP_TV) kurulumu, kaçış/süre senaryoları, AI bağlama (arkadaşın lane'i) |
| **Görüş algısı 5.8 regresyonu** | ✅ DÜZELTİLDİ + TEST EDİLDİ (2026-07-26): oyuncu sight kaynağına açık kayıt (StimuliSourceComponent) + RequestStimuliListenerUpdate. Yaratık yeniden görüyor/kovalıyor/saldırıyor |

### Editörde kullanıcının yaptıkları (tamam)
- FPS kamera; MyParanormalCharacter → SKM_Manny_Simple + ABP_Unarmed
- 7 Input Action (IA_Interact/Throw/Use/Melee/Drop/Sprint/Crouch), IMC_Default'a bağlı, karaktere atalı
- BP_FirstPersonGameMode → parent = ParanormalGameMode
- Test sahnesi: NavMesh, 4 PlayerStart, test odası, MyThrowableItem + BP_DestructibleProp
- WBP_HealthBar → OnHealthChanged'e bağlı
- K debug tuşu → Apply Damage(Self, 150) (ölüm testi)

### Editörde kurulanlar (2026-07-19, hepsi test edildi ✅)
- **BP_Creature** (AParanormalCreature): mesh = `hayalet_UE5_yenilenmis` (kendi iskeleti; ABP yok — GhostAnimComp prosedürel + single-node idle, bkz. YARATIK_ANIMASYON_DEGISIKLIK_NOTU.md), MaxHealth HealthComp'ta. (Eski "SKM_Quinn_Simple + ABP_Unarmed" bilgisi bayattı — 2026-08-01 düzeltildi)
- **BP_RitualReceptacle** (ARitualReceptacle) — sahnede 1 adet
- **BP_CursedItem** (AInteractableItem) — Actor Tags: `RitualItem`, sahnede 3 adet
- **BP_ParanormalGameState** (AParanormalGameState) — BP_FirstPersonGameMode'un Game State Class'ı buna çevrildi; `OnFinalBillReady` + `OnMissionPhaseChanged` eventleri burada (şimdilik Print String)
- Yaratık instance'ında `InitialCreatureState = Empowered` (ritüel haritası kurulumu)
- Debug tuşları: **K** = kendine 150 hasar (ölüm testi), **L** = SetMissionPhase(Completed) — fatura testi (sadece sunucu penceresinde çalışır)

### Editörde bekleyenler
- **Fatura UI'ı (WBP):** OnFinalBillReady şu an Print String — gerçek fatura ekranı widget'ı yapılacak
- **Görev listesi UI'ı (WBP):** MissionManager->OnObjectiveUpdated'a bağlı "Yak: 2/3" göstergesi
- Ritüel kabul/red VFX-ses (`OnRitualItemAccepted`/`OnRitualItemRejected`) ve yaratık durum görselleri (`OnCreatureStateVisuals`, `OnDamageIgnored` çınlaması) — şimdilik boş, kozmetik

### 2026-07-21 oturumunda yapılanlar (bu oturum)
**Kod (hepsi derlendi, UE 5.8):**
- **UE 5.7 → 5.8 geçişi:** `.Target.cs`'lerde `BuildSettingsVersion.V7` + `IncludeOrderVersion.Unreal5_8`. Build.bat 5.8 yolundan çalışıyor.
- **`UHealthComponent::Kill`** eklendi (ForceBanish temeli).
- **Hançer atışı:** `UThrowableComponent::bAlignToThrowDirection` — uç öne hizalama (TeleportPhysics ile; eski itki-patlaması bug'ı çözüldü). Eskiden kaldırılan hizalama artık DOĞRU şekilde geri geldi.
- **Forgiving pickup:** `AParanormalCharacter::PickupTraceRadius` — küre süpürmesiyle küçük eşyaya nişan alma kolaylaştı.
- Geçici teşhis debug ekran-yazıları eklenip **sonra tamamen kaldırıldı** (orijinal `bDebugDrawHits`→`DrawDebugPoint` yerinde).

**Editörde yapılan + öğrenilen (kullanıcı, test edildi ✅):**
- **BP_ExtractionZone** oluşturuldu (`AExtractionZone`'dan). Yerleştirme/çıkış akışı testi hâlâ sürüyor.
- **Hançer BP kritik ayarları:** `BladeAxis = Z` (mesh'in gerçek uzun ekseni; başta X'te kalmıştı, uç yana bakıyordu — teşhisle Z bulundu), `bStickOnHit=açık`, `bSpinWhileThrown=kapalı`, `bUseDirectionalDamage=açık`, `ThrowSpeed≈3000`.
- **`HoldSocket` şart:** Karakterin `SKM_Manny_Simple` iskeletinde `hand_r`'a **`HoldSocket`** adında soket eklendi — YOKSA eşya mesh orijinine (ayak/yer) takılır ve atınca yere saplanır. (Kod bu ismi arıyor, harf duyarlı.)
- ⚠ **`AMyExtractionZone`** diye boş/gereksiz bir C++ alt sınıfı var (yanlışlıkla oluşturulmuş, repoda commit'li). BP için gerekmez; silinebilir.

**Repo (git):**
- `.gitignore` alt-klasör pattern'leriyle düzeltildi; `Binaries/Intermediate/Saved/DerivedDataCache` takipten çıkarıldı.
- Geçmiş tek temiz commit'e indirilip **force-push** edildi (`saaaalih/ParanormalCleaners`, main). Remote ~387 gerekli dosya, LFS asset'leri dahil.
- Bundan sonra sıradan akış: `git add -A && git commit -m "..." && git push` (generated dosyalar artık otomatik hariç).

**Sıradaki mantıklı adım:** BP_ExtractionZone'u sahnede kurup çıkış akışını (Extraction→Completed) test etmek + BP_RitualBindZone oluşturmak (bkz. bölüm 7 madde 1 ve 5, editör kurulumu bekliyor).

### 2026-07-22 oturumunda yapılanlar (bu oturum)
**Kod (hepsi derlendi, UE 5.8):**
- **`UThrowableComponent` — Temas Hasarı ekseni:** `bDealContactDamage` / `ContactDamage` / `ThrownImpactSpeed`. "Eşyanın üstünden geçince hasar alma" sorunu çözüldü — hıza göre fırlatma-çarpması vs dokunma ayrımı. Şişe/tava dokununca acıtmaz (sadece atınca), bıçak dokununca da azaltılmış hasar verir (blade bölgesine).
- **`UThrowableComponent` — Kırılma:** `bBreakOnImpact` / `BreakImpactSpeed` / `OnBreak(Location)` BP kancası + `MulticastBreak` (component replike edildi). Şişe/vazo sert çarpınca parçalanır: mesh gizle + collision kapat + kozmetik kanca (her makinede), sunucu 0.2sn sonra Destroy.
- **`UMeleeComponent` — trace genişletme:** `Swing` artık `Pawn + WorldDynamic + PhysicsBody` object-type sorgusu; melee eskiden sadece yaratık/oyuncuya vururken artık yıkılabilir prop/kapı/yerdeki eşyalara da vuruyor.
- **Kavram netleştirmesi (kod yok):** Throwable/Melee parent SINIF değil COMPONENT. Aynı BP'ye ikisi birden eklenince eşya hem fırlatılır hem savrulur (bkz. bölüm 3 "KOMBİNASYON").

**Editörde bekleyen (bu oturumun kodları için):**
- **Şişe BP:** `ThrowableComponent` → `bDealContactDamage` KAPALI + `bBreakOnImpact` AÇIK (`BreakImpactSpeed` ayarla). `OnBreak`'e cam kırılma sesi/kıymık Niagara (kozmetik).
- **Bıçak (MyThrowableItem) BP:** `bDealContactDamage` AÇIK + `ContactDamage` ayarla. Ayrıca **MeleeComponent EKLE** (hem fırlat hem savur). `OnSwingHit`'e animasyon/ses.
- **Melee istenen diğer item'lar (sopa/kürek):** parent `AInteractableItem`, Components → ThrowableComponent + MeleeComponent ekle.

**Sıradaki mantıklı adım:** Bu oturumun editör kurulumları (şişe kırılma + bıçak melee) + hâlâ bekleyen BP_ExtractionZone çıkış akışı testi ve BP_RitualBindZone kurulumu.

### 2026-07-23 oturumunda yapılanlar (bu oturum)
**Kod (hepsi derlendi, UE 5.8):**
- **`UPossessableComponent` (YENİ dosya):** Yaratığın eşyaları ele geçirmesi (possession) altyapısı — bkz. bölüm 3 "Eşyalar". Fikir havuzundaki (bölüm 9) "yaratık nesneleri ele geçirir" maddesinin altyapısı. Tip-bağımsız component ("kutucuk"), AI lane sözleşmesi (`FindNearestPossessable`/`CanBePossessed`/`ServerStartPossession`), fizik savurma davranışı, temas hasarı, gürültü, kap yok olunca yaratık kaçar.
- **`AParanormalCreature`:** `EnterPossession`/`ExitPossession`/`IsPossessing` + replike `bIsPossessing` + `ApplyPossessionVisuals` + BP kancaları (`OnEnterPossession`/`OnExitPossession`). Possession güç durumundan/stun'dan bağımsız ayrı eksen.
- **`ACreatureAIController`:** Tick'te `IsPossessing()` iken FSM duraklar (stun deseninin aynısı).
- **`UThrowableComponent`:** `SetSuspended(bool)` — possession sırasında throwable çarpma/kırılma/gürültü mantığı susar (uçan bıçak çifte hasar/erken kırılma önlenir).
- **`AInteractableItem`:** `CanInteract` possessed'ken `false` (uçan eşya yanlışlıkla alınıp possession bozulmasın).

**Tasarım kararları (kullanıcı seçti):** Savurma stili = **fizik savurma/kaos** (impuls). Kap yok olunca = **yaratık uzağa kaçar** (savunmasız pencere yok). Kapsam = hem bıçak hem TV/prop (tip-bağımsız).

**Editörde bekleyen (bu oturumun kodları için):**
- **TV/prop:** `BP_DestructibleProp`'a (veya yeni TV BP'sine) `PossessableComponent` ekle. **DİKKAT:** prop mesh Mobility = **Movable** olmalı (yoksa `SetSimulatePhysics` sessizce başarısız → uçmaz); collision profili `PhysicsActor` önerilir.
- **Bıçak:** `MyThrowableItem`'a `PossessableComponent` ekle (ThrowableComponent zaten var; possession sırasında otomatik susturuluyor).
- **AI bağlama (arkadaşın lane'i):** yaratık AI'ı `FindNearestPossessable` + `ServerStartPossession` çağıracak. Test için geçici debug tuşu kullanılabilir.
- BP kancalarına kozmetik VFX/ses (parlayan gözler, çığlık, emilme/maddeleşme) — opsiyonel.

**Sıradaki mantıklı adım:** Possession'ı editörde kurup test etmek (TV uçuşu + temas hasarı + kaçış) + AI arkadaşıyla possession tetiklemeyi bağlamak. Ayrıca hâlâ bekleyen şişe/bıçak (2026-07-22) ve BP_ExtractionZone/BindZone kurulumları.

### 2026-07-26 oturumunda yapılanlar (bu oturum)
**Bulunan ve düzeltilen sorunlar (kod, derlendi UE 5.8):**
- **GÖRÜŞ ALGISI REGRESYONU (kritik):** 5.8 geçişinden beri yaratık oyuncuyu GÖREMİYORDU — sadece işitme çalıştığı için sesin konumuna gelip saldırmadan duruyordu (saldırı yalnızca görüş tabanlı Chasing'de yapılır). Çözüm: `AParanormalCharacter`'a `UAIPerceptionStimuliSourceComponent` eklendi (oyuncu kendini sight kaynağı olarak AÇIKÇA kaydeder; motorun "tüm pawn'lar otomatik kaynak" varsayımına güven kalktı) + `ACreatureAIController::BeginPlay`'deki ConfigureSense sonrası `RequestStimuliListenerUpdate()` çağrısı eklendi. Editörde test edildi: görüş + kovalama + saldırı çalışıyor.
- **Possession yalancı-başarı bug'ı:** `UPossessableComponent::ServerStartPossession`, yaratık `IsPossessing()`/`IsBanished()` olduğunda `EnterPossession` sessizce reddettiği halde `true` dönüyordu (eşya sahipsiz "possessed" kalıyordu). Artık bu durumlar başta kontrol edilip `false` döner.
- **GEÇİCİ TEŞHİS mesajları eklendi (sonra silinecek):** ekran mesajlarıyla görüş/işitme/saldırı/possession akışının her adımı görünür: `[AI] GORUS/SES`, `[Yaratik] SALDIRI/GIZLENDI/EnterPossession REDDEDILDI`, `[Possession] BASLADI/RED/ADAY YOK (nedenli envanter)/TEMAS HASARI`. Editör kurulum turu bitince temizlenecek.

**Editörde yapılan + öğrenilen (kullanıcı, test edildi ✅):**
- **SAHNEDE MÜKERRER YARATIK TUZAĞI:** sahnede 2 BP_Creature instance'ı vardı; P debug tuşu index-0'daki (görünmeyen) yaratığı possessliyordu, kullanıcı diğerine bakıyordu — "possession çalışmıyor" sanılıyordu. Fazla instance silinince possession düzgün çalıştı. ⚠ Asset düzeyinde de mükerrerlik sürüyor: `BP_Creature`/`BP_DestructibleProp` hem `Content/Blueprints/` hem `anlık/` altında — canlı olanlar `anlık/` altındakiler; kökündekiler temizlenmeli.
- **P debug tuşu** `MyParanormalCharacter`'da kuruldu: P → Switch Has Authority → Get All Actors(BP_Creature)[0] → `FindNearestPossessable(Seeker=yaratık, R=2000)` → `ServerStartPossession(Possessor=yaratık)`. GEÇİCİ — AI arkadaşının lane'i kalıcı tetiklemeyi yapacak.
- **Possession UÇTAN UCA TEST EDİLDİ:** kepçe (BP_Scoop + PossessableComponent) ile — yaratık gizlenme, eşya uçup oyuncuya dalma, temas hasarı (15, yaratık saldırısı olarak) çalışıyor.

**Editörde bekleyen (sıralı yapılacaklar — bir sonraki oturum buradan devam):**
1. **Mükerrer asset temizliği:** `Content/Blueprints/` KÖKÜNDEKİ eski `BP_Creature`/`BP_DestructibleProp`'u sil (canlılar `anlık/` altında; silmeden Reference Viewer'a bak). Sahneye yanlışlıkla iki yaratık koymamaya dikkat — possession debug'ı index-0'ı seçer.
2. **BP_Bottle:** `Deal Contact Damage` KAPALI doğrula + `Break On Impact` AÇIK (`BreakImpactSpeed`≈250). Test: üstünden geç=hasarsız, fırlat=kırılır.
3. **MyThrowableItem (bıçak):** `Deal Contact Damage` AÇIK (`ContactDamage` 5-10) + **MeleeComponent EKLE**. Test: dokunma=az hasar (blade), melee prop'lara da vuruyor, fırlatma+saplanma bozulmadı.
4. **BP_Pan/BP_Scoop:** MeleeComponent ekle (tava: yüksek hasar/yavaş cooldown).
5. **BP_TV oluştur** (parent DestructibleProp, `anlık/`): mesh MİRAS StaticMeshComp'a (`prop_tuplu_tv_UE5`), **Mobility=Movable**, PhysicsActor, PossessableComponent, MaxHealth/PropDisplayName/PenaltyCost. Testler: possession + **kaçış** (TV possessed'ken kır → yaratık uzakta belirir; hiç test edilmedi) + **süre dolumu** (TV konumunda belirir) + fatura cezası.
6. **BP_ExtractionZone faz testi:** Preparing→(bin-in)→InProgress→(ritüel 3/3)→Extraction→(bin)→Completed+fatura. Çok oyunculuda "tüm yaşayanlar binince" kuralı.
7. **BP_RitualBindZone oluştur** + test: bölgedeki yaratık + RitualItem tag'li eşyayla E → süresiz stun; yanlış eşya → OnBindRejected; Empowered'da da çalışır.
8. Tur bitince: **GEÇİCİ TEŞHİS ekran mesajları koddan silinecek** (AI'a söyle, tek derleme) + fatura/görev listesi UI'ları (WBP) + possession tetiklemenin AI lane'ine devri.

### 2026-07-31 oturumu (yaratık AI lane'i — Arkadaş 2/Fuat)
**Kod (derlendi, UE 5.8 — yalnız `CreatureAIController.h/.cpp` değişti, ortak dosyalara dokunulmadı):**
- **Davranış ağacı deseni:** Tick artık öncelik seçici (kaçış > savaş > pusu > araştırma > dolaşma); kapılar (banish/stun/possession) korundu. İleride StateTree'ye birebir taşınacak şekilde modellendi.
- **Taktik possession (pusu) — P debug tuşunun kalıcı yerine:** ses duyup araştırmaya çıkarken `PossessChance` (0.35) zarı tutarsa `FindNearestPossessable` → `ServerStartPossession` ile yakın eşyaya girer. `bUsePossessionTactic` (vars. KAPALI), `PossessSearchRadius` 2000, `PossessCooldown` 45sn; başarısız/boş denemede 5sn retry (ayak sesi spam'i zarı şişirmesin).
- **Kaçış huyu (`Fleeing` state):** `bFleeWhenWeakened` (vars. KAPALI) açıkken Weakened yaratık oyuncu `FleeTriggerRange` (900) içine girince kaçar (histerezis 1.5x), önce eşyaya saklanmayı dener (zarsız), yoksa nav örneklemesiyle tehdide en uzak noktaya koşar. Kaçış savaşı ezer: görülen/vuran oyuncu hedeflenmez.
- **Ses hafızası + possession sonrası temizlik:** `LastNoiseLocation` açık alana çıkarıldı; possession bitince uzakta belirdiyse eski hedef unutulur (beeline yok), yakında belirdiyse korunur.
- Tüm karar mantığı sunucu-yerel (yeni alan replike edilmedi); görünen etkiler mevcut replike gövde API'sinden akar. Yeni GEÇİCİ TEŞHİS mesajları: `[AI] PUSU/SAKLANMA`, `[AI] KACIS`.
- **Döküman:** `YARATIK_AI_DEGISIKLIK_NOTU.txt` (Arkadaş 1 için: değişen dosyalar, yeni ayarlar, harita lane'ine etkisi, profil kurulumu, test adımları).

**Editörde bekleyen (bu oturumun kodları için):**
- BP_Creature'un controller'ında `bUsePossessionTactic` / `bFleeWhenWeakened` açılıp pusu + kaçış testleri (sahnede TEK yaratık + possessable eşya; bkz. not txt §5).
- Profil controller BP'leri (kütüphane: kör+keskin kulak+pusucu+korkak; gemi: normal görüş, possession kapalı) — not txt §4.
- Testler geçince MyParanormalCharacter'daki **P debug tuşu node'u silinebilir** (kalıcı tetikleme artık kodda).

---

## 6. Tasarım Direkleri (Sözleşmeler)

1. **Minimum hasar = maksimum ödül.** Çevreye verilen collateral hasar oranında coin düşer. Temiz çözmeyi ödüllendirir; panik bunu zorlaştırır (asıl tasarım gerilimi).
2. **Ritüel yolu (akıllı çözüm).** Büyüyü bul → ritüel → yaratık zayıflar → dövülebilir/hapsedilebilir. Güçlüyken doğrudan saldırı zayıf/riskli.
3. **Etkileşimli + yıkılabilir çevre**, her nesnenin canı + efekti.
4. **Friendly-fire komedisi.** Arkadaşını hapsetmek, kendi tuzağına düşmek.

---

## 7. Yapılacaklar Listesi — ANA MİMARİ EKLEMELERİ (Kullanıcının Lane'i, Önerilen Sıra)

> ✅ TAMAMLANANLAR (2026-07-19, bkz. bölüm 3): güç durumu sözleşmesi (ECreatureState),
> gürültü motoru + işitme AI'ı, görev yöneticisi omurgası, hasar defteri + fatura,
> ritüel yuvası (tek adımlı "topla ve yak" akışı).
>
> ✅✅ TAMAMLANANLAR (2026-07-20 — bu listenin 1-6 maddeleri KOD OLARAK YAZILDI + DERLENDİ):
> aşağıda her maddenin başındaki [✅ KOD] işareti. Editörde kurulum/test bekliyorlar (bkz. bölüm 5).
> Sadece madde 7 (skor ince ayarı, oynanış testi) ve madde 8 (tuzak sistemi + panik) beklemede.
>
> Bu liste 2026-07-19'da harita vizyonlarına (bkz. bölüm 8) karşı mimari analizle çıkarıldı ve
> KARARLAŞTIRILDI. Analiz sonucu: mevcut mimari elveriyor, hiçbir sistem yeniden yazılmayacak,
> hepsi eklemeli. Haritaların kendisi ŞİMDİ YAPILMAYACAK — önce bu mimari parçalar bitecek,
> harita tasarımına geçince kullanılacaklar.

1. **[✅ KOD 2026-07-20] `AExtractionZone` (varış/kaçış noktası — kayık/minibüs)** — Sadece çıkış değil GİRİŞ de:
   görev başında oyuncuları bırakır (Preparing→InProgress tetikler), görev sonunda tüm yaşayan
   oyuncular içindeyken Extraction→Completed tetikler (şu anki L debug tuşunun yerini alır).
   Kayık/araç animasyonu ve scripted giriş-çıkış sahneleri için BP kancaları (`OnAllPlayersAboard` vb.).
   Görev döngüsünü kapatan son halka — İLK bu yapılacak.
2. **[✅ KOD 2026-07-20] Sıralı hedef zinciri** — `FMissionObjective`'e `PrerequisiteObjectiveID` alanı: önkoşul hedef
   tamamlanmadan ilerleme kaydedilemez. `ARitualReceptacle`'a da aynı önkoşul alanı (örn. top,
   mühimmat hedefi bitmeden yakıt kabul etmez). Her aşama = ayrı yuva + ayrı tag. Çok adımlı
   ritüellerin (gemi topu: mühimmat→yakıt→ateş→zincirle→ateşle) temeli.
3. **[✅ KOD 2026-07-20] Stun mekaniği** — Yaratıkta `ApplyStun(Duration)`: replike `bIsStunned` + süre; güç
   durumundan BAĞIMSIZ ayrı eksen (Empowered yaratık stunlanabilir — ECreatureState'e
   EKLENMEYECEK). AI controller stunluyken FSM'i duraklatır. BP kancaları: `OnStunned`/`OnStunEnded`.
   Tuzak sisteminin de temeli (tuz çemberi = süresiz stun).
4. **[✅ KOD 2026-07-20] `ForceBanish(Banisher)`** — Hasar sisteminden bağımsız doğrudan def etme giriş noktası
   (scripted top vuruşu, ileride büyüyle hapsetme). Yaratık sınıfı yorumunda bu genişleme zaten
   öngörülmüştü; ödül/GameState bildirimi normal banish'le aynı yoldan akacak.
5. **[✅ KOD 2026-07-20] `ARitualBindZone` (ritüel zincirleme noktası)** — İşaretli bölge: yaratık içindeyken oyuncu
   ritüel itemiyle etkileşince yaratık oraya sabitlenir (süresiz stun + hareket kilidi, serbest
   bırakılana/def edilene kadar). 3 + 4'ün üstüne oturur, RitualReceptacle deseninin kardeşi.
6. **[✅ KOD 2026-07-20] Algı ayarlarının açılması (küçük iş)** — `SightRadius`/`LoseSightRadius`/`PeripheralVisionAngle`
   artık UPROPERTY (varsayılan 1400/1800/75°, BeginPlay'de config'e yeniden uygulanır). Böylece kör-ama-keskin-kulaklı yaratık
   (kütüphane) vs normal görüşlü yaratık (gemi) BP'den ayarlanır — AI arkadaşının lane'ine kapı açar.
7. **Skor formülü ince ayarı** — fatura verisi (FMissionBill) hazır; MissionRewardPool, PenaltyCost,
   FF katsayısının oynanış testiyle dengelenmesi.
8. **Tuzak sistemi** (friendly-fire farkında — 3'teki stun'ın üstüne) + **fear/panik göstergesi**
   (opsiyonel eksantrik katman; gürültü motoruyla sinerjik: panik = istemsiz çığlık = gürültü).

**Mimari GEREKTIRMEYEN istekler (not düşüldü, ilgili lane hallcek):** çürük tahta (DestructibleProp
türevi/BP, overlap→kır — harita lane'i), scripted sahneler (Level Sequencer + mevcut BP kancaları +
ForceBanish yeter), ay ışığı/lamba/gıcırtı ambiyansı (sanat/ses), proximity chat sesinin yaratığa
gitmesi (Faz 2'de mikrofon şiddeti → `EmitNoise`, kapı hazır).

---

## 8. Harita Vizyonları (2026-07-19'da konuşuldu — ŞİMDİ YAPILMAYACAK, tasarıma geçince buradan okunacak)

### Harita A: Korsan Gemisi (kayıklı giriş-çıkış)
- **Akış:** Kayık oyuncuları oyun başında gemiye bırakır (kayık = ExtractionZone) → görev → dönüşte tekrar kayığa binilir, görev biter.
- **Yaratık:** Fiziksel hasar ALMAZ (kalıcı Empowered, hiç Weakened olmaz) ama **stunlanabilir**. Tek ölümü scripted top vuruşu.
- **Bitirme yöntemi (sıralı zincir):** Geminin en altında yukarı bakan bir top → 1) mühimmat bul & yükle → 2) yakıt bul & yükle → 3) ateş kaynağı bul → 4) özel itemlerle güvertede topun tam baktığı noktada yaratığı **ritüelle zincirle** (RitualBindZone) → 5) topu ateşle → **scripted sahne:** top katları yıkarak yaratığa vurur (Level Sequencer + ForceBanish + DestructibleProp yıkımı) → kayığa dön.
- **Atmosfer:** Gece, okyanus, ay ışığı sudan seker, gaz lambaları, tahta gıcırtısı. **Çürük tahtalar:** basarsan kırılır, alt kata düşersin. Animasyon tarafını AI/animasyon arkadaşı halledecek.

### Harita B: Terkedilmiş Kütüphane / Yurt
- **Yaratık:** Sese ÇOK duyarlı, görüşü KÖTÜ (algı ayarları BP'den: Sight düşük, Hearing yüksek — bkz. bölüm 7 madde 6). Proximity chat'ten gelen konuşma sesini de duyacak (Faz 2).
- **Bitirme yöntemi:** 3 lanetli nesneyi yaratığa yakalanmadan toplayıp **kazan dairesinde yak** — mevcut RitualReceptacle akışının birebir kendisi, bugün çalışıyor.
- **Atmosfer:** Gıcırdayan tahtalar (gürültü motoruna bağlı — basınca ses çıkar, yaratık duyar).

### Genel İlke
Her haritanın **kendine özgü bitirme yöntemi** olacak (topla-yak / zincirle-topla-vur / ...) — MissionManager + hedef zinciri + yuva/bölge actor'ları bu çeşitliliği taşıyacak şekilde genişletilecek, harita başına özel C++ yazılmayacak.

---

## 9. Fikir Havuzu (Eksantrik / Eğlence-Korku Artırıcı)

Sistemlerle sinerjik olanlar:
- ~~**Gürültü yaratığı çeker**~~ ✅ YAPILDI (2026-07-19): koşma/düşürme/fırlatma/kırılma/ritüel gürültü yayıyor, yaratık duyup sesin konumuna geliyor. Proximity chat gelince mikrofon sesi de bağlanabilir (Faz 2).
- **Yaratık nesneleri ele geçirir** — ✅ ALTYAPI YAPILDI (2026-07-23, `UPossessableComponent`): TV/sandalye/bıçak geçici possessed olup fizikle uçar/oyuncuya savrulur, kap yok olunca yaratık kaçar. Çevre + AI lane'lerini bağlar (AI ne zaman/neyi possesleyeceğine karar verir). Kalan: editör kurulumu + AI tetikleme + kozmetik (TV'den yaratık sesi = komik + ürpertici).
- **Fear/panik göstergesi** — yaratığa yakın/karanlıkta artar. Yüksekken: istemsiz çığlık (= gürültü!), eşya düşürme, ekran titremesi.
- **Kendi tuzağına düşmek / arkadaşını hapsetmek** — tuz çemberine düşen arkadaş ancak başkası mini-ritüel yapınca kurtulur → zorunlu komik iş birliği.
- **"Aptal çözüm" cazibesi** — güçlüyken de yenilebilir ama coin çöker + tehlikeli; ritüel zeki yol.
- **Saçma eşyalar** — lastik tavuk (gürültü!), balıkla tokat, perili robot süpürge.
- **Düşen arkadaşı taşıma** — ragdoll'u kucaklayıp güvenli bölgeye taşıma.
- **Emote/jest sistemi** — dans/işaret; ucuz, yüksek getirili komedi.
- **Ortak minibüs/hub** — görevler arası buluşma, coin harcama, dalga geçme alanı.

---

## 10. Ertelenenler (Şimdilik Engel Değil)

- **Kalıcılık katmanı** (GameInstanceSubsystem — coin/XP haritalar arası taşınsın; mağaza metası için)
- **Steam/OSS online + proximity chat** (Faz 2)
- **`IInteractable` tam kullanımı** — KISMEN ÇÖZÜLDÜ (2026-07-19): eşya-dışı hedefler (ritüel yuvası, gelecek kapı/kol) artık `ServerInteract` ile interface üzerinden çalışıyor. Kalan: eşya pickup akışı hâlâ AInteractableItem cast'i kullanıyor (bilinçli — çalışıyor, dokunulmadı)
- **Tuş değiştirme (keybinding remap)** — Enhanced Input remap sistemi
- **StateTree** (yaratık davranışları çeşitlenince C++ FSM'den geçiş)
- ~~**.gitignore**~~ ✅ ÇÖZÜLDÜ (2026-07-21): pattern'ler alt-klasör projesine göre düzeltildi, generated klasörler takipten çıkarıldı, geçmiş tek temiz commit'e indirilip force-push edildi. Remote artık ~387 gerekli dosya.

---

## 11. Bir Sonraki AI İçin Konvansiyonlar

- **Her şey server-authoritative:** HasAuthority kontrolleri, Server RPC'ler, replikasyon (DOREPLIFETIME, OnRep).
- **Component tabanlı eşya davranışları** (Throwable/Melee), kalıtım değil.
- **BP kancaları** (BlueprintImplementableEvent) VFX/ses/animasyon için — tasarımcı C++'a dokunmasın.
- **Kod yorumları Türkçe**, tanımlayıcılar (class/fonksiyon adları) İngilizce. Kullanıcıyla iletişim Türkçe.
- Derleme `Build.bat` ile, editör kapalıyken (bkz. bölüm 2).
- **Hafıza dosyaları oturum başında otomatik yüklenir** — `memory/MEMORY.md` ve bağlı dosyalara bak.
- Kod değişikliği sonrası kullanıcı **her değişikliğin raporunu** istiyor.

### Build komutu
```
& "C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat" ParanormalCleanersEditor Win64 Development -Project="C:\Users\salih2\OneDrive\Belgeler\GitHub\ParanormalCleaners\ParanormalCleaners\ParanormalCleaners.uproject" -WaitMutex
```
