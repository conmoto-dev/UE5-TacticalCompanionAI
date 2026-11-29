#include "AI/Components/AttackPatternHistoryComponent.h"

#include "Abilities/GameplayAbility.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "NativeGameplayTags.h"
#include "TacticalAI.h"

UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_Ability_Attack, "Ability.Attack");

// ==================================================
// 소유자의 ASC에서 어빌리티 활성화 알림을 구독한다.
// 所有者のASCからアビリティの発動通知を受け取る。
// ==================================================
void UAttackPatternHistoryComponent::BeginPlay()
{
	Super::BeginPlay();

	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
	if (!ASC) return;

	OwnerAbilitySystem = ASC;
	ASC->AbilityActivatedCallbacks.AddUObject(this, &UAttackPatternHistoryComponent::HandleAbilityActivated);
}

void UAttackPatternHistoryComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UAbilitySystemComponent* ASC = OwnerAbilitySystem.Get())
	{
		ASC->AbilityActivatedCallbacks.RemoveAll(this);
	}
	OwnerAbilitySystem.Reset();
	LastPatternTag = FGameplayTag();
	ConsecutiveUseCount = 0;

	Super::EndPlay(EndPlayReason);
}

// ==================================================
// 공격 GA의 활성화를 1회로 기록한다. 피격·명중 및 몽타주 결과는 집계와 무관하다.
// 攻撃GAの発動を1回として記録する。被弾・命中やモンタージュの結果は集計に影響しない。
// ==================================================
void UAttackPatternHistoryComponent::HandleAbilityActivated(UGameplayAbility* Ability)
{
	if (!Ability) return;

	// [1] Ability.Attack 하위의 명시적 Asset Tag 하나로 공격 패턴을 식별한다.
	// [1] Ability.Attack配下に明示されたAsset Tagを一つ使って攻撃パターンを識別する。
	FGameplayTag PatternTag;
	for (const FGameplayTag& Tag : Ability->GetAssetTags())
	{
		if (!Tag.MatchesTag(TAG_Ability_Attack) || Tag == TAG_Ability_Attack) continue;
		if (PatternTag.IsValid())
		{
			UE_LOG(LogTacticalAI, Warning, TEXT("攻撃パターンのタグが複数あるため、使用履歴を更新しません。Ability=%s"),
				*GetNameSafe(Ability));
			return;
		}
		PatternTag = Tag;
	}
	if (!PatternTag.IsValid()) return;

	// [2] 같은 패턴은 누적하고, 다른 패턴이 활성화되면 1회부터 기록한다.
	// [2] 同じパターンは加算し、別のパターンが発動した場合は1回から記録する。
	ConsecutiveUseCount = GetConsecutiveUseCount(PatternTag) + 1;
	LastPatternTag = PatternTag;
}

int32 UAttackPatternHistoryComponent::GetConsecutiveUseCount(FGameplayTag PatternTag) const
{
	return PatternTag == LastPatternTag ? ConsecutiveUseCount : 0;
}
