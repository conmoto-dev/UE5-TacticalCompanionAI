#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "AbilitySystem/Interfaces/AbilityRangeProvider.h"
#include "SingleMeleeAttackAbility.generated.h"

class UAnimMontage;
class UGameplayEffect;
class UTargetSelectorComponent;

// ==================================================
// 한 번의 근접공격에 사용할 몽타주와 피해 배율.
// 1回の近接攻撃に使用するモンタージュとダメージ倍率。
// ==================================================
USTRUCT(BlueprintType)
struct TACTICALAI_API FSingleMeleeAttackVariant
{
	GENERATED_BODY()

	// 이 공격을 선택했을 때 한 번 재생할 몽타주.
	// この攻撃が選ばれたときに1回再生するモンタージュ。
	UPROPERTY(EditAnywhere, Category = "Melee Attack")
	TObjectPtr<UAnimMontage> Montage = nullptr;

	// 기본 공격력에 곱하는 피해 배율.
	// 基礎攻撃力に乗算するダメージ倍率。
	UPROPERTY(EditAnywhere, Category = "Melee Attack", meta = (ClampMin = "0.0"))
	float DamageMultiplier = 1.f;
};

// ==================================================
// 단발 근접공격. 발동 시 방향과 모션을 정하고 타격 시점에 범위를 검사한다.
// 単発の近接攻撃。発動時に方向とモーションを決め、ヒット時に範囲を判定する。
// ==================================================
UCLASS(Abstract, Blueprintable)
class TACTICALAI_API USingleMeleeAttackAbility : public UGameplayAbility,
	public IAbilityRangeProvider
{
	GENERATED_BODY()

public:
	USingleMeleeAttackAbility();

	virtual bool TryGetEngageDistance(
		const FGameplayAbilityActorInfo& ActorInfo,
		float& OutDistance) const override;

protected:
	virtual void ActivateAbility(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo,
		const FGameplayEventData* TriggerEventData) override;

private:
	// ==================================================
	// 공격 설정 / 攻撃設定
	// ==================================================

	// 같은 거리 조건에서 선택 가능한 단발 공격 목록.
	// 同じ距離条件で選択できる単発攻撃の一覧。
	UPROPERTY(EditAnywhere, Category = "Melee Attack")
	TArray<FSingleMeleeAttackVariant> AttackVariants;

	// 같은 공격을 연속 사용할 때마다 해당 공격의 가중치에 곱하는 값.
	// 同じ攻撃を連続使用するたびに、その攻撃の重みに乗算する値。
	UPROPERTY(EditAnywhere, Category = "Melee Attack", meta = (ClampMin = "0.01", ClampMax = "1.0"))
	float RepeatWeightMultiplier = 0.5f;

	// 시전자 캡슐 표면에서 바깥쪽으로 닿는 거리(cm).
	// 使用者のカプセル表面から外側に届く距離(cm)。
	UPROPERTY(EditAnywhere, Category = "Melee Attack|Hit", meta = (ClampMin = "0.0", Units = "cm"))
	float AttackReach = 150.f;

	// 공격 정면에서 한쪽으로 허용하는 수평 각도. 60이면 전체 판정각은 120도.
	// 攻撃正面から片側に許容する水平角度。60の場合、判定範囲全体は120度。
	UPROPERTY(EditAnywhere, Category = "Melee Attack|Hit", meta = (ClampMin = "0.0", ClampMax = "180.0"))
	float HitHalfAngle = 60.f;

	// Data.Damage를 받아 피해를 적용하는 Gameplay Effect.
	// Data.Damageを受け取り、ダメージを適用するGameplay Effect。
	UPROPERTY(EditAnywhere, Category = "Melee Attack|Hit")
	TSubclassOf<UGameplayEffect> DamageEffectClass;

	// ==================================================
	// 공격 실행 / 攻撃実行
	// ==================================================
	int32 SelectVariant() const;

	UFUNCTION()
	void HandleHitEvent(FGameplayEventData Payload);

	UFUNCTION()
	void HandleMontageCompleted();

	UFUNCTION()
	void HandleMontageCancelled();

	// 캐릭터별 GA 인스턴스에 유지하는 모션 선택 이력.
	// キャラクターごとのGAインスタンスに保持するモーション選択履歴。
	int32 LastVariantIndex = INDEX_NONE;
	float LastVariantWeight = 1.f;

	int32 ActiveVariantIndex = INDEX_NONE;
	FVector AttackDirection = FVector::ForwardVector;
	TWeakObjectPtr<UTargetSelectorComponent> TargetSelector;
};