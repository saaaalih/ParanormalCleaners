// Fill out your copyright notice in the Description page of Project Settings.

#include "HeadAnimationComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimSequence.h"
#include "Engine/SkinnedAsset.h"
#include "Engine/SkeletalMeshSocket.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/IAssetRegistry.h"

UHeadAnimationComponent::UHeadAnimationComponent()
{
	// Tick VARSAYILAN OLARAK KAPALI açılır: kafa kurulduktan sonra, gerçekten hareketli
	// parça varsa açılır (bkz. UpdateTickEnabled). Sabit kafalar hiç tick etmez.
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;

	// Kozmetik katman: replike edilecek hiçbir şeyi yok
	SetIsReplicatedByDefault(false);
}

void UHeadAnimationComponent::BeginPlay()
{
	Super::BeginPlay();

	// Dedicated server'da kafa çizilmez: ne mesh kurulur ne tick edilir
	if (GetNetMode() == NM_DedicatedServer)
	{
		SetComponentTickEnabled(false);
	}
}

void UHeadAnimationComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ClearHead();

	Super::EndPlay(EndPlayReason);
}

void UHeadAnimationComponent::ApplyHead(const FHeadDefinition& HeadDef, USceneComponent* AttachParent, FName SocketName)
{
	// Dedicated server'da kafanın görseli hiç kurulmaz (kozmetik). Listen server'da
	// kurulur: orada gerçek bir oyuncu ekranı vardır.
	if (GetNetMode() == NM_DedicatedServer)
	{
		CurrentHeadId = HeadDef.HeadId;
		return;
	}

	ClearHead();
	CurrentHeadId = HeadDef.HeadId;

	if (!AttachParent)
	{
		return;
	}

	// Kafanın KÖK transform'u: önce kemiğin kendi eksen takımı/ölçeği iptal edilir
	// (bkz. ComputeSocketCorrection), sonra tasarımcının ince ayarı onun üstüne biner.
	// Bundan sonra kafanın tüm parçaları bu kökü kullanır — kafa tek parça gibi durur.
	const FTransform HeadRoot = HeadDef.SocketOffset * ComputeSocketCorrection(AttachParent, SocketName);

	// Kafanın hareketsiz gövdesi
	if (UStaticMesh* BaseMesh = HeadDef.BaseMesh.LoadSynchronous())
	{
		BaseComp = CreateHeadPiece(BaseMesh, AttachParent, SocketName, HeadRoot);
	}

	// Klasörden otomatik bulunan sabit parçalar (elle listelemeye gerek yok)
	AttachFolderParts(HeadDef, AttachParent, SocketName, HeadRoot);

	// Hareketli static parçalar (TV gözleri gibi)
	for (const FHeadPartDefinition& PartDef : HeadDef.Parts)
	{
		CreateAnimatedPart(PartDef, AttachParent, SocketName, HeadRoot);
	}

	// Kendi iskeleti olan parçalar (fanus balığı, pompa sapı) — animasyonları varsa oynar
	for (const FHeadSkeletalPart& SkelDef : HeadDef.SkeletalParts)
	{
		CreateSkeletalPart(SkelDef, AttachParent, SocketName, HeadRoot);
	}

	UE_LOG(LogTemp, Log, TEXT("[Kafa] '%s': %d klasor parcasi, %d hareketli parca, %d skeletal parca kuruldu."),
		*HeadDef.HeadId.ToString(), FolderParts.Num(), RuntimeParts.Num(), SkeletalParts.Num());

	ElapsedTime = 0.f;
	UpdateTickEnabled();
}

