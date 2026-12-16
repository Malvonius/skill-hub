#include "TKDiver.h"

#include "Animation/AnimSequenceBase.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "TKOceanDirector.h"
#include "TKPlayerController.h"
#include "TiefseeKolonie.h"

namespace TKDiverTuning
{
	constexpr float EyeHeight = 64.f;
	constexpr float WalkSpeed = 380.f;
	constexpr float SprintSpeed = 640.f;
	constexpr float GravityScale = 0.45f;  // water: slow falls, long floaty jumps
	constexpr float JumpVelocity = 460.f;
	constexpr float LookSensitivity = 0.6f;
	constexpr float BobAmount = 2.2f;      // cm of head bob at full walk speed
	constexpr float FirstRepeatDelay = 0.35f;
	constexpr float RepeatInterval = 0.11f;
	// Blender arms reach toward +Y after import; turn them to the camera's +X.
	const FRotator ArmsRotation(0.f, -90.f, 0.f);
	const FVector ArmsOffset(-4.f, 0.f, 6.f);
	const TCHAR* ArmsMeshPath = TEXT("/Game/Diver/SK_DiverArms.SK_DiverArms");
	const TCHAR* IdlePath = TEXT("/Game/Diver/A_Idle.A_Idle");
	const TCHAR* WalkPath = TEXT("/Game/Diver/A_Walk.A_Walk");
	const TCHAR* PressPath = TEXT("/Game/Diver/A_Press.A_Press");
}

