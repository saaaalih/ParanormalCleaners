# Can Barı (Oyuncu HUD) — Değişiklik Günlüğü

> Tarih: 2026-08-01 · Derleme: ✅ ParanormalCleanersEditor Win64 Development (0 hata)
> Konu: Oyuncu karakteri için minimalist, event-driven can barı GUI'si (UMG, koddan kurulan)
> **v2 (aynı gün): bar sağ üst köşeye taşındı + görsel rötuş — bkz. §7**
> **v3 (aynı gün): boyut büyütme (okunurluk) — bkz. §8**
> **v4 (aynı gün): enerji (stamina) şeridi eklendi — detay AYRI notta: ENERJI_SISTEMI_DEGISIKLIK_NOTU.md**
> **v5 (2026-08-22): ekran ortasına nişangâh (beyaz nokta) — bkz. §9**

---

## 1. Ne yapıldı (özet)

Oyuncunun canını ekrana yansıtan **ince şerit** biçiminde bir can barı eklendi:

- **Tamamen C++/koddan kurulan UMG widget** — WBP oluşturmak/atamak ZORUNLU DEĞİL, editörü açıp
  Play'e basınca bar çalışır. (Proje deseni: yaratık tarafındaki koddan kurulan UI ile aynı yaklaşım.)
- **Event-driven:** Tick YOK. Bar yalnızca `UHealthComponent::OnHealthChanged` delegate'i
  tetiklendiğinde güncellenir. Yumuşak dolum geçişi Slate'in yerleşik `EnableFillAnimation`'ı ile
  sağlanır (bizim kodumuz kare başına hiçbir iş yapmaz).
- **Minimalist tasarım:** 220×5 px hap biçimli (yuvarlatılmış) şerit, ekranın **alt-ortasında**,
  alttan 36 px yukarıda. Silik koyu zemin (%35 opak) + kırık beyaz dolum. Crosshair'den ve görüş
  alanından uzak; ekranı işgal etmez.
- **Eşik renkleri (event anında değişir):** can > %60 → kırık beyaz · %30–%60 → kehribar ·
  < %30 → kan kırmızısı.
- **Multiplayer-doğru:** bar YALNIZCA pawn'ı yerel kontrol eden makinede yaratılır (UI kişiseldir);
  dedicated server ve diğer client'larda hiç doğmaz. Can değeri zaten replike
  (`ReplicatedUsing=OnRep_Health` → `OnHealthChanged` her makinede tetiklenir), bar client'ta da doğru akar.

---

## 2. Yeni dosyalar

### `Source/ParanormalCleaners/PlayerHealthBarWidget.h/.cpp` — `UPlayerHealthBarWidget : UUserWidget`

