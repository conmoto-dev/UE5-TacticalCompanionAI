#include "AbilitySystem/Tasks/AbilityTask_LeapRepositionRun.h"

#include "AI/Targeting/Targetable.h"
#include "Abilities/GameplayAbility.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
	double GetSurfaceDistance(const AActor& Runner, const AActor& Target)
	{
		return FMath::Max(0.0, FVector::Dist2D(Runner.GetActorLocation(), Target.GetActorLocation())
			- Runner.GetSimpleCollisionRadius() - Target.GetSimpleCollisionRadius());
	}

	double GetYawToTarget(const ACharacter& Runner, const AActor& Target)
	{
		const FVector Offset = Target.GetActorLocation() - Runner.GetActorLocation();
		return Offset.SizeSquared2D() <= UE_SMALL_NUMBER ? Runner.GetActorRotation().Yaw : Offset.Rotation().Yaw;
	}

	bool CanLeap(double SurfaceDistance, double FacingError, const FLeapRepositionRunSettings& Settings)
	{
		return SurfaceDistance >= Settings.MinLeapDistance && SurfaceDistance <= Settings.MaxLeapDistance
			&& FMath::Abs(FacingError) <= Settings.AlignAngle;
	}
}

UAbilityTask_LeapRepositionRun* UAbilityTask_LeapRepositionRun::CreateLeapRepositionRun(
	UGameplayAbility* OwningAbility, AActor* TargetActor, const FLeapRepositionRunSettings& InSettings)
{
	UAbilityTask_LeapRepositionRun* Task = NewAbilityTask<UAbilityTask_LeapRepositionRun>(OwningAbility);
	Task->Target = TargetActor;
	Task->Settings = InSettings;
	Task->bTickingTask = true;
	return Task;
}

bool UAbilityTask_LeapRepositionRun::IsTargetAvailable() const
{
	AActor* Actor = Target.Get();
	return Actor && Actor->Implements<UTargetable>() && ITargetable::Execute_IsTargetable(Actor);
}

// ==================================================
// 시작 시에만 좌우 이탈 공간을 검사한다. 선회 도중 좌우를 다시 선택하지 않는다.
// 開始時に左右の離脱スペースを確認し、旋回中は左右を切り替えない。
// ==================================================
bool UAbilityTask_LeapRepositionRun::BeginExit(double TargetYaw, double SurfaceDistance)
{
	const UCapsuleComponent* Capsule = Runner->GetCapsuleComponent();
	const FVector Start = Capsule->GetComponentLocation();
	const double ExitLength = FMath::Max<double>(Capsule->GetScaledCapsuleRadius(),
		(Settings.MaxLeapDistance + Settings.ExitMargin - SurfaceDistance)
		/ FMath::Cos(FMath::DegreesToRadians(static_cast<double>(Settings.ExitAngle))));
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(LeapRepositionExit), false, Runner.Get());
	QueryParams.AddIgnoredActor(Target.Get());

	TurnSign = FMath::RandBool() ? 1.0 : -1.0;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		Heading = FRotator::NormalizeAxis(TargetYaw + 180.0 + TurnSign * Settings.ExitAngle);
		const FVector End = Start + FRotator(0.0, Heading, 0.0).Vector() * ExitLength;
		const bool bBlocked = Runner->GetWorld()->SweepTestByProfile(Start, End, Capsule->GetComponentQuat(),
			Capsule->GetCollisionProfileName(), Capsule->GetCollisionShape(), QueryParams);
		if (!bBlocked) return true;
		TurnSign = -TurnSign;
	}
	return false;
}

void UAbilityTask_LeapRepositionRun::Activate()
{
	Runner = Cast<ACharacter>(Ability->GetAvatarActorFromActorInfo());
	if (!Runner.IsValid() || !Runner->GetCharacterMovement() || !IsTargetAvailable()
		|| Settings.MinLeapDistance < 0.f || Settings.MaxLeapDistance <= Settings.MinLeapDistance
		|| Settings.RunSpeed <= 0.f || Settings.TurnRadius <= 0.f
		|| Settings.ExitAngle < 0.f || Settings.ExitAngle >= 90.f)
	{
		FinishRun(false);
		return;
	}

	// [1] 이미 정렬된 경우에는 이동 설정을 건드리지 않고 즉시 도약한다.
	// [1] 既に距離と向きが合っていれば、移動設定を変えずに跳躍する。
	const double SurfaceDistance = GetSurfaceDistance(*Runner.Get(), *Target.Get());
	const double TargetYaw = GetYawToTarget(*Runner.Get(), *Target.Get());
	Heading = Runner->GetActorRotation().Yaw;
	const double FacingError = FMath::FindDeltaAngleDegrees(Heading, TargetYaw);
	if (CanLeap(SurfaceDistance, FacingError, Settings))
	{
		FinishRun(true);
		return;
	}

	// [2] 도약 거리 밖에서는 접근하고, 근거리 또는 창 안에서 정렬에 실패하면 이탈한다.
	// [2] 遠距離では接近し、近距離または跳躍範囲内で向きが合わない場合は離脱する。
	if (SurfaceDistance > Settings.MaxLeapDistance)
	{
		Phase = ERunPhase::Approach;
	}
	else if (!BeginExit(TargetYaw, SurfaceDistance))
	{
		FinishRun(false);
		return;
	}

	// [3] 질주 중에는 이동 입력에 맞춰 몸을 돌린다.
	// [3] 走行中は移動入力に合わせて体を回す。
	UCharacterMovementComponent* Movement = Runner->GetCharacterMovement();
	PreviousWalkSpeed = Movement->MaxWalkSpeed;
	bPreviousOrientToMovement = Movement->bOrientRotationToMovement;
	bPreviousUseDesiredRotation = Movement->bUseControllerDesiredRotation;
	bPreviousUseControllerYaw = Runner->bUseControllerRotationYaw;
	bHasMovementOverride = true;
	Movement->MaxWalkSpeed = Settings.RunSpeed;
	Movement->bOrientRotationToMovement = true;
	Movement->bUseControllerDesiredRotation = false;
	Runner->bUseControllerRotationYaw = false;
}

