#include "AbilitySystem/Tags/BlockingTagCondition.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"

bool FBlockingTagCondition::IsBlocked(const AActor* ActorToCheck) const
{
	// [1] 검사할 액터나 차단 태그가 없으면 조건에 걸리지 않는다.
	// [1] 判定対象のActorまたはブロック対象のタグがなければ条件に該当しない。
	if (!ActorToCheck || BlockedTags.IsEmpty()) return false;

	// [2] 대상 ASC가 보유한 태그 중 차단 목록과 일치하는 태그가 있는지 확인한다.
	// [2] 対象のASCが持つタグに、ブロック対象のタグと一致するものがあるか確認する。
	const UAbilitySystemComponent* ASC =
		UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(
			ActorToCheck, /*LookForComponent=*/true);

	return ASC && ASC->HasAnyMatchingGameplayTags(BlockedTags);
}