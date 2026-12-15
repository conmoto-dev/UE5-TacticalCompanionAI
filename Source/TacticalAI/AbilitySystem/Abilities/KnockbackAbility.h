#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "KnockbackAbility.generated.h"

class UAnimMontage;

// ==================================================
// 피격 이벤트로 전달받은 방향과 거리에 따라 넉백을 실행한다.
// 이동과 피격 몽타주를 함께 실행하고 이동 종료 시 Ability를 종료한다.
//
// 被弾イベントで通知された方向と距離に従ってノックバックを実行する。
// 移動と被弾モンタージュを同時に開始し、移動終了時にAbilityを終了する。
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
	// 넉백 이동 설정 / ノックバック移動設定
	// ==================================================

	// 넉백 이동에 걸리는 시간(초).
	// 같은 거리라면 값이 작을수록 빠르게 이동한다.
	// ノックバック移動にかかる時間（秒）。
	// 同じ距離の場合、値が小さいほど速く移動する。
	UPROPERTY(EditDefaultsOnly, Category = "Knockback|Movement",
		meta = (ClampMin = "0.01", Units = "s"))
	float KnockbackDuration = 0.3f;

	// ==================================================
	// 피격 애니메이션 / 被弾アニメーション
	// ==================================================

	// 넉백 시작 시 재생하는 피격 몽타주.
	// 미설정 시 넉백 이동만 실행한다.
	// ノックバック開始時に再生する被弾モンタージュ。
	// 未設定の場合はノックバック移動のみ実行する。
	UPROPERTY(EditDefaultsOnly, Category = "Knockback|Animation")
	TObjectPtr<UAnimMontage> HitMontage;

	// ==================================================
	// 넉백 이동 종료 / ノックバック移動終了
	// ==================================================

	// 목표 위치 도달 여부와 관계없이 이동 시간이 끝나면 종료한다.
	// 目標位置への到達にかかわらず、移動時間が終了した時点で終了する。
	UFUNCTION()
	void HandleMovementFinished();
};