ATKDiver::ATKDiver()
{
	PrimaryActorTick.bCanEverTick = true;
	GetCapsuleComponent()->InitCapsuleSize(38.f, 88.f);
	bUseControllerRotationYaw = true;

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->MaxWalkSpeed = TKDiverTuning::WalkSpeed;
	Move->GravityScale = TKDiverTuning::GravityScale;
	Move->JumpZVelocity = TKDiverTuning::JumpVelocity;
	Move->AirControl = 0.55f;
	Move->BrakingDecelerationWalking = 900.f;
	Move->GroundFriction = 5.f;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(GetCapsuleComponent());
	Camera->SetRelativeLocation(FVector(0.f, 0.f, TKDiverTuning::EyeHeight));
	Camera->bUsePawnControlRotation = true;
	Camera->SetFieldOfView(92.f);

	ArmsPivot = CreateDefaultSubobject<USceneComponent>(TEXT("ArmsPivot"));
	ArmsPivot->SetupAttachment(Camera);

	Arms = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Arms"));
	Arms->SetupAttachment(ArmsPivot);
	Arms->SetRelativeLocationAndRotation(TKDiverTuning::ArmsOffset, TKDiverTuning::ArmsRotation);
	Arms->SetOnlyOwnerSee(true);
	Arms->SetCastShadow(false);
	Arms->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereF(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	for (int32 Side = 0; Side < 2; ++Side)
	{
		UStaticMeshComponent* Glove = CreateDefaultSubobject<UStaticMeshComponent>(Side == 0 ? TEXT("GloveL") : TEXT("GloveR"));
		Glove->SetMobility(EComponentMobility::Movable);
		Glove->SetupAttachment(ArmsPivot);
		Glove->SetStaticMesh(SphereF.Object);
		Glove->SetRelativeLocation(FVector(42.f, Side == 0 ? -20.f : 20.f, -26.f));
		Glove->SetRelativeScale3D(FVector(0.16f, 0.1f, 0.07f));
		Glove->SetOnlyOwnerSee(true);
		Glove->SetCastShadow(false);
		Glove->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		(Side == 0 ? GloveL : GloveR) = Glove;
	}

	Lamp = CreateDefaultSubobject<USpotLightComponent>(TEXT("Lamp"));
	Lamp->SetMobility(EComponentMobility::Movable);
	Lamp->SetupAttachment(Camera);
	Lamp->SetRelativeLocation(FVector(10.f, 12.f, 8.f));
	Lamp->SetIntensityUnits(ELightUnits::Candelas);
	Lamp->SetIntensity(900.f);
	Lamp->SetAttenuationRadius(3200.f);
	Lamp->SetInnerConeAngle(12.f);
	Lamp->SetOuterConeAngle(30.f);
	Lamp->SetLightColor(FLinearColor(0.75f, 0.95f, 1.f));
}

void ATKDiver::BeginPlay()
{
	Super::BeginPlay();
	USkeletalMesh* ArmsMesh = LoadObject<USkeletalMesh>(nullptr, TKDiverTuning::ArmsMeshPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
	AnimIdle = LoadObject<UAnimSequenceBase>(nullptr, TKDiverTuning::IdlePath, nullptr, LOAD_NoWarn | LOAD_Quiet);
	AnimWalk = LoadObject<UAnimSequenceBase>(nullptr, TKDiverTuning::WalkPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
	AnimPress = LoadObject<UAnimSequenceBase>(nullptr, TKDiverTuning::PressPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
	const bool bHasArms = ArmsMesh != nullptr;
	if (bHasArms)
	{
		Arms->SetSkeletalMesh(ArmsMesh);
		PlayArms(AnimIdle, true);
	}
	else
	{
		UE_LOG(LogTiefsee, Warning, TEXT("Diver arms not imported yet (/Game/Diver). Using simple gloves; see README."));
		for (UStaticMeshComponent* Glove : { GloveL.Get(), GloveR.Get() })
		{
			if (UMaterialInstanceDynamic* Mid = Glove->CreateDynamicMaterialInstance(0))
			{
				Mid->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.55f, 0.08f)); // amber diver rubber
			}
		}
	}
	Arms->SetVisibility(bHasArms);
	GloveL->SetVisibility(!bHasArms);
	GloveR->SetVisibility(!bHasArms);
}

void ATKDiver::CreateInput()
{
	if (Mapping)
	{
		return;
	}
	// Built in code, no input assets: WASD/mouse, Space jump, Shift sprint, LMB/E use, Tab menu, Q buy amount.
	auto MakeAction = [this](const TCHAR* Name, EInputActionValueType Type)
	{
		UInputAction* Action = NewObject<UInputAction>(this, Name);
		Action->ValueType = Type;
		return Action;
	};
	MoveAction = MakeAction(TEXT("IA_Move"), EInputActionValueType::Axis2D);
	LookAction = MakeAction(TEXT("IA_Look"), EInputActionValueType::Axis2D);
	JumpAction = MakeAction(TEXT("IA_Jump"), EInputActionValueType::Boolean);
	UseAction = MakeAction(TEXT("IA_Use"), EInputActionValueType::Boolean);
	SprintAction = MakeAction(TEXT("IA_Sprint"), EInputActionValueType::Boolean);
	MenuAction = MakeAction(TEXT("IA_Menu"), EInputActionValueType::Boolean);
	BuyModeAction = MakeAction(TEXT("IA_BuyMode"), EInputActionValueType::Boolean);

	Mapping = NewObject<UInputMappingContext>(this, TEXT("IMC_Diver"));
	auto Negate = [this](bool bX, bool bY)
	{
		UInputModifierNegate* Mod = NewObject<UInputModifierNegate>(this);
		Mod->bX = bX;
		Mod->bY = bY;
		Mod->bZ = false;
		return Mod;
	};
	auto Swizzle = [this]() { return NewObject<UInputModifierSwizzleAxis>(this); }; // default YXZ: a key's X becomes forward

	Mapping->MapKey(MoveAction, EKeys::D);
	Mapping->MapKey(MoveAction, EKeys::A).Modifiers.Add(Negate(true, false));
	Mapping->MapKey(MoveAction, EKeys::W).Modifiers.Add(Swizzle());
	FEnhancedActionKeyMapping& Back = Mapping->MapKey(MoveAction, EKeys::S);
	Back.Modifiers.Add(Swizzle());
	Back.Modifiers.Add(Negate(false, true));
	Mapping->MapKey(MoveAction, EKeys::Gamepad_Left2D);
	Mapping->MapKey(LookAction, EKeys::Mouse2D).Modifiers.Add(Negate(false, true));
	Mapping->MapKey(LookAction, EKeys::Gamepad_Right2D).Modifiers.Add(Negate(false, true));
	Mapping->MapKey(JumpAction, EKeys::SpaceBar);
	Mapping->MapKey(JumpAction, EKeys::Gamepad_FaceButton_Bottom);
	Mapping->MapKey(UseAction, EKeys::LeftMouseButton);
	Mapping->MapKey(UseAction, EKeys::E);
	Mapping->MapKey(UseAction, EKeys::Gamepad_RightTrigger);
	Mapping->MapKey(SprintAction, EKeys::LeftShift);
	Mapping->MapKey(MenuAction, EKeys::Tab);
	Mapping->MapKey(MenuAction, EKeys::Gamepad_Special_Right);
	Mapping->MapKey(BuyModeAction, EKeys::Q);
}

void ATKDiver::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	CreateInput();
	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!Input)
	{
		UE_LOG(LogTiefsee, Error, TEXT("TKDiver needs Enhanced Input (see Config/DefaultInput.ini)."));
		return;
	}
	Input->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ATKDiver::Move);
	Input->BindAction(LookAction, ETriggerEvent::Triggered, this, &ATKDiver::Look);
	Input->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
	Input->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);
	Input->BindAction(UseAction, ETriggerEvent::Started, this, &ATKDiver::StartUse);
	Input->BindAction(UseAction, ETriggerEvent::Completed, this, &ATKDiver::StopUse);
	Input->BindAction(SprintAction, ETriggerEvent::Started, this, &ATKDiver::StartSprint);
	Input->BindAction(SprintAction, ETriggerEvent::Completed, this, &ATKDiver::StopSprint);
	Input->BindAction(MenuAction, ETriggerEvent::Started, this, &ATKDiver::ToggleMenu);
	Input->BindAction(BuyModeAction, ETriggerEvent::Started, this, &ATKDiver::CycleBuyMode);
}

