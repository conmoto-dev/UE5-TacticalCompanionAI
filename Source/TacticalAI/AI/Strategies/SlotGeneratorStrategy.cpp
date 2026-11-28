#include "AI/Strategies/SlotGeneratorStrategy.h"

#include "GameFramework/Actor.h"

bool USlotGeneratorStrategy::ShouldReposition(const FSlotGenContext& Context,
	const FVector& CommittedSlot, float TimeSinceCommit) const
{
	// [1] 커밋 슬롯에서 타겟을 못 때리면 재배치.
	// [1] コミットスロットからターゲットを撃てないなら再配置。
	const AActor* Target = Context.PrimaryTarget.Get();
	if (!Target) return false;

	const float SurfaceDist =
		FVector::Dist2D(CommittedSlot, Target->GetActorLocation()) - Context.BaseRadius;
	if (SurfaceDist > Context.AttackRange) return true;

	// [2] 인지한 적(타겟 포함)의 몸통이 커밋 슬롯을 덮으면 도착할 수 없음 → 재배치.
	//     타겟이 슬롯 쪽으로 이동한 경우와 다른 적이 슬롯 위에 선 경우를 함께 처리한다.
	// [2] 知覚した敵（ターゲット含む）の胴体がコミットスロットを覆うと到着できない → 再配置。
	//     ターゲットがスロット側へ移動した場合と、他の敵がスロット上に立った場合を併せて処理する。
	for (const TWeakObjectPtr<const AActor>& EnemyPtr : Context.PerceivedEnemies)
	{
		const AActor* Enemy = EnemyPtr.Get();
		if (!Enemy) continue;

		const float BlockRadius = Enemy->GetSimpleCollisionRadius() + BodyClearance;
		if (FVector::DistSquared2D(CommittedSlot, Enemy->GetActorLocation()) < FMath::Square(BlockRadius))
		{
			return true;
		}
	}

	return false;
}