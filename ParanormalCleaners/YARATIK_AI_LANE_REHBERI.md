# ParanormalCleaners — Yaratık AI Lane Rehberi

> Bu döküman yaratık AI'ını geliştiren ekip üyesi için hazırlandı (2026-07-31, koddan doğrulanarak).
> Amaç: mevcut mimariyle ÇELİŞMEDEN yaratık davranışları geliştirmek. Bir AI asistanıyla
> çalışıyorsan bu dosyayı ona başlangıç bağlamı olarak ver.
> Derin mimari anlatım `PROJECT_HANDOFF.md`'de, hızlı dosya haritası `CODE_INDEX.md`'de.

---

## 0. Altın Kurallar (özet)

1. **GÖVDE / BEYİN AYRIMI:** `AParanormalCreature` = gövde (can, hasar, saldırı vuruşu, replikasyon).
   `ACreatureAIController` = beyin (karar: nereye yürü, kimi kovala, ne zaman saldır).
   **AI karar verir, gövde uygular — tersi ASLA olmaz.** Yeni davranışlar controller tarafına yazılır;
   gövdeye sadece yeni "uygulama" fonksiyonu gerekiyorsa dokunulur (o da proje sahibiyle konuşularak).
2. **Her şey server-authoritative.** AI yalnızca sunucuda koşar (`HasAuthority` kontrolü Tick'in başında var).
   Client'ta AI mantığı çalıştırma; görsel/ses işleri BP kancalarıyla (BlueprintImplementableEvent) tüm makinelere gider.
3. **Cana/hasara doğrudan dokunma.** Tek kaynak `UHealthComponent`. Hasar vermek = `UGameplayStatics::ApplyDamage`
   (EventInstigator'ı doğru geçir), öldürmek/def etmek = `ForceBanish`. HealthComp'un içini değiştirme.
4. **`CreatureState`'i AI SET ETMEZ, sadece OKUR.** Güç durumunu (Empowered/Weakened) ritüel sistemi
   (MissionManager) değiştirir. AI `OnCreatureStateChanged` delegate'ine bağlanıp huyunu değiştirebilir.
5. **Gürültü yaymak istersen tek kapı:** `UParanormalNoiseEmitter::EmitNoise`. Doğrudan
   `ReportNoiseEvent` çağırma.
6. **Possession'ı `UPossessableComponent::ServerStartPossession` üzerinden başlat.**
   `Creature->EnterPossession`'ı elle çağırma — o fonksiyon component'in iç akışına aittir.
7. **Kod yorumları Türkçe, tanımlayıcılar (sınıf/fonksiyon/değişken) İngilizce.**
8. Derleme editör KAPALIYKEN `Build.bat` ile (aşağıda §9). Editör açıkken üye/fonksiyon ekleme derlemesi olmaz.

---

## 1. Sahiplik: Hangi Dosyalar Senin, Hangileri Değil

**Senin lane'in (özgürce geliştir):**
- `Source/ParanormalCleaners/CreatureAIController.h/.cpp` — mevcut FSM beyni. Bunu genişletebilir
  veya YENİ controller sınıfları türetebilirsin (önerilen: yaratık tipi başına `ACreatureAIController`
  alt sınıfı ya da parametre farkı; bkz. §5).
- Yeni AI controller / davranış sınıfları (yeni dosyalar).

**Dokunmadan KULLANACAĞIN kontratlar (değiştirmek istersen önce proje sahibine sor):**
- `ParanormalCreature.h/.cpp` — gövde API'si (aşağıda §2).
- `PossessableComponent.h/.cpp` — possession kap tarafı (aşağıda §4).
- `HealthComponent`, `ParanormalNoiseEmitter`, `ParanormalCharacter`, GameState/GameMode/görev/fatura sistemleri.

---

## 2. Gövde API'si — `AParanormalCreature` (senin çağıracakların)

### Hareket & saldırı
| Fonksiyon | Ne yapar |
|---|---|
| `PerformAttack(AActor* Target)` → bool | Saldırmayı DENER; cooldown'daysa veya `AttackRange` dışındaysa `false` döner. Menzil/cooldown kontrolü İÇİNDE — sen sadece "vur" de. Vuruş `ApplyDamage` + `OnAttackPerformed` BP kancasını (tüm makinelerde) tetikler. |
| `SetChasing(bool)` | Hız profilini değiştirir: wander (vars. 200) ↔ chase (vars. 520). Kovalamaya/araştırmaya başlarken `true`, bırakınca `false`. |
| `AttackRange` / `AttackDamage` / `AttackCooldown` | BP'den ayarlanır; controller `AttackRange`'i mesafe kararı için okur. |

### Durum sorguları (her Tick'te kontrol etmen gerekenler)
| Sorgu | Anlamı | FSM'de yapılması gereken |
|---|---|---|
| `IsBanished()` | Def edildi (ölüm) | AI tamamen durur (mevcut Tick zaten böyle) |
| `IsStunned()` | Stun (tuzak/zincirleme) | Hareketi durdur, FSM'i DURAKLAT — State'i SIFIRLAMA, stun bitince kaldığı yerden devam etsin |
| `IsPossessing()` | Bir eşyanın içinde (gövde gizli) | FSM tamamen duraklar; kontrol `UPossessableComponent`'te |
| `GetCreatureState()` | Empowered / Weakened / Banished | Huy değişimi için oku (örn. Weakened'ken korkak davranış). SET ETME |

**Eksenler BAĞIMSIZDIR:** Empowered yaratık da stunlanabilir; possession, güç durumundan ve stun'dan ayrı eksendir. Hepsini ayrı ayrı kontrol et.

### Def etme
- Normal yol: oyuncular hasar verir → HealthComp ölür → `HandleBanish` (ödül + GameState bildirimi + ragdoll) otomatik akar. AI'ın bir şey yapması gerekmez.
- `ForceBanish(AController* Banisher)`: hasar sistemini VE Empowered dokunulmazlığını atlayan scripted def (top vuruşu vb.). Ödül `Banisher`'a yazılır. AI genelde bunu çağırmaz; harita scriptleri çağırır.
- **Empowered'ken `TakeDamage` hasarı kaynağında keser** (HealthComp'a hiç ulaşmaz) ama saldırana aggro verir (`NotifyDamagedBy` tetiklenir) — bu davranış gövdede, sana hazır geliyor.

### Gövdenin SANA verdiği geri çağrılar
- `NotifyDamagedBy(APawn* Attacker)` — yaratık hasar alınca gövde controller'daki bu fonksiyonu çağırır
  ("intikam": görünmeyen açıdan vurulsa bile saldıran hedeflenir). Yeni controller yazarsan bu ismi/imzayı koru
  (gövde `ACreatureAIController` cast'iyle çağırıyor; farklı base kullanacaksan proje sahibiyle konuş).
- `OnCreatureStateChanged` delegate (dynamic multicast) — güç durumu değişince tüm makinelerde tetiklenir; AI huy değişimi için bağlanabilir.

### Gövdedeki BP kancaları (kozmetik — animasyon/VFX/ses; C++ değil BP'de doldurulur)
`OnCreatureHealthChanged`, `OnBanished`, `OnAttackPerformed`, `OnCreatureStateVisuals`,
`OnDamageIgnored`, `OnStunned`/`OnStunEnded`, `OnEnterPossession`/`OnExitPossession`.
Yeni davranışların görsel ihtiyacı olursa aynı desenle (BlueprintImplementableEvent + gerekiyorsa multicast) ekle.

---

## 3. Mevcut Beyin — `ACreatureAIController` (bugünkü davranış)

**FSM:** `ECreatureAIState` = `Wandering` / `Chasing` / `Investigating`.
- **Wandering:** NavMesh'te `WanderRadius` (1200) içinde rastgele reachable nokta + `WanderPauseMin/Max` (1-3sn) mola.
- **Chasing:** Görülen oyuncuya `MoveToActor(Target, AttackRange*0.6)`; menzildeyse dur + `PerformAttack`.
  Görüş kaybında `LoseInterestDelay` (4sn) "sabır", sonra `ClearTarget` → Wandering.
- **Investigating:** Gürültü duyunca sesin KONUMUNA gider (oyuncu actor'ına DEĞİL — wallhack yok),
  chase hızıyla ("duydu, geliyor" baskısı). Varınca/`InvestigateTimeout` (10sn) dolunca Wandering.
  **Görüş her zaman sesten önceliklidir:** Chasing'deyken sesler yok sayılır; Investigating'de oyuncu görülürse Chasing'e terfi.

**Algı (AI Perception, tamamen C++'ta kurulu):**
- Görüş: `SightRadius` 1400 / `LoseSightRadius` 1800 / `PeripheralVisionAngle` 75° (=150° koni).
- İşitme: `HearingRange` 2400. Gürültü motorundan gelen `Loudness` bu menzili ÇARPAR (2.0 = iki kat mesafeden duyulur).
- Bu değerler **UPROPERTY** — BP'de yaratık başına değiştirilebilir (BeginPlay'de config'e yeniden uygulanıyor).
  Kör-ama-keskin-kulaklı kütüphane yaratığı vs normal görüşlü gemi yaratığı = aynı C++ sınıfı, farklı BP değeri.
  **Yeni yaratık profilleri için önce bu yolu dene; yeni C++ sınıfı ancak davranış MANTIĞI farklıysa gerekir.**

**Hedef geçerliliği:** `IsTargetValid` ölü oyuncuları (`AParanormalCharacter::IsDead`) ve controller'sız pawn'ları eler. Yeni davranışlarda da ölü oyuncu hedeflenmez.

**StateTree bilinçli ERTELENDİ:** davranış çeşitliliği artınca C++ FSM'den StateTree'ye geçilebilir; gövde değişiklik gerektirmez. Şimdilik FSM'i genişlet.

---

## 4. Possession (Eşya Ele Geçirme) — Senin Tetikleyeceğin Sistem

Altyapı hazır ve test edildi; **NE ZAMAN / HANGİ eşya kararı SENİN lane'inde, henüz bağlanmadı** (şu an geçici P debug tuşu tetikliyor — kalıcı tetiklemeyi sen yazacaksın).

**Sözleşme (sunucuda):**
```
UPossessableComponent* Aday = UPossessableComponent::FindNearestPossessable(Seeker=yaratık, Radius);
if (Aday && Aday->CanBePossessed())          // FindNearestPossessable zaten eler ama tekrar kontrol ucuz
{
    bool bOk = Aday->ServerStartPossession(Creature);   // false dönebilir (yaratık zaten possessing/banished)
}
```
- `ServerStartPossession` başarılıysa: yaratık gövdesi gizlenir, senin FSM'in `IsPossessing()` sayesinde otomatik duraklar, eşya fizikle canlanıp oyunculara savrulmaya (lunge) başlar. **Sonrasını component yönetir — sen karışma.**
- Bitiş otomatik: süre dolarsa yaratık eşyanın konumunda belirir; eşya kırılırsa yaratık uzak bir nav noktasına KAÇAR. İstersen `ServerEndPossession()` ile erken bitirebilirsin.
- Temas hasarının instigator'ı yaratığın controller'ı = "yaratık saldırısı" sayılır, dost ateşi faturasına GİRMEZ. Bunu bozma.
- Karar mantığı örnekleri (senin alanın): canı azalınca saklanmak için possess, oyuncu yaklaşınca pusu, Weakened olunca kaçış aracı... Karar tamamen sende; component sadece uygular.

---

## 5. Yeni Yaratık / Davranış Eklerken İzlenecek Yol

1. **Sadece parametre farkıysa** (daha iyi kulak, kör, hızlı): yeni BP + mevcut `ACreatureAIController`,
   UPROPERTY değerlerini değiştir. C++ gerekmez.
2. **Davranış mantığı farklıysa** (korkak, tuzakçı, possession'cı): `ACreatureAIController`'dan türet
   veya mevcut FSM'e yeni state ekle. Kurallara uy:
   - Tick başındaki koruma sırası korunur: `HasAuthority` → `IsBanished` → `IsStunned` (hareketi durdur + çık) → `IsPossessing` (çık).
   - Hız değişimi `SetChasing` üzerinden; saldırı `PerformAttack` üzerinden.
   - Hareket UE navigasyonuyla (`MoveToLocation`/`MoveToActor`) — sahnede NavMesh şart.
3. **Gövdeye yeni yetenek gerekiyorsa** (örn. "uzaktan eşya fırlatma"): gövde API'sine `PerformAttack`
   deseninde bir "uygula" fonksiyonu eklenir (karar sende, uygulama gövdede). Bu, ortak dosyaya
   dokunmak demek — proje sahibiyle koordine et.
4. Yeni pawn tipinin oyuncular tarafından GÖRÜLMESİ değil, yaratığın GÖRMESİ önemliyse bir şey yapmana
   gerek yok; ama yaratığın görmesi gereken YENİ bir actor tipi eklersen ona
   `UAIPerceptionStimuliSourceComponent` ile sight kaydı ekletmen gerekir (bkz. §7, 5.8 tuzağı).

---

## 6. Gürültü Motoru (İşitmenin Beslendiği Yer)

- Tüm sesler `UParanormalNoiseEmitter::EmitNoise(WorldContext, Source, Location, Loudness, NoiseInstigator, MaxRange=0)`
  kapısından geçer. Yalnızca SUNUCUDA işler (client çağrısı sessizce yok sayılır).
- `Loudness` dinleyicinin `HearingRange`'inin çarpanıdır: 1.0 normal, 0.3 sessiz (drop), 5.0 "tüm ev duydu" (ritüel).
- Mevcut kaynaklar: sprint ayak sesi, eşya düşürme, fırlatma çarpması, prop kırılması, ritüel kabul, possessed lunge.
- Yaratığın kendi eylemlerine ses eklemek istersen (kükreme ile diğer yaratıkları çağırma vb.) aynı kapıyı kullan.

---

## 7. Bilinen Tuzaklar / Uyarılar (yaşandı, vakit kaybetme)

- **UE 5.8 görüş regresyonu (ÇÖZÜLDÜ ama bil):** 5.8'de pawn'lar otomatik sight kaynağı OLMUYOR.
  Oyuncu karakterine `UAIPerceptionStimuliSourceComponent` eklendi (açık kayıt) ve controller
  BeginPlay'de `ConfigureSense` sonrası `RequestStimuliListenerUpdate()` çağırıyor. **Runtime'da sense
  config değiştirirsen bu çağrıyı YAPMAZSAN değişiklik sessizce askıda kalır.**
- **Sahneye İKİ yaratık koyma (test ederken):** `GetAllActorsOfClass(...)[0]` desenli debug'lar görünmeyen
  index-0 yaratığını seçer, "çalışmıyor" sanılır. 2026-07-26'da possession bu yüzden bozuk sanıldı.
- **Mükerrer BP'ler:** canlı BP'ler `Content/Blueprints/anlık/` altında (`BP_Creature`, `BP_DestructibleProp`).
  Kökündekiler eski kopya — kullanma (temizlenecek).
- **Geçici teşhis mesajları:** `CreatureAIController` / `ParanormalCreature` / `PossessableComponent`'te
  `GEÇİCİ TEŞHİS` yorumlu ekran mesajları var (görüş/ses/saldırı/possession akışını gösterir). Test için
  faydalı; editör kurulum turu bitince topluca silinecek — kalıcı kod ekleme onların üstüne.
- **Possessable prop'larda mesh Mobility=Movable olmalı** (yoksa `SetSimulatePhysics` sessizce başarısız olur, eşya uçmaz); collision `PhysicsActor` önerilir.
- **Editör açıkken tam derleme yapılamaz** (Live Coding üye eklemeyi engeller). Editörü kapat, derle, aç.
  "Modules built with a different engine version" sorarsa → Yes (zararsız).
- Projeyi **yalnızca UE 5.8** ile aç (5.7 modül uyumsuzluğu verir).

---

## 8. Test Ortamı

- Test sahnesi: `Lvl_FirstPerson` — NavMesh, 4 PlayerStart, BP_Creature (SAHNEDE 1 ADET), test odası.
- Debug tuşları (MyParanormalCharacter BP'sinde): **K** = kendine 150 hasar (ölüm testi),
  **L** = MissionPhase Completed (fatura testi, sadece sunucu penceresi), **P** = en yakın possessable'ı
  possess ettir (GEÇİCİ — senin kalıcı tetiklemen gelince kalkacak).
- Multiplayer test: PIE'de 2+ oyuncu, "Play As Listen Server". AI yalnızca sunucu penceresinde koşar.
- Yaratık BP'si: `Content/Blueprints/anlık/BP_Creature` (mesh: `hayalet_UE5_yenilenmis`; 2026-08-01'den beri GhostAnimComp prosedürel animasyon). `InitialCreatureState`
  test sahnesinde Weakened (attack-only banish testi bozulmasın); ritüel testi için instance'da Empowered yap.

## 9. Derleme

```
& "C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat" ParanormalCleanersEditor Win64 Development -Project="<proje yolu>\ParanormalCleaners.uproject" -WaitMutex
```
(Editör kapalıyken. Git: LFS kurulu olmalı — `git lfs install` — ve repo `git clone` ile alınır.)

---

## 10. Sana Açık İş Listesi (öncelik sırası önerisi)

1. ~~**Possession tetikleme kararı**~~ ✅ KOD YAPILDI (2026-07-31): pusu (ses duyunca zar +
   cooldown'la eşyaya girme) + Weakened kaçış saklanması `CreatureAIController`'da;
   `bUsePossessionTactic` bayrağıyla BP'den açılır (vars. kapalı). Editör testi bekliyor —
   bkz. `YARATIK_AI_DEGISIKLIK_NOTU.txt`. Test geçince P debug tuşu BP'den silinecek.
2. **Yaratık davranış profilleri:** kütüphane yaratığı (kör + keskin kulak: düşük Sight, yüksek Hearing)
   ve gemi yaratığı (normal görüş, hasar almaz ama stunlanabilir — kalıcı Empowered) BP değerleriyle.
3. **Güç durumuna göre huy değişimi:** `OnCreatureStateChanged`'e bağlanıp Weakened'ken farklı davranış
   (kaçma/saklanma/possession'a sığınma?) — tasarımla koordine.
4. İleride: davranış çeşitliliği artınca FSM → StateTree geçişi (gövde değişmez).
