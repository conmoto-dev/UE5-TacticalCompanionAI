#include "AbilitySystem/Abilities/SingleMeleeAttackAbility.h"

#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "AbilitySystem/Attributes/TacticalCombatAttributeSet.h"
#include "AbilitySystem/Tags/TacticalGameplayTags.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "AI/Targeting/TargetSelectorComponent.h"
#include "Animation/AnimMontage.h"
#include "Engine/EngineTypes.h"
#include "GameFramework/Pawn.h"
#include "GameplayEffect.h"
#include "Kismet/KismetSystemLibrary.h"

USingleMeleeAttackAbility::USingleMeleeAttackAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;

	FGameplayTagContainer AssetTags = GetAssetTags();
	AssetTags.AddTag(TacticalGameplayTags::Ability_Attack_Basic);
	SetAssetTags(AssetTags);

	ActivationOwnedTags.AddTag(TacticalGameplayTags::State_Attacking);
	ActivationBlockedTags.AddTag(TacticalGameplayTags::State_Attacking);
	ActivationBlockedTags.AddTag(TacticalGameplayTags::State_Dead);
}

// ==================================================
// 제자리 공격의 교전 거리는 BP에서 지정한 도달 거리를 사용한다.
// その場攻撃の交戦距離には、BPで設定したリーチを使用する。
// ==================================================
bool USingleMeleeAttackAbility::TryGetEngageDistance(
	const FGameplayAbilityActorInfo& ActorInfo,
	float& OutDistance) const
{
	OutDistance = AttackReach;
	return true;
}

// ==================================================
// 직전에 사용한 모션의 가중치를 반영해 이번 모션을 선택한다.
// 直前に使用したモーションの重みを反映し、今回のモーションを選択する。
// ==================================================
int32 USingleMeleeAttackAbility::SelectVariant() const
{
	const int32 NumVariants = AttackVariants.Num();
	if (!AttackVariants.IsValidIndex(LastVariantIndex))
	{
		return FMath::RandHelper(NumVariants);
	}

	// 직전 모션만 감쇠하고, 다른 모션은 각각 가중치 1을 사용한다.
	// 直前のモーションのみ減衰させ、他のモーションの重みはそれぞれ1とする。
	const float TotalWeight = static_cast<float>(NumVariants - 1) + LastVariantWeight;
	float Roll = FMath::FRand() * TotalWeight;

	for (int32 Index = 0; Index < NumVariants - 1; ++Index)
	{
		const float Weight = Index == LastVariantIndex ? LastVariantWeight : 1.f;
		if (Roll < Weight) return Index;
		Roll -= Weight;
	}

	return NumVariants - 1;
}

// ==================================================
// 대상 방향을 확정하고 타격 이벤트를 등록한 뒤 몽타주를 재생한다.
// 対象方向を確定し、ヒットイベントを登録してからモンタージュを再生する。
// ==================================================
void USingleMeleeAttackAbility::ActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	// [1] 현재 타깃과 공격 설정을 확인한다.
	// [1] 現在のターゲットと攻撃設定を確認する。
	AActor* Avatar = GetAvatarActorFromActorInfo();
	TargetSelector = Avatar ? Avatar->FindComponentByClass<UTargetSelectorComponent>() : nullptr;
	AActor* Target = TargetSelector.IsValid() ? TargetSelector->GetCurrentTarget() : nullptr;

	if (!IsValid(Target) || !TargetSelector->IsValidCandidate(Target) ||
		AttackVariants.IsEmpty() || !DamageEffectClass)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	const int32 SelectedIndex = SelectVariant();
	UAnimMontage* Montage = AttackVariants[SelectedIndex].Montage.Get();
	if (!Montage || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// [2] 공격 시작 시 대상 방향을 한 번만 반영한다.
	// [2] 攻撃開始時に1回だけ対象方向を反映する。
	AttackDirection = (Target->GetActorLocation() - Avatar->GetActorLocation()).GetSafeNormal2D();
	if (AttackDirection.IsNearlyZero())
	{
		AttackDirection = Avatar->GetActorForwardVector().GetSafeNormal2D();
	}
	else
	{
		Avatar->SetActorRotation(AttackDirection.Rotation());
	}

	ActiveVariantIndex = SelectedIndex;

	// [3] 첫 타격 Notify를 놓치지 않도록 몽타주보다 먼저 이벤트 대기를 시작한다.
	// [3] 最初のヒットNotifyを受信できるよう、再生前にイベント待機を開始する。
	UAbilityTask_WaitGameplayEvent* HitTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(
		this, TacticalGameplayTags::Event_Attack_Basic_Hit, nullptr, true, true);

	UAbilityTask_PlayMontageAndWait* MontageTask =
		UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
			this, NAME_None, Montage, 1.f, NAME_None, true, 1.f, 0.f, true);

	if (!HitTask || !MontageTask)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	HitTask->EventReceived.AddDynamic(this, &USingleMeleeAttackAbility::HandleHitEvent);
	MontageTask->OnCompleted.AddDynamic(this, &USingleMeleeAttackAbility::HandleMontageCompleted);
	MontageTask->OnInterrupted.AddDynamic(this, &USingleMeleeAttackAbility::HandleMontageCancelled);
	MontageTask->OnCancelled.AddDynamic(this, &USingleMeleeAttackAbility::HandleMontageCancelled);

	HitTask->ReadyForActivation();
	MontageTask->ReadyForActivation();

	// [4] 재생 시작에 실패해 동기 종료된 경우에는 선택 이력을 갱신하지 않는다.
	// [4] 再生開始に失敗して同期終了した場合は選択履歴を更新しない。
	if (IsActive())
	{
		const float PreviousWeight = SelectedIndex == LastVariantIndex ? LastVariantWeight : 1.f;
		LastVariantWeight = FMath::Max(0.01f, PreviousWeight * RepeatWeightMultiplier);
		LastVariantIndex = SelectedIndex;
	}
}

