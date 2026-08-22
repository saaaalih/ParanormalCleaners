// Fill out your copyright notice in the Description page of Project Settings.

#include "CharacterAnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "BonePose.h"
#include "BoneContainer.h"

void FCharacterAnimInstanceProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);

	// Game thread: girdileri worker-thread kopyalarına al
	if (const UCharacterAnimInstance* CharacterAnim = Cast<UCharacterAnimInstance>(InAnimInstance))
	{
		IdleSequence = CharacterAnim->IdleSequence;
		BoneSwings = CharacterAnim->BoneSwings;
	}

	if (IdleSequence)
	{
		const float Length = IdleSequence->GetPlayLength();
		if (Length > 0.f)
		{
			IdleTime = FMath::Fmod(IdleTime + DeltaSeconds, Length);
		}
	}
}

bool FCharacterAnimInstanceProxy::Evaluate(FPoseContext& Output)
{
	// --- 1) Taban poz ---
	if (IdleSequence)
	{
		FAnimationPoseData PoseData(Output);
		IdleSequence->GetAnimationPose(PoseData, FAnimExtractContext(static_cast<double>(IdleTime), false, {}, true));
	}
	else
	{
		Output.ResetToRefPose();
	}

	if (BoneSwings.Num() == 0)
	{
		return true;
	}

	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();

	// --- 2) Kemik-LOCAL delta dönüşler ---
	for (const FProceduralBoneSwing& Swing : BoneSwings)
	{
		if (Swing.BoneName.IsNone() || FMath::IsNearlyZero(Swing.Angle, 0.02f))
		{
			continue;
		}

		const int32 PoseIndex = Bones.GetPoseBoneIndexForBoneName(Swing.BoneName);
		if (PoseIndex == INDEX_NONE)
		{
			// Rig'de olmayan ad — sessizce atla (rig değişiminde animasyon kırılmasın)
			continue;
		}

		const FCompactPoseBoneIndex CompactIndex = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(PoseIndex));
		if (CompactIndex == INDEX_NONE)
		{
			continue;
		}

		const FQuat Delta(Swing.Axis.GetSafeNormal(), FMath::DegreesToRadians(Swing.Angle));
		FTransform& BoneTM = Output.Pose[CompactIndex];
		BoneTM.SetRotation(BoneTM.GetRotation() * Delta);
	}

	return true;
}
