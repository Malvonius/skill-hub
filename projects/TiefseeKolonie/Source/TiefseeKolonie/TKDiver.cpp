#include "TKDiver.h"
#include "TKSettings.h"

#include "Animation/AnimSequenceBase.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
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
#include "TKCatch.h"
#include "TKEconomySubsystem.h"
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
	constexpr float BobAmount = 2.2f;      // cm of head bob at full walk speed
	constexpr float FirstRepeatDelay = 0.35f;
	constexpr float RepeatInterval = 0.11f;
	constexpr float SwingSeconds = 0.24f;
	constexpr int32 RimSegments = 16;
	constexpr float RimRadius = 22.f;      // visual ring at level 0; the catch sphere itself is TKCatch::NetRadius
	const FVector NetRest(28.f, 26.f, -30.f);
	// Blender arms reach toward +Y after import; turn them to the camera's +X.
	const FRotator ArmsRotation(0.f, -90.f, 0.f);
	const FVector ArmsOffset(-4.f, 0.f, 6.f);
	const TCHAR* ArmsMeshPath = TEXT("/Game/Diver2/SK_DiverArms.SK_DiverArms");
	const TCHAR* IdlePath = TEXT("/Game/Diver2/A_Idle.A_Idle");
	const TCHAR* WalkPath = TEXT("/Game/Diver2/A_Walk.A_Walk");
	const TCHAR* PressPath = TEXT("/Game/Diver2/A_Press.A_Press");
	const TCHAR* SwingPath = TEXT("/Game/Diver2/A_Swing.A_Swing");
	// Bones from Tools/Blender/make_diver_arms.py: the pole runs through the fist from grip_r toward grip_tip_r.
	const FName GripBone(TEXT("grip_r"));
	const FName GripTipBone(TEXT("grip_tip_r"));
	const FName HandBone(TEXT("hand_r"));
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

	// Hand net: pole, ring and a see-through bag, held low on the right like a butterfly net.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderF(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeF(TEXT("/Engine/BasicShapes/Cone.Cone"));
	auto ViewOnly = [](UPrimitiveComponent* Part)
	{
		Part->SetMobility(EComponentMobility::Movable);
		Part->SetOnlyOwnerSee(true);
		Part->SetCastShadow(false);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	};
	NetPivot = CreateDefaultSubobject<USceneComponent>(TEXT("NetPivot"));
	NetPivot->SetupAttachment(ArmsPivot);
	NetPivot->SetRelativeLocation(TKDiverTuning::NetRest);
	NetPole = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("NetPole"));
	NetPole->SetupAttachment(NetPivot);
	NetPole->SetStaticMesh(CylinderF.Object);
	// Pivot = the fist: 15 cm of handle behind it, 75 cm in front up to the ring.
	NetPole->SetRelativeLocationAndRotation(FVector(30.f, 0.f, 0.f), FRotationMatrix::MakeFromZ(FVector::ForwardVector).Rotator());
	NetPole->SetRelativeScale3D(FVector(0.022f, 0.022f, 0.9f));
	ViewOnly(NetPole);
	NetHead = CreateDefaultSubobject<USceneComponent>(TEXT("NetHead"));
	NetHead->SetupAttachment(NetPivot);
	NetHead->SetRelativeLocation(FVector(75.f + TKDiverTuning::RimRadius, 0.f, 0.f));
	NetRim = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("NetRim"));
	NetRim->SetupAttachment(NetHead);
	NetRim->SetStaticMesh(CylinderF.Object);
	ViewOnly(NetRim);
	NetBag = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("NetBag"));
	NetBag->SetupAttachment(NetHead);
	NetBag->SetStaticMesh(ConeF.Object);
	// Engine cone: 100 cm, apex up (+Z). Point the apex away so the bag trails behind the ring.
	NetBag->SetRelativeLocationAndRotation(FVector(26.f, 0.f, 0.f), FRotationMatrix::MakeFromZ(FVector::ForwardVector).Rotator());
	NetBag->SetRelativeScale3D(FVector(0.44f, 0.44f, 0.52f));
	ViewOnly(NetBag);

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
	AnimSwing = LoadObject<UAnimSequenceBase>(nullptr, TKDiverTuning::SwingPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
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

	// Net ring: short cylinders around the head's X axis (ring faces forward).
	NetRim->ClearInstances();
	const float SegLen = 2.f * PI * TKDiverTuning::RimRadius / TKDiverTuning::RimSegments * 1.08f;
	for (int32 i = 0; i < TKDiverTuning::RimSegments; ++i)
	{
		const float A = 2.f * PI * i / TKDiverTuning::RimSegments;
		const FVector Tangent(0.f, -FMath::Sin(A), FMath::Cos(A));
		NetRim->AddInstance(FTransform(FRotationMatrix::MakeFromZ(Tangent).ToQuat(),
			FVector(0.f, FMath::Cos(A), FMath::Sin(A)) * TKDiverTuning::RimRadius, FVector(0.018f, 0.018f, SegLen / 100.f)));
	}
	UMaterialInterface* Neon = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Tiefsee/M_TKNeon.M_TKNeon"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	UMaterialInterface* Jelly = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Tiefsee/M_TKJelly.M_TKJelly"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	auto Paint = [this](UPrimitiveComponent* Part, UMaterialInterface* BaseMat, const FLinearColor& Color, float Glow)
	{
		UMaterialInstanceDynamic* Mid = BaseMat ? UMaterialInstanceDynamic::Create(BaseMat, this) : Part->CreateDynamicMaterialInstance(0);
		if (Mid)
		{
			Mid->SetVectorParameterValue(TEXT("Color"), Color);
			Mid->SetScalarParameterValue(TEXT("Glow"), Glow);
			Part->SetMaterial(0, Mid);
		}
	};
	Paint(NetPole, Neon, FLinearColor(0.12f, 0.07f, 0.035f), 0.f);  // dark wet wood
	Paint(NetRim, Neon, FLinearColor(0.5f, 0.42f, 0.25f), 0.4f);    // brass ring
	Paint(NetBag, Jelly, FLinearColor(0.75f, 0.85f, 0.85f), 0.5f);  // fine mesh; opaque grey without the jelly material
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
	ToolNetAction = MakeAction(TEXT("IA_ToolNet"), EInputActionValueType::Boolean);
	ToolHarpoonAction = MakeAction(TEXT("IA_ToolHarpoon"), EInputActionValueType::Boolean);
	ToolSuctionAction = MakeAction(TEXT("IA_ToolSuction"), EInputActionValueType::Boolean);
	ToolCycleAction = MakeAction(TEXT("IA_ToolCycle"), EInputActionValueType::Axis1D);
	SonarAction = MakeAction(TEXT("IA_Sonar"), EInputActionValueType::Boolean);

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
	Mapping->MapKey(ToolNetAction, EKeys::One);
	Mapping->MapKey(ToolHarpoonAction, EKeys::Two);
	Mapping->MapKey(ToolSuctionAction, EKeys::Three);
	Mapping->MapKey(ToolCycleAction, EKeys::MouseWheelAxis);
	Mapping->MapKey(SonarAction, EKeys::F);
	Mapping->MapKey(SonarAction, EKeys::Gamepad_FaceButton_Top);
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
	Input->BindAction(ToolNetAction, ETriggerEvent::Started, this, &ATKDiver::SelectNet);
	Input->BindAction(ToolHarpoonAction, ETriggerEvent::Started, this, &ATKDiver::SelectHarpoon);
	Input->BindAction(ToolSuctionAction, ETriggerEvent::Started, this, &ATKDiver::SelectSuction);
	Input->BindAction(ToolCycleAction, ETriggerEvent::Triggered, this, &ATKDiver::CycleTool);
	Input->BindAction(SonarAction, ETriggerEvent::Started, this, &ATKDiver::FireSonar);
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
	const FTKSettings& Settings = FTKSettings::Get();
	const FVector2D Axis = Value.Get<FVector2D>() * Settings.MouseSensitivity;
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(Settings.bInvertY ? -Axis.Y : Axis.Y);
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
	bSprinting = true; // Tick applies the speed (fins scale it)
}

