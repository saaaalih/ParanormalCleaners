// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "PlayerHeadTypes.h"
#include "HeadAnimationComponent.generated.h"

class UStaticMeshComponent;
class USkeletalMeshComponent;
class USceneComponent;

// Kafa parçalarının çalışma zamanı kaydı: hangi component, hangi tarif, hangi
// başlangıç transform'u. Base transform bir kez saklanır çünkü hareket ONUN ÜSTÜNE
// delta olarak biner — parçanın kafadaki gerçek yeri Blender'dan gelir, biz sadece
// oynatırız (aynı yaklaşım: UGhostAnimationComponent mesh'in relative transform'unu sürer).
USTRUCT()
struct FHeadRuntimePart
{
	GENERATED_BODY()

	// Hareketin uygulandığı düğüm: parçanın gerçek dönme merkezine oturur, mesh de
	// bunun altında ters offset'le durur. Böylece dönüş/ölçek doğru noktada olur.
	UPROPERTY(Transient)
	USceneComponent* Pivot = nullptr;

	UPROPERTY(Transient)
	UStaticMeshComponent* Comp = nullptr;

	UPROPERTY()
	FHeadPartDefinition Def;

	// Pivot'un hareketsiz hâldeki relative transform'u (hareketin sıfır noktası)
	FTransform BaseRelative = FTransform::Identity;

	// Spin için biriken açı (derece); sinüs hareketlerinde kullanılmaz
	FVector SpinAccum = FVector::ZeroVector;

	// Blink sayacı (sn); kırpma aralığını takip eder
	float BlinkTimer = 0.f;
};

// Karakterin (ve menüdeki önizleme aktörünün) DEĞİŞEBİLİR kafasını kurar ve oynatır.
//
// İki işi vardır:
//   1) KURULUM — FHeadDefinition'a bakıp gerekli StaticMeshComponent'leri runtime'da
//      yaratır, verilen soket kemiğine (varsayılan "KafaSoketi") takar. Kafa değişince
//      eskiler sökülür; gövde mesh'ine, iskelete, kapsüle HİÇ dokunulmaz.
//   2) ANİMASYON — parçaların Blender'daki obje animasyonunu prosedürel olarak yeniden
//      üretir (balık döner, sap sallanır, gözler gezinip kırpar).
//
// TAMAMEN KOZMETİKTİR: replike edilen alan SIFIR, oynanış kararı vermez. Kafa seçimi
// AParanormalPlayerState üzerinden replike olur; bu component sadece sonucu çizer.
// Dedicated server'da kendini kapatır.
UCLASS(ClassGroup = (Cosmetic), meta = (BlueprintSpawnableComponent))
class PARANORMALCLEANERS_API UHeadAnimationComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHeadAnimationComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// Kafayı kurar (varsa öncekini söker). AttachParent genelde karakterin GetMesh()'i,
	// SocketName ise iskeletteki kafa kemiğidir — UE kemik adını soket gibi kabul eder,
	// bu yüzden editörde ayrıca soket oluşturmak ZORUNLU değildir.
	void ApplyHead(const FHeadDefinition& HeadDef, USceneComponent* AttachParent, FName SocketName);

	// Tüm kafa component'lerini söker (ölümde/kafa değişiminde)
	void ClearHead();

	// Şu an kurulu kafanın id'si (aynı kafa tekrar gelirse boşuna yeniden kurmayız)
	FName GetCurrentHeadId() const { return CurrentHeadId; }

	// Kafayı SAHİBİ görmesin: gerçek FPS'te kamera kafanın içindedir, kendi kafanı
	// görürsen ekran kapanır. Diğer oyuncular normal görür. Menüdeki önizleme
	// aktöründe bu KAPATILIR (orada kafayı görmek işin ta kendisi).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Head")
	bool bOwnerNoSee = true;

protected:
	// Tek bir parça/gövde component'i yaratıp takar (ortak kurulum: collision kapalı,
	// gölge açık, OwnerNoSee politikası)
	UStaticMeshComponent* CreateHeadPiece(UStaticMesh* Mesh, USceneComponent* AttachParent, FName SocketName, const FTransform& RelativeTransform);

	// Hareketli bir parçayı kurar: pivot düğümü + altına mesh (ters offset'le)
	bool CreateAnimatedPart(const FHeadPartDefinition& PartDef, USceneComponent* AttachParent, FName SocketName, const FTransform& HeadRoot);

	// PartsFolder doluysa oradaki tüm Static Mesh'leri otomatik takar. Parts listesinde
	// adı geçen mesh'ler ATLANIR — onlar hareketli, kendi tarifleriyle kurulacaklar.
	void AttachFolderParts(const FHeadDefinition& HeadDef, USceneComponent* AttachParent, FName SocketName, const FTransform& HeadRoot);

	// Kendi iskeleti olan parçayı kurar; animasyonu varsa döngüde oynatır
	bool CreateSkeletalPart(const FHeadSkeletalPart& PartDef, USceneComponent* AttachParent, FName SocketName, const FTransform& HeadRoot);

	// Hareketli parçaları bir kare ilerletir
	void AdvanceParts(float DeltaTime);

	// Hiç hareketli parça yoksa tick'i kapatır (sabit kafalar bedava olsun)
	void UpdateTickEnabled();

	// Kafa kemiğinin KENDİ eksen takımını ve ölçeğini iptal eden düzeltme transform'u.
	//
	// NEDEN GEREKLİ: gövde Blender'dan geliyor ve iskeletin kökü (Karakter_Iskelet)
	// referans pozunda Scale = 100, Kok kemiği ise Roll = -90 taşıyor (Blender'ın
	// "kemik boyu +Y" kuralı + metre->cm dönüşümü). Bu değerler gövdede GÖRÜNMEZ,
	// çünkü skinning matrisi bind pose'un tersiyle çarpılınca sadeleşirler. Ama kemiğe
	// SONRADAN takılan bir component sadeleşmeyi görmez: kafa 100 kat büyür ve 90 derece
	// yan yatar. Düzeltme, kafayı kemiğin KONUMUNDA bırakıp yönünü/ölçeğini mesh
	// uzayına (yani gövdenin gördüğü uzaya) geri döndürür.
	//
	// Referans poz kullanılır, anlık poz değil: kafa kemiği ileride animasyonla dönerse
	// kafa o dönüşü normal şekilde takip etmeye devam eder.
	FTransform ComputeSocketCorrection(USceneComponent* AttachParent, FName SocketName) const;

	// Kafanın hareketsiz gövdesi
	UPROPERTY(Transient)
	UStaticMeshComponent* BaseComp = nullptr;

	// Hareketli parçalar
	UPROPERTY(Transient)
	TArray<FHeadRuntimePart> RuntimeParts;

	// Klasörden otomatik bulunan sabit parçalar
	UPROPERTY(Transient)
	TArray<UStaticMeshComponent*> FolderParts;

	// Kendi iskeleti + animasyonu olan parçalar (fanus balığı, pompa sapı)
	UPROPERTY(Transient)
	TArray<USkeletalMeshComponent*> SkeletalParts;

	// Kurulu kafanın id'si
	UPROPERTY(Transient)
	FName CurrentHeadId;

	// Sinüs hareketlerinin ortak zaman ekseni (sn)
	float ElapsedTime = 0.f;
};
