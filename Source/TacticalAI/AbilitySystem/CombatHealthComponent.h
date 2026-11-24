#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CombatHealthComponent.generated.h"

class UAbilitySystemComponent;
struct FOnAttributeChangeData;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnCombatDeathStarted);

// ==================================================
// 전투 HP가 0이 되면 ASC에 사망 상태를 부여하고 소유 액터에 통지한다.
// 戦闘HPが0になったとき、ASCに死亡状態を付与して所有Actorに通知する。
// ==================================================
UCLASS(ClassGroup=(Combat), meta=(BlueprintSpawnableComponent))
class TACTICALAI_API UCombatHealthComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	// ==================================================
	// 초기 HP 적용 후 소유 액터의 ASC에서 체력 변경을 구독한다.
	// 初期HPの適用後、所有ActorのASCで体力変更を購読する。
	// ==================================================
	void InitializeWithAbilitySystem(UAbilitySystemComponent& InAbilitySystem);

	// 사망 상태가 부여된 직후 권한 측에서 발생한다.
	// 死亡状態が付与された直後に権限側で発生する。
	UPROPERTY(BlueprintAssignable, Category = "Combat Health")
	FOnCombatDeathStarted OnDeathStarted;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	// ==================================================
	// 전투 HP 변경 구독
	// 戦闘HP変更の購読
	// ==================================================
	void HandleHealthChanged(const FOnAttributeChangeData& ChangeData);

	TWeakObjectPtr<UAbilitySystemComponent> ObservedAbilitySystem;
	FDelegateHandle HealthChangedHandle;
};