void ATKDiver::StopSprint()
{
	bSprinting = false;
}

const UTKEconomySubsystem* ATKDiver::GetEconomy() const
{
	const UGameInstance* GI = GetGameInstance();
	return GI ? GI->GetSubsystem<UTKEconomySubsystem>() : nullptr;
}

bool ATKDiver::HasTool(int32 Tool) const
{
	const UTKEconomySubsystem* Econ = GetEconomy();
	return Tool == Tool_Net
		|| (Econ && Tool == Tool_Harpoon && Econ->GetGearLevel(TKCatch::Gear_Harpoon) > 0)
		|| (Econ && Tool == Tool_Suction && Econ->GetGearLevel(TKCatch::Gear_Suction) > 0);
}

void ATKDiver::SelectTool(int32 Tool)
{
	if (IsMenuOpen() || Tool < 0 || Tool >= NumTools || !HasTool(Tool))
	{
		return;
	}
	ActiveTool = Tool;
	NetPivot->SetVisibility(Tool == Tool_Net, true); // shortcut: the other tools have no hand mesh yet
}

void ATKDiver::CycleTool(const FInputActionValue& Value)
{
	const float Step = Value.Get<float>();
	if (FMath::IsNearlyZero(Step))
	{
		return;
	}
	for (int32 k = 1; k < NumTools; ++k) // next owned tool in the wheel's direction
	{
		const int32 Tool = (ActiveTool + (Step > 0.f ? k : NumTools - k)) % NumTools;
		if (HasTool(Tool))
		{
			SelectTool(Tool);
			return;
		}
	}
}

