#include "AbilitySystem/Abilities/KnockbackAbility.h"

#include "Abilities/GameplayAbilityTargetTypes.h"
#include "Abilities/GameplayAbilityTypes.h"
#include "Abilities/Tasks/AbilityTask_ApplyRootMotionMoveToForce.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "AbilitySystem/Tags/TacticalGameplayTags.h"
#include "Animation/AnimMontage.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/RootMotionSource.h"
#include "TacticalAI.h"

namespace
{
	// ==================================================
	// 피격 이벤트에서 넉백 방향과 충격 강도를 읽는다.
	// 被弾イベントからノックバック方向と衝撃の強さを取得する。
	// ==================================================
	bool TryReadKnockbackEvent(
		const FGameplayEventData* Payload,
		FVector& OutDirection,
		float& OutPower)
	{
		// [1] 넉백 이벤트와 충격 강도를 확인한다.
		// [1] ノックバックイベントと衝撃の強さを確認する。
		if (!Payload || Payload->EventTag != TacticalGameplayTags::Event_Hit_Knockback)
		{
			return false;
		}

		const float Power = Payload->EventMagnitude;
		if (!FMath::IsFinite(Power) || Power <= 0.f) return false;

		// [2] 공격자가 전달한 TargetData의 형식을 확인한다.
		// [2] 攻撃側から通知されたTargetDataの型を確認する。
		if (Payload->TargetData.Num() == 0) return false;

		const FGameplayAbilityTargetData* TargetData = Payload->TargetData.Get(0);
		if (!TargetData ||
			TargetData->GetScriptStruct() != FGameplayAbilityTargetData_LocationInfo::StaticStruct())
		{
			return false;
		}

		const auto* Contact =
			static_cast<const FGameplayAbilityTargetData_LocationInfo*>(TargetData);

		if (Contact->TargetLocation.LocationType !=
			EGameplayAbilityTargetingLocationType::LiteralTransform)
		{
			return false;
		}

		// [3] 회전에 기록된 월드 방향을 수평 단위 벡터로 변환한다.
		// [3] 回転に記録されたワールド方向を水平単位ベクトルに変換する。
		const FVector Direction = Contact->TargetLocation.LiteralTransform
			.GetUnitAxis(EAxis::X).GetSafeNormal2D();

		if (Direction.ContainsNaN() || Direction.IsNearlyZero()) return false;

		OutDirection = Direction;
		OutPower = Power;
		return true;
	}
}

// ==================================================
// 넉백 Ability의 실행 정책 및 GameplayTag 설정.
// ノックバックAbilityの実行ポリシーおよびGameplayTag設定。
// ==================================================
UKnockbackAbility::UKnockbackAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;

	// [1] 피격 반응 Ability를 식별한다.
	// [1] 被弾リアクションAbilityを識別する。
	FGameplayTagContainer AssetTags = GetAssetTags();
	AssetTags.AddTag(TacticalGameplayTags::Ability_Reaction_Knockback);
	SetAssetTags(AssetTags);

	// [2] 넉백 이벤트를 수신하면 발동을 시도한다.
	// [2] ノックバックイベントを受信すると発動を試みる。
	FAbilityTriggerData& Trigger = AbilityTriggers.AddDefaulted_GetRef();
	Trigger.TriggerTag = TacticalGameplayTags::Event_Hit_Knockback;
	Trigger.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;

	// [3] 넉백 중에는 상태 태그를 부여하고 재발동을 제한한다.
	// [3] ノックバック中は状態タグを付与し、再発動を制限する。
	ActivationOwnedTags.AddTag(TacticalGameplayTags::State_Knockback);

	ActivationBlockedTags.AddTag(TacticalGameplayTags::State_Dead);
	ActivationBlockedTags.AddTag(TacticalGameplayTags::State_Knockback);

	// [4] 실행 중인 공격을 취소하고 넉백 종료까지 공격 발동을 차단한다.
	// [4] 実行中の攻撃をキャンセルし、ノックバック終了まで攻撃の発動を制限する。
	CancelAbilitiesWithTag.AddTag(TacticalGameplayTags::Ability_Attack);
	BlockAbilitiesWithTag.AddTag(TacticalGameplayTags::Ability_Attack);
}

