// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "PlayerHeadTypes.generated.h"

class UStaticMesh;
class USkeletalMesh;
class UAnimSequence;
class UTexture2D;

// Karakterin gövdesi SABİT, kafası değişkendir. Kafa modelleri (kafa_tv / kafa_pompa /
// kafa_fanus) Blender'da ARMATURE'SÜZ tasarlandı: iskelet yok, ama parçaların ÜZERİNDE
// obje seviyesinde keyframe animasyonu var (balık yüzüyor, pompa sapı sallanıyor,
// TV gözleri kayıp kırpıyor). UE bu tür animasyonu iskeletsiz içeri alamaz — bu yüzden
// hareket, projenin mevcut deseniyle (bkz. UGhostAnimationComponent) PROSEDÜREL olarak
// koddan yeniden üretilir. Aşağıdaki tipler o hareketin tarifidir.
//
// Genlik/frekans değerleri FBX eğrilerinden ÖLÇÜLEREK varsayılan yapıldı; tasarımcı
// DataAsset'ten gözle ayarlayabilir.

UENUM(BlueprintType)
enum class EHeadPartMotion : uint8
{
	// Parça sabit durur (kafanın gövdesi, ekran, halka vb.)
	None UMETA(DisplayName = "Sabit"),

	// Eksen etrafında SÜREKLİ dönüş — Amplitude derece/SANİYE olarak okunur.
	// Ölçüm: fanus balığı Z ekseninde 10.38 sn'de 360 derece = 34.7 derece/sn
	Spin UMETA(DisplayName = "Sürekli dönüş"),

	// Sinüs salınımlı DÖNÜŞ — Amplitude derece cinsinden tepe genliktir.
	// Ölçüm: pompa sapı X'te +-6, Y'de +-4 derece
	Wobble UMETA(DisplayName = "Salınım (dönüş)"),

	// Sinüs salınımlı KONUM kayması — Amplitude cm cinsinden tepe genliktir.
	// Ölçüm: TV gözleri X'te +-5 cm gezinir, pompa göz bebeği X/Z'de titrer
	Drift UMETA(DisplayName = "Salınım (konum)"),

	// Periyodik ÖLÇEK ezilmesi = göz kırpma. Ölçüm: TV gözlerinin Z ölçeği
	// 0.06'dan 0.004'e iniyor (oran ~0.07) ve geri açılıyor
	Blink UMETA(DisplayName = "Göz kırpma")
};

// Kafanın TEK bir parçası. Kafa FBX'i editöre "Combine Meshes = KAPALI" ile alınır;
// her Blender objesi ayrı bir Static Mesh olur ve (Transform Vertex to Absolute açık
// olduğu için) kendi yerinde durur. Böylece parçalar kimlik transform'uyla üst üste
// eklendiğinde kafa kendiliğinden birleşir; hareket bunun ÜSTÜNE delta olarak biner.
USTRUCT(BlueprintType)
struct FHeadPartDefinition
{
	GENERATED_BODY()

	// Parçanın mesh'i (ör. SM_Kafa_Fanus_YuzmePivot)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Head Part")
	TSoftObjectPtr<UStaticMesh> PartMesh;

	// Hareket tipi; None ise parça hiç tick edilmez (sabit parçalar bedavadır)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Head Part")
	EHeadPartMotion Motion = EHeadPartMotion::None;

	// Anlamı Motion'a göre değişir: Spin = derece/sn, Wobble = derece, Drift = cm.
	// Eksen başına ayrı verilir; sıfır bırakılan eksen hiç oynamaz.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Head Part")
	FVector Amplitude = FVector::ZeroVector;

	// Salınım frekansı (Hz). Spin'de kullanılmaz.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Head Part", meta = (ClampMin = "0.0"))
	float Frequency = 1.f;

	// Hareketin MERKEZİ, kafanın orijinine göre (cm). Parçalar editöre
	// "Transform Vertex to Absolute" ile girdiği için her parçanın component orijini
	// kafanın merkezidir — pivot verilmezse sap/balık/göz kendi ekseninde değil kafanın
	// merkezinde döner. Buraya parçanın gerçek dönme noktası yazılır (ör. pompa sapının
	// mafsalı, TV gözünün merkezi). Drift (konum kayması) bundan etkilenmez.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Head Part")
	FVector PivotOffset = FVector::ZeroVector;

	// Faz kaydırması (0..1 = tam tur). Aynı hareketi paylaşan iki parçanın (sağ/sol göz)
	// senkron oynamasını istemiyorsan birine 0.5 ver.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Head Part", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float PhaseOffset = 0.f;

	// --- Blink'e özel ---

	// İki kırpma arasındaki süre (sn)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Head Part|Blink", meta = (ClampMin = "0.1"))
	float BlinkInterval = 3.2f;

