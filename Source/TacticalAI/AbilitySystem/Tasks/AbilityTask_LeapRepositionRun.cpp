#include "AbilitySystem/Tasks/AbilityTask_LeapRepositionRun.h"

#include "AI/Targeting/Targetable.h"
#include "Abilities/GameplayAbility.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
	// 선회 중 실제 이동 방향이 입력 방향을 따라가는 데 필요한 가속도를 추정할 때 쓰는 목표 각도(도).
	// CharacterMovement는 매 프레임 속도를 입력 방향으로 약 (GroundFriction + MaxAcceleration / 속도) 비율로
	// 당기므로, 정상 선회 시 지연 각도는 근사적으로 선회 각속도 / 그 비율이 된다.
	// 旋回中に実際の移動方向を入力方向へ追従させるための加速度を見積もる際の目標角度(度)。
	// CharacterMovementは毎フレーム、速度を入力方向へ約(GroundFriction + MaxAcceleration / 速度)の割合で
	// 引き寄せるため、定常旋回時の遅れ角は近似的に旋回角速度 / その割合となる。
	constexpr double MaxSlipAngleDegrees = 8.0;

	double GetSurfaceDistance(const AActor& Runner, const AActor& Target)
	{
		return FMath::Max(0.0, FVector::Dist2D(Runner.GetActorLocation(), Target.GetActorLocation())
			- Runner.GetSimpleCollisionRadius() - Target.GetSimpleCollisionRadius());
	}

	double GetYawToLocation(const ACharacter& Runner, const FVector& Location)
	{
		const FVector Offset = Location - Runner.GetActorLocation();
		return Offset.SizeSquared2D() <= UE_SMALL_NUMBER ? Runner.GetActorRotation().Yaw : Offset.Rotation().Yaw;
	}

	bool CanLeap(double SurfaceDistance, double FacingError, const FLeapRepositionRunSettings& Settings)
	{
		return SurfaceDistance >= Settings.MinLeapDistance && SurfaceDistance <= Settings.MaxLeapDistance
			&& FMath::Abs(FacingError) <= Settings.AlignAngle;
	}
}

UAbilityTask_LeapRepositionRun::UAbilityTask_LeapRepositionRun(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bTickingTask = true;
}

// ==================================================
// GA에서 Task를 생성하고 타겟과 설정을 복사한다.
// GAからTaskを生成し、ターゲットと設定をコピーする。
// ==================================================
UAbilityTask_LeapRepositionRun* UAbilityTask_LeapRepositionRun::CreateLeapRepositionRun(
	UGameplayAbility* OwningAbility, AActor* TargetActor, const FLeapRepositionRunSettings& InSettings)
{
	UAbilityTask_LeapRepositionRun* Task = NewAbilityTask<UAbilityTask_LeapRepositionRun>(OwningAbility);
	Task->Target = TargetActor;
	Task->Settings = InSettings;
	return Task;
}

// ==================================================
// 타겟이 존재하고 공격 대상으로 지정 가능한 상태인지 확인한다.
// ターゲットが存在し、攻撃対象として指定可能な状態かを確認する。
// ==================================================
bool UAbilityTask_LeapRepositionRun::IsTargetAvailable() const
{
	AActor* Actor = Target.Get();
	return Actor && Actor->Implements<UTargetable>() && ITargetable::Execute_IsTargetable(Actor);
}

// ==================================================
// 시작 시에만 좌우 이탈 공간을 검사한다. 이 결과는 이탈 방향만 정하고, 선회 방향은 Turn 진입 시 정한다.
// 開始時に左右の離脱スペースを確認する。この結果は離脱方向のみを決め、旋回方向はTurn開始時に決める。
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

	double ExitSideSign = FMath::RandBool() ? 1.0 : -1.0;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		Heading = FRotator::NormalizeAxis(TargetYaw + 180.0 + ExitSideSign * Settings.ExitAngle);
		const FVector End = Start + FRotator(0.0, Heading, 0.0).Vector() * ExitLength;
		const bool bBlocked = Runner->GetWorld()->SweepTestByProfile(Start, End, Capsule->GetComponentQuat(),
			Capsule->GetCollisionProfileName(), Capsule->GetCollisionShape(), QueryParams);
		if (!bBlocked) return true;
		ExitSideSign = -ExitSideSign;
	}
	return false;
}

