#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "BlockingTagCondition.generated.h"

class AActor;

// ==================================================
// 지정한 액터의 ASC가 차단 태그를 하나라도 보유했는지 검사한다.
// 指定したActorのASCがブロック対象のタグを一つでも持つか判定する。
// ==================================================
USTRUCT(BlueprintType)
struct TACTICALAI_API FBlockingTagCondition
{
	GENERATED_BODY()

	// 검사할 액터가 이 목록의 태그를 하나라도 보유하면 차단한다.
	// 判定対象のActorが一覧のタグを一つでも持っていればブロックする。
	UPROPERTY(EditAnywhere, Category = "Tags")
	FGameplayTagContainer BlockedTags;

	bool IsBlocked(const AActor* ActorToCheck) const;
};