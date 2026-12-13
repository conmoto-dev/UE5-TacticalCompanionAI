#include "AbilitySystem/Abilities/TacticalAttackAbility.h"

#include "AbilitySystem/Attributes/TacticalCombatAttributeSet.h"
#include "AbilitySystem/HitEffects/CombatHitEffect.h"
#include "AbilitySystem/Tags/TacticalGameplayTags.h"
#include "AbilitySystemComponent.h"
#include "GameFramework/Actor.h"
#include "GameplayEffect.h"
#include "TacticalAI.h"

// ==================================================
// 공격 Ability 공통 실행 정책.
// 공격 종류와 네트워크 실행 정책은 자식 Ability에서 지정한다.
//
// 攻撃Ability共通の実行設定。
// 攻撃の種類とネットワーク実行ポリシーは派生Abilityで指定する。
// ==================================================
UTacticalAttackAbility::UTacticalAttackAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;

	ActivationOwnedTags.AddTag(TacticalGameplayTags::State_Attacking);

	ActivationBlockedTags.AddTag(TacticalGameplayTags::State_Attacking);
	ActivationBlockedTags.AddTag(TacticalGameplayTags::State_Dead);
}

// ==================================================
// 피해 Spec 생성
// 호출 시점의 공격력과 피해 배율로 피해량을 확정한다.
//
// ダメージSpecの生成
// 呼び出し時点の攻撃力とダメージ倍率でダメージ量を確定する。
// ==================================================
FGameplayEffectSpecHandle UTacticalAttackAbility::MakeDamageSpec(float DamageMultiplier) const
{
	UAbilitySystemComponent* SourceASC = GetAbilitySystemComponentFromActorInfo();
	if (!SourceASC || !DamageEffectClass) return FGameplayEffectSpecHandle();

	// [1] 현재 기본 공격력에 공격별 피해 배율을 적용한다.
	// [1] 現在の基礎攻撃力に攻撃ごとのダメージ倍率を適用する。
	const float BasicAttackPower = SourceASC->GetNumericAttribute(
		UTacticalCombatAttributeSet::GetBasicAttackPowerAttribute());

	const float Damage = BasicAttackPower * DamageMultiplier;
	if (Damage <= 0.f) return FGameplayEffectSpecHandle();

	// [2] 현재 Ability의 실행 정보를 사용하여 피해 Spec을 생성한다.
	// [2] 現在のAbilityの実行情報を使用してダメージSpecを生成する。
	FGameplayEffectSpecHandle DamageSpec =
		MakeOutgoingGameplayEffectSpec(DamageEffectClass, GetAbilityLevel());

	if (!DamageSpec.IsValid())
	{
		UE_LOG(LogTacticalAI, Warning, TEXT("ダメージSpecの生成に失敗しました。Ability=%s"),
			*GetNameSafe(this));

		return FGameplayEffectSpecHandle();
	}

	// [3] 피해 GE가 참조할 SetByCaller 값에 확정된 피해량을 설정한다.
	// [3] ダメージGEが参照するSetByCaller値に確定したダメージ量を設定する。
	DamageSpec.Data->SetSetByCallerMagnitude(TacticalGameplayTags::Data_Damage, Damage);

	return DamageSpec;
}

// ==================================================
// 공격 적중 처리
// 피해를 먼저 적용하고 생존한 대상에게 추가 효과를 적용한다.
//
// 攻撃のヒット処理
// ダメージ適用後、生存している対象に追加効果を適用する。
// ==================================================
void UTacticalAttackAbility::ApplyAttackHit(const FCombatHitContext& Context,
	const FGameplayEffectSpecHandle& DamageSpec) const
{
	UAbilitySystemComponent* SourceASC = Context.SourceASC.Get();
	UAbilitySystemComponent* TargetASC = Context.TargetASC.Get();
	if (!SourceASC || !TargetASC || !Context.Target.IsValid() || !DamageSpec.IsValid()) return;

	// [1] 예측 실행되는 공격도 피해와 추가 효과는 서버에서만 적용한다.
	// [1] 予測実行される攻撃も、ダメージと追加効果はサーバー側でのみ適用する。
	if (!SourceASC->IsOwnerActorAuthoritative()) return;

	// [2] 대상의 AttributeSet을 통해 피해를 반영한다.
	// [2] 対象のAttributeSetを通じてダメージを反映する。
	SourceASC->ApplyGameplayEffectSpecToTarget(*DamageSpec.Data.Get(), TargetASC);

	// [3] 피해 처리 중 대상이 파괴되거나 사망한 경우 추가 효과를 적용하지 않는다.
	// [3] ダメージ処理中に対象が破棄、または死亡した場合は追加効果を適用しない。
	if (!Context.Target.IsValid() || !Context.TargetASC.IsValid()) return;
	if (TargetASC->HasMatchingGameplayTag(TacticalGameplayTags::State_Dead)) return;

	ApplyHitEffects(Context);
}

// ==================================================
// 추가 적중 효과 실행
// 공격 BP에서 설정한 효과를 배열 순서대로 실행한다.
//
// 追加ヒット効果の実行
// 攻撃BPで設定した効果を配列順に実行する。
// ==================================================
void UTacticalAttackAbility::ApplyHitEffects(const FCombatHitContext& Context) const
{
	for (const UCombatHitEffect* HitEffect : HitEffects)
	{
		if (!HitEffect) continue;

		// 이전 효과의 실행으로 대상이 파괴되거나 사망할 수 있다.
		// 直前の効果によって対象が破棄、または死亡する場合がある。
		UAbilitySystemComponent* TargetASC = Context.TargetASC.Get();
		if (!TargetASC || !Context.Target.IsValid()) break;
		if (TargetASC->HasMatchingGameplayTag(TacticalGameplayTags::State_Dead)) break;

		HitEffect->Apply(Context);
	}
}