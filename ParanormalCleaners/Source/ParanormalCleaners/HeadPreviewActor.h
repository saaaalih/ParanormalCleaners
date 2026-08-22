// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HeadPreviewActor.generated.h"

class USkeletalMeshComponent;
class UHeadAnimationComponent;

// Ana menü haritasına yerleştirilen "manken": kişiselleştirme ekranında seçilen kafayı
// gerçek gövde üstünde gösterir. Oyunun karakteriyle AYNI kafa sistemini kullanır
// (UHeadAnimationComponent) — böylece menüde gördüğün şey oyunda göreceğinin birebir
// aynısıdır, ayrı bir önizleme kodu bakımı gerekmez.
//
// Neden ayrı aktör: gerçek FPS'te oyuncu kendi kafasını GÖRMEZ (kamera kafanın
// içindedir, bkz. UHeadAnimationComponent::bOwnerNoSee). Menüde ise kafayı görmek
// işin ta kendisidir; bu yüzden burada o kısıt kapatılır.
//
// KURULUM: ana menü haritasına bir tane yerleştir, kameranın baktığı yere koy,
// Mesh alanına karakter gövdesini (SK_Karakter) ata.
UCLASS()
class PARANORMALCLEANERS_API AHeadPreviewActor : public AActor
{
	GENERATED_BODY()

public:
	AHeadPreviewActor();

	virtual void BeginPlay() override;

	// Karakter gövdesi (SK_Karakter). Animasyon gerekmez: manken durur, kafa oynar.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Preview")
	USkeletalMeshComponent* BodyMesh;

	// Kafayı kuran/oynatan ortak component
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Preview")
	UHeadAnimationComponent* HeadAnimComp;

	// Kafanın takılacağı kemik; karakterle aynı varsayılan
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Preview")
	FName HeadAttachSocket;

	// Menü ekranı seçim değişince bunu çağırır
	UFUNCTION(BlueprintCallable, Category = "Preview")
	void ShowHead(FName HeadId);

	// GameInstance'taki güncel seçimi gösterir (BeginPlay'de ve menüye dönüşte)
	UFUNCTION(BlueprintCallable, Category = "Preview")
	void ShowSelectedHead();

	// Mankeni yavaşça döndür (0 = sabit dursun)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Preview")
	float TurntableSpeed;

	virtual void Tick(float DeltaTime) override;
};
