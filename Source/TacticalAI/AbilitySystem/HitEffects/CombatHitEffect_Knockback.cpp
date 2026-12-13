#include "AbilitySystem/HitEffects/CombatHitEffect_Knockback.h"

#include "Abilities/GameplayAbilityTargetTypes.h"
#include "Abilities/GameplayAbilityTypes.h"
#include "AbilitySystem/Tags/TacticalGameplayTags.h"
#include "AbilitySystemComponent.h"
#include "GameFramework/Actor.h"

namespace
{
	// ==================================================
	// 정규화된 입력값에 선택한 보간 방식을 적용한다.
	// 正規化した入力値に指定された補間方式を適用する。
	// ==================================================
	float EvaluateEasing(float Value, EKnockbackEasing Easing)
	{
		const float Alpha = FMath::Clamp(Value, 0.f, 1.f);

		switch (Easing)
		{
		case EKnockbackEasing::Linear:
			return Alpha;

		case EKnockbackEasing::EaseIn:
			return FMath::InterpEaseIn(0.f, 1.f, Alpha, 2.f);

		case EKnockbackEasing::EaseOut:
			return FMath::InterpEaseOut(0.f, 1.f, Alpha, 2.f);

		case EKnockbackEasing::EaseInOut:
			return FMath::SmoothStep(0.f, 1.f, Alpha);
		}

		return Alpha;
	}
}

// ==================================================
// 충돌 강도와 속도에 따른 배율을 계산하고 넉백 거리로 변환한다.
// 衝撃の強さと速度に応じた倍率を算出し、ノックバック距離に変換する。
// ==================================================
float UCombatHitEffect_Knockback::CalculateDistance(const FCombatHitContext& Context) const
{
	// [1] 공격 판정에서 전달받은 충돌 강도에 보간을 적용한다.
	// [1] 攻撃判定から受け取った衝撃の強さに補間を適用する。
	const float ImpactMultiplier = EvaluateEasing(Context.NormalizedImpactStrength, ImpactEasing);

	// [2] 속도 정보가 있는 공격만 기준 속도에 따라 배율을 보정한다.
	// [2] 速度情報がある攻撃のみ、基準速度に応じて倍率を補正する。
	float SpeedMultiplier = 1.f;
	if (Context.ImpactSpeed.IsSet())
	{
		const float NormalizedSpeed = Context.ImpactSpeed.GetValue() / ReferenceSpeed;
		SpeedMultiplier = EvaluateEasing(NormalizedSpeed, SpeedEasing);
	}

	// [3] 두 배율을 곱한 결과로 최소 거리와 최대 거리 사이를 보간한다.
	// [3] 両方の倍率を掛け合わせた結果で、最小距離と最大距離の間を補間する。
	const float Strength = ImpactMultiplier * SpeedMultiplier;
	return FMath::Lerp(MinDistance, MaxDistance, Strength);
}

// ==================================================
// 피격자에게 넉백 방향과 기본 이동 거리를 전달한다.
// 被弾対象にノックバック方向と基本移動距離を通知する。
// ==================================================
void UCombatHitEffect_Knockback::Apply(const FCombatHitContext& Context) const
{
	// [1] 피해 적용 후에도 피격 대상과 ASC가 유효한지 확인한다.
	// [1] ダメージ適用後も被弾対象とASCが有効か確認する。
	AActor* Target = Context.Target.Get();
	UAbilitySystemComponent* TargetASC = Context.TargetASC.Get();
	if (!Target || !TargetASC) return;

	const FVector Direction = Context.ImpactDirection.GetSafeNormal2D();
	if (Direction.IsNearlyZero()) return;

	// [2] 피격 이벤트에 공격자, 대상 및 넉백 거리(cm)를 설정한다.
	// [2] 被弾イベントに攻撃者、対象、ノックバック距離(cm)を設定する。
	FGameplayEventData Reaction;
	Reaction.EventTag = TacticalGameplayTags::Event_Hit_Knockback;
	Reaction.Instigator = Context.Instigator.Get();
	Reaction.Target = Target;
	Reaction.EventMagnitude = CalculateDistance(Context);

	// [3] 적중 당시의 대상 위치와 충격 방향을 월드 좌표로 전달한다.
	// [3] ヒット時の対象位置と衝撃方向をワールド座標で渡す。
	auto* Contact = new FGameplayAbilityTargetData_LocationInfo();
	Contact->TargetLocation.LocationType = EGameplayAbilityTargetingLocationType::LiteralTransform;
	Contact->TargetLocation.LiteralTransform = FTransform(Direction.Rotation(), Context.TargetLocation);
	Reaction.TargetData.Add(Contact);

	// [4] 넉백의 발동 가능 여부와 실제 동작은 피격자의 Ability가 결정한다.
	// [4] ノックバックの発動可否と実際の動作は被弾側のAbilityが決定する。
	TargetASC->HandleGameplayEvent(Reaction.EventTag, &Reaction);
}