void UHeadAnimationComponent::ClearHead()
{
	for (FHeadRuntimePart& Part : RuntimeParts)
	{
		// Önce mesh, sonra pivot: çocuk sökülmeden ebeveyni yok etme
		if (Part.Comp)
		{
			Part.Comp->DestroyComponent();
			Part.Comp = nullptr;
		}
		if (Part.Pivot)
		{
			Part.Pivot->DestroyComponent();
			Part.Pivot = nullptr;
		}
	}
	RuntimeParts.Reset();

	for (UStaticMeshComponent* Piece : FolderParts)
	{
		if (Piece)
		{
			Piece->DestroyComponent();
		}
	}
	FolderParts.Reset();

	for (USkeletalMeshComponent* Piece : SkeletalParts)
	{
		if (Piece)
		{
			Piece->DestroyComponent();
		}
	}
	SkeletalParts.Reset();

	if (BaseComp)
	{
		BaseComp->DestroyComponent();
		BaseComp = nullptr;
	}

	CurrentHeadId = NAME_None;
	SetComponentTickEnabled(false);
}

UStaticMeshComponent* UHeadAnimationComponent::CreateHeadPiece(UStaticMesh* Mesh, USceneComponent* AttachParent, FName SocketName, const FTransform& RelativeTransform)
{
	AActor* Owner = GetOwner();
	if (!Owner || !Mesh || !AttachParent)
	{
		return nullptr;
	}

	UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(Owner, UStaticMeshComponent::StaticClass(), NAME_None, RF_Transient);
	if (!Piece)
	{
		return nullptr;
	}

	Piece->SetMobility(EComponentMobility::Movable);
	Piece->SetStaticMesh(Mesh);

	// Kafa saf görseldir: hiçbir trace/çarpışma ona takılmaz. Oyuncunun kapsülü zaten
	// gövdeyi temsil ediyor; kafanın collision'ı olsaydı fırlatılan eşyalar ve
	// etkileşim trace'leri yanlış yerde durabilirdi.
	Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Piece->SetGenerateOverlapEvents(false);
	Piece->CanCharacterStepUpOn = ECB_No;

	// Gölge KALIR: kafa gölgesi olmadan karakter başsız görünür
	Piece->SetCastShadow(true);

	// Gerçek FPS: kendi kafanı içeriden görme (bkz. header). Gölgesi yine düşer.
	Piece->SetOwnerNoSee(bOwnerNoSee);

	Piece->RegisterComponent();
	Piece->AttachToComponent(AttachParent, FAttachmentTransformRules::SnapToTargetIncludingScale, SocketName);
	Piece->SetRelativeTransform(RelativeTransform);

	return Piece;
}

bool UHeadAnimationComponent::CreateAnimatedPart(const FHeadPartDefinition& PartDef, USceneComponent* AttachParent, FName SocketName, const FTransform& HeadRoot)
{
	AActor* Owner = GetOwner();
	UStaticMesh* Mesh = PartDef.PartMesh.LoadSynchronous();
	if (!Owner || !Mesh || !AttachParent)
	{
		return false;
	}

	// 1) Pivot düğümü: parçanın GERÇEK dönme merkezine oturur
	USceneComponent* Pivot = NewObject<USceneComponent>(Owner, USceneComponent::StaticClass(), NAME_None, RF_Transient);
	if (!Pivot)
	{
		return false;
	}

	Pivot->SetMobility(EComponentMobility::Movable);
	Pivot->RegisterComponent();
	Pivot->AttachToComponent(AttachParent, FAttachmentTransformRules::SnapToTargetIncludingScale, SocketName);

	FTransform PivotTransform = HeadRoot;
	PivotTransform.SetLocation(HeadRoot.TransformPosition(PartDef.PivotOffset));
	Pivot->SetRelativeTransform(PivotTransform);

	// 2) Mesh: pivot'un altında TERS offset'le durur — böylece parça kafadaki gerçek
	// yerinde kalır, ama dönüş/ölçek pivot noktasından uygulanır
	UStaticMeshComponent* Piece = CreateHeadPiece(Mesh, Pivot, NAME_None, FTransform(-PartDef.PivotOffset));
	if (!Piece)
	{
		Pivot->DestroyComponent();
		return false;
	}

	FHeadRuntimePart& Runtime = RuntimeParts.AddDefaulted_GetRef();
	Runtime.Pivot = Pivot;
	Runtime.Comp = Piece;
	Runtime.Def = PartDef;
	Runtime.BaseRelative = Pivot->GetRelativeTransform();
	Runtime.SpinAccum = FVector::ZeroVector;

	// Kırpma sayacı parça başına kaydırılır: iki gözün aynı anda kırpmasını istemiyorsan
	// birine PhaseOffset ver, senkron istiyorsan ikisini de 0 bırak
	Runtime.BlinkTimer = PartDef.PhaseOffset * PartDef.BlinkInterval;

	return true;
}

