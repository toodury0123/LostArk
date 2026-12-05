// Fill out your copyright notice in the Description page of Project Settings.


#include "Player/LostArkPlayerController.h"

#include "Blueprint/AIBlueprintHelperLibrary.h"

#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"	

#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

#include "GameFramework/SpringArmComponent.h"

#include "Player/LostArkCharacter.h"
#include "Monster/BaseMonster.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "InputKeyEventArgs.h"
#include "Navigation/PathFollowingComponent.h"

ALostArkPlayerController::ALostArkPlayerController()
{
	// ViewPort ���� Mouse Ȱ��ȭ �ڵ�
    bShowMouseCursor = true;
    bEnableClickEvents = true;
    bEnableMouseOverEvents = true;
	DefaultMouseCursor = EMouseCursor::Default;
}

void ALostArkPlayerController::BeginPlay()
{
    Super::BeginPlay();

	bShowMouseCursor = true;
	bEnableClickEvents = true;
	bEnableMouseOverEvents = true;

	SetShowMouseCursor(true);

	CurrentMouseCursor = EMouseCursor::Default;

	FInputModeGameAndUI InputMode;
	InputMode.SetHideCursorDuringCapture(false);
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);

    if (ULocalPlayer* LocalPlayer = GetLocalPlayer())
    {
        if (UEnhancedInputLocalPlayerSubsystem* Subsystem =
            LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
        {
            Subsystem->AddMappingContext(IMC_LostArk, 0);
        }
    }
	LockMove(5.0f);
}

void ALostArkPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	// �����̽��ٷ� ���� �����̵��� �����Ѵ�.
	if (IsValid(InputComponent))
	{
		InputComponent->BindKey(EKeys::SpaceBar, IE_Pressed, this, &ALostArkPlayerController::OnSlide);
		InputComponent->BindKey(EKeys::Two, IE_Pressed, this, &ALostArkPlayerController::OnGrenade);
		InputComponent->BindKey(EKeys::Z, IE_Pressed, this, &ALostArkPlayerController::OnPersonalSkill);
#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
		InputComponent->BindKey(EKeys::X, IE_Pressed, this, &ALostArkPlayerController::OnFillIdentityGauge);
#endif
		InputComponent->BindKey(EKeys::T, IE_Pressed, this, &ALostArkPlayerController::ToggleAutoMove);
	}

	if (UEnhancedInputComponent* EnhancedInput =
		Cast<UEnhancedInputComponent>(InputComponent))
	{
		EnhancedInput->BindAction(ia_RightClick, ETriggerEvent::Triggered, this, &ALostArkPlayerController::Move);
		EnhancedInput->BindAction(ia_MouseWheel, ETriggerEvent::Triggered, this, &ALostArkPlayerController::Zoom);
		EnhancedInput->BindAction(ia_LeftClick, ETriggerEvent::Triggered, this, &ALostArkPlayerController::OnLeftClick);
		EnhancedInput->BindAction(ia_Bomb, ETriggerEvent::Started, this, &ALostArkPlayerController::OnBomb
		);
	}
}

bool ALostArkPlayerController::InputKey(const FInputKeyEventArgs& Params)
{
	if ((Params.Event == IE_Pressed || Params.Event == IE_DoubleClick)
		&& Params.Key != EKeys::T && IsAutoMoveActive())
	{
		CancelCurrentMove();
	}

	return Super::InputKey(Params);
}

bool ALostArkPlayerController::IsAutoMoveActive() const
{
	if (!AutoMoveRequestId.IsValid())
	{
		return false;
	}

	const UPathFollowingComponent* PathFollowing = FindComponentByClass<UPathFollowingComponent>();
	return IsValid(PathFollowing) && PathFollowing->GetStatus() != EPathFollowingStatus::Idle
		&& PathFollowing->GetCurrentRequestId() == AutoMoveRequestId;
}