// ==================================================
// 타격 프레임에 주변 Pawn을 조회하고, 정면 범위의 유효한 대상에게 피해를 적용한다.
// ヒット時に周囲のPawnを取得し、前方範囲内の有効な対象にダメージを適用する。
// ==================================================
void USingleMeleeAttackAbility::HandleHitEvent(FGameplayEventData Payload)
{
	AActor* Avatar = GetAvatarActorFromActorInfo();
	UAbilitySystemComponent* SourceASC = GetAbilitySystemComponentFromActorInfo();
	UTargetSelectorComponent* Selector = TargetSelector.Get();
	if (!IsActive() || !Avatar || !SourceASC || !Selector) return;

	// [1] 기존 피해 GE와 동일한 SetByCaller 값으로 이번 공격 피해를 확정한다.
	// [1] 既存のダメージGEと同じSetByCaller値で今回のダメージを確定する。
	const float Power = SourceASC->GetNumericAttribute(
		UTacticalCombatAttributeSet::GetBasicAttackPowerAttribute());
	const float Damage = Power * AttackVariants[ActiveVariantIndex].DamageMultiplier;
	if (Damage <= 0.f) return;

	FGameplayEffectSpecHandle Spec = MakeOutgoingGameplayEffectSpec(DamageEffectClass, GetAbilityLevel());
	if (!Spec.IsValid()) return;

	Spec.Data->SetSetByCallerMagnitude(TacticalGameplayTags::Data_Damage, Damage);

	// [2] 캡슐 표면에서 AttackReach만큼 확장한 구로 주변 Pawn을 한 번 조회한다.
	// [2] カプセル表面からAttackReach分広げた球で周囲のPawnを1回取得する。
	const FVector Origin = Avatar->GetActorLocation();
	const float Radius = Avatar->GetSimpleCollisionRadius() + AttackReach;
	const TArray<TEnumAsByte<EObjectTypeQuery>> ObjectTypes = {
		UEngineTypes::ConvertToObjectType(ECC_Pawn)
	};
	const TArray<AActor*> IgnoredActors = { Avatar };
	TArray<AActor*> Overlaps;

	UKismetSystemLibrary::SphereOverlapActors(
		Avatar, Origin, Radius, ObjectTypes, APawn::StaticClass(), IgnoredActors, Overlaps);

	// [3] 타격 순간의 대상 자격과 공격 시작 시 확정한 수평 방향을 확인한다.
	// [3] ヒット時点の対象資格と、攻撃開始時に確定した水平方向を確認する。
	const double MinDot = FMath::Cos(FMath::DegreesToRadians(static_cast<double>(HitHalfAngle)));
	for (AActor* Candidate : Overlaps)
	{
		if (!Selector->IsValidCandidate(Candidate)) continue;

		const FVector Direction = (Candidate->GetActorLocation() - Origin).GetSafeNormal2D();
		if (!Direction.IsNearlyZero() && FVector::DotProduct(AttackDirection, Direction) < MinDot)
		{
			continue;
		}

		UAbilitySystemComponent* TargetASC =
			UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Candidate);
		if (TargetASC)
		{
			SourceASC->ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), TargetASC);
		}
	}
}

// ==================================================
// 자연 종료와 중단을 구분해 StateTree에 전달한다.
// 自然終了と中断を区別し、StateTreeに結果を返す。
// ==================================================
void USingleMeleeAttackAbility::HandleMontageCompleted()
{
	if (IsActive()) EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void USingleMeleeAttackAbility::HandleMontageCancelled()
{
	if (IsActive()) EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
}