// ==================================================
// 즉시 도약·접근·이탈 중 시작 구간을 정하고, 질주 중의 이동 설정을 덮어쓴다.
// 即時跳躍・接近・離脱のうち開始区間を決め、走行中の移動設定を上書きする。
// ==================================================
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
	const double AimYaw = GetYawToLocation(*Runner.Get(), GetAimLocation());
	Heading = Runner->GetActorRotation().Yaw;
	const double FacingError = FMath::FindDeltaAngleDegrees(Heading, AimYaw);
	if (CanLeap(SurfaceDistance, FacingError, Settings))
	{
		FinishRun(true);
		return;
	}

	// [2] 최대 도약 거리보다 멀면 접근한다. 너무 가깝거나 도약 가능 거리에서 몸 방향이 맞지 않으면 이탈한다.
	// [2] 遠距離では接近し、近距離または跳躍範囲内で向きが合わない場合は離脱する。
	if (SurfaceDistance > Settings.MaxLeapDistance)
	{
		Phase = ERunPhase::Approach;
	}
	else if (!BeginExit(GetYawToLocation(*Runner.Get(), Target->GetActorLocation()), SurfaceDistance))
	{
		FinishRun(false);
		return;
	}

	// [3] 복원용으로 현재 이동 설정을 저장한다.
	// [3] 復元用に現在の移動設定を保存する。
	UCharacterMovementComponent* Movement = Runner->GetCharacterMovement();
	PreviousWalkSpeed = Movement->MaxWalkSpeed;
	PreviousMaxAcceleration = Movement->MaxAcceleration;
	bPreviousOrientToMovement = Movement->bOrientRotationToMovement;
	bPreviousUseDesiredRotation = Movement->bUseControllerDesiredRotation;
	bPreviousUseControllerYaw = Runner->bUseControllerRotationYaw;
	bHasMovementOverride = true;

	// [4] 선회 중 이동 방향의 지연을 줄이기 위해 필요한 가속도를 추정한다. 기존 값이 더 크면 유지한다.
	// [4] 旋回中の移動方向の遅れを抑える加速度を見積もる。既存値の方が大きければ維持する。
	const double TurnRateRadians = Settings.RunSpeed / Settings.TurnRadius;
	const double RequiredAcceleration = Settings.RunSpeed
		* (TurnRateRadians / FMath::DegreesToRadians(MaxSlipAngleDegrees) - Movement->GroundFriction);
	Movement->MaxAcceleration = FMath::Max(PreviousMaxAcceleration, static_cast<float>(RequiredAcceleration));

	// [5] 질주 중에는 이동 입력에 맞춰 몸을 돌린다.
	// [5] 走行中は移動入力に合わせて体を回す。
	Movement->MaxWalkSpeed = Settings.RunSpeed;
	Movement->bOrientRotationToMovement = true;
	Movement->bUseControllerDesiredRotation = false;
	Runner->bUseControllerRotationYaw = false;
}

// ==================================================
// 이탈은 고정 방위, 선회는 선회 방향, 재진입은 조준점 방위를 사용한다.
// 離脱は固定方位、旋回は旋回方向、再進入は照準点の方位を使う。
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

	const FVector AimLocation = GetAimLocation();
	const double Distance = GetSurfaceDistance(*Runner.Get(), *Target.Get());
	const double AimYaw = GetYawToLocation(*Runner.Get(), AimLocation);
	const double HeadingError = FMath::FindDeltaAngleDegrees(Heading, AimYaw);
	const double MaxStep = FMath::RadiansToDegrees(Settings.RunSpeed / Settings.TurnRadius) * DeltaTime;

	// 구간이 바뀌면 같은 프레임에 다음 구간의 조건과 이동 입력까지 평가한다.
	// 区間が変わったフレームで次の区間の条件と移動入力も評価する。
	// [1] 돌아서 조준점을 정면으로 볼 때 MaxLeapDistance + ExitMargin만큼 거리가 남을 것으로 예상되면 선회를 시작한다.
	//     추격당해 거리를 못 채워도 제한 시간 후에는 선회한다. 선회 방향은 이 시점의 오차 부호로 정한다.
	// [1] 照準点を正面に捉えた時にMaxLeapDistance + ExitMargin以上の距離が残る見込みなら旋回を始める。
	//     追走されて距離を確保できなくても制限時間で旋回する。旋回方向はこの時点の誤差の符号で決める。
	if (Phase == ERunPhase::Exit)
	{
		const double CandidateSign = HeadingError >= 0.0 ? 1.0 : -1.0;
		const double RadiusSum = Runner->GetSimpleCollisionRadius() + Target->GetSimpleCollisionRadius();
		const double AlignSurfaceDistance = GetTangentAlignDistance(AimLocation, CandidateSign) - RadiusSum;
		const double TurnTargetDistance = Settings.MaxLeapDistance + Settings.ExitMargin;
		if (AlignSurfaceDistance >= TurnTargetDistance || Elapsed >= Settings.MaxExitTime)
		{
			TurnSign = CandidateSign;
			Phase = ERunPhase::Turn;
		}
	}

	// [2] 조준점이 반대편으로 확실히 넘어간 경우에만 선회 방향을 뒤집는다.
	// [2] 照準点が反対側へ明確に越えた場合のみ旋回方向を反転する。
	if (Phase == ERunPhase::Turn)
	{
		if (TurnSign * HeadingError < -Settings.TurnSideHysteresis)
		{
			TurnSign = -TurnSign;
		}
		if (FMath::Abs(HeadingError) < 90.0)
		{
			Phase = ERunPhase::Approach;
		}
	}

	// [3] 재진입 중에만 실제 몸 방향으로 발동을 판정한다. 타겟이 안쪽으로 파고들면 종료한다.
	// [3] 再進入中のみ実際の体の向きで発動を判定する。内側に入られたら終了する。
	if (Phase == ERunPhase::Approach)
	{
		const double FacingError = FMath::FindDeltaAngleDegrees(Runner->GetActorRotation().Yaw, AimYaw);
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

	// [4] 처음 몸을 돌릴 때는 입력을 줄여, 등을 보인 채 전속력으로 밀려나지 않게 한다.
	// [4] 体を切り返す間は入力を抑え、後ろ向きに全速で滑るのを避ける。
	Heading = FRotator::NormalizeAxis(Heading);
	const FVector Direction = FRotator(0.0, Heading, 0.0).Vector();
	const float InputScale = FMath::Clamp(FVector::DotProduct(Runner->GetActorForwardVector(), Direction), 0.15, 1.0);
	Runner->AddMovementInput(Direction, InputScale);
}

