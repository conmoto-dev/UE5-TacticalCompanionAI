#include "AbilitySystem/HitEffects/CombatHitEffect_Knockback.h"

#include "Abilities/GameplayAbilityTargetTypes.h"
#include "Abilities/GameplayAbilityTypes.h"
#include "AbilitySystem/Tags/TacticalGameplayTags.h"
#include "AbilitySystemComponent.h"
#include "GameFramework/Actor.h"

// ==================================================
// 공격의 기본 넉백 강도에 적중 위치에 따른 배율을 적용한다.
// 攻撃の基本ノックバック強度にヒット位置に応じた倍率を適用する。
// ==================================================
float UCombatHitEffect_Knockback::CalculateKnockbackPower(
	const FCombatHitContext& Context) const
{
	// [1] 정면에 가까울수록 강하게, 가장자리에 스칠수록 약하게 보정한다.
	// [1] 正面に近いほど強く、かすり当たりほど弱く補正する。
	const float ImpactMultiplier =
		FMath::SmoothStep(0.f, 1.f, Context.NormalizedImpactStrength);

	// [2] 피격자의 저항을 적용하기 전의 충격 강도를 계산한다.
	// [2] 被弾対象の耐性を適用する前のノックバック強度を算出する。
	return KnockbackPower * ImpactMultiplier;
}

// ==================================================
// 피격자에게 넉백 방향과 충격 강도를 전달한다.
// 被弾対象にノックバック方向とノックバック強度を通知する。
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

	// [2] 적중 위치에 따른 충격 강도가 0이면 넉백 이벤트를 송신하지 않는다.
	// [2] ヒット位置に応じたノックバック強度が0の場合はイベントを送信しない。
	const float Power = CalculateKnockbackPower(Context);
	if (Power <= 0.f) return;

	// [3] 피격 이벤트에 공격자, 대상 및 충격 강도를 설정한다.
	// [3] 被弾イベントに攻撃者、対象、ノックバック強度を設定する。
	FGameplayEventData Reaction;
	Reaction.EventTag = TacticalGameplayTags::Event_Hit_Knockback;
	Reaction.Instigator = Context.Instigator.Get();
	Reaction.Target = Target;
	Reaction.EventMagnitude = Power;

	// [4] 적중 당시의 대상 위치와 충격 방향을 월드 좌표로 전달한다.
	// [4] ヒット時の対象位置と衝撃方向をワールド座標で渡す。
	auto* Contact = new FGameplayAbilityTargetData_LocationInfo();
	Contact->TargetLocation.LocationType = EGameplayAbilityTargetingLocationType::LiteralTransform;
	Contact->TargetLocation.LiteralTransform = FTransform(Direction.Rotation(), Context.TargetLocation);
	Reaction.TargetData.Add(Contact);

	// [5] 넉백의 발동 가능 여부와 실제 동작은 피격자의 Ability가 결정한다.
	// [5] ノックバックの発動可否と実際の動作は被弾側のAbilityが決定する。
	TargetASC->HandleGameplayEvent(Reaction.EventTag, &Reaction);
}