void ATKDiver::PawnClientRestart()
{
	Super::PawnClientRestart();
	CreateInput();
	const APlayerController* PC = Cast<APlayerController>(GetController());
	if (UEnhancedInputLocalPlayerSubsystem* Sub = PC ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()) : nullptr)
	{
		Sub->ClearAllMappings();
		Sub->AddMappingContext(Mapping, 0);
	}
}

ATKPlayerController* ATKDiver::GetTKController() const
{
	return Cast<ATKPlayerController>(GetController());
}

bool ATKDiver::IsMenuOpen() const
{
	const ATKPlayerController* PC = GetTKController();
	return PC && PC->IsMenuOpen();
}

ATKOceanDirector* ATKDiver::GetDirector()
{
	if (!Director.IsValid())
	{
		for (TActorIterator<ATKOceanDirector> It(GetWorld()); It; ++It)
		{
			Director = *It;
			break;
		}
	}
	return Director.Get();
}

void ATKDiver::Move(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	const FRotationMatrix Yaw(FRotator(0.f, GetControlRotation().Yaw, 0.f));
	AddMovementInput(Yaw.GetUnitAxis(EAxis::X), Axis.Y);
	AddMovementInput(Yaw.GetUnitAxis(EAxis::Y), Axis.X);
}

void ATKDiver::Look(const FInputActionValue& Value)
{
	if (IsMenuOpen())
	{
		return;
	}
	const FVector2D Axis = Value.Get<FVector2D>() * TKDiverTuning::LookSensitivity;
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(Axis.Y);
	LookLag += Axis;
}

void ATKDiver::StartUse()
{
	if (IsMenuOpen())
	{
		return;
	}
	bUseHeld = true;
	UseRepeatIn = TKDiverTuning::FirstRepeatDelay;
	UseFocus();
}

void ATKDiver::StopUse()
{
	bUseHeld = false;
}

void ATKDiver::StartSprint()
{
	GetCharacterMovement()->MaxWalkSpeed = TKDiverTuning::SprintSpeed;
}

void ATKDiver::StopSprint()
{
	GetCharacterMovement()->MaxWalkSpeed = TKDiverTuning::WalkSpeed;
}

void ATKDiver::ToggleMenu()
{
	if (ATKPlayerController* PC = GetTKController())
	{
		PC->SetMenuOpen(!PC->IsMenuOpen());
		bUseHeld = false;
	}
}

void ATKDiver::CycleBuyMode()
{
	if (ATKPlayerController* PC = GetTKController())
	{
		PC->CycleBuyMode();
	}
}

