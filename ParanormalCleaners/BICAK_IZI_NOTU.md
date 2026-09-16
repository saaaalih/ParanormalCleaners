# Bıçak izi (NS_KnifeTrail) — iz neden silinmiyordu

> Fırlatılan hançerin arkasında kalan beyaz iz **hiç kaybolmuyordu**, sonsuza kadar
> havada asılı kalıyordu. Sebep C++ tarafında değil, Niagara asset'indeydi.
> Tarih: 2026-08-31 · UE 5.8 · Derleme: gerekmedi (sadece asset)

---

## Teşhis

Önce kod elendi — `UThrowableComponent` doğru çalışıyordu:

| kontrol | sonuç |
|---|---|
| `bSpawnTrailOnThrow` | `true` |
| `TrailEffect` | `NS_KnifeTrail` |
| `bStickOnHit` | `true` → çarpınca `ActiveTrailComponent->Deactivate()` **çalışıyor** |
| `SpawnSystemAttached(..., bAutoDestroy=true)` | doğru |

`Deactivate()` yeni parçacık üretimini durduruyor, `bAutoDestroy` da var olanlar
söndükten sonra component'i temizliyor. Yani mantık kusursuz — **ama parçacıklar hiç
sönmüyordu.**

Asıl sebep emitter'da:

```
NS_KnifeTrail
└── emitter "CompletelyEmpty"  (Ribbon renderer)
    ├── ParticleSpawnScript  : InitializeParticle  (Lifetime = 0.3 sn)
    └── ParticleUpdateScript : BOŞ                      ← sorun burada
```

**`ParticleUpdateScript` tamamen boştu.** Niagara'da parçacığın yaşını işleyip ömrü
dolanı öldüren şey `ParticleState` modülüdür ve o **Particle Update** yığınında durur.
Modül yoksa `Lifetime` alanı yazılır ama **kimse okumaz** — parçacık hiç ölmez.

> **Genel ders:** Niagara'da `Lifetime` tek başına hiçbir şey yapmaz. Ömrü uygulayan
> `ParticleState` modülüdür. "Lifetime ayarlı ama efekt kaybolmuyor" görürsen önce
> Particle Update yığınına bak.

## Düzeltme

1. `ParticleState` modülü Particle Update yığınına eklendi
   (`/Niagara/Modules/Update/Lifetime/ParticleState.ParticleState`).
   `Kill Particles When Lifetime Has Elapsed` varsayılan olarak açık geliyor.
2. Ömür **0.3 → 1.2 sn**. Gerekçe: 0.3 sn uçuşta çok kısa bir şerit bırakıyordu;
   1.2 sn'de bıçak hızlı olduğu için uçuşta hâlâ uzun bir iz var, saplandıktan sonra
   iz **kuyruktan başa doğru ~1.2 saniyede siliniyor** — istenen "yavaş yavaş kaybolma".

Derleme durumu düzeltmeden sonra: `UpToDate`, 0 hata, 0 uyarı, yığında sorun yok.
Kaydedildi: 2026-08-31 16:44.

## Ayar

Tek sayı: `InitializeParticle > Lifetime`. Uzun/kısa gelirse buradan oynatılır,
kod derlemesi gerekmez. Daha yumuşak bir sönme istenirse Particle Update'e
`ScaleColor` (`/Niagara/Modules/Update/Color/ScaleColor.ScaleColor`) eklenip alfa
ömür boyunca azaltılabilir — şu an yok, iz kuyruktan erimeyle kayboluyor.
