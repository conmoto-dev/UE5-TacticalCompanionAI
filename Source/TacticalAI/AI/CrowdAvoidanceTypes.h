#pragma once
#include "CoreMinimal.h"
#include "CrowdAvoidanceTypes.generated.h"

UENUM(BlueprintType)
enum class ECrowdAvoidanceRole : uint8
{
	Leader   UMETA(DisplayName = "Leader"),    // 플레이어 빙의. 아무도 안 피함.
	Normal   UMETA(DisplayName = "Normal"),    // 일반 동료.
	Yielding UMETA(DisplayName = "Yielding"),  // 양보 중.
};

// Detour 비트마스크. 위 enum 순번(0,1,2)과는 별개의 비트값(1,2,4).
namespace CrowdGroupBits
{
	constexpr int32 Leader   = 1 << 0; // 1
	constexpr int32 Normal   = 1 << 1; // 2
	constexpr int32 Yielding = 1 << 2; // 4

	// 적 캐릭터. 위 enum의 역할 전환과 달리 적 AIController가 고정으로 지정한다.
	// 敵キャラクター。上のenumの役割切替とは異なり、敵AIControllerが固定で指定する。
	constexpr int32 Enemy    = 1 << 3; // 8

	// 파티 전체(플레이어 + 동료의 모든 역할). 적의 회피·무시 대상 지정에 사용한다.
	// パーティ全体（プレイヤー＋仲間の全役割）。敵の回避・無視対象の指定に使用する。
	constexpr int32 PartyAll = Leader | Normal | Yielding; // 7
}