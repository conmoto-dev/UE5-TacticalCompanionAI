#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "AttackPatternHistoryComponent.generated.h"

class UAbilitySystemComponent;
class UGameplayAbility;

// ==================================================
// 소유자의 ASC에서 활성화한 마지막 공격 패턴과 연속 사용 횟수를 기록한다.
// 所有者のASCで発動した直近の攻撃パターンと連続使用回数を記録する。
// ==================================================
UCLASS(ClassGroup=(TacticalAI), meta=(BlueprintSpawnableComponent))
class TACTICALAI_API UAttackPatternHistoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	// ==================================================
	// 후보 패턴의 연속 사용 횟수. 직전 공격과 다르면 0을 반환한다.
	// 候補パターンの連続使用回数。直前の攻撃と異なる場合は0を返す。
	// ==================================================
	int32 GetConsecutiveUseCount(FGameplayTag PatternTag) const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void HandleAbilityActivated(UGameplayAbility* Ability);

	// ==================================================
	// 활성화 알림을 구독한 ASC와 소유자별 공격 이력
	// 発動通知を購読したASCと所有者ごとの攻撃履歴
	// ==================================================
	TWeakObjectPtr<UAbilitySystemComponent> OwnerAbilitySystem;
	FGameplayTag LastPatternTag;
	int32 ConsecutiveUseCount = 0;
};
