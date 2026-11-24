#include "Characters/EnemyCharacter.h"
#include "Enemies/Encounter/EnemyEncounter.h"
#include "AbilitySystem/CombatHealthComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "AI/Targeting/EnemyTargetSelectorComponent.h"

AEnemyCharacter::AEnemyCharacter()
{
	PrimaryActorTick.bCanEverTick = false;

	// 적의 캡슐과 메시가 카메라의 Spring Arm 충돌 검사를 막지 않도록 한다.
	// 敵のカプセルとメッシュがカメラのSpring Armの衝突判定を遮らないようにする。
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	GetMesh()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	
	// 레벨에 배치되거나 런타임에 생성된 적에 AIController가 자동으로 빙의하도록 설정한다.
	// レベル配置または実行時生成された敵にAIControllerが自動で憑依するよう設定する。
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	
	TargetSelector = CreateDefaultSubobject<UEnemyTargetSelectorComponent>(TEXT("TargetSelector"));
	CombatHealthComponent = CreateDefaultSubobject<UCombatHealthComponent>(TEXT("CombatHealthComponent"));
}

void AEnemyCharacter::BeginPlay()
{
	Super::BeginPlay();

	// [1] HP 감시를 시작하기 전에 사망 통지를 받을 함수를 등록한다.
	// [1] HPの監視を開始する前に、死亡通知を受け取る関数を登録する。
	CombatHealthComponent->OnDeathStarted.AddDynamic(
		this, &AEnemyCharacter::HandleDeathStarted);

	// [2] 부모 클래스에서 초기화한 ASC의 체력 변경을 구독한다.
	// [2] 親クラスで初期化したASCの体力変更を購読する。
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		CombatHealthComponent->InitializeWithAbilitySystem(*ASC);
	}
}

void AEnemyCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	CombatHealthComponent->OnDeathStarted.RemoveDynamic(
		this, &AEnemyCharacter::HandleDeathStarted);

	Super::EndPlay(EndPlayReason);
}

void AEnemyCharacter::HandleDeathStarted()
{
	// [1] 사망한 적의 이동용 캡슐이 플레이어와 동료를 막지 않도록 한다.
	// [1] 死亡した敵の移動用カプセルがプレイヤーと仲間を遮らないようにする。
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// [2] 소속 인카운터에 멤버 사망을 통지한다.
	// [2] 所属エンカウンターにメンバーの死亡を通知する。
	if (AEnemyEncounter* Encounter = GetEncounter())
	{
		Encounter->NotifyMemberDied(this);
	}
}

void AEnemyCharacter::SetEncounter(AEnemyEncounter* InEncounter)
{ OwningEncounter = InEncounter; }

AEnemyEncounter* AEnemyCharacter::GetEncounter() const
{ return OwningEncounter.Get(); }

UTargetSelectorComponent* AEnemyCharacter::GetTargetSelector() const 
{ return TargetSelector; }