| Üye | Görev |
|---|---|
| `InitializeHealthBar(UHealthComponent*)` | Barı can kaynağına bağlar + mevcut değerle ilk boyama. Tekrar çağrılırsa eski bağı çözer (respawn güvenli). BlueprintCallable. |
| `RebuildWidget()` override | Görsel ağacı koddan kurar: `CanvasPanel(root) > SizeBox(220×5) > ProgressBar`. Anchor (0.5, 1.0) = alt-orta. Stil: `FSlateRoundedBoxBrush` (hap görünüm) + `EnableFillAnimation`. |
| `NativeDestruct()` override | `OnHealthChanged` bağını çözer (ölü widget'a event sızmaz). |
| `HandleHealthChanged(...)` | Delegate'e bağlanan TEK güncelleme noktası → `RefreshBar`. |
| `RefreshBar(float, float)` | `SetPercent` + eşik rengi (`SetFillColorAndOpacity`). |

**Ayarlanabilir UPROPERTY'ler** (BP alt sınıfı Details'ten ezebilir — C++'a dokunmadan görünüm değişir):
`BarWidth=220`, `BarHeight=5`, `BottomMargin=36`, `HealthyColor`, `WarningColor`, `CriticalColor`,
`BackgroundColor`, `WarningThreshold=0.6`, `CriticalThreshold=0.3`.

---

## 3. Güncellenen dosyalar

### `ParanormalCharacter.h/.cpp`

| Eklenen | Görev |
|---|---|
| `TSubclassOf<UPlayerHealthBarWidget> HealthBarWidgetClass` (UPROPERTY, EditDefaultsOnly, "UI") | Basılacak bar sınıfı. Constructor'da varsayılan = `UPlayerHealthBarWidget::StaticClass()`. Tasarımcı BP türetip buraya atayarak görünümü değiştirir. |
| `UPlayerHealthBarWidget* HealthBarWidget` (Transient) | Yaşayan instance; yalnızca yerel oyuncunun makinesinde dolu. |
| `CreateHealthBarWidget()` | Bar üretimi: çift-kurulum korumalı, `PC->IsLocalController()` şartlı, `AddToViewport(0)` + `InitializeHealthBar(HealthComp)`. ZOrder 0 → gelecek görev/fatura UI'ları üstüne binebilir. |
| `RemoveHealthBarWidget()` | `RemoveFromParent` + null'lama. |
| `BeginPlay()` (değişti) | Sonuna `CreateHealthBarWidget()` eklendi (IsLocallyControlled zaten sağlanmışsa anında kurar). |
| `PawnClientRestart()` override (YENİ) | Client'ta possession, BeginPlay'den SONRA gelebilir → BeginPlay'de bar kurulamaz. Possession tamamlanınca burası garanti kurar. ⚠ Bu, projede daha önce AI controller'da da düşülen **possess/BeginPlay sıralama tuzağının** UI tarafı. |
| `HandleDeath()` (değişti) | Başına `RemoveHealthBarWidget()` eklendi — ceset 15 sn sahnede kalıyor, boş bar o süre ekranda asılı kalmasın. Respawn'daki YENİ pawn kendi barını sıfırdan kurar (akış: GameMode `RestartPlayer` → yeni pawn → `PawnClientRestart`/`BeginPlay` → bar). |
| `EndPlay()` override (YENİ) | Güvenlik ağı: pawn her ne sebeple kalkarsa kalksın (level geçişi, lifespan, Destroy) bar öksüz kalmaz. |

### `ParanormalCleaners.Build.cs`
- `PrivateDependencyModuleNames` += **`UMG`, `Slate`, `SlateCore`** (UMG widget sınıfları + koddan
  stil kurulumu `FProgressBarStyle`/`FSlateRoundedBoxBrush` için).

---

## 4. Veri akışı (kim kimi tetikler)

```
Hasar/İyileşme (sunucu)
  → UHealthComponent::Health değişir (Replicated)
      → sunucuda doğrudan / client'ta OnRep_Health
          → OnHealthChanged delegate'i (TÜM makinelerde)
              ├→ AParanormalCharacter::HandleHealthChanged → BP kancası OnHealthChanged (eski yol, korunuyor)
              └→ UPlayerHealthBarWidget::HandleHealthChanged → RefreshBar (YENİ — yalnızca yerel oyuncuda var)
```

- Tick yok; can değişmeyen karede UI'a sıfır dokunuş.
- Widget delegate'e **kendisi** bağlanır ve `NativeDestruct`'ta **kendisi** çözer; karakter yalnızca
  üretim/söküm yaşam döngüsünü yönetir.

## 5. Editörde yapılacak (tek madde) ⚠

**Eski `WBP_HealthBar` çift bar yapmasın:** `Content/Blueprints/anlık/WBP_HealthBar.uasset` eski
placeholder bar. `MyParanormalCharacter` BP'sinde (muhtemelen BeginPlay ya da `OnHealthChanged`
event'inde) **Create Widget + Add to Viewport düğümleri varsa SİL** — yoksa ekranda iki bar görünür.
`WBP_HealthBar` asset'ini silmeden önce Reference Viewer'a bak (proje kuralı). C++ bar hiçbir BP
düğümüne ihtiyaç duymaz.

Test önerisi: mevcut **K debug tuşu** (Apply Damage 150) ölüm+bar sökülmesini; daha küçük hasar
değeriyle eşik renklerini (kehribar/kırmızı) test eder.

## 6. Gelecek genişletme rehberi (stamina/mana buraya bakar)

- **Yeni bar eklemek için desen:** `UPlayerHealthBarWidget`'ı kopyalamak YERİNE genelleştir —
  ya (a) `BottomMargin`'i farklı verip ikinci bir widget bas (hızlı yol), ya da (b) tek bir
  `PlayerHUDWidget` yapıp can/stamina şeritlerini onun içinde dikey diz (temiz yol; ikiden fazla
  bar olacaksa bunu seç, karakterdeki üretim kancası TEK widget'a iner).
- Stamina için `HealthComponent` deseni birebir kopyalanabilir: değer + `ReplicatedUsing` +
  `OnXChanged` delegate → widget'ta `InitializeFromComponent` + `RemoveDynamic/AddDynamic`.
- Karakterdeki yaşam döngüsü kancaları (`CreateHealthBarWidget` çağrı noktaları: BeginPlay,
  PawnClientRestart, HandleDeath, EndPlay) yeni HUD öğeleri için de aynı yerlerdir.
- ZOrder rezervasyonu: **0 = alt katman HUD şeritleri**; görev listesi/fatura UI'ları 1+.

---

## 7. v2 — Sağ üst köşe + görsel rötuş (2026-08-01, aynı gün)

Yalnızca `PlayerHealthBarWidget.h/.cpp` değişti; karakter/Build.cs/veri akışı AYNI.

**Yerleşim:**
- Bar **alt-ortadan SAĞ ÜST köşeye** taşındı: anchor/alignment (1, 0), sağdan `RightMargin=28` px,
  üstten `TopMargin=26` px içeride. (`BottomMargin` property'si kaldırıldı → yerine
  `RightMargin` + `TopMargin`.)
- Yeni kök düzen: `CanvasPanel > HorizontalBox(BarRow) > [HealthText][SizeBox > ProgressBar]`.
  Sayı barın SOLUNDA — satır büyürse ekran içine doğru uzar, sağ kenar hizası bozulmaz.

**Görsel rötuş ("anlaşılır ve güzel"):**
- **Sayısal can göstergesi** (`HealthText`, UTextBlock): barın solunda güncel can değeri
  (`CeilToInt` — 0'dan büyük can asla "0" göstermez). Motor fontu Roboto **Bold 11pt** (yeni font
  asset'i gerekmez) + 1px gölge (açık zeminde okunurluk). Sayı, şeritle **aynı eşik rengini giyer**
  (beyaz/kehribar/kırmızı) — tek bakışta tutarlı bilgi. `bShowHealthNumber=false` ile kapatılabilir.
- **1px kontur çerçevesi:** zemin brush'ı artık `FSlateRoundedBoxBrush(bg, radius, OutlineColor, 1px)`
  — hafif beyaz kontur (%18 opak), açık zeminlerde bar kaybolmaz, köşede derli toplu durur.
- **Oran ayarı:** köşe düzenine uygun olarak şerit 220×5 → **180×6** (biraz kısa, tık kalın);
  zemin opaklığı 0.35 → **0.45** (boş kısım daha okunur).

**Yeni/değişen UPROPERTY'ler:** `RightMargin=28`, `TopMargin=26`, `bShowHealthNumber=true`,
`NumberFontSize=11`, `OutlineColor=(1,1,1,0.18)`; `BarWidth=180`, `BarHeight=6`,
`BackgroundColor` alpha 0.45. (~~`BottomMargin`~~ kaldırıldı.)

**Değişmeyenler:** event-driven model (Tick yok), delegate bağlama/çözme, karakter yaşam döngüsü
kancaları, multiplayer davranışı, eşik renk mantığı, WBP_HealthBar temizlik adımı (§5 hâlâ geçerli).

---

## 8. v3 — Boyut büyütme (2026-08-01, aynı gün)

Kullanıcı geri bildirimi: v2 boyutları gözle seçilmesi zor. YALNIZCA
`PlayerHealthBarWidget.h`'daki üç varsayılan değişti (mantık/yerleşim/akış aynı):

| Property | v2 | v3 |
|---|---|---|
| `BarWidth` | 180 | **260** |
| `BarHeight` | 6 | **10** |
| `NumberFontSize` | 11 | **16** |

Hap yarıçapı `BarHeight`'tan türediği için (BarHeight × 0.5) yuvarlak görünüm otomatik ölçeklendi;
kontur 1px kaldı. Konum (sağ üst, 28/26 px marj) değişmedi.

> Not: Bu değerler `EditDefaultsOnly` — ileride BP alt sınıfı yapılırsa oradan ince ayar
> C++'sız yapılabilir. Ders: HUD boyutları ilk turda gerçek oyun mesafesinde (PIE tam ekran)
> test edilmeli; 1080p+ ekranda 6px şerit fazla iddialı bir minimalizmmiş.

---

## 9. v5 — Nişangâh: ekranın ortasında beyaz nokta (2026-08-22)

**İstek:** "ekranın tam ortasına bir crosshair, beyaz bir nokta, görünecek şekilde".

**Nerede durur:** Yeni bir widget sınıfı AÇILMADI. Nişangâh, HUD'un zaten var olan
kök Canvas'ına ikinci bir çocuk olarak eklendi (`UPlayerHealthBarWidget::RebuildWidget`).
Sebep: bu widget pratikte "oyuncu HUD'u" ve yalnızca yerel kontrolcüde yaratılıyor —
nişangâhın yaşam döngüsü (doğ/öl/menüye dön) can barıyla birebir aynı olmalı.
İkinci bir widget + ikinci bir CreateWidget kancası bedava karmaşıklık olurdu.

> Not: sınıfın adı artık içeriğinden dar kalıyor (`PlayerHealthBarWidget` ama içinde
> can + enerji + nişangâh var). Yeniden adlandırma ayrı bir iş; BP alt sınıfı varsa
> onu da etkiler.

**Nasıl ortalanıyor:** `UCanvasPanelSlot` üzerinde anchor `(0.5, 0.5)` + alignment
`(0.5, 0.5)` + konum `(0, 0)`. Yani noktanın KENDİ merkezi viewport'un merkezine
oturur — her çözünürlükte, kenar boşluğu hesabı olmadan.

**Neden daire:** Ayrı doku (texture) eklemeden yuvarlak nokta için şeritlerdeki
`FSlateRoundedBoxBrush` deseni kullanıldı; köşe yarıçapı = çapın yarısı verilince
yuvarlatılmış kutu tam daireye dönüşür.

**Neden konturlu:** Saf beyaz nokta AÇIK zeminde (gökyüzü, açık duvar, sarı zemin)
kaybolur. `CrosshairOutlineColor` (%55 opak siyah, 1.5 px) her zeminde okunur kılıyor —
kullanıcının "görünecek şekilde" isteği asıl bununla karşılanıyor.

**Ayar düğmeleri** (`MyParanormalCharacter > HealthBarWidgetClass`'tan BP türetip
Details > Health Bar|Crosshair):

| Alan | Varsayılan | Ne yapar |
|---|---|---|
| `bShowCrosshair` | true | kapatılırsa nokta hiç kurulmaz |
| `CrosshairSize` | 10 px | noktanın çapı (sabit piksel, çözünürlükle büyümez) |
| `CrosshairColor` | beyaz (%95) | nokta rengi |
| `CrosshairOutlineColor` | siyah (%55) | kontur — açık zeminde okunurluk |
| `CrosshairOutlineThickness` | 1.5 px | 0 = konturu kapat |

**Maliyet:** Tick yok, delegate yok, event yok. Bir kez kurulur ve durur.
`HitTestInvisible` olduğu için fare/odak asla ona takılmaz.

**Derleme:** ✅ ParanormalCleanersEditor Win64 Development, 0 hata.
Yeni UPROPERTY eklendiği için Live Coding YETMEZ — editör kapatılıp tam derleme yapıldı
(bkz. bu tuzağın hikâyesi: 2026-08-22 oturumu).