// ==================================================
// 이탈은 고정 방위, 선회는 고정 회전 방향, 재진입은 현재 타겟 방위를 사용한다.
// 離脱は固定方位、旋回は固定の回転方向、再進入は現在のターゲット方位を使う。
// ==================================================
void UAbilityTask_LeapRepositionRun::TickTask(float DeltaTime)
{
	Super::TickTask(DeltaTime);
	Elapsed += DeltaTime;
	if (!Runner.IsValid() || !IsTargetAvailable() || Elapsed >= Settings.MaxRunTime)
	{
		FinishRun(false);
		return;
	}

	const double Distance = GetSurfaceDistance(*Runner.Get(), *Target.Get());
	const double TargetYaw = GetYawToTarget(*Runner.Get(), *Target.Get());
	const double HeadingError = FMath::FindDeltaAngleDegrees(Heading, TargetYaw);
	const double MaxStep = FMath::RadiansToDegrees(Settings.RunSpeed / Settings.TurnRadius) * DeltaTime;

	// [1] 추격당해 이탈 거리를 못 채워도 지정 시간 후에는 선회를 시작한다.
	// [1] 追走されて距離を確保できなくても、制限時間で旋回へ移る。
	if (Phase == ERunPhase::Exit && (Distance >= Settings.MaxLeapDistance + Settings.ExitMargin
		|| Elapsed >= Settings.MaxExitTime))
	{
		Phase = ERunPhase::Turn;
	}
	if (Phase == ERunPhase::Turn && FMath::Abs(HeadingError) < 90.0)
	{
		Phase = ERunPhase::Approach;
	}

	// [2] 재진입 중에만 실제 몸 방향으로 발동을 판정한다. 타겟이 안쪽으로 파고들면 종료한다.
	// [2] 再進入中のみ実際の体の向きで発動を判定する。内側に入られたら終了する。
	if (Phase == ERunPhase::Approach)
	{
		const double FacingError = FMath::FindDeltaAngleDegrees(Runner->GetActorRotation().Yaw, TargetYaw);
		if (CanLeap(Distance, FacingError, Settings))
		{
			FinishRun(true);
			return;
		}
		if (Distance < Settings.MinLeapDistance)
		{
			FinishRun(false);
			return;
		}
		Heading += FMath::Clamp(HeadingError, -MaxStep, MaxStep);
	}
	else if (Phase == ERunPhase::Turn)
	{
		Heading += TurnSign * MaxStep;
	}

	// [3] 처음 몸을 돌릴 때는 입력을 줄여, 등을 보인 채 전속력으로 밀려나지 않게 한다.
	// [3] 体を切り返す間は入力を抑え、後ろ向きに全速で滑るのを避ける。
	Heading = FRotator::NormalizeAxis(Heading);
	const FVector Direction = FRotator(0.0, Heading, 0.0).Vector();
	const float InputScale = FMath::Clamp(FVector::DotProduct(Runner->GetActorForwardVector(), Direction), 0.15, 1.0);
	Runner->AddMovementInput(Direction, InputScale);
}

void UAbilityTask_LeapRepositionRun::RestoreMovement()
{
	if (!bHasMovementOverride) return;
	bHasMovementOverride = false;
	if (!Runner.IsValid()) return;

	Runner->bUseControllerRotationYaw = bPreviousUseControllerYaw;
	if (UCharacterMovementComponent* Movement = Runner->GetCharacterMovement())
	{
		Movement->MaxWalkSpeed = PreviousWalkSpeed;
		Movement->bOrientRotationToMovement = bPreviousOrientToMovement;
		Movement->bUseControllerDesiredRotation = bPreviousUseDesiredRotation;
	}
}

void UAbilityTask_LeapRepositionRun::FinishRun(bool bReadyToLeap)
{
	RestoreMovement();
	if (ShouldBroadcastAbilityTaskDelegates())
	{
		OnRunFinished.ExecuteIfBound(bReadyToLeap);
	}
	EndTask();
}

void UAbilityTask_LeapRepositionRun::OnDestroy(bool bAbilityEnded)
{
	RestoreMovement();
	Super::OnDestroy(bAbilityEnded);
}