void ALostArkPlayerController::ToggleAutoMove()
{
	if (IsAutoMoveActive())
	{
		CancelCurrentMove();
		return;
	}

	const ALostArkCharacter* PlayerCharacter = Cast<ALostArkCharacter>(GetPawn());
	FVector Destination;
	if (!bCanMove || !IsValid(PlayerCharacter) || PlayerCharacter->IsActionLocked()
		|| PlayerCharacter->IsMovementLocked() || !GetMouseWorldLocation(Destination))
	{
		return;
	}

	// 누른 순간의 커서 지점으로 경로를 한 번만 요청한다.
	UAIBlueprintHelperLibrary::SimpleMoveToLocation(this, Destination);
	const UPathFollowingComponent* PathFollowing = FindComponentByClass<UPathFollowingComponent>();
	if (IsValid(PathFollowing) && PathFollowing->GetStatus() != EPathFollowingStatus::Idle)
	{
		AutoMoveRequestId = PathFollowing->GetCurrentRequestId();
	}
}

// 유효한 양수 시간에만 타이머를 등록해 0초 설정에서도 잠금이 남지 않게 한다.
void ALostArkPlayerController::LockMove(float Duration)
{
	GetWorldTimerManager().ClearTimer(MoveLockTimerHandle);
	bCanMove = !FMath::IsFinite(Duration) || Duration <= 0.f;
	if (bCanMove) { return; }
	CancelCurrentMove();
	GetWorldTimerManager().SetTimer(MoveLockTimerHandle, this,
		&ALostArkPlayerController::UnlockMove, Duration, false);
}

void ALostArkPlayerController::UnlockMove()
{
	bCanMove = true;
}

void ALostArkPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(MoveLockTimerHandle);
	Super::EndPlay(EndPlayReason);
}

bool ALostArkPlayerController::GetMouseWorldLocation(FVector& OutLocation)
{
	FHitResult Hit;
	bool bHit = GetHitResultUnderCursor(ECC_Visibility, false, Hit);

	if (!bHit)
	{
		return false;
	}

	OutLocation = Hit.ImpactPoint;
	return true;
}

void ALostArkPlayerController::OnLeftClick(const FInputActionValue& InputValue)
{
	ALostArkCharacter* PlayerCharacter =
		Cast<ALostArkCharacter>(GetPawn());

	if (!PlayerCharacter)
	{
		return;
	}

	// ��ų ��� ���̸� ��Ŭ�� �Է� ����
	if (PlayerCharacter->IsActionLocked() || PlayerCharacter->IsMovementLocked())
	{
		UE_LOG(LogTemp, Error, TEXT("LEFT CLICK BLOCKED BY ACTION LOCK"));
		return;
	}
	
	FHitResult Hit;
	FVector2D CursorPosition;
	if (!GetMousePosition(CursorPosition.X, CursorPosition.Y))
	{
		return;
	}

	// ������ ���͸� ������ �� �÷��̾� �ڽ��� ���ؼ��� ������ �ʵ��� �Ѵ�.
	FCollisionQueryParams Query(SCENE_QUERY_STAT(BasicAttackTarget), false, PlayerCharacter);
	if (!GetHitResultAtScreenPosition(CursorPosition, ECC_Visibility, Query, Hit))
	{
		return;
	}

	if (!Hit.bBlockingHit)
	{
		return;
	}

	CancelCurrentMove();

	FVector Direction =
		Hit.ImpactPoint - PlayerCharacter->GetActorLocation();

	Direction.Z = 0.f;

	if (!Direction.IsNearlyZero())
	{
		PlayerCharacter->SetActorRotation(
			Direction.Rotation()
		);
	}

	Attack(Hit);
}

void ALostArkPlayerController::Attack(const FHitResult& Hit)
{
	ALostArkCharacter* PlayerCharacter = Cast<ALostArkCharacter>(GetCharacter());

	if (!PlayerCharacter)
	{
		return;
	}

	PlayerCharacter->Attack(Hit);
}

