// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "IInteractable.h"
#include "InteractableItem.generated.h"

class UStaticMeshComponent;
class USphereComponent;
class AParanormalCharacter;

UCLASS()
class PARANORMALCLEANERS_API AInteractableItem : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	// Sets default values for this actor's properties
	AInteractableItem();

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

public:
	// Called every frame
	virtual void Tick(float DeltaTime) override;

	// Network Replication Setup
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// --- COMPONENTS ---

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	UStaticMeshComponent* StaticMeshComp;

	// İleride yakınlık bazlı UI/prompt (örn. "E - Al") için kullanılabilir
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	USphereComponent* CollisionSphereComp;

	// --- PROPERTIES ---

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item Properties")
	float ItemWeight;

	// Elde tutulma durumu; değiştiğinde tüm client'larda OnRep_IsPickedUp tetiklenir
	UPROPERTY(ReplicatedUsing = OnRep_IsPickedUp, EditAnywhere, BlueprintReadWrite, Category = "Item Properties")
	bool bIsPickedUp;

	// Eşyanın ELDE nasıl duracağı — soketin üstüne binen düzeltme (konum + dönüş).
	//
	// NEDEN GEREKLİ: `HoldSocket` tektir ama her mesh'in pivotu ve doğal ekseni başkadır.
	// Ofset olmadan her eşya PİVOTUNDAN ve soketin ham dönüşüyle tutulur: tava kepçesinden,
	// hançer bıçağının ortasından, hepsi de yamuk açılarda.
	//
	// Konum SOKET UZAYINDA ve cm'dir. Soketin dünya ölçeği 1.0'dır (kemik ×100, soket 0.01
	// — 2026-08-31'de get_socket_transform ile doğrulandı), o yüzden burada ×100 hesabı
	// YOKTUR — kemiğe takılan diğer şeylerin aksine.
	//
	// --- DEĞERLER NASIL TÜRETİLDİ (tahmin değil, ölçüm + çözüm) ---
	//
	// 1. Mesh sınırları `StaticMeshTools.get_bounds` ile ölçülüp her eşyanın KAVRAMA
	//    NOKTASI (elin tutacağı yer, mesh-yerel cm) belirlendi.
	// 2. Bir eşya elde tutulurken PIE'de dünya dönüşü okundu → soketin dünya dönüşü S.
	//    S karaktere göre RİJİT: iki ayrı ölçümde de aradaki yaw farkı 19.924° çıktı.
	// 3. Her eşya için hedef duruş D kuruldu (hangi yerel eksen hangi dünya yönüne baksın),
	//    sonra çözüldü:   R = S⁻¹·D        (dönüş)
	//                     T = −R·kavrama   (konum — dönüşe BAĞLI, ayrı ayarlanamaz)
	//
	// ⚠ T ile R BİRLİKTE değişir. Dönüşü elle oynatırsan konumu da yeniden hesaplaman
	//   gerekir, yoksa kavrama noktası soketten kayar.
	//
	// eşya    | BP              | kavrama       | hedef duruş
	// --------|-----------------|---------------|------------------------------------
	// tava    | BP_Pan          | (38, 0, 4)    | sapın ucu elde, kepçe YUKARI (balta gibi)
	// hançer  | MyThrowableItem | (0, 0, −5)    | kabza elde, bıçak YUKARI, yassı yüzü öne
	// kepçe   | BP_Scoop        | (19, 0, 34.5) | sap elde, kâse YUKARIDA
	// şişe    | BP_Bottle       | (0, 0, −9)    | EN DİPTEN kavrar, dik durur
	// şırınga | (BP yok)        | (0, 0, 10)    | —
	//
	// ⚠ BU DEĞERLER KOLUN DİNLENME POZUNA GÖRE. Karakterin `AnimClass`'ı şu an `None`,
	//   yani kol sabit. ABP bağlanıp taşıma pozu (`CarrySwingAngle`) devreye girdiğinde
	//   `Kol_L` dönecek, S değişecek ve dört dönüşün de yeniden ölçülmesi gerekecek.
	//
	// Tam anlatım + son sayılar: KARAKTER_V2_IMPORT_NOTU.md §4.8
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item Properties|Hold")
	FTransform HoldOffset;

	// --- FUNCTIONS ---

	// Alt sınıflar (el feneri, süpürge, dedektör vb.) davranışı ezebilsin diye virtual
	UFUNCTION(BlueprintCallable, Category = "Item Functions")
	virtual void Interact(AParanormalCharacter* Interactor);

	// Eşyayı bırak/ayır
	UFUNCTION(BlueprintCallable, Category = "Item Functions")
	virtual void Drop();

	// Elde tutulurken aktif kullanım/tüketim davranışı için genişletilebilir kanca.
	// Karakter tarafında tip bazlı Cast eklemeye gerek kalmadan, ileride eklenecek
	// her yeni eşya tipi (UsableItem, Consumable vb.) bu fonksiyonu ezerek kendi davranışını tanımlayabilir.
	UFUNCTION(BlueprintCallable, Category = "Item Functions")
	virtual void Use();

	// --- IInteractable ---
	// Mevcut Interact() akışını değiştirmez; sadece onu ortak sözleşme üzerinden de
	// çağrılabilir hale getirir. Yetki kontrolü hâlâ Interact() içinde (HasAuthority()).
	virtual void OnInteract_Implementation(AActor* InteractingActor) override;
	virtual bool CanInteract_Implementation() const override;
	virtual FText GetInteractionPrompt_Implementation() const override;

protected:
	// bIsPickedUp replicate olduğunda fizik/collision durumunu client'ta senkron tutar
	UFUNCTION()
	virtual void OnRep_IsPickedUp();
};