void ATKDiver::UseFocus()
{
	ATKOceanDirector* Dir = GetDirector();
	UPrimitiveComponent* Target = Focus.Get();
	if (!Dir || !Target)
	{
		bUseHeld = false;
		return;
	}
	const ATKPlayerController* PC = GetTKController();
	const bool bRepeat = Dir->UseTarget(Target, PC ? PC->GetBuyMode() : 1);
	bUseHeld = bUseHeld && bRepeat; // only colony terminals repeat while held; the heart wants real clicks
	if (AnimPress && Arms->IsVisible())
	{
		Arms->PlayAnimation(AnimPress, false); // restarts even if a press is still running
		CurrentAnim = AnimPress;
		PressLeft = AnimPress->GetPlayLength();
	}
	else
	{
		PressLeft = 0.25f;
	}
}

void ATKDiver::UpdateFocus()
{
	Focus.Reset();
	FocusPrompt.Reset();
	ATKOceanDirector* Dir = GetDirector();
	if (!Dir)
	{
		return;
	}
	UPrimitiveComponent* Found = nullptr;
	if (!IsMenuOpen())
	{
		const FVector Start = Camera->GetComponentLocation();
		const FVector End = Start + Camera->GetForwardVector() * UseRange;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(TKDiverUse), false, this);
		FHitResult Hit;
		if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params)
			&& Dir->DescribeTarget(Hit.GetComponent(), GetTKController() ? GetTKController()->GetBuyMode() : 1, FocusPrompt, FocusColor))
		{
			Found = Hit.GetComponent();
		}
	}
	Focus = Found;
	Dir->SetHighlight(Found);
}

void ATKDiver::PlayArms(UAnimSequenceBase* Anim, bool bLoop)
{
	if (!Anim || !Arms->IsVisible() || Anim == CurrentAnim)
	{
		return;
	}
	Arms->PlayAnimation(Anim, bLoop);
	CurrentAnim = Anim;
}

void ATKDiver::UpdateBodyFeel(float Dt)
{
	const float Speed01 = FMath::Clamp(GetVelocity().Size2D() / TKDiverTuning::SprintSpeed, 0.f, 1.f);
	const bool bGrounded = GetCharacterMovement()->IsMovingOnGround();
	StepPhase += Dt * (4.f + 5.f * Speed01) * (bGrounded ? 1.f : 0.3f);

	// Head bob: heavy boots, slow rhythm. Sway: arms lag behind fast mouse moves.
	const float Bob = bGrounded ? FMath::Sin(StepPhase) * TKDiverTuning::BobAmount * Speed01 : 0.f;
	const float Shake = GetDirector() ? GetDirector()->GetShake() : 0.f;
	const float T = GetWorld()->GetTimeSeconds() * 25.f;
	Camera->SetRelativeLocation(FVector(0.f, 12.f * Shake * FMath::PerlinNoise1D(T), TKDiverTuning::EyeHeight + Bob + 12.f * Shake * FMath::PerlinNoise1D(T + 100.f)));
	LookLag = FMath::Vector2DInterpTo(LookLag, FVector2D::ZeroVector, Dt, 6.f);
	const FVector2D Lag = LookLag.ClampAxes(-6.f, 6.f);
	const float Breath = FMath::Sin(GetWorld()->GetTimeSeconds() * 1.3f);
	const float Punch = (PressLeft > 0.f && !Arms->IsVisible()) ? FMath::Sin(PressLeft / 0.25f * PI) : 0.f; // fallback gloves
	ArmsPivot->SetRelativeLocationAndRotation(
		FVector(6.f * Punch, -Lag.X * 0.6f, Lag.Y * 0.6f + Breath * 0.4f + Bob * 0.6f),
		FRotator(Lag.Y * 0.8f, -Lag.X * 0.8f, -Lag.X * 0.5f));

	PressLeft = FMath::Max(0.f, PressLeft - Dt);
	if (PressLeft <= 0.f)
	{
		PlayArms(Speed01 > 0.15f && bGrounded ? AnimWalk.Get() : AnimIdle.Get(), true);
	}
}

void ATKDiver::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!IsLocallyControlled())
	{
		return;
	}
	UpdateFocus();
	if (bUseHeld)
	{
		UseRepeatIn -= DeltaSeconds;
		if (UseRepeatIn <= 0.f)
		{
			UseRepeatIn = TKDiverTuning::RepeatInterval;
			UseFocus();
		}
	}
	UpdateBodyFeel(DeltaSeconds);
}
