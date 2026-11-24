#include "AbilitySystem/CombatHealthComponent.h"

#include "AbilitySystem/Attributes/TacticalCombatAttributeSet.h"
#include "AbilitySystem/Tags/TacticalGameplayTags.h"
#include "AbilitySystemComponent.h"
#include "GameFramework/Actor.h"
#include "GameplayEffectTypes.h"

void UCombatHealthComponent::InitializeWithAbilitySystem(UAbilitySystemComponent& InAbilitySystem)
{
	// [1] 권한 측에서 소유 액터의 ASC를 한 번만 구독한다.
	// [1] 権限側で所有ActorのASCを一度だけ購読する。
	if (!GetOwner() || !GetOwner()->HasAuthority()) return;
	if (HealthChangedHandle.IsValid()) return;

	// [2] 피해가 반영된 후의 최종 HP를 확인한다.
	// [2] ダメージ適用後の最終HPを確認する。
	ObservedAbilitySystem = &InAbilitySystem;
	HealthChangedHandle = InAbilitySystem.GetGameplayAttributeValueChangeDelegate(
		UTacticalCombatAttributeSet::GetHealthAttribute())
		.AddUObject(this, &UCombatHealthComponent::HandleHealthChanged);
}

void UCombatHealthComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UAbilitySystemComponent* ASC = ObservedAbilitySystem.Get())
	{
		ASC->GetGameplayAttributeValueChangeDelegate(
			UTacticalCombatAttributeSet::GetHealthAttribute())
			.Remove(HealthChangedHandle);
	}

	HealthChangedHandle.Reset();
	ObservedAbilitySystem.Reset();

	Super::EndPlay(EndPlayReason);
}

void UCombatHealthComponent::HandleHealthChanged(const FOnAttributeChangeData& ChangeData)
{
	// [1] 양수였던 HP가 0 이하로 떨어진 경우에만 사망을 처리한다.
	// [1] 正のHPが0以下になった場合のみ死亡を処理する。
	if (ChangeData.OldValue <= 0.f || ChangeData.NewValue > 0.f) return;

	UAbilitySystemComponent* ASC = ObservedAbilitySystem.Get();
	if (!ASC || ASC->HasMatchingGameplayTag(TacticalGameplayTags::State_Dead)) return;
	
	// [2] 이벤트 수신자가 사망 상태를 즉시 조회할 수 있도록 태그를 먼저 부여한다.
	// [2] イベント受信側が死亡状態をすぐに参照できるよう、先にタグを付与する。
	ASC->AddLooseGameplayTag(TacticalGameplayTags::State_Dead);
	
	ASC->CancelAllAbilities();
	
	OnDeathStarted.Broadcast();
}