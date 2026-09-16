# Blender -> UE export boru hattı (karakter)

Arkadaşının `.blend` dosyasından UE'ye gidecek FBX'leri **elle değil bu script'lerle** al.
Blender'ın export penceresinde yapılan hataların hepsi burada kapatıldı.

## Çalıştırma

```bash
BLENDER="/c/Program Files (x86)/Steam/steamapps/common/Blender/blender.exe"
KAYNAK="C:/Users/fuate/OneDrive/Masaüstü/karakter2/karakter_v2.blend"
HEDEF="C:/Users/fuate/OneDrive/Masaüstü/UE_Export_v2"

"$BLENDER" -b "$KAYNAK" --python export_govde.py  -- "$HEDEF/SK_Karakter_Govde.fbx"
"$BLENDER" -b "$KAYNAK" --python export_kafalar.py -- "$HEDEF"
```

`-b` = arka plan (GUI açılmaz). Blender dosyayı **kaydetmez**, kaynak `.blend` bozulmaz.

## Neden script — elle export'ta yaşanan üç hata

### 1. `hide_viewport` yüzünden iskelet export'a girmiyor  ← en sinsisi

`Karakter_Iskelet` kaynak dosyada **monitör ikonu kapalı** (`hide_viewport = True`).
Blender'da gizli obje **seçilemez**: `select_set(True)` hata vermez, sessizce hiçbir şey
yapmaz. "Selected Objects" ile export edince armature dosyaya hiç yazılmaz.

Sonuç kurnazca: mesh'ler yine de düzgün görünen bir karakter oluşturur, çünkü parent
export edilmeyince çocuklar **yerel** transform'larıyla yazılır ve armature-yerel uzay
zaten karakter uzayıdır. Yani dosya "çalışıyor gibi" durur ama Skeletal Mesh değildir:
kafa soketi yok, `HoldSocket` yok, animasyon yok.

Script her seçimden sonra `assert arm.select_get()` ile bunu doğruluyor.

### 2. Subdivision modifier export'ta pişiyor

Kaynak kafesler ufak (el/ayak 262 vertex) ama üstlerinde SUBSURF var (gövde lvl 1,
uzuvlar lvl 2). "Apply Modifiers" açık export **158.910 üçgen** üretti.
Script seviyeleri oyun bütçesine çekiyor: gövde 0, uzuvlar 1, soketler 0 → **40.284 üçgen**.

Ayrıca: shape key'i olan mesh'e (`Karakter_Govde`, `GobekSallan_*`) modifier
uygulanırsa **shape key'ler kaybolur**. Script gövdenin subsurf'ünü tamamen kaldırıyor
(lvl 0 zaten kimlik), diğerlerini ayrı ayrı pişiriyor.

### 3. Armature dünya orijininde değil

Kaynak sahnede `Karakter_Iskelet` **x = 3.5**'te duruyor (kafalar da 8.3 / 9.9'da).
Armature export'a dahil edilince bu ofset kök kemiğe geçer ve karakter UE'de
350 cm yana kayar. Script export'tan önce her kökü orijine taşıyor.

### 4. En üst düğümün geometrisi import edilmiyor

Kafalarda hiyerarşinin tepesi `Kafa_X_Fis` (fişin kendisi) idi. Interchange en üst
düğümü **sahne kökü** sayıyor ve mesh'ini içeri almıyor — üç kafanın da fişi kayboldu
(`character.md` §5.2'de v1'de Pompa ve TV için yaşanmıştı, sebebi buymuş).
Diğer bütün parçalar sorunsuz geldiği için gözden kaçması kolay.

Çözüm: script her kafaya `Kafa_X_Kok` adında **boş bir kök** ekliyor ve `Fis`'i onun
çocuğu yapıyor. Kaybolan tek şey boş obje oluyor, geometri tam geliyor.
Aynı sebeple gövdede sorun yok — orada tepe zaten `Karakter_Iskelet` (armature).

## Export ayarları ve gerekçeleri

| Ayar | Değer | Neden |
|---|---|---|
| `apply_scale_options` | `FBX_SCALE_UNITS` | Ölçek FBX'in `UnitScaleFactor`'ına yazılır, **kök kemiğe ×100 olarak binmez**. `character.md` §0'daki "kafa 100 kat büyük" belasının kaynağı buydu. |
| `add_leaf_bones` | `False` | UE sahte `_end` kemikleri istemiyor |
| `use_mesh_modifiers` | `True` | TV gövdesindeki BEVEL pişsin diye (gövdede zaten modifier bırakılmıyor) |
| `mesh_smooth_type` | `FACE` | UE smoothing group bekliyor |
| `primary/secondary_bone_axis` | `Y` / `X` | Blender varsayılanı — eski boru hattıyla **aynı**, ölçülmüş eksenler geçerli kalsın |
| `axis_forward/up` | `-Z` / `Y` | Blender varsayılanı, eskisiyle aynı |
| `bake_anim_simplify_factor` | `1.0` | **0 yapma.** 0'da sabit kanallar da yazılır, kafanın 13 parçasının hepsi "animasyonlu" görünür ve UE hepsini skeletal yapar. 1.0 sadece gerçekten hareket edenleri bırakır (anahtarları seyreltmiyor — ölçüldü: 120 kare, 120 anahtar). |
| `bake_anim` (gövde) | `False` | Gövdede animasyon yok |

## Doğrulama

Export'tan sonra dosyayı geri okuyup kontrol et — gövdede beklenen:

- `armatures: ['Karakter_Iskelet']`, 8 kemik: `Kok / Govde / Gogus / KafaSoketi / Kol_L / Kol_R / Bacak_L / Bacak_R`
- `Karakter_Govde`: 7 vertex group + `Basis, GobekSallan_Asagi, GobekSallan_Yana`
- kalan 11 parça: `parent_type=BONE`, doğru `parent_bone`
- toplam 40.284 üçgen, boy 117,5 cm

Kafalarda beklenen animasyonlu obje sayısı: Fanus 1 (`YuzmePivot`), Pompa 2
(`SapPivot`, `TakmaGozBebek`), TV 2 (`DijitalGoz_Sag/Sol`).