// ==================================================
// 타겟 위치를 수평 속도로 LeadTime만큼 앞당긴 조준점.
// ターゲット位置を水平速度でLeadTime分先行させた照準点。
// ==================================================
FVector UAbilityTask_LeapRepositionRun::GetAimLocation() const
{
	const AActor* Actor = Target.Get();
	if (!Actor) return FVector::ZeroVector;

	FVector Lead = Actor->GetVelocity() * Settings.LeadTime;
	Lead.Z = 0.0;
	return Actor->GetActorLocation() + Lead.GetClampedToMaxSize2D(Settings.MaxLeadDistance);
}

// ==================================================
// 선회원 위에서 조준점을 정면으로 보게 되는 지점은 조준점에서 그은 접선의 접점이다.
// 그 지점에서 조준점까지의 거리는 √(중심-조준점 거리² − 반경²).
// 旋回円上で照準点を正面に捉える地点は、照準点から引いた接線の接点である。
// その地点から照準点までの距離は√(中心〜照準点の距離² − 半径²)。
// ==================================================
double UAbilityTask_LeapRepositionRun::GetTangentAlignDistance(const FVector& AimLocation, double InTurnSign) const
{
	// [1] 우선회(+1)의 중심은 헤딩 오른쪽, 좌선회(-1)는 왼쪽에 둔다.
	// [1] 右旋回(+1)の中心は向きの右側、左旋回(-1)は左側に置く。
	const FVector RightDirection = FRotator(0.0, Heading + 90.0, 0.0).Vector();
	const FVector TurnCenter = Runner->GetActorLocation() + RightDirection * (InTurnSign * Settings.TurnRadius);

	// [2] 조준점이 선회원 안에 있으면 선회만으로는 정면을 볼 수 없다.
	// [2] 照準点が旋回円の内側にある場合、旋回だけでは正面に捉えられない。
	const double CenterDistanceSq = FVector::DistSquared2D(TurnCenter, AimLocation);
	const double RadiusSq = FMath::Square(static_cast<double>(Settings.TurnRadius));
	return CenterDistanceSq > RadiusSq ? FMath::Sqrt(CenterDistanceSq - RadiusSq) : -1.0;
}

// ==================================================
// 덮어쓴 이동 설정을 원래 값으로 되돌린다. 여러 종료 경로에서 호출돼도 한 번만 복원한다.
// 上書きした移動設定を元に戻す。複数の終了経路から呼ばれても一度だけ復元する。
// ==================================================
void UAbilityTask_LeapRepositionRun::RestoreMovement()
{
	if (!bHasMovementOverride) return;
	bHasMovementOverride = false;
	if (!Runner.IsValid()) return;

	Runner->bUseControllerRotationYaw = bPreviousUseControllerYaw;
	if (UCharacterMovementComponent* Movement = Runner->GetCharacterMovement())
	{
		Movement->MaxWalkSpeed = PreviousWalkSpeed;
		Movement->MaxAcceleration = PreviousMaxAcceleration;
		Movement->bOrientRotationToMovement = bPreviousOrientToMovement;
		Movement->bUseControllerDesiredRotation = bPreviousUseDesiredRotation;
	}
}

// ==================================================
// 이동 설정 복원 → 결과 통지 → Task 종료 순서로 처리한다.
// 移動設定の復元 → 結果通知 → Task終了の順に処理する。
// ==================================================
void UAbilityTask_LeapRepositionRun::FinishRun(bool bReadyToLeap)
{
	RestoreMovement();
	if (ShouldBroadcastAbilityTaskDelegates())
	{
		OnRunFinished.ExecuteIfBound(bReadyToLeap);
	}
	EndTask();
}

// ==================================================
// GA 종료·취소를 포함한 모든 종료 경로에서 이동 설정을 복원한다.
// GAの終了・キャンセルを含む全ての終了経路で移動設定を復元する。
// ==================================================
void UAbilityTask_LeapRepositionRun::OnDestroy(bool bAbilityEnded)
{
	RestoreMovement();
	Super::OnDestroy(bAbilityEnded);
}