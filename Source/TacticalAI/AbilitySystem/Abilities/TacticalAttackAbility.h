#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "GameplayEffectTypes.h"
#include "TacticalAttackAbility.generated.h"

class UCombatHitEffect;
class UGameplayEffect;
struct FCombatHitContext;

// ==================================================
// 공격 Ability의 공통 설정 및 적중 처리.
//
// 자식 Ability가 공격 판정과 피해량 확정 시점을 결정한다.
// 부모 Ability는 피해 Spec 생성, 피해 적용 및 추가 효과 실행을 담당한다.
//
// 攻撃Abilityの共通設定およびヒット処理。
//
// 派生Abilityが攻撃判定とダメージ量の確定タイミングを決定する。
// 基底AbilityはダメージSpecの生成、ダメージ適用、追加効果の実行を担当する。
// ==================================================
UCLASS(Abstract, Blueprintable)
class TACTICALAI_API UTacticalAttackAbility : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UTacticalAttackAbility();

protected:
	// ==================================================
	// 피해 설정 / ダメージ設定
	// ==================================================

	// Data.Damage로 전달받은 피해량을 대상에게 적용하는 Gameplay Effect.
	// Data.Damageで受け取ったダメージ量を対象に適用するGameplay Effect。
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack|Damage")
	TSubclassOf<UGameplayEffect> DamageEffectClass;

	// ==================================================
	// 피해 Spec 생성 / ダメージSpecの生成
	// ==================================================

	// 호출 시점의 기본 공격력에 피해 배율을 적용하여 Spec을 생성한다.
	// 피해량 확정 시점과 생성된 Spec의 보관은 자식 Ability가 결정한다.
	// 呼び出し時点の基礎攻撃力にダメージ倍率を掛けてSpecを生成する。
	// ダメージ量の確定タイミングと生成したSpecの保持は派生Abilityが決定する。
	FGameplayEffectSpecHandle MakeDamageSpec(float DamageMultiplier) const;

	// ==================================================
	// 공격 적중 처리 / 攻撃のヒット処理
	// ==================================================

	// 대상 한 명에게 피해를 적용한 후 생존한 대상에게 추가 효과를 적용한다.
	// 対象1体にダメージを適用し、生存している場合は追加効果を適用する。
	void ApplyAttackHit(const FCombatHitContext& Context,
		const FGameplayEffectSpecHandle& DamageSpec) const;

private:
	// ==================================================
	// 적중 시 추가 효과 / ヒット時の追加効果
	// ==================================================

	// 공격 적중 시 대상에게 적용할 추가 효과 목록.
	// 효과의 종류와 설정값을 공격별로 지정한다.
	// 攻撃命中時に対象へ適用する追加効果の一覧。
	// 効果の種類と設定値を攻撃ごとに指定する。
	UPROPERTY(EditAnywhere, Instanced, Category = "Attack|Hit")
	TArray<TObjectPtr<UCombatHitEffect>> HitEffects;

	// 적중 정보를 전달하여 설정된 추가 효과를 실행한다.
	// ヒット情報を渡し、設定された追加効果を実行する。
	void ApplyHitEffects(const FCombatHitContext& Context) const;
};