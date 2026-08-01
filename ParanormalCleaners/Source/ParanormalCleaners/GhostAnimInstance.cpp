// Fill out your copyright notice in the Description page of Project Settings.


#include "GhostAnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "BonePose.h"
#include "BoneContainer.h"

void FGhostAnimInstanceProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);

	// Game thread: instance'taki girdileri worker-thread kopyalarına al
	if (const UGhostAnimInstance* Ghost = Cast<UGhostAnimInstance>(InAnimInstance))
	{
		IdleSequence = Ghost->IdleSequence;
		ArmSwingAngle = Ghost->ArmSwingAngle;
		FingerCurlAngle = Ghost->FingerCurlAngle;
		ArmBoneNames = Ghost->ArmBoneNames;
		FingerBoneNames = Ghost->FingerBoneNames;
		ArmSwingAxis = Ghost->ArmSwingAxis;
	}

	// Idle loop zamanı burada (game thread) ilerletilir; Evaluate yalnızca okur
	if (IdleSequence)
	{
		const float Length = IdleSequence->GetPlayLength();
		if (Length > 0.f)
		{
			IdleTime = FMath::Fmod(IdleTime + DeltaSeconds, Length);
		}
	}
}

bool FGhostAnimInstanceProxy::Evaluate(FPoseContext& Output)
{
	// --- 1) Taban poz: idle sequence (loop) ya da referans pozu ---
	if (IdleSequence)
	{
		FAnimationPoseData PoseData(Output);
		IdleSequence->GetAnimationPose(PoseData, FAnimExtractContext(static_cast<double>(IdleTime), false, {}, true));
	}
	else
	{
		Output.ResetToRefPose();
	}

	const bool bSwingActive = !FMath::IsNearlyZero(ArmSwingAngle, 0.05f);
	const bool bCurlActive = !FMath::IsNearlyZero(FingerCurlAngle, 0.05f);
	if (!bSwingActive && !bCurlActive)
	{
		return true;
	}

	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();

	// --- 2) Parmak pençesi: local-space kıvrım (zincirde birikir — doğal pençe eğrisi) ---
	if (bCurlActive)
	{
		const FQuat CurlDelta(FVector(0.f, 1.f, 0.f), FMath::DegreesToRadians(FingerCurlAngle));
		for (const FName& BoneName : FingerBoneNames)
		{
			const int32 PoseIndex = Bones.GetPoseBoneIndexForBoneName(BoneName);
			if (PoseIndex == INDEX_NONE)
			{
				continue; // rig'de olmayan ad — sessizce atla (yeni rig'e geçişte kırılmasın)
			}

			const FCompactPoseBoneIndex CompactIndex = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(PoseIndex));
			if (CompactIndex != INDEX_NONE)
			{
				FTransform& BoneTM = Output.Pose[CompactIndex];
				BoneTM.SetRotation(BoneTM.GetRotation() * CurlDelta);
			}
		}
	}

	// --- 3) Kol savurması: LOCAL-space döndürme (parmaklarla aynı yöntem) ---
	// v4 dersi: component-space (FCSPose) dönüşümü bu rig'de kolu eklemden KOPARIP
	// savuruyordu (lazy CS dönüşümünün tek-kemik değişiminde güvenilmez local'e çevrilmesi).
	// Local dönüş translation'a hiç dokunmaz → kemik eklem yerinden AYRILAMAZ; en kötü
	// ihtimalle yön farklı olur, o da eksen/işaret ayarıyla düzelir (C++ gerekmez).
	if (bSwingActive)
	{
		const FQuat SwingDelta(ArmSwingAxis.GetSafeNormal(), FMath::DegreesToRadians(ArmSwingAngle));
		for (const FName& BoneName : ArmBoneNames)
		{
			const int32 PoseIndex = Bones.GetPoseBoneIndexForBoneName(BoneName);
			if (PoseIndex == INDEX_NONE)
			{
				continue;
			}

			const FCompactPoseBoneIndex CompactIndex = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(PoseIndex));
			if (CompactIndex != INDEX_NONE)
			{
				FTransform& BoneTM = Output.Pose[CompactIndex];
				BoneTM.SetRotation(BoneTM.GetRotation() * SwingDelta);
			}
		}
	}

	return true;
}
