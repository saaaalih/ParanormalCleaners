# ParanormalCleaners — Kod & İçerik İndeksi

> Projenin gezinme haritası: hangi dosya nerede, ne işe yarar, neyle konuşur.
> Mimarinin DERİN anlatımı `PROJECT_HANDOFF.md`'de; burası TERSE hızlı-başvuru indeksidir.
> Son güncelleme: 2026-08-01 (yaratık animasyonu: GhostAnimationComponent prosedürel süzülme + wind-up saldırı, bkz. YARATIK_ANIMASYON_DEGISIKLIK_NOTU.md · oyuncu HUD: can+enerji şeritleri + StaminaComponent, bkz. CAN_BARI/ENERJI_SISTEMI notları)

Yol: `Source/ParanormalCleaners/` · Modül: `ParanormalCleaners` (Runtime) · UE 5.8

---

## 1. Kaynak Kod Haritası (sistemlere göre)

### Oyuncu
| Dosya | Satır | Görev |
|---|---|---|
| `ParanormalCharacter.h/.cpp` | — | Gerçek FPS karakter: pickup/throw/use/melee/drop (Server RPC), sprint/crouch, ServerInteract (IInteractable), gürültü kancaları, ölüm/respawn, dost ateşi tespiti, **sight-kaynağı kaydı** (`StimuliSourceComp` — 5.8'de görüşün kopmaması için açık kayıt), **sprint enerji kapısı** (`StaminaComp` — enerji bitince sprint kesilir, client ön kontrol + sunucu doğrulama) |

### Etkileşim & Eşyalar
| Dosya | Satır | Görev |
|---|---|---|
| `IInteractable.h` | 34 | Etkileşim sözleşmesi: `OnInteract`/`CanInteract`/`GetInteractionPrompt` (interface) |
| `InteractableItem.h/.cpp` | 79 / 158 | Temel eşya (AActor, IInteractable): pickup/drop/use, replike `bIsPickedUp` |
| `UsableItem.h/.cpp` | 39 / 40 | Aç/kapa eşya (el feneri/radyo): `bIsActive`, `ToggleUse` |
| `ThrowableComponent.h/.cpp` | — | Fırlatma davranışı component'i: impuls, spin/tumble, bölgesel bıçak hasarı, saplanma, Niagara iz, çarpma gürültüsü, **temas hasarı** (hız ayrımı), **kırılma** (`bBreakOnImpact`/`OnBreak`), **`SetSuspended`** (possession sırasında sus) |
| `MeleeComponent.h/.cpp` | 46 / 71 | Yakın dövüş component'i: sphere trace (Pawn+WorldDynamic+PhysicsBody), cooldown, hasar, `OnSwingHit` kancası |
| `PossessableComponent.h/.cpp` | — | Ele geçirilebilir davranışı: yaratık eşyayı possesler, eşya fizikle oyuncuya savrulur (lunge) + temas hasarı + gürültü; `CanBePossessed`/`ServerStartPossession`/`FindNearestPossessable` (AI sözleşmesi); kap yok olunca yaratık kaçar. **2026-07-26:** yaratık zaten possessing/banished ise `ServerStartPossession` artık dürüstçe `false` döner; ⚠ geçici teşhis ekran mesajları içeriyor |

### Çevre & Ritüel
| Dosya | Satır | Görev |
|---|---|---|
| `DestructibleProp.h/.cpp` | 78 / 83 | Yıkılabilir obje: HealthComp, kırılınca fatura cezası + gürültü |
| `RitualReceptacle.h/.cpp` | 103 / 127 | Ritüel yuvası (kazan): tag'li eşyayı yakar, görev ilerletir, MAX gürültü. **Önkoşul kapısı var** |
| `RitualBindZone.h/.cpp` | 112 / 158 | **[YENİ]** Zincirleme noktası: bölgedeki yaratığa süresiz stun; `ReleaseCreature` |
| `ExtractionZone.h/.cpp` | 101 / 183 | **[YENİ]** Kayık/minibüs: giriş (Preparing→InProgress) + çıkış (Extraction→Completed) faz döngüsü |

### Yaratık (AI)
| Dosya | Satır | Görev |
|---|---|---|
| `ParanormalCreature.h/.cpp` | — | Yaratık gövdesi: can, saldırı (**2026-08-01: wind-up'lı — görsel önce, hasar `AttackWindupTime` sonra timer'la, vuruşta menzil yeniden doğrulanır, kaçan yemez**), ECreatureState (Empowered/Weakened/Banished), **stun ekseni**, **ForceBanish**, **possession** (`EnterPossession`/`ExitPossession`/`IsPossessing`), def olma/ödül (**banish görseli: prosedürel erime, `bUseRagdollOnBanish` ile eski ragdoll**) |
| `GhostAnimationComponent.h/.cpp` | — | **[YENİ]** "Süzülen hayalet" kozmetik katmanı: hover+bobbing (hızla frekans artar — Velocity'den, AI durumu replike edilmeden), lean, stun titremesi, **saldırı koreografisi (gövde lunge + kol savurma + pençe — açı hesabı burada)**, banish erimesi, possession küçülme/büyüme geçişleri. Mesh relative transform sürülür, kapsül yerde; replikasyon SIFIR; dedicated'da kapalı. Detay: `YARATIK_ANIMASYON_DEGISIKLIK_NOTU.md` |
| `GhostAnimInstance.h/.cpp` | — | **[YENİ]** ABP'siz animasyon beyni (`UAnimInstance` + özel proxy): idle sequence loop + kol kemiğine component-space savurma + parmak kemiklerine local pençe kıvrımı. Kemik adları iskeletten doğrulandı (`Hayalet_Kol_Sag`, `Hayalet_Parmak_Sag_0..3`); rig'de olmayan adlar sessizce atlanır. Mesh'e koddan `SetAnimInstanceClass`; tasarımcı ABP atarsa devre dışı kalır |
| `CreatureAIController.h/.cpp` | — | Beyin: davranış ağacı deseninde FSM (Wandering/Chasing/Investigating/**Fleeing**) + öncelik seçici (kaçış > savaş > pusu > araştırma > dolaşma), görüş+işitme algısı, stun/possession duraklatma, algı UPROPERTY'leri. **2026-07-31:** taktik possession (pusu — P debug tuşunun kalıcı yerine, `bUsePossessionTactic`) + Weakened kaçış huyu (`bFleeWhenWeakened`) + ses hafızası; iki bayrak da vars. KAPALI. **2026-07-26:** BeginPlay yeniden-config sonrası `RequestStimuliListenerUpdate()`; ⚠ geçici teşhis ekran mesajları içeriyor |

### Can Sistemi (ortak)
| Dosya | Satır | Görev |
|---|---|---|
| `HealthComponent.h/.cpp` | 95 / 104 | Can/hasar/ölüm TEK kaynağı (Character+Creature+Prop). `OnHealthChanged`/`OnDamaged`/`OnDeath`, `Heal`, **`Kill`** |
| `StaminaComponent.h/.cpp` | — | **[YENİ]** Sprint enerjisi (HealthComponent'in kardeşi): sunucu-otoriter harcama/dolum, `bExhausted` histerezisi (0'da kilit, 20'de açılır), `RegenDelay`, `OnStaminaChanged` (UI) + `OnStaminaDepleted` (sunucu politika kancası), `CanSprint`. Detay: `ENERJI_SISTEMI_DEGISIKLIK_NOTU.md` |

### Oyuncu HUD (UI)
| Dosya | Satır | Görev |
|---|---|---|
| `PlayerHealthBarWidget.h/.cpp` | — | **[YENİ]** Minimalist HUD şeritleri: görsel ağaç KODDAN kurulur (WBP gerekmez), delegate'lere bağlı (Tick YOK). **SAĞ ÜST köşe**, `VerticalBox` sütunu: sayısal can (16pt) + 260×10 konturlu can şeridi (beyaz/kehribar/kırmızı) + altında 260×6 **enerji şeridi** (açık mavi; exhausted'da gri-mavi). Üretim/söküm: `ParanormalCharacter` (BeginPlay+PawnClientRestart / HandleDeath+EndPlay). Görünüm ayarları BP alt sınıfından ezilebilir. Detay: `CAN_BARI_DEGISIKLIK_NOTU.md` + `ENERJI_SISTEMI_DEGISIKLIK_NOTU.md` |

### Gürültü Motoru
| Dosya | Satır | Görev |
|---|---|---|
| `ParanormalNoiseEmitter.h/.cpp` | 36 / 23 | Küresel gürültü kapısı: `EmitNoise` → UAISense_Hearing (sunucu-yetkili) |

### Framework (kurallar & durum)
| Dosya | Satır | Görev |
|---|---|---|
| `ParanormalGameMode.h/.cpp` | 57 / 88 | Kurallar (sunucu): sınıf bağlama, respawn, DamageLedger subobject |
| `ParanormalGameState.h/.cpp` | 140 / 107 | Ortak durum: MissionPhase, FinalBill, MissionManager subobject, **global olay kanalı** (banish/died/prop/FF) |
| `ParanormalPlayerState.h/.cpp` | 49 / 52 | Kişisel: `Coins` (`AddCoins`), `AddMissionScore` |

### Görev & Muhasebe
| Dosya | Satır | Görev |
|---|---|---|
| `MissionManagerComponent.h/.cpp` | 113 / 191 | Hedef listesi (replike), `EnsureObjective`/`RegisterObjectiveProgress`, **sıralı zincir** (`PrerequisiteObjectiveID`/`CanRegisterProgress`) |
| `BillingTypes.h` | 92 | Struct'lar: `FDamageLedgerEntry`/`FPlayerBillEntry`/`FMissionBill` |
| `DamageLedgerComponent.h/.cpp` | 77 / 181 | Hasar defteri: prop/FF kayıtları → bölüm sonu `FinalizeBill` + coin dağıtımı |

### Modül altyapısı
| Dosya | Görev |
|---|---|
| `ParanormalCleaners.h/.cpp` | Modül giriş noktası (IMPLEMENT_PRIMARY_GAME_MODULE) |
| `IInteractable.cpp` | Interface gövdesi (boş — UHT için) |
| `ParanormalCleaners.Build.cs` | Bağımlılıklar: Core/Engine/EnhancedInput + Niagara/AIModule/NavigationSystem/GameplayTasks |

---

## 2. Sınıf Hiyerarşisi

```
AActor
├── AInteractableItem (IInteractable)      → eşya taban
│   └── AUsableItem                        → aç/kapa eşya
├── ADestructibleProp (IInteractable)      → yıkılabilir çevre
├── ARitualReceptacle (IInteractable)      → ritüel yuvası
├── ARitualBindZone (IInteractable)        → zincirleme noktası  [YENİ]
├── AExtractionZone                        → kayık/minibüs        [YENİ]
└── AMyExtractionZone : AExtractionZone    → ⚠ BOŞ/GEREKSİZ (bkz. §6)

ACharacter
├── AParanormalCharacter                   → oyuncu
└── AParanormalCreature                    → yaratık gövdesi

AAIController → ACreatureAIController       → yaratık beyni
AGameModeBase → AParanormalGameMode
AGameStateBase → AParanormalGameState
APlayerState → AParanormalPlayerState

UActorComponent
├── UHealthComponent                       → ortak can
├── UStaminaComponent                      → sprint enerjisi (oyuncu)  [YENİ]
├── UGhostAnimationComponent               → yaratık prosedürel animasyon (kozmetik)  [YENİ]
├── UThrowableComponent / UMeleeComponent  → eşya davranışları
├── UPossessableComponent                  → ele geçirilebilir davranışı  [YENİ]
├── UMissionManagerComponent               → görev (GameState üstünde)
└── UDamageLedgerComponent                 → fatura (GameMode üstünde)

UBlueprintFunctionLibrary → UParanormalNoiseEmitter
UUserWidget → UPlayerHealthBarWidget            → oyuncu can barı (koddan kurulan)  [YENİ]
UAnimInstance → UGhostAnimInstance              → hayalet ABP'siz animasyon beyni  [YENİ]
```

---

## 3. Sistemler Arası Akış (özet)

- **Hasar → ölüm:** `ApplyDamage` → `UHealthComponent::HandleTakeAnyDamage` → `OnDeath` → sahibinin politikası (Character=respawn / Creature=banish+ödül / Prop=fatura). `Kill()` hasarı atlar, aynı OnDeath'i tetikler.
- **Gürültü → AI:** herhangi bir eylem → `EmitNoise` → Hearing → `CreatureAIController` Investigating (sesin konumuna gider).
- **Ritüel → zafer:** RitualReceptacle 3/3 → `MissionManager` yaratıkları Weakened + faz Extraction → ExtractionZone'a biniş → Completed → `DamageLedger` fatura + coin.
- **Olay kanalı:** kaynaklar `GameState->Notify*` çağırır; tüketiciler (MissionManager, DamageLedger) `GameState->On*` dinler — doğrudan bağ yok.
- **Possession (ele geçirme):** AI `FindNearestPossessable` → `ServerStartPossession` → yaratık `EnterPossession` (gizlenir, AI durur) + eşya fizikle oyuncuya savrulur (lunge/temas hasarı). Bitiş: süre dolar → yaratık eşyanın konumunda belirir; kap yok edilir → yaratık uzağa kaçar. Yaratık NE ZAMAN/NE seçer = AI lane; davranış = UPossessableComponent.

---

## 4. Blueprint ↔ C++ Eşlemesi

Aktif proje BP'leri `Content/Blueprints/anlık/` altında:

| Blueprint | C++ ebeveyn | Not |
|---|---|---|
| `MyParanormalCharacter` | `AParanormalCharacter` | SKM_Manny_Simple + ABP_Unarmed |
| `BP_Creature` | `AParanormalCreature` | mesh = `hayalet_UE5_yenilenmis` (KENDİ iskeleti, Mannequin değil; ABP yok — single-node idle + prosedürel GhostAnimComp). Not: eski "SKM_Quinn_Simple" bilgisi bayattı, 2026-08-01'de düzeltildi |
| `MyThrowableItem` | `AInteractableItem` (+ThrowableComponent) | mutfak bıçağı |
| `BP_CursedItem` | `AInteractableItem` | Actor Tag: `RitualItem` |
| `BP_DestructibleProp` | `ADestructibleProp` | |
| `BP_RitualReceptacle` | `ARitualReceptacle` | |
| `BP_ExtractionZone` | `AExtractionZone` | ✅ oluşturulmuş |
| `BP_ParanormalGameState` | `AParanormalGameState` | GameMode'un Game State Class'ı |
| `WBP_HealthBar` | UUserWidget | ⚠ ESKİ placeholder — yerini C++ `UPlayerHealthBarWidget` aldı (2026-08-01). BP'deki Create Widget/Add to Viewport düğümleri kaldırılmalı, yoksa ÇİFT bar (bkz. §5) |
| `BP_FirstPersonGameMode` (`Content/FirstPerson/Blueprints`) | `AParanormalGameMode` | reparent edilmiş |

**Girdi aksiyonları** (`Content/Input/Actions/`): IA_Move/Look/Jump/Interact/Throw/Use/Melee/Drop/Sprint/Crouch → `IMC_Default`.
**Absürt eşya varlıkları** (`Content/Blueprints/denem/`): hançer, kepçe, şırınga, şişe, tava (mesh+materyal, henüz BP'leşmemiş).

---

## 5. Editörde Bekleyen (bkz. PROJECT_HANDOFF.md §5)

Kod tamam, editör kurulumu bekleyen: BP_ExtractionZone yerleştir+ayarla, BP_RitualBindZone oluştur, stun/algı/ExtractionZone/BindZone BP kancaları (kozmetik), fatura & görev listesi UI (WBP).

**Can barı (2026-08-01):** C++ bar otomatik çalışır, editör işi TEK: `MyParanormalCharacter` BP'sindeki eski `WBP_HealthBar` Create Widget/Add to Viewport düğümlerini SİL (çift bar önlemi). Detay: `CAN_BARI_DEGISIKLIK_NOTU.md` §5.

**Yaratık animasyonu (2026-08-01):** sistem otomatik çalışır, editör işi TEK: `anlık/BP_Creature` > Components > GhostAnimComp > **Idle Animation = `hayalet_UE5_yenilenmis_Anim`** ata (opsiyonel ama önerilir). Detay: `YARATIK_ANIMASYON_DEGISIKLIK_NOTU.md` §4.

**Possession (2026-07-23):** TV/prop'a `PossessableComponent` ekle (**mesh Mobility=Movable**, yoksa uçmaz) + bıçağa (`MyThrowableItem`) `PossessableComponent` ekle. Yaratık AI'ı henüz possession çağırmıyor (arkadaşının lane'i) — test için debug tuşuyla `FindNearestPossessable`+`ServerStartPossession`. BP kancaları (`OnPossessionStarted`/`OnPossessedLunge`, `OnEnterPossession`) kozmetik.

---

## 6. İşaretler / Uyarılar

- ⚠ **`MyExtractionZone.h/.cpp` (AMyExtractionZone):** `AExtractionZone`'dan türetilmiş TAMAMEN BOŞ C++ alt sınıfı. Muhtemelen Blueprint yapmak isterken yanlışlıkla C++ sınıfı olarak oluşturuldu. Gereksiz — BP için gerekmez. Silinebilir (editör kapalıyken sil + proje dosyalarını yeniden üret) ya da yok sayılabilir. `BP_ExtractionZone` zaten doğru şekilde `AExtractionZone`'dan yapılmış.
- 🔁 **Yinelenen BP'ler (CANLI SORUN ÇIKARDI):** `BP_DestructibleProp` ve `BP_Creature` hem `Content/Blueprints/` hem `Content/Blueprints/anlık/` altında. **Canlı olanlar `anlık/` altındakiler** — kökündekileri sil (önce Reference Viewer'a bak). 2026-07-26'da sahnedeki 2. yaratık instance'ı possession'ı "çalışmıyor" gösterdi (debug index-0'ı possessliyordu, kullanıcı diğerine bakıyordu).
- 🖥 **Geçici teşhis mesajları:** `CreatureAIController`/`ParanormalCreature`/`PossessableComponent`'te `GEÇİCİ TEŞHİS` yorumlu ekran mesajları var (görüş/saldırı/possession akışını anlatır). Editör kurulum turu bitince topluca silinecek — `GEÇİCİ TEŞHİS` diye ara.
- 🧹 **.gitignore yok:** repo `Binaries/Intermediate/Saved/DerivedDataCache` klasörlerini takip ediyor (UE 5.8 geçişi öncesi temizlenmeli).
- 📦 **Content:** 322 uasset'in çoğu şablon/starter (Mannequins, FirstPerson, Pistol/Rifle animasyonları) — oyuna özel varlıklar `Content/Blueprints/` altında yoğunlaşıyor.