void ALostArkPlayerController::Move(const FInputActionValue& InputValue)
{
	if (!bCanMove || IsAutoMoveActive()) { return; }
	UE_LOG(LogTemp, Error,
		TEXT("MOVE CALLED / VALUE = %f"),
		InputValue.Get<float>());

	ALostArkCharacter* PlayerCharacter =
		Cast<ALostArkCharacter>(GetPawn());

	if (!PlayerCharacter)
	{
		return;
	}

	UE_LOG(
		LogTemp,
		Error,
		TEXT("Move / MovementLock=%d / ActionLock=%d"),
		PlayerCharacter->IsMovementLocked(),
		PlayerCharacter->IsActionLocked()
	);

	if (PlayerCharacter->IsMovementLocked())
	{
		return;
	}

	if (PlayerCharacter->IsActionLocked())
	{
		return;
	}

	const float AxisValue = InputValue.Get<float>();

	if (AxisValue <= 0.f)
	{
		return;
	}

	FHitResult Hit;

	if (!GetHitResultUnderCursor(ECC_Visibility, false, Hit))
	{
		return;
	}

	if (!Hit.bBlockingHit)
	{
		return;
	}

	if (MoveClickEffect)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			GetWorld(),
			MoveClickEffect,
			Hit.ImpactPoint
		);
	}

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("Move To: %s"),
		*Hit.ImpactPoint.ToString()
	);

	UAIBlueprintHelperLibrary::SimpleMoveToLocation(
		this,
		Hit.ImpactPoint
	);
}

void ALostArkPlayerController::Zoom(const FInputActionValue& inputValue)
{
	float AxisValue = inputValue.Get<float>();

	ALostArkCharacter* PlayerCharacter = Cast<ALostArkCharacter>(GetCharacter());
	
	if (!IsValid(PlayerCharacter) || PlayerCharacter->IsStartupActive())
	{
		return;
	}

	if (!PlayerCharacter->GetCameraBoom())
	{
		return;
	}

	float newLength =
		PlayerCharacter->GetCameraBoom()->TargetArmLength
		+ (-AxisValue * 100.f);

	newLength = FMath::Clamp(newLength, 500.f, 1200.f);
	PlayerCharacter->SetCameraArmLength(newLength);
}

void ALostArkPlayerController::OnBomb()
{
	UE_LOG(LogTemp, Error, TEXT("BOMB CALLED"));

	ALostArkCharacter* LostArkCharacter =
		Cast<ALostArkCharacter>(GetPawn());

	if (!LostArkCharacter)
	{
		return;
	}

	// �ٸ� �ൿ ���̸� Bomb �Է� ����
	if (LostArkCharacter->IsActionLocked())
	{
		UE_LOG(LogTemp, Error, TEXT("MOVE BLOCKED - ACTION LOCK"));
		return;
	}

	// Bomb ��Ÿ�� ���̸� 1 �Է� ����
	if (!LostArkCharacter->CanBomb())
	{
		UE_LOG(LogTemp, Warning, TEXT("BOMB INPUT BLOCKED - COOLDOWN"));
		return;
	}

	FHitResult Hit;

	if (!GetBombHitUnderCursor(Hit))
	{
		return;
	}

	if (!Hit.bBlockingHit)
	{
		return;
	}

	CancelCurrentMove();

	LostArkCharacter->BombAttack(Hit);
}

void ALostArkPlayerController::OnGrenade()
{
	if (ALostArkCharacter* PlayerCharacter = Cast<ALostArkCharacter>(GetPawn()); IsValid(PlayerCharacter))
	{
		FHitResult Hit;
		if (PlayerCharacter->CanGrenade() && GetBombHitUnderCursor(Hit))
		{
			PlayerCharacter->GrenadeAttack(Hit);
		}
	}
}

#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
void ALostArkPlayerController::OnFillIdentityGauge()
{
	ALostArkCharacter* PlayerCharacter = Cast<ALostArkCharacter>(GetPawn());
	if (IsValid(PlayerCharacter) && !PlayerCharacter->IsDead())
	{
		PlayerCharacter->FillIdentityGaugeForTesting();
	}
}
#endif

