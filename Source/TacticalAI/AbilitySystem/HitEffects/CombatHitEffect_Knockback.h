#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/HitEffects/CombatHitEffect.h"
#include "CombatHitEffect_Knockback.generated.h"

// ==================================================
// 공격의 기본 넉백 강도와 적중 위치를 바탕으로
// 충격 강도를 계산하고 피격자에게 전달한다.
// 넉백 저항, 이동 거리와 시간, 피격 애니메이션은
// 피격자의 Ability가 담당한다.
//
// 攻撃の基本ノックバック強度とヒット位置に基づいて
// 衝撃の強さを算出し、被弾対象に通知する。
// ノックバック耐性、移動距離と時間、被弾アニメーションは
// 被弾側のAbilityが処理する。
// ==================================================
UCLASS(DisplayName = "Knockback")
class TACTICALAI_API UCombatHitEffect_Knockback : public UCombatHitEffect
{
	GENERATED_BODY()

public:
	// ==================================================
	// 적중 정보를 바탕으로 넉백 방향과 충격 강도를 전달한다.
	// ヒット情報を基にノックバック方向と衝撃の強さを通知する。
	// ==================================================
	virtual void Apply(const FCombatHitContext& Context) const override;

private:
	// ==================================================
	// 넉백 설정 / ノックバック設定
	// ==================================================

	// 공격의 기본 넉백 강도. 값이 클수록 강하게 밀어낸다.
	// 적중 위치와 피격자의 넉백 저항에 따라 실제 이동 거리와 시간이 결정된다.
	// 攻撃の基本ノックバック強度。値が大きいほど強く吹き飛ばす。
	// ヒット位置と被弾対象のノックバック耐性に応じて実際の移動距離と時間が決まる。
	UPROPERTY(EditAnywhere, Category = "Knockback", meta = (ClampMin = "0.0"))
	float KnockbackPower = 100.f;

	// ==================================================
	// 적중 위치에 따른 넉백 강도 계산
	// ヒット位置に応じたノックバック強度の算出
	// ==================================================
	float CalculateKnockbackPower(const FCombatHitContext& Context) const;
};