// TacticalCrowdFollowingComponent.cpp
#include "AI/Components/TacticalCrowdFollowingComponent.h"

UTacticalCrowdFollowingComponent::UTacticalCrowdFollowingComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void UTacticalCrowdFollowingComponent::BeginPlay()
{
	Super::BeginPlay();
}

void UTacticalCrowdFollowingComponent::ApplyRole(ECrowdAvoidanceRole CrowdRole)
{
	// 상태가 안 바뀌었으면 일찍 반환 (불필요한 재등록 방지).
	if (bHasInitializedState && CachedRole == CrowdRole) return;
	CachedRole = CrowdRole;
	bHasInitializedState = true;
	
	SetCrowdAvoidanceRangeMultiplier(CrowdAvoidanceRangeMultiplier);
	
	using namespace CrowdGroupBits;
	
	// 그룹 비트:
	//  Leader(1)   : 아무도 안 피함.
	//  Normal(2)   : 일반 동료. 리더·동료·양보자·적 모두 회피.
	//  Yielding(4) : 양보 중. 리더·동료·적을 피함.
	//  Enemy(8)    : 적. 그룹 설정은 적 AIController가 담당한다.
	switch (CrowdRole)
	{
	case ECrowdAvoidanceRole::Leader:
		SetAvoidanceGroup(Leader);
		SetGroupsToAvoid(0);
		SetGroupsToIgnore(Normal | Yielding);
		break;
	case ECrowdAvoidanceRole::Yielding:
		SetAvoidanceGroup(Yielding);
		SetGroupsToAvoid(Leader | Normal | Enemy);
		SetGroupsToIgnore(0);
		break;
	case ECrowdAvoidanceRole::Normal:
	default:
		SetAvoidanceGroup(Normal);
		SetGroupsToAvoid(Leader | Normal | Yielding | Enemy);
		SetGroupsToIgnore(0);
		break;
	}
}