void ALostArkPlayerController::OnPersonalSkill()
{
	if (ALostArkCharacter* PlayerCharacter = Cast<ALostArkCharacter>(GetPawn()); IsValid(PlayerCharacter))
	{
		// 기존 범위 스킬 조준을 재사용해 몬스터 위에 커서가 있어도 충격파를 지면에 놓는다.
		FHitResult Hit;
		if (GetBombHitUnderCursor(Hit) && Hit.bBlockingHit && Hit.ImpactNormal.Z >= 0.5f
			&& !Cast<APawn>(Hit.GetActor()))
		{
			PlayerCharacter->Skill_Character_Personal(Hit.ImpactPoint);
		}
	}
}

void ALostArkPlayerController::CancelCurrentMove()
{
	AutoMoveRequestId = FAIRequestID::InvalidRequest;
	StopMovement();
}

bool ALostArkPlayerController::IsMonster(AActor* Actor) const
{
	if (!Actor)
	{
		return false;
	}

	return Actor->ActorHasTag(TEXT("Monster"));
}

// ���� �� �̵� ����� �����ϸ� �����̵��� ��û�Ѵ�.
void ALostArkPlayerController::OnSlide()
{
	if (!bCanMove) { return; }
	if (ALostArkCharacter* SlidingCharacter = Cast<ALostArkCharacter>(GetPawn()); IsValid(SlidingCharacter))
	{
		SlidingCharacter->Slide();
	}
}


bool ALostArkPlayerController::GetBombHitUnderCursor(FHitResult& OutHit) const
{
	float MouseX = 0.f, MouseY = 0.f;
	FVector Start, Direction;
	return GetMousePosition(MouseX, MouseY) &&
		DeprojectScreenPositionToWorld(MouseX, MouseY, Start, Direction) &&
		GetBombHitFromRay(Start, Start + Direction * HitResultTraceDistance, OutHit);
}


bool ALostArkPlayerController::GetBombHitFromRay(const FVector& TraceStart, const FVector& TraceEnd, FHitResult& OutHit) const
{
	UWorld* World = GetWorld();
	if (!IsValid(World)) { return false; }
	FCollisionQueryParams Query(SCENE_QUERY_STAT(BombTarget), false, GetPawn());
	const bool bWorldHit = World->LineTraceSingleByChannel(OutHit, TraceStart, TraceEnd, ECC_Visibility, Query);
	float ClosestDistance = bWorldHit ? OutHit.Distance : FVector::Distance(TraceStart, TraceEnd);
	FCollisionObjectQueryParams Pawns;
	Pawns.AddObjectTypesToQuery(ECC_Pawn);
	TArray<FHitResult> PawnHits;
	World->LineTraceMultiByObjectType(PawnHits, TraceStart, TraceEnd, Pawns, Query);
	ABaseMonster* Target = nullptr;
	for (const FHitResult& Hit : PawnHits)
	{
		ABaseMonster* Monster = Cast<ABaseMonster>(Hit.GetActor());
		// ���� �� �ڳ� ����� ���ʹ� �� ǥ������ �������� �ʴ´�.
		if (IsValid(Monster) && !Monster->bIsDead && Hit.Distance <= ClosestDistance)
		{
			ClosestDistance = Hit.Distance;
			Target = Monster;
			OutHit = Hit;
		}
	}
	if (!IsValid(Target)) { return bWorldHit; }

	// Ŀ���� ���� �ڷ� ������� �ʰ� �ϰ� ���� �߽��� ǥ�� �߹� �ٴ����� �����.
	const UCapsuleComponent* Capsule = Target->GetCapsuleComponent();
	if (IsValid(Capsule))
	{
		FCollisionQueryParams GroundQuery(Query);
		GroundQuery.AddIgnoredActor(Target);
		const FVector GroundStart = Target->GetActorLocation();
		FHitResult GroundHit;
		if (World->LineTraceSingleByChannel(GroundHit, GroundStart,
			GroundStart - FVector(0.f, 0.f, Capsule->GetScaledCapsuleHalfHeight() + 100.f), ECC_Visibility, GroundQuery) &&
			GroundHit.ImpactNormal.Z >= 0.5f && !Cast<APawn>(GroundHit.GetActor()))
		{
			OutHit = GroundHit;
		}
	}
	return true;
}
