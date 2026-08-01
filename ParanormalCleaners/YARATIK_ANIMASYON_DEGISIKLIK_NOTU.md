# Yaratık (Hayalet) Animasyon Sistemi — Değişiklik Günlüğü

> Tarih: 2026-08-01 · Derleme: ✅ ParanormalCleanersEditor Win64 Development (0 hata)
> Konu: "Süzülen hayalet" prosedürel animasyon katmanı + wind-up'lı saldırı.
> Sorun: yaratık A-pose'da kayarak geliyordu (hayalet iskeletine ait hiç ABP yok).
> **v2 (aynı gün): saldırıya KOL/PENÇE kemik animasyonu — bkz. §7 (GhostAnimInstance)**
> **v3 (aynı gün): kol animasyonu düzeltmeleri — kalkık kolda donma bug'ı (Whiff fazı) + otomatik savurma ekseni — bkz. §8**
> **v4 (aynı gün): kolun eklemden kopma bug'ı — FCSPose component-space dönüşü kaldırıldı, kol da LOCAL-space döndürülüyor — bkz. §9**

---

## 1. Tasarım kararları

- **Süzülen hayalet, ABP'siz:** yürüme animasyonu/retarget yerine tamamen prosedürel süzülme.
  Mesh'in RELATIVE transform'u koddan sürülür; **kapsül yerde kalır** → nav/collision/saldırı
  menzili/oynanış SIFIR değişir. Eldeki tek animasyon (`hayalet_UE5_yenilenmis_Anim`)
  single-node loop olarak iskelet pozunu oynatır (ABP gerekmez, `PlayAnimation` yolu).