void UHeadAnimationComponent::AttachFolderParts(const FHeadDefinition& HeadDef, USceneComponent* AttachParent, FName SocketName, const FTransform& HeadRoot)
{
	const FString FolderPath = HeadDef.PartsFolder.Path;
	if (FolderPath.IsEmpty())
	{
		return;
	}

	// Parts listesinde adı geçen mesh'ler otomatik taramada ATLANIR: onlar hareketli,
	// kendi pivotlarıyla ayrıca kuruluyorlar. Aksi hâlde parça iki kez takılır ve
	// hareketsiz kopya hareketli olanın üstünde hayalet gibi durur.
	TSet<FSoftObjectPath> Excluded;
	for (const FHeadPartDefinition& PartDef : HeadDef.Parts)
	{
		if (!PartDef.PartMesh.IsNull())
		{
			Excluded.Add(PartDef.PartMesh.ToSoftObjectPath());
		}
	}

	const FAssetRegistryModule& AssetRegistryModule =
		FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry"));

	FARFilter Filter;
	Filter.PackagePaths.Add(FName(*FolderPath));
	Filter.bRecursivePaths = true;
	Filter.ClassPaths.Add(UStaticMesh::StaticClass()->GetClassPathName());

	TArray<FAssetData> FoundAssets;
	AssetRegistryModule.Get().GetAssets(Filter, FoundAssets);

	for (const FAssetData& AssetData : FoundAssets)
	{
		if (Excluded.Contains(AssetData.ToSoftObjectPath()))
		{
			continue;
		}

		if (UStaticMesh* Mesh = Cast<UStaticMesh>(AssetData.GetAsset()))
		{
			if (UStaticMeshComponent* Piece = CreateHeadPiece(Mesh, AttachParent, SocketName, HeadRoot))
			{
				FolderParts.Add(Piece);
			}
		}
	}
}

bool UHeadAnimationComponent::CreateSkeletalPart(const FHeadSkeletalPart& PartDef, USceneComponent* AttachParent, FName SocketName, const FTransform& HeadRoot)
{
	AActor* Owner = GetOwner();
	USkeletalMesh* Mesh = PartDef.PartMesh.LoadSynchronous();
	if (!Owner || !Mesh || !AttachParent)
	{
		return false;
	}

	USkeletalMeshComponent* Piece = NewObject<USkeletalMeshComponent>(Owner, USkeletalMeshComponent::StaticClass(), NAME_None, RF_Transient);
	if (!Piece)
	{
		return false;
	}

	Piece->SetMobility(EComponentMobility::Movable);
	Piece->SetSkinnedAssetAndUpdate(Mesh);
	Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Piece->SetGenerateOverlapEvents(false);
	Piece->CanCharacterStepUpOn = ECB_No;
	Piece->SetCastShadow(true);
	Piece->SetOwnerNoSee(bOwnerNoSee);

	Piece->RegisterComponent();
	Piece->AttachToComponent(AttachParent, FAttachmentTransformRules::SnapToTargetIncludingScale, SocketName);
	Piece->SetRelativeTransform(HeadRoot);

	// Animasyon varsa ABP'siz tek-node modunda oynatılır: bu, arkadaşının Blender'da
	// çizdiği hareketin TA KENDİSİDİR — prosedürel yaklaştırmaya gerek kalmaz.
	if (UAnimSequence* Anim = PartDef.PartAnimation.LoadSynchronous())
	{
		Piece->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		Piece->PlayAnimation(Anim, PartDef.bLoop);
	}

	SkeletalParts.Add(Piece);
	return true;
}

