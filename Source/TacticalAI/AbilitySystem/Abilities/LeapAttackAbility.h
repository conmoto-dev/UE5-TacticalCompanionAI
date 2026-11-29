#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "AbilitySystem/Interfaces/AbilityRangeProvider.h"
#include "AbilitySystem/Tasks/AbilityTask_LeapRepositionRun.h"
#include "LeapAttackAbility.generated.h"

class ACharacter;
class UAnimMontage;
class UGameplayEffect;
class UMotionWarpingComponent;
class UTargetSelectorComponent;

// ==================================================
// 재배치 질주 후 착지 목표를 고정하고, 몸통에 접촉한 대상마다 도약당 한 번 피해를 준다.
// 再配置走行後に着地目標を固定し、胴体に接触した対象ごとに跳躍1回につき1度ダメージを与える。
// ==================================================
UCLASS(Abstract, Blueprintable)
class TACTICALAI_API ULeapAttackAbility : public UGameplayAbility, public IAbilityRangeProvider
{
	GENERATED_BODY()

public:
	ULeapAttackAbility();

	virtual bool TryGetEngageDistance(const FGameplayAbilityActorInfo& ActorInfo, float& OutDistance) const override;

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

private:
	// ==================================================
	// 준비 질주와 공중 이동 / 準備走行と空中移動
	// ==================================================

	// 선회 질주의 속도, 도약 허용 거리와 각도.
	// 旋回走行の速度、跳躍を許す距離と角度。
	UPROPERTY(EditAnywhere, Category = "Leap|Run")
	FLeapRepositionRunSettings RunSettings;

	// LeapLanding 워핑 구간과 이륙·접촉 종료 Notify를 포함하는 도약 몽타주.
	// LeapLandingのワープ区間と、離陸・接触終了Notifyを含む跳躍モンタージュ。
	UPROPERTY(EditAnywhere, Category = "Leap|Flight")
	TObjectPtr<UAnimMontage> LeapMontage;

	// 수평 도약 거리(cm). 0은 LeapLanding 워핑 구간의 원본 수평 변위, 양수는 지정한 거리.
	// 水平跳躍距離(cm)。0ならLeapLanding区間の元の水平変位、正の値なら指定距離。
	UPROPERTY(EditAnywhere, Category = "Leap|Flight", meta = (ClampMin = "0.0", Units = "cm"))
	float LeapDistanceOverride = 0.f;

	// ==================================================
	// 몸통 접촉 판정 / 胴体の接触判定
	// ==================================================

	// 캡슐 중심 기준 몸통 판정 중심의 로컬 오프셋(cm). X는 전방, Z는 위쪽.
	// カプセル中心からの胴体判定のローカルオフセット(cm)。Xは前方、Zは上方向。
	UPROPERTY(EditAnywhere, Category = "Leap|Hit", meta = (Units = "cm"))
	FVector ContactOffset = FVector::ZeroVector;

	// 몸통 판정 구의 반경(cm). 0이면 캐릭터의 실제 충돌 반경을 사용한다.
	// 胴体判定球の半径(cm)。0ならキャラクターの実際のコリジョン半径を使用する。
	UPROPERTY(EditAnywhere, Category = "Leap|Hit", meta = (ClampMin = "0.0", Units = "cm"))
	float ContactRadius = 0.f;

	// 기본 공격력에 적용할 배율.
	// 基礎攻撃力に掛ける倍率。
	UPROPERTY(EditAnywhere, Category = "Leap|Hit", meta = (ClampMin = "0.0"))
	float DamageMultiplier = 1.f;

	// Data.Damage로 피해량을 받는 GE.
	// Data.Damageでダメージ量を受け取るGE。
	UPROPERTY(EditAnywhere, Category = "Leap|Hit")
	TSubclassOf<UGameplayEffect> DamageEffectClass;

	void HandleRunFinished(bool bReadyToLeap);

	UFUNCTION()
	void HandleTakeoff(FGameplayEventData Payload);

	UFUNCTION()
	void HandleContactEnd(FGameplayEventData Payload);

	UFUNCTION()
	void HandleMovementUpdated(float DeltaSeconds, FVector OldLocation, FVector OldVelocity);

	UFUNCTION()
	void CloseContact();

	UFUNCTION()
	void HandleCompleted();

	UFUNCTION()
	void HandleCancelled();

	float GetLeapDistance(ACharacter& Runner) const;
	void SampleContact();
	FVector GetContactCenter(const ACharacter& Runner) const;

	// ==================================================
	// 이번 도약의 워프 목표, 이동 콜백과 대상별 피해 이력
	// 今回のワープ目標、移動コールバック、対象別のダメージ履歴
	// ==================================================
	TWeakObjectPtr<ACharacter> RunCharacter;
	TWeakObjectPtr<UMotionWarpingComponent> MotionWarping;
	TWeakObjectPtr<UTargetSelectorComponent> TargetSelector;
	TWeakObjectPtr<AActor> RunTarget;
	TSet<TWeakObjectPtr<AActor>> HitActors;
	FVector LeapDirection = FVector::ForwardVector;
	ECollisionResponse PreviousPawnResponse = ECR_Block;
	FVector PreviousContactCenter = FVector::ZeroVector;

	UPROPERTY(Transient)
	FGameplayEffectSpecHandle ContactDamageSpec;

	bool bContactOpen = false;
	bool bTookOff = false;
};