- **Kozmetik component:** `UGhostAnimationComponent` hiçbir oynanış kararı vermez, hiçbir şey
  replike etmez. Tetikleyiciler gövdenin MEVCUT replike kancalarından gelir (OnRep'ler,
  multicast FX'ler) — **yeni replike alan SIFIR**. Dedicated server'da kendini kapatır.
- **AI durumu replike edilmeden görsel fark:** "kovalıyor mu" bilgisi `Velocity`'den türetilir
  (`SpeedRatio = |Velocity2D| / ChaseSpeed`; Wander 200 → ~0.38, Chase 520 → 1.0). Velocity her
  makinede zaten var — chase'te bobbing hızlanır + öne yatar, C++ replikasyon değişikliği yok.
- **Wind-up'lı saldırı (oynanış — gövdede):** görsel önce başlar, hasar `AttackWindupTime`
  (0.35 sn) sonra timer'la iner ve VURUŞ ANINDA yeniden doğrulanır — kaçan oyuncu hasar yemez.
  Cooldown wind-up başında sayılır → saldırı ritmi ve AI sözleşmesi ("true = başlatıldı")
  değişmez, **CreatureAIController'a dokunulmadı**.

## 2. Yeni dosyalar — `GhostAnimationComponent.h/.cpp` (`UGhostAnimationComponent`)

Öncelik makinesi (TickComponent): Banish erimesi > possession geçişleri > gizli bekleme >
possession'da hiçlik > stun titremesi > normal süzülme (+saldırı lunge overlay).

| Katman | Davranış | Ayarlar (EditAnywhere) |
|---|---|---|
| Hover | Kalıcı yükselme + sinüs bobbing; frekans hızla artar (birikimli faz — sıçramaz) | `FloatHeight=25`, `HoverAmplitude=12`, `HoverFrequency=0.6Hz`, `ChaseFrequencyMultiplier=2` |
| Lean | Hızla öne yatma, yaw değişim hızından yana yatma; FInterpTo yumuşatma | `LeanForwardAngle=14°`, `TurnRollAngle=8°`, `LeanInterpSpeed=6` |
| Stun | Bobbing durur, yüksek frekans X-Y titremesi ("zincirlenmiş çırpınma"); `IsStunned()` her tick okunur (replike bool) | `StunJitterAmplitude=3`, `StunJitterFrequency=24Hz` |
| Saldırı | Wind-up'ta ease-in geriye gerilme → vuruşta ANLIK öne fırlama → yumuşak dönüş | `AttackLungeBackDistance=15`, `AttackLungeForwardDistance=40`, `AttackLungeRecoverTime=0.25` |
| Banish | Küçülme (ease) + hızlanan girdap spin + zemine batma; bitişte aktör gizlenir (`SetLifeSpan(8)` temizlik olarak kalır) | `BanishDuration=1.6`, `BanishSpinRate=540°/s`, `BanishSinkDepth=60` |
| Possession | Girişte küçülerek kaybolma / çıkışta küçükten büyüme | `PossessTransitionTime=0.35` |
| Idle | `IdleAnimation` atanırsa single-node loop; atanmazsa salt prosedürel (hatasız) | `IdleAnimation` (BP'den atanır) |

API (gövde çağırır): `NotifyAttackWindup/NotifyAttackImpact`, `StartPossessionVanish/Appear`,
`StartBanishDissolve`, `IsVisualActive` (dedicated'da false → çağıran görselsiz yola düşer).

**Taban koruması:** BeginPlay'de mesh'in BP'deki relative transform'u cache'lenir; tüm scale'ler
`Base * faktör`, tüm konumlar `Base + offset` — **"boyut SADECE mesh scale" kuralı ezilmez.**
(Sınır: runtime'da BP mesh scale değiştirirse taban bayatlar; boyut ayarı spawn öncesi yapılmalı.)

## 3. Değişen dosyalar — `ParanormalCreature.h/.cpp`

| Değişiklik | Görev |
|---|---|
| `GhostAnimComp` (CreateDefaultSubobject) | Tüm BP'ler otomatik alır, editörde component ekleme yok |
| `AttackWindupTime=0.35`, `AttackImpactRangeMultiplier=1.6` (UPROPERTY) | Wind-up süresi + VURUŞ menzil toleransı (başlatma 1.2'de kaldı; 1.6 = kararlı sprint kaçışı kurtarır) |
| `PerformAttack` (yeniden yapı) | Guard'lara `bAttackWindupActive` kilidi; cooldown wind-up BAŞINDA; `MulticastAttackWindupFX` hemen + `DeliverAttackDamage` timer'ı |
| `DeliverAttackDamage` (YENİ, sunucu) | İptal koşulları (banish/stun/possession/hedef yok) + vuruş menzili → `ApplyDamage` + `MulticastAttackFX`. Kaçan oyuncuya hasar/FX YOK |
| `CancelPendingAttack` (YENİ) | Timer temizliği; `ApplyStun`/`EnterPossession`/`HandleBanish` çağırır |
| `MulticastAttackWindupFX` (YENİ, Unreliable) + BIE `OnAttackWindup(Target)` | Tüm makinelerde geri çekilme + BP kancası (gerilme sesi buraya) |
| `MulticastAttackFX` | Artık VURUŞ anında gelir; + `NotifyAttackImpact` (öne fırlama). BP `OnAttackPerformed` anlamı korunur (hasar + vuruş görseli yine aynı karede) |
| `bUseRagdollOnBanish=false` (UPROPERTY) | `ApplyBanishVisuals`: false → prosedürel erime; true → eski ragdoll (tek tıkla A/B) |
| `ApplyPossessionVisuals` | Collision/hareket ANINDA (değişmedi); görsel gizleme/gösterme geçişli (`StartPossessionVanish/Appear`); dedicated'da eski anında davranış |

**Değişmeyenler:** CreatureAIController (sözleşme korundu), HealthComponent, replikasyon şeması
(yeni replike alan yok; tek yeni RPC `MulticastAttackWindupFX` — Unreliable, mevcut FX'lerle aynı sınıf).

## 4. Editörde yapılacak (tek madde)

1. `Content/Blueprints/anlık/BP_Creature` aç → Components > **GhostAnimComp** (otomatik gelmiş
   olacak) → Details > Ghost|Idle > **Idle Animation = `hayalet_UE5_yenilenmis_Anim`**.
   (Atamasan da sistem çalışır — sadece iskelet sabit pozda süzülür.)
2. Kontrol: BP_Creature'ın Mesh component'inde Anim Class doluysa None yap (PlayAnimation zaten
   ezer ama temiz dursun).

## 5. Test senaryoları (PIE, tercihen listen server + 1 client)

1. **Hover:** hayalet süzülüyor/bobbing yapıyor; kapı geçişi, melee vuruş mesafesi, nav değişmedi.
2. **Chase farkı:** wander→chase'te bobbing hızlanması + öne yatma (client ekranından da).
3. **Wind-up:** menzilde geri gerilme → ~0.35 sn sonra hasar + öne fırlama; wind-up sırasında
   sprintle kaçınca hasar YOK; saldırı ritmi eskisiyle aynı.
4. **Wind-up iptali:** wind-up sırasında stun (bind zone) / banish / possession → hasar inmez.
5. **Stun:** titreme; EndStun'da süzülmeye dönüş.
6. **Banish:** ~1.6 sn küçülme+girdap+batma; `bUseRagdollOnBanish=true` ile eski ragdoll.
7. **Possession:** girişte küçülerek kayboluş (collision ANINDA kapalı), çıkışta büyüyerek beliriş.
8. **IdleAnimation boş:** hatasız salt prosedürel çalışma.

Bilinen küçük sınırlar (kabul edildi): geç katılan client mid-possession join'de kısa vanish
görebilir; dedicated server'da possession gizlemesi anında olur (replike bHidden client
animasyonunu erken kesebilir) — mevcut test düzeni listen server olduğu için etkisiz.

## 6. Gelecek genişletme

- Gerçek animasyon setine geçiş (Mixamo/retarget) gelirse: `IdleAnimation` yerine ABP atanır,
  prosedürel katmandan istenmeyenler (ör. lean) parametreyle sıfırlanır — iki katman bağımsız.
- Görünüş/kaybolma efektlerine materyal fade eklemek istenirse: M_Hayalet'e opacity parametresi
  ekleyip `TickPossessTransition`/`TickBanishDissolve`'da dynamic material instance sürülür
  (şu an bilinmeyen materyal parametrelerine güvenmemek için bilinçli olarak sadece transform).
- Ses: BP'de `OnAttackWindup` (gerilme), `OnAttackPerformed` (vuruş), `OnBanished` (erime) kancaları hazır.

---

## 7. v2 — Saldırıya KOL/PENÇE kemik animasyonu (2026-08-01, aynı gün)

Kullanıcı geri bildirimi: yalnız gövde atılması yavan — "elini kullansın". Hayalet iskeletine
saldırı animasyonu asset'i olmadığı için **prosedürel kemik kontrolü** eklendi.

**İskelet keşfi (binary'den doğrulandı):** `hayalet_UE5_yenilenmis_Skeleton` kemikleri Türkçe:
`Hayalet_Govde`, `Hayalet_Kol_Sag/Sol`, `Hayalet_Avuc_Sag/Sol`,
`Hayalet_Parmak_Sag/Sol` + `_0.._3` (boğumlar), `Hayalet_Goz_*`, `Hayalet_Agiz`, `KuyrukSag/Sol`.

### Yeni dosyalar — `GhostAnimInstance.h/.cpp` (`UGhostAnimInstance` + `FGhostAnimInstanceProxy`)
- **ABP'siz animasyon beyni:** C++ `UAnimInstance` + özel proxy. `Evaluate` içinde:
  (1) idle sequence loop'tan taban poz (null ise ref poz), (2) parmak kemiklerine local-space
  kıvrım (zincirde birikir → doğal pençe eğrisi), (3) kol kemiğine **component-space** savurma
  (rig'in local eksen sürprizlerinden bağımsız — `FCSPose` dönüşümüyle).
- Thread-safe desen: girdiler `PreUpdate`'te (game thread) proxy'ye kopyalanır; idle zamanı da orada ilerler.
- Rig'de olmayan kemik adları sessizce atlanır (rig değişiminde kırılmaz).
- Mesh'e `SetAnimInstanceClass` ile KODDAN bağlanır (component BeginPlay). Tasarımcı BP'de kendi
  ABP'sini atarsa ona saygı duyulur: idle single-node'a döner, kemik animasyonu devre dışı.

### Değişen — `GhostAnimationComponent.h/.cpp`
- Saldırı koreografisi artık üç katmanlı: **gövde lunge + kol + pençe** (açı hesapları
  component'te, iskelete uygulama anim instance'ta):
  - **Wind-up:** gövde geriye gerilir, kol yukarı kalkar (`ArmRaiseAngle=70°`), pençe açılır (`FingerSplayAngle=20°`)
  - **Vuruş (anlık):** gövde öne fırlar, kol aşağı/öne savrulur (`ArmStrikeAngle=-60°`), pençe kapanır (`FingerClawAngle=35°`)
  - **Recover:** hepsi yumuşakça tabana döner
- Yeni ayarlar (BP'den, C++'sız): açılar + `AttackArmBones` (vars. `Hayalet_Kol_Sag`; `_Sol`
  eklenirse **çift kollu saldırı**) + `AttackFingerBones` + `ArmSwingAxis` (yön ters görünürse
  eksen/işaret çevrilir).
- Stun/banish/possession geçişleri kol/pençe açılarını da sıfırlar (görsel çelişki yok).

Replikasyon değişmedi (kemik animasyonu da mevcut multicast'lerden tetiklenen anlık açılardan
türer, her makine kendi hesaplar). Editör adımı değişmedi (§4 aynen).

---

## 8. v3 — Kol animasyonu düzeltmeleri (2026-08-01, aynı gün)

Kullanıcı geri bildirimi: "kol belli bir şekilde hareket edip duruyor". İki kök neden bulundu
ve düzeltildi (yalnızca `GhostAnimationComponent.h/.cpp` + `GhostAnimInstance.cpp`):

**1) Kalkık kolda donma bug'ı → Whiff fazı.** Sunucu saldırıyı wind-up sonrası iptal ederse
(hedef kaçtı → vuruş menzili doldu / stun / possession) vuruş multicast'i HİÇ gelmiyordu;
görsel taraf Windup fazında sonsuza dek kalıyor, kol 70°'de kalkık DONUYORDU. Kovalamaca
sırasında bu sürekli tekrarlanınca "kol tuhaf şekilde hareket edip duruyor" görüntüsü çıkıyordu.
Faz makinesi genişletildi: `Windup → WindupHold (grace 0.25 sn — vuruş sinyali bekler) →
Whiff (0.3 sn'de boşa sallayıp tabana döner)`. Vuruş sinyali gelirse her fazdan `Recover`'a
geçilir (değişmedi). Yeni ayarlar: `WindupHoldGraceTime=0.25`, `AttackWhiffRecoverTime=0.3`.

**2) Sabit eksen tahmini → otomatik eksen.** `ArmSwingAxis=(0,1,0)` bu özel rig'de kolu
yukarı değil yanlış yöne büküyordu. Artık `bAutoSwingAxis=true` (varsayılan): eksen her tick
**aktörün sağ-ekseninin mesh component uzayına çevrilmesiyle** hesaplanır
(`InverseTransformVectorNoScale`) — mesh'in import yönelimi ne olursa olsun **"pozitif açı =
kol yukarı kalkar"** garantili (işaret düzeltmesi anim instance'ta: sağ eksen etrafında pozitif
dönüş ileriyi aşağı çevirir, açı `-1` ile çevrilir). Elle eksen istenirse `bAutoSwingAxis=false`
+ `ArmSwingAxis`.

Test: kovalamaca sırasında oyuncu sürekli kaçarken kol artık kalkıp → kısa bekleyip → boşa
sallayıp inmeli (donma yok); menzilde kalınca kalkış → savurma → dönüş tam zincir çalışmalı.

---

## 9. v4 — Kolun eklemden kopma bug'ı (2026-08-01, aynı gün)

Kullanıcı geri bildirimi: "kol gövdeden ayrılıp saçma bir açıyla dönüp geri geliyor" (mesh
aynalı import edildiği için adı Sag olan kemik ekranda SOL kol olarak görünüyor — kozmetik).

**Kök neden:** kol savurması `FCSPose` ile component-space'te yapılıyordu; lazy CS dönüşümünün
tek-kemik değişiminde local poza geri çevrimi bu rig'de güvenilmez çalışıp kemiği eklemden
KOPARIYORDU. **Çözüm:** component-space yolu tamamen kaldırıldı; kol da parmaklarla AYNI yöntemle
**kemik-LOCAL uzayda** döndürülüyor (`BoneTM.SetRotation(Rot * Delta)`). Local dönüş
translation'a hiç dokunmaz → **eklemden kopma matematiksel olarak imkânsız**; en kötü ihtimalle
savurma YÖNÜ beğenilmez, o da BP'den düzelir.

Değişenler (yalnızca): `GhostAnimInstance.cpp` (Evaluate kol bloğu local'e döndü),
`GhostAnimationComponent` (`bAutoSwingAxis` ve CS eksen hesabı kaldırıldı; `ArmSwingAxis`
artık kemik-LOCAL eksen, vars. (0,1,0) — parmaklarla aynı; açılar yumuşatıldı:
`ArmRaiseAngle` 70→**50**, `ArmStrikeAngle` -60→**-45**).

**Yön ince ayarı (gerekirse, BP_Creature > GhostAnimComp > Ghost|Attack):** savurma yanlış
DÜZLEMDE görünürse `ArmSwingAxis`'i sırayla (1,0,0) ve (0,0,1) dene (üç eksenden biri doğru
düzlemi verir); doğru düzlem ama ters yönse `ArmRaiseAngle`/`ArmStrikeAngle` işaretlerini çevir.
Ekrandaki DİĞER kolun sallanması istenirse `AttackArmBones`'taki adı `Hayalet_Kol_Sol` yap
(parmaklar için `AttackFingerBones`'ta `_Sag` → `_Sol`).
