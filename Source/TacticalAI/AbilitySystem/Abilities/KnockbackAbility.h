#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "KnockbackAbility.generated.h"

// ==================================================
// 피격 이벤트로 전달받은 방향과 충격 강도에 따라 넉백을 실행한다.
// 충격 강도를 바탕으로 이동 거리와 시간을 결정하며,
// 캐릭터에 설정된 피격 몽타주를 재생한다.
// 몽타주 설정 여부와 관계없이 이동 종료 시 Ability를 종료한다.
//
// 被弾イベントで通知された方向と衝撃の強さに応じてノックバックを実行する。
// 衝撃の強さに基づいて移動距離と移動時間を決定し、
// キャラクターに設定された被弾モンタージュを再生する。
// モンタージュの設定有無にかかわらず、移動終了時にAbilityを終了する。
// ==================================================
UCLASS(Abstract, Blueprintable)
class TACTICALAI_API UKnockbackAbility : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UKnockbackAbility();

	// ==================================================
	// 피격 이벤트 발동 조건 / 被弾イベントの発動条件
	// ==================================================

	virtual bool ShouldAbilityRespondToEvent(
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayEventData* Payload) const override;

protected:
	// ==================================================
	// 넉백 실행 / ノックバックの実行
	// ==================================================

	virtual void ActivateAbility(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo,
		const FGameplayEventData* TriggerEventData) override;

private:
	// ==================================================
	// 넉백 이동 종료 / ノックバック移動終了
	// ==================================================

	// 목표 위치 도달 여부와 관계없이 이동 시간이 끝나면 종료한다.
	// 目標位置への到達にかかわらず、移動時間が終了した時点で終了する。
	UFUNCTION()
	void HandleMovementFinished();
};