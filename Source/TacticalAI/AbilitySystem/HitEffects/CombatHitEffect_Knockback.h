#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/HitEffects/CombatHitEffect.h"
#include "CombatHitEffect_Knockback.generated.h"

// ==================================================
// 정규화된 충돌 강도와 속도에 적용할 보간 방식.
// 正規化した衝撃の強さと速度に適用する補間方式。
// ==================================================
UENUM(BlueprintType)
enum class EKnockbackEasing : uint8
{
	// 입력값에 비례하여 증가한다.
	// 入力値に比例して増加する。
	Linear UMETA(DisplayName = "Linear"),

	// 초반에는 완만하고 후반에 급격히 증가한다.
	// 前半は緩やかに、後半は急激に増加する。
	EaseIn UMETA(DisplayName = "Ease In"),

	// 초반에는 급격하고 후반에 완만하게 증가한다.
	// 前半は急激に、後半は緩やかに増加する。
	EaseOut UMETA(DisplayName = "Ease Out"),

	// 양 끝에서는 완만하고 중간 구간에서 급격히 증가한다.
	// 両端では緩やかに、中間付近で急激に増加する。
	EaseInOut UMETA(DisplayName = "Ease In Out")
};

// ==================================================
// 충돌 강도와 속도에 따라 넉백 거리를 계산하고 피격자에게 전달한다.
// 실제 이동과 피격 애니메이션은 피격자의 Ability가 담당한다.
//
// 衝撃の強さと速度に応じてノックバック距離を算出し、被弾対象に通知する。
// 実際の移動と被弾アニメーションは被弾側のAbilityが担当する。
// ==================================================
UCLASS(DisplayName = "Knockback")
class TACTICALAI_API UCombatHitEffect_Knockback : public UCombatHitEffect
{
	GENERATED_BODY()

public:
	// ==================================================
	// 적중 정보를 바탕으로 넉백 방향과 이동 거리를 전달한다.
	// ヒット情報を基にノックバック方向と移動距離を通知する。
	// ==================================================
	virtual void Apply(const FCombatHitContext& Context) const override;

private:
	// ==================================================
	// 넉백 거리 / ノックバック距離
	// ==================================================

	// 최소 넉백 거리(cm). 최종 배율이 0일 때 적용한다.
	// 最小ノックバック距離(cm)。最終倍率が0の場合に適用する。
	UPROPERTY(EditAnywhere, Category = "Knockback", meta = (ClampMin = "0.0", Units = "cm"))
	float MinDistance = 50.f;

	// 최대 넉백 거리(cm). 최종 배율이 1일 때 적용한다.
	// 最大ノックバック距離(cm)。最終倍率が1の場合に適用する。
	UPROPERTY(EditAnywhere, Category = "Knockback", meta = (ClampMin = "0.0", Units = "cm"))
	float MaxDistance = 400.f;

	// ==================================================
	// 충돌 강도 보정 / 衝撃の強さの補正
	// ==================================================

	// 정규화된 충돌 강도(0~1)에 적용할 보간 방식.
	// 正規化した衝撃の強さ(0～1)に適用する補間方式。
	UPROPERTY(EditAnywhere, Category = "Knockback")
	EKnockbackEasing ImpactEasing = EKnockbackEasing::EaseInOut;

	// ==================================================
	// 충돌 속도 보정 / 衝突速度の補正
	// ==================================================

	// 충돌 속도를 정규화하는 기준 수평 속도(cm/s).
	// 이 속도 이상이면 정규화된 속도는 1이 된다.
	// 衝突速度を正規化する基準水平速度(cm/s)。
	// この速度以上の場合、正規化した速度は1になる。
	UPROPERTY(EditAnywhere, Category = "Knockback", meta = (ClampMin = "1.0", Units = "cm/s"))
	float ReferenceSpeed = 1500.f;

	// 정규화된 충돌 속도(0~1)에 적용할 보간 방식.
	// 속도 정보가 없는 공격에는 속도 보정을 적용하지 않는다.
	// 正規化した衝突速度(0～1)に適用する補間方式。
	// 速度情報がない攻撃には速度補正を適用しない。
	UPROPERTY(EditAnywhere, Category = "Knockback")
	EKnockbackEasing SpeedEasing = EKnockbackEasing::Linear;

	// ==================================================
	// 넉백 거리 계산 / ノックバック距離の算出
	// ==================================================
	float CalculateDistance(const FCombatHitContext& Context) const;
};