	// Tek kırpmanın kapanıp açılma süresi (sn)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Head Part|Blink", meta = (ClampMin = "0.01"))
	float BlinkDuration = 0.14f;

	// Kırpmanın en kapalı anındaki ölçek. Ölçüm: TV gözünde Z 0.06 -> 0.004 (oran 0.07)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Head Part|Blink")
	FVector BlinkScale = FVector(1.f, 1.f, 0.07f);
};

// Kafanın KENDİ İSKELETİ olan parçası. Interchange, animasyonlu bir boş (Null) objenin
// altındaki mesh'leri kemik hiyerarşisine çevirip skeletal mesh üretiyor — fanustaki
// balık (göz + kuyruk dahil) ve pompadaki sap böyle geliyor. Bunlar prosedürel olarak
// sürülmez: varsa arkadaşının ÇİZDİĞİ animasyon doğrudan oynatılır, yoksa sabit durur.
USTRUCT(BlueprintType)
struct FHeadSkeletalPart
{
	GENERATED_BODY()

	// Parçanın skeletal mesh'i (ör. Kafa_Fanus_Balik)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Head Part")
	TSoftObjectPtr<USkeletalMesh> PartMesh;

	// Oynatılacak animasyon. Boş bırakılırsa parça hareketsiz durur.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Head Part")
	TSoftObjectPtr<UAnimSequence> PartAnimation;

	// Animasyon döngüye alınsın mı
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Head Part")
	bool bLoop = true;
};

// Kişiselleştirme ekranında seçilebilen TEK bir kafa seçeneği.
USTRUCT(BlueprintType)
struct FHeadDefinition
{
	GENERATED_BODY()

	// Kaydetme/replikasyon anahtarı. Mesh yolu DEĞİL bu id saklanır — böylece asset
	// taşınsa/yeniden adlandırılsa oyuncunun kayıtlı seçimi bozulmaz.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Head")
	FName HeadId;

	// Menüde görünecek ad (ör. "Televizyon Kafa")
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Head")
	FText DisplayName;

	// Kafanın hareketsiz gövdesi. Kafa tek parçaysa yalnızca bu doldurulur.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Head")
	TSoftObjectPtr<UStaticMesh> BaseMesh;

	// Kafanın parçalarının bulunduğu klasör (ör. /Game/Characters/Kafalar/Fanus).
	// Doldurulursa buradaki TÜM Static Mesh'ler otomatik bulunup takılır — parçaları
	// tek tek listelemeye GEREK KALMAZ. Aşağıdaki Parts listesi yalnızca hareketi olan
	// parçalar için doldurulur; oradaki mesh'ler otomatik taramada ATLANIR (çift takılmaz).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Head", meta = (ContentDir))
	FDirectoryPath PartsFolder;

	// Yalnızca HAREKETLİ static parçalar (ör. TV'nin gözleri). Otomatik taramadan
	// muaftırlar; buradaki tarif neyse o uygulanır. Klasör kullanmıyorsan kafanın
	// tüm parçalarını da buraya Motion = Sabit ile girebilirsin.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Head")
	TArray<FHeadPartDefinition> Parts;

	// Kendi iskeleti olan parçalar (fanus balığı, pompa sapı) ve varsa animasyonları
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Head")
	TArray<FHeadSkeletalPart> SkeletalParts;

	// Soket üzerinde ince ayar: model Blender'da tam hizalanmadıysa buradan kaydırılır
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Head")
	FTransform SocketOffset;

	// Menüdeki küçük görsel (opsiyonel; yoksa sadece isim yazılır)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Head")
	TSoftObjectPtr<UTexture2D> Thumbnail;
};

// Tüm kafa seçeneklerinin TEK kaynağı. Editörde bir kez oluşturulur
// (Content Browser > Miscellaneous > Data Asset > PlayerHeadDataAsset) ve
// UParanormalGameInstance'a atanır; menü, karakter ve önizleme aktörü hepsi buradan okur.
UCLASS(BlueprintType)
class PARANORMALCLEANERS_API UPlayerHeadDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	// Sıra menüdeki sıradır. İlk eleman varsayılan kafadır.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Heads")
	TArray<FHeadDefinition> Heads;

	// Id ile arar; bulunamazsa nullptr (çağıran varsayılana düşer)
	const FHeadDefinition* FindHead(FName HeadId) const;

	// Kayıtlı seçim geçersizse/ilk açılışta kullanılacak kafa
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Heads")
	FName GetDefaultHeadId() const;

	// Menünün ok tuşları için: verilen id'nin listedeki sırası (bulunamazsa 0)
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Heads")
	int32 IndexOfHead(FName HeadId) const;
};
