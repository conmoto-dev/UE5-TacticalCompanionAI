#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "CharacterAnimationSet.generated.h"

class UAnimMontage;

// ==================================================
// 캐릭터 공통 몽타주 설정.
//
// 여러 캐릭터가 공유하는 기본 몽타주를 Ability 태그별로 관리한다.
// 캐릭터별 설정의 우선순위는 캐릭터가 결정하며,
// 몽타주의 재생과 종료 처리는 각 Gameplay Ability가 담당한다.
//
// キャラクター共通のモンタージュ設定。
//
// 複数のキャラクターで共有する基本モンタージュをAbilityタグ別に管理する。
// キャラクター固有の設定との優先順位はキャラクター側で決定し、
// モンタージュの再生と終了処理は各Gameplay Abilityが担当する。
// ==================================================
UCLASS()
class TACTICALAI_API UCharacterAnimationSet : public UDataAsset
{
	GENERATED_BODY()

public:
	// ==================================================
	// 몽타주 조회 / モンタージュ取得
	// ==================================================

	// 지정한 Ability 태그와 정확히 일치하는 몽타주를 반환한다.
	// 등록되지 않았거나 몽타주가 지정되지 않은 경우 nullptr을 반환한다.
	//
	// 指定したAbilityタグと完全一致するモンタージュを返す。
	// 未登録またはモンタージュが未設定の場合はnullptrを返す。
	UAnimMontage* FindMontage(FGameplayTag AbilityTag) const
	{
		return Montages.FindRef(AbilityTag).Get();
	}

private:
	// ==================================================
	// 공통 몽타주 설정 / 共通モンタージュ設定
	// ==================================================

	// Ability 태그별로 사용할 기본 몽타주.
	// 이 에셋을 참조하는 캐릭터들이 공통으로 사용한다.
	//
	// Abilityタグ別に使用する基本モンタージュ。
	// このアセットを参照するキャラクター間で共有する。
	UPROPERTY(EditAnywhere, Category = "Animation",
		meta = (Categories = "Ability"))
	TMap<FGameplayTag, TObjectPtr<UAnimMontage>> Montages;
};