FTransform UHeadAnimationComponent::ComputeSocketCorrection(USceneComponent* AttachParent, FName SocketName) const
{
	// Bir kemiğe/sokete takılan component, o kemiğin DÜNYA transform'unu olduğu gibi
	// devralır: dönüşünü de, ölçeğini de. Gövde mesh'inde bu görünmez çünkü skinning
	// bind pose'un tersiyle çarpar ve kemiğin kendi eksen takımı sadeleşir; sonradan
	// takılan kafa ise ham kemik uzayına düşer. Bu fonksiyon o farkı geri alır.
	const USkeletalMeshComponent* SkelComp = Cast<USkeletalMeshComponent>(AttachParent);
	if (!SkelComp || SocketName.IsNone())
	{
		return FTransform::Identity;
	}

	const USkinnedAsset* SkinnedAsset = SkelComp->GetSkinnedAsset();
	if (!SkinnedAsset)
	{
		return FTransform::Identity;
	}

	const FReferenceSkeleton& RefSkeleton = SkinnedAsset->GetRefSkeleton();

	// Ad önce KEMİK olarak aranır (projede kafa doğrudan "KafaSoketi" kemiğine takılıyor);
	// bulunamazsa gerçek bir soket olabilir — o zaman soketin kemiğinden devam edilir.
	FTransform SocketLocal = FTransform::Identity;
	int32 BoneIndex = RefSkeleton.FindBoneIndex(SocketName);
	if (BoneIndex == INDEX_NONE)
	{
		const USkeletalMeshSocket* Socket = SkelComp->GetSocketByName(SocketName);
		if (!Socket)
		{
			return FTransform::Identity;
		}

		SocketLocal = Socket->GetSocketLocalTransform();
		BoneIndex = RefSkeleton.FindBoneIndex(Socket->BoneName);
		if (BoneIndex == INDEX_NONE)
		{
			return FTransform::Identity;
		}
	}

	// Kemiğin REFERANS pozdaki component-space transform'u: kökten aşağıya zincirin çarpımı.
	// Anlık poz değil referans poz kullanılır — böylece kafa kemiği ileride animasyonla
	// dönerse kafa o dönüşü normal şekilde takip eder, sadece rig'in sabit eğriliği silinir.
	const TArray<FTransform>& RefPose = RefSkeleton.GetRefBonePose();
	FTransform BoneCS = SocketLocal;
	for (int32 Index = BoneIndex; Index != INDEX_NONE; Index = RefSkeleton.GetParentIndex(Index))
	{
		if (!RefPose.IsValidIndex(Index))
		{
			return FTransform::Identity;
		}

		BoneCS = BoneCS * RefPose[Index];
	}

	// Dönüşün tersi + ölçeğin tersi. KONUM dokunulmaz: kafa kemiğin durduğu yerde kalmalı.
	const FVector BoneScale = BoneCS.GetScale3D();
	const FVector InvScale(
		FMath::IsNearlyZero(BoneScale.X) ? 1.f : 1.f / BoneScale.X,
		FMath::IsNearlyZero(BoneScale.Y) ? 1.f : 1.f / BoneScale.Y,
		FMath::IsNearlyZero(BoneScale.Z) ? 1.f : 1.f / BoneScale.Z);

	FTransform Correction(BoneCS.GetRotation().Inverse(), FVector::ZeroVector, InvScale);

	UE_LOG(LogTemp, Verbose, TEXT("[Kafa] '%s' kemik duzeltmesi: donus %s, olcek %s"),
		*SocketName.ToString(), *Correction.GetRotation().Rotator().ToCompactString(), *InvScale.ToCompactString());

	return Correction;
}