void ATKDiver::FireSonar()
{
	const UTKEconomySubsystem* Econ = GetEconomy();
	ATKOceanDirector* Dir = GetDirector();
	if (IsMenuOpen() || !Econ || !Dir || SonarCooldownLeft > 0.f || Econ->GetGearLevel(TKCatch::Gear_Sonar) == 0)
	{
		return;
	}
	SonarCooldownLeft = static_cast<float>(TKCatch::SonarCooldown(Econ->GetGearLevel(TKCatch::Gear_Sonar)));
	Dir->SonarPulse(GetActorLocation());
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
	if (!Dir)
	{
		bUseHeld = false;
		return;
	}
	if (!Target)
	{
		// Nothing to use: the tool in hand works. Held = the net keeps sweeping; suction runs in Tick.
		if (ATKOceanDirector::IsInSafeZone(GetActorLocation()))
		{
			return; // no catching from the safe zone (it has endless air)
		}
		const UTKEconomySubsystem* Econ = GetEconomy();
		if (ActiveTool == Tool_Harpoon && Econ && HarpoonCooldownLeft <= 0.f)
		{
			HarpoonCooldownLeft = static_cast<float>(TKCatch::HarpoonCooldown(Econ->GetGearLevel(TKCatch::Gear_Harpoon)));
			Dir->FireHarpoon(Camera->GetComponentLocation(), Camera->GetForwardVector());
		}
		else if (ActiveTool == Tool_Net)
		{
			TrySwingNet();
		}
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
	Camera->SetFieldOfView(FTKSettings::Get().FieldOfView);
	HarpoonCooldownLeft = FMath::Max(0.f, HarpoonCooldownLeft - DeltaSeconds);
	SonarCooldownLeft = FMath::Max(0.f, SonarCooldownLeft - DeltaSeconds);
	const UTKEconomySubsystem* Econ = GetEconomy();
	const float Swim = Econ ? static_cast<float>(TKCatch::SwimMult(Econ->GetGearLevel(TKCatch::Gear_Fins))) : 1.f;
	GetCharacterMovement()->MaxWalkSpeed = (bSprinting ? TKDiverTuning::SprintSpeed : TKDiverTuning::WalkSpeed) * Swim;
	if (ActiveTool != Tool_Net && !HasTool(ActiveTool))
	{
		ActiveTool = Tool_Net; // tool gone (reset): back to the net, even while the menu is open
		NetPivot->SetVisibility(true, true);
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
	if (bUseHeld && ActiveTool == Tool_Suction && !Focus.IsValid() && !IsMenuOpen() && !ATKOceanDirector::IsInSafeZone(GetActorLocation()))
	{
		if (ATKOceanDirector* Dir = GetDirector())
		{
			Dir->Suck(Camera->GetComponentLocation(), Camera->GetForwardVector(), DeltaSeconds);
		}
	}
	UpdateBodyFeel(DeltaSeconds);
	UpdateNet(DeltaSeconds);
}

void ATKDiver::TrySwingNet()
{
	ATKOceanDirector* Dir = GetDirector();
	const UGameInstance* GI = GetGameInstance();
	const UTKEconomySubsystem* Econ = GI ? GI->GetSubsystem<UTKEconomySubsystem>() : nullptr;
	if (!Dir || !Econ || SwingCooldownLeft > 0.f)
	{
		return;
	}
	SwingCooldownLeft = static_cast<float>(TKCatch::SwingCooldown(Econ->GetGearLevel(TKCatch::Gear_SwingSpeed)));
	SwingT = 0.f;
	if (AnimSwing && Arms->IsVisible())
	{
		Arms->PlayAnimation(AnimSwing, false); // the arm sweeps; the net follows the fist (UpdateNet)
		CurrentAnim = AnimSwing;
		PressLeft = AnimSwing->GetPlayLength();
	}
	Dir->SwingNet(Camera->GetComponentLocation(), Camera->GetForwardVector());
}

void ATKDiver::UpdateNet(float Dt)
{
	SwingCooldownLeft = FMath::Max(0.f, SwingCooldownLeft - Dt);
	const UGameInstance* GI = GetGameInstance();
	if (const UTKEconomySubsystem* Econ = GI ? GI->GetSubsystem<UTKEconomySubsystem>() : nullptr)
	{
		const int32 NetLevel = Econ->GetGearLevel(TKCatch::Gear_NetSize);
		if (NetLevel != AppliedNetLevel)
		{
			AppliedNetLevel = NetLevel;
			NetHead->SetRelativeScale3D(FVector(FMath::Sqrt(TKCatch::NetRadius(NetLevel) / TKCatch::NetRadius(0)))); // bigger ring, still fits the view
		}
	}
	if (Arms->IsVisible() && Arms->DoesSocketExist(TKDiverTuning::GripBone) && Arms->DoesSocketExist(TKDiverTuning::GripTipBone))
	{
		// Held in the glove: the pole follows the fist bones of every animation.
		const FVector Grip = Arms->GetSocketLocation(TKDiverTuning::GripBone);
		const FVector Along = Arms->GetSocketLocation(TKDiverTuning::GripTipBone) - Grip;
		const FVector Up = Grip - Arms->GetSocketLocation(TKDiverTuning::HandBone);
		NetPivot->SetWorldLocationAndRotation(Grip, FRotationMatrix::MakeFromXZ(Along, Up).Rotator());
		SwingT = -1.f;
		return;
	}
	// No arms imported: the net floats where a hand would hold it.
	// Rest: tilted up and to the right. Swing: a fast sweep right-to-left through the crosshair, then back.
	float Yaw = 28.f;
	float Pitch = 18.f;
	float Reach = 0.f;
	if (SwingT >= 0.f)
	{
		SwingT += Dt / TKDiverTuning::SwingSeconds;
		const float T = FMath::Min(SwingT, 1.f);
		const float Sweep = FMath::Sin(T * PI);              // 0 -> 1 -> 0
		Yaw = FMath::Lerp(28.f, -32.f, Sweep);
		Pitch = 18.f - 22.f * Sweep;
		Reach = 26.f * Sweep;
		if (SwingT >= 1.f)
		{
			SwingT = -1.f;
		}
	}
	NetPivot->SetRelativeLocationAndRotation(TKDiverTuning::NetRest + FVector(Reach, 0.f, 0.f), FRotator(Pitch, Yaw, -12.f));
}
