# Enerji (Stamina) Sistemi — Değişiklik Günlüğü

> Tarih: 2026-08-01 · Derleme: ✅ ParanormalCleanersEditor Win64 Development (0 hata)
> Konu: Sprint enerjisi — klasik stamina: koşarken azalır, biterse koşamazsın, dinlenince dolar.
> HUD: enerji düzeyi can barının altında açık mavi şerit (bkz. CAN_BARI_DEGISIKLIK_NOTU.md — bu, o widget'ın v4'üdür).

---

## 1. Tasarım kararları

- **`UHealthComponent`'in kardeşi:** enerji mantığı `UStaminaComponent`'te tek yerde
  (değer + replikasyon + delegate). Proje deseni birebir: sunucu-otoriter simülasyon,
  `ReplicatedUsing` + sunucuda elle broadcast, UI event-driven.
- **Histerezis (0 sınırı titremesin):** enerji 0'a inince `bExhausted` kilidi açılır; sprint,
  enerji `MinStaminaToSprint`'e (vars. 20) dolana kadar YENİDEN BAŞLATILAMAZ. Kilit olmasaydı
  0 sınırında "1 kare koş / 1 kare dur" titremesi olurdu.
- **Dolum gecikmesi (`RegenDelay` 1.2 sn):** shift'i pompalayarak bedava enerji kaçağını keser.
- **Harcama eşiği = ayak sesi eşiği:** sprint tuşu basılı ama duvara yaslanmış oyuncu ses de
  üretmez, enerji de yakmaz (`Velocity > WalkSpeed`, karakter Tick'indeki mevcut koşulun aynısı).
- **UI'da Tick yok:** şerit yalnızca `OnStaminaChanged` event'iyle güncellenir. Sunucuda değer
  değiştikçe broadcast; client'ta her net güncellemesinde OnRep → broadcast. Ara boşlukları
  Slate'in `EnableFillAnimation`'ı yumuşatır.

## 2. Yeni dosyalar — `StaminaComponent.h/.cpp` (`UStaminaComponent`)

| Üye | Görev |
|---|---|
| `MaxStamina=100`, `Stamina` (ReplicatedUsing=OnRep_Stamina) | Değer + replikasyon |
| `bExhausted` (ReplicatedUsing=OnRep_Exhausted) | Tükenme kilidi (histerezis); UI "kilitli" rengi + client ön kontrolü bunu okur |
| `SprintDrainPerSecond=18` | ~5.5 sn kesintisiz sprint bütçesi |
| `RegenPerSecond=14`, `RegenDelay=1.2` | Dolum hızı + son harcamadan sonra bekleme |
| `MinStaminaToSprint=20` | Kilidin açılma tabanı |
| `OnStaminaChanged` (tüm makineler) | UI kanalı — can sistemindeki `OnHealthChanged`'in ikizi |
| `OnStaminaDepleted` (YALNIZCA sunucu) | Politika kancası: karakter buna bağlanıp sprinti keser (component karar VERMEZ, actor verir — HealthComponent/OnDeath deseni) |
| `SetDraining(bool)` | Karakter sunucu Tick'inden "şu an gerçekten koşuyor" bilgisini besler |
| `CanSprint()` | `!bExhausted && Stamina > 0` — client ön kontrolü ve sunucu doğrulaması AYNI kuralı okur |
| `TickComponent` | YALNIZCA sunucuda (client'ta BeginPlay'de tick kapatılır): harcama/dolum + kilit yönetimi + değer DEĞİŞTİYSE broadcast |

Ayarlar `EditAnywhere` — BP'de Components > StaminaComp > Details'ten oynanabilir.

## 3. Güncellenen dosyalar

### `ParanormalCharacter.h/.cpp`
| Değişiklik | Görev |
|---|---|
| `StaminaComp` (CreateDefaultSubobject) | Component karaktere takıldı |
| `BeginPlay` | Sunucuda `OnStaminaDepleted` → `HandleStaminaDepleted` bağı |
| `Tick` | (1) Sunucu: `SetDraining(sprint && hareket)` beslemesi; (2) owning client: enerji 0 görünce hızını BEKLEMEDEN düşürür (ping gizleme — otorite yine sunucu) |
| `StartSprint` | Yerel ön kontrol: `CanSprint()` false ise tuş hiç işlemez |
| `ServerSetSprinting_Implementation` | Sunucu doğrulaması: enerjisiz sprint isteği düşer (hile/desync koruması) |
| `HandleStaminaDepleted` (YENİ) | Otoriter kesiş: `SetSprinting(false)` → replike `bIsSprinting` tüm makineleri senkronlar |
| `CreateHealthBarWidget` | Widget'a `InitializeStaminaBar(StaminaComp)` çağrısı eklendi |

### `PlayerHealthBarWidget.h/.cpp` (v4)
- Kök düzen değişti: `CanvasPanel > VerticalBox(HUDRows) > [can satırı] + [enerji şeridi]`.
  Köşe hizalaması artık sütun üzerinden; **yeni HUD şeritleri de HUDRows'a eklenir.**
- Enerji şeridi: can şeridiyle AYNI genişlik (260), **daha ince (6 px)**, 5 px altında,
  SAĞA yaslı (sağ kenarlar hizalı → ikili tek panel gibi okunur). Aynı hap stil + 1px kontur.
- Yeni API: `InitializeStaminaBar(UStaminaComponent*)` — can tarafıyla aynı sözleşme
  (bağlan/çöz, ilk boyama, `NativeDestruct`'ta temizlik).
- **Renk dili:** normal = açık mavi `(0.45, 0.78, 1.0)`; `bExhausted` kilidi sürerken soluk
  gri-mavi — "şu an koşamazsın" bilgisini renk verir, ek ikon gerekmez.
- Yeni UPROPERTY'ler: `StaminaBarHeight=6`, `StaminaBarSpacing=5`, `StaminaColor`,
  `StaminaExhaustedColor`.

## 4. Veri akışı

```
Shift basılı + hareket (sunucu Tick tespiti)
  → StaminaComp->SetDraining(true) → TickComponent: Stamina azalır (yalnızca sunucu)
      → değer değişti → OnStaminaChanged (sunucu) / replikasyon → OnRep → OnStaminaChanged (client)
          → UPlayerHealthBarWidget::HandleStaminaChanged → RefreshStaminaBar (yalnızca yerel oyuncuda)
  → Stamina 0: bExhausted=true → OnStaminaDepleted (sunucu) → karakter SetSprinting(false)
      → bIsSprinting replike → herkes yürüme hızına döner
  → sprint yok + RegenDelay geçti → dolum → MinStaminaToSprint'te kilit açılır → şerit maviye döner
```

## 5. Editörde yapılacak

**YOK.** Sistem tamamen C++; editörü aç, Play'e bas. (Can barındaki eski WBP temizliği adımı
hâlâ geçerliyse o ayrı — bkz. CAN_BARI_DEGISIKLIK_NOTU.md §5.)

Test: Shift'le koş → mavi şerit ~5.5 sn'de boşalır, karakter kendiliğinden yürümeye düşer, şerit
gri-maviye döner; ~1.2 sn sonra dolum başlar, 20'ye gelince renk açık maviye döner ve sprint yeniden açılır.

## 6. Gelecek genişletme

- Mana/başka kaynak: `StaminaComponent`'i şablon al (değer+delegate+histerezis hazır);
  widget'ta `HUDRows`'a yeni şerit satırı ekle (renk property'si + Initialize çifti).
- Yorgunluk kozmetiği (nefes sesi, kamera sallanması): `OnStaminaDepleted`/`bExhausted`
  BP'den `OnStaminaChanged`'e bağlanarak C++'sız eklenebilir (delegate'ler BlueprintAssignable).
- Sprint dışı tüketiciler (zıplama maliyeti vb.): component'e `Consume(float)` eklemek yeter —
  harcama yolu zaten tek noktada.