void UHeadAnimationComponent::UpdateTickEnabled()
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		SetComponentTickEnabled(false);
		return;
	}

	const bool bAnyMotion = RuntimeParts.ContainsByPredicate([](const FHeadRuntimePart& Part)
	{
		return Part.Def.Motion != EHeadPartMotion::None && Part.Pivot != nullptr;
	});

	SetComponentTickEnabled(bAnyMotion);
}

void UHeadAnimationComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	ElapsedTime += DeltaTime;
	AdvanceParts(DeltaTime);
}

void UHeadAnimationComponent::AdvanceParts(float DeltaTime)
{
	for (FHeadRuntimePart& Part : RuntimeParts)
	{
		if (!Part.Pivot || Part.Def.Motion == EHeadPartMotion::None)
		{
			continue;
		}

		const FHeadPartDefinition& Def = Part.Def;

		// Ortak sinüs fazı: hepsi aynı zaman eksenini kullanır, PhaseOffset ile kaydırılır
		const float Phase = 2.f * PI * (Def.Frequency * ElapsedTime + Def.PhaseOffset);
		const float Wave = FMath::Sin(Phase);

		switch (Def.Motion)
		{
		case EHeadPartMotion::Spin:
		{
			// Amplitude = derece/SANİYE. Açı birikir; taşmayı önlemek için 360'a sarılır
			Part.SpinAccum += Def.Amplitude * DeltaTime;
			Part.SpinAccum.X = FMath::Fmod(Part.SpinAccum.X, 360.f);
			Part.SpinAccum.Y = FMath::Fmod(Part.SpinAccum.Y, 360.f);
			Part.SpinAccum.Z = FMath::Fmod(Part.SpinAccum.Z, 360.f);

			// FRotator(Pitch, Yaw, Roll) = (Y ekseni, Z ekseni, X ekseni)
			const FRotator Delta(Part.SpinAccum.Y, Part.SpinAccum.Z, Part.SpinAccum.X);
			Part.Pivot->SetRelativeRotation(Part.BaseRelative.GetRotation() * Delta.Quaternion());
			break;
		}

		case EHeadPartMotion::Wobble:
		{
			// Amplitude = tepe genlik (derece)
			const FVector Angles = Def.Amplitude * Wave;
			const FRotator Delta(Angles.Y, Angles.Z, Angles.X);
			Part.Pivot->SetRelativeRotation(Part.BaseRelative.GetRotation() * Delta.Quaternion());
			break;
		}

		case EHeadPartMotion::Drift:
		{
			// Amplitude = tepe genlik (cm). Konum kaymasında pivot noktası önemsizdir.
			Part.Pivot->SetRelativeLocation(Part.BaseRelative.GetLocation() + Def.Amplitude * Wave);
			break;
		}

		case EHeadPartMotion::Blink:
		{
			// Sayaç: BlinkInterval boyunca göz açık, sonra BlinkDuration boyunca kapanıp açılır
			Part.BlinkTimer += DeltaTime;
			const float Cycle = Def.BlinkInterval + Def.BlinkDuration;
			if (Part.BlinkTimer >= Cycle)
			{
				Part.BlinkTimer = FMath::Fmod(Part.BlinkTimer, Cycle);
			}

			float Alpha = 0.f;
			if (Part.BlinkTimer > Def.BlinkInterval && Def.BlinkDuration > KINDA_SMALL_NUMBER)
			{
				// 0 -> 1 -> 0 (kapanma + açılma) tek sinüs yarım dalgasıyla
				const float T = (Part.BlinkTimer - Def.BlinkInterval) / Def.BlinkDuration;
				Alpha = FMath::Sin(PI * FMath::Clamp(T, 0.f, 1.f));
			}

			const FVector TargetScale = FMath::Lerp(FVector::OneVector, Def.BlinkScale, Alpha);
			Part.Pivot->SetRelativeScale3D(Part.BaseRelative.GetScale3D() * TargetScale);
			break;
		}

		default:
			break;
		}
	}
}