// ==================================================
// 공격 취소 및 상태 태그 부여 전에 피격 이벤트의 유효성을 확인한다.
// 攻撃キャンセルおよび状態タグ付与の前に被弾イベントの有効性を確認する。
// ==================================================
bool UKnockbackAbility::ShouldAbilityRespondToEvent(
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayEventData* Payload) const
{
	if (!ActorInfo || !Payload) return false;
	if (!Super::ShouldAbilityRespondToEvent(ActorInfo, Payload)) return false;

	// [1] 피격 대상과 이동 가능한 캐릭터인지 확인한다.
	// [1] 被弾対象および移動可能なキャラクターであることを確認する。
	const ACharacter* Character = Cast<ACharacter>(ActorInfo->AvatarActor.Get());
	if (!Character || Payload->Target.Get() != Character) return false;

	const UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
	if (!IsValid(Movement) || !Movement->IsActive() || Movement->MovementMode == MOVE_None)
	{
		return false;
	}

	// [2] 넉백 방향과 충격 강도가 유효한 이벤트만 발동을 허용한다.
	// [2] ノックバック方向と衝撃の強さが有効なイベントのみ発動を許可する。
	FVector Direction;
	float Power;
	return TryReadKnockbackEvent(Payload, Direction, Power);
}

// ==================================================
// 넉백 이동과 피격 몽타주를 실행한다.
// ノックバック移動と被弾モンタージュを実行する。
// ==================================================
void UKnockbackAbility::ActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	// [1] 발동 시점의 캐릭터와 넉백 방향 및 충격 강도를 확인한다.
	// [1] 発動時点のキャラクター、ノックバック方向、衝撃の強さを確認する。
	ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo());

	FVector Direction;
	float Power;
	if (!Character || !TryReadKnockbackEvent(TriggerEventData, Direction, Power))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// [2] 충격 강도에 따라 이동 거리와 시간을 결정한다.
	// 강도 100을 기준으로 400cm를 0.4초 동안 이동한다.
	// [2] 衝撃の強さに応じて移動距離と移動時間を決定する。
	// 強度100を基準に400cmを0.4秒かけて移動する。
	const float Distance = Power * 4.f;
	const float Duration = 0.4f * FMath::Sqrt(Power / 100.f);
	const FVector Destination = Character->GetActorLocation() + Direction * Distance;

	// [3] 기존 이동 모드를 유지하면서 목표 위치까지 이동한다.
	// [3] 現在の移動モードを維持しながら目標位置まで移動する。
	UAbilityTask_ApplyRootMotionMoveToForce* MovementTask =
		UAbilityTask_ApplyRootMotionMoveToForce::ApplyRootMotionMoveToForce(
			this,
			NAME_None,
			Destination,
			Duration,
			false,
			MOVE_Walking,
			true,
			nullptr,
			ERootMotionFinishVelocityMode::ClampVelocity,
			FVector::ZeroVector,
			0.f);

	if (!MovementTask)
	{
		UE_LOG(LogTacticalAI, Warning,
			TEXT("ノックバック移動Taskの生成に失敗しました。Character=%s"),
			*GetNameSafe(Character));

		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// [4] 장애물 등으로 목표 위치에 도달하지 못한 경우에도 종료한다.
	// [4] 障害物などで目標位置に到達できなかった場合も終了する。
	MovementTask->OnTimedOut.AddDynamic(
		this, &UKnockbackAbility::HandleMovementFinished);

	MovementTask->OnTimedOutAndDestinationReached.AddDynamic(
		this, &UKnockbackAbility::HandleMovementFinished);

	MovementTask->ReadyForActivation();

	// [5] 캐릭터에 설정된 넉백 몽타주가 있으면 이동과 함께 재생한다.
	// [5] キャラクターにノックバックモンタージュが設定されていれば移動と同時に再生する。
	if (!IsActive()) return;

	const ATacticalCharacterBase* TacticalCharacter =
		Cast<ATacticalCharacterBase>(Character);

	UAnimMontage* Montage = TacticalCharacter
		? TacticalCharacter->FindAbilityMontage(
			TacticalGameplayTags::Ability_Reaction_Knockback)
		: nullptr;

	if (Montage)
	{
		UAbilityTask_PlayMontageAndWait* MontageTask =
			UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
				this,
				NAME_None,
				Montage,
				1.f,
				NAME_None,
				true);

		if (MontageTask)
		{
			MontageTask->ReadyForActivation();
		}
	}
}

// ==================================================
// 이동 종료와 함께 넉백 상태 및 공격 발동 제한을 해제한다.
// 移動終了と同時にノックバック状態および攻撃の発動制限を解除する。
// ==================================================
void UKnockbackAbility::HandleMovementFinished()
{
	if (!IsActive()) return;

	EndAbility(
		GetCurrentAbilitySpecHandle(),
		GetCurrentActorInfo(),
		GetCurrentActivationInfo(),
		true,
		false);
}