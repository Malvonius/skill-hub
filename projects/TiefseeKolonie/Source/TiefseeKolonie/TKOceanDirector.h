#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "InputCoreTypes.h"
#include "TKOceanDirector.generated.h"

class UCameraComponent;
class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPointLightComponent;
class UPrimitiveComponent;
class UStaticMesh;
class UStaticMeshComponent;
class ATKHUD;
class UTKEconomySubsystem;
class UTKSynth;

// Plain C++ runtime data for the director's animated pools.
struct FTKTierVisual
{
	TArray<FVector> Base;
	TArray<float> Phase;
	TArray<float> BornTime;
	int32 Shown = 0;
};

struct FTKMote
{
	FVector Offset = FVector::ZeroVector; // relative to the camera depth
	float Speed = 30.f;
	float Phase = 0.f;
	float Scale = 0.04f;
};

struct FTKBubble
{
	FVector Pos = FVector::ZeroVector;
	FVector Vel = FVector::ZeroVector;
	float Age = 0.f;
	float Life = 1.f;
	float Scale = 0.1f;
	bool bActive = false;
};

/**
 * Builds and animates the whole deep-sea scene from engine basic shapes, so the project needs
 * no imported assets: one actor ticks every creature, mote and bubble (one aggregated tick
 * instead of hundreds), reacts to economy events with juice, and owns camera and sound.
 */
UCLASS()
class ATKOceanDirector : public AActor
{
	GENERATED_BODY()

public:
	ATKOceanDirector();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

private:
	// Economy events
	void HandlePurchased(int32 Tier, int32 Count, bool bFirstOfTier);
	void HandleUpgrade(int32 UpgradeId);
	void HandleEruption(int32 LavaGained);
	void HandleRelicFound(int32 RelicId);
	void HandleReset();
	void HandleDrift(int32 PlatesGained);

	UFUNCTION()
	void HandleHeartClicked(UPrimitiveComponent* TouchedComponent, FKey ButtonPressed);

	UFUNCTION()
	void HandleFishClicked(UPrimitiveComponent* TouchedComponent, FKey ButtonPressed);

	UFUNCTION()
	void HandleWreckClicked(UPrimitiveComponent* TouchedComponent, FKey ButtonPressed);

	// Per-frame
	void UpdateCamera(float Dt, float Time);
	void UpdateCreatures(float Time);
	void UpdateSnow(float Dt, float Time);
	void UpdateBubbles(float Dt);
	void UpdateHeart(float Dt, float Time);
	void UpdateFish(float Dt, float Time);
	void UpdateWreck(float Dt, float Time);
	void UpdateAtmosphere(float Dt);

	// Helpers
	void SpawnBubbles(const FVector& At, int32 Count, float Spread);
	void Popup(const FVector& At, const FString& Text, const FLinearColor& Color, float Scale = 1.f);
	void AddTrauma(float Amount);
	void RefreshDrone();
	void SetFishActive(bool bActive);
	void SetWreckActive(bool bActive);
	FVector TierAnchor(int32 Tier) const;
	FVector HeartLocation() const;
	UInstancedStaticMeshComponent* MakePool(UInstancedStaticMeshComponent* Pool, UStaticMesh* Mesh, int32 Count, bool bShadows);
	UMaterialInstanceDynamic* MakeColor(const FLinearColor& Color);
	ATKHUD* GetTKHUD() const;
	UTKEconomySubsystem* GetEconomy() const;
	bool IntenseEffects() const;

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UCameraComponent> Camera;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UExponentialHeightFogComponent> Fog;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UTKSynth> Synth;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Heart;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> HeartLight;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Fish;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> FishLight;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Wreck;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> WreckLight;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> SnowPool;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> BubblePool;
	UPROPERTY(VisibleAnywhere) TArray<TObjectPtr<UInstancedStaticMeshComponent>> TierPools;
	UPROPERTY(VisibleAnywhere) TArray<TObjectPtr<UPointLightComponent>> TierLights;

	UPROPERTY() TObjectPtr<UStaticMesh> SphereMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> ConeMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> CylinderMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> CubeMesh;
	UPROPERTY() TObjectPtr<UMaterialInterface> BaseMaterial;

	TArray<FTKTierVisual> TierVisuals;
	TArray<FTKMote> Snow;
	TArray<FTKBubble> Bubbles;
	int32 NextBubble = 0;

	float CameraZ = 0.f;
	float Trauma = 0.f;
	float HeartPunch = 0.f;
	float HeartGlow = 0.f;
	float FogFlash = 0.f;
	float FishT = -1.f;          // <0: no fish swimming
	float FishCountdown = 20.f;  // seconds until the next swarm
	float WreckT = -1.f;         // <0: no wreck sinking
	float WreckCountdown = 30.f; // seconds until the next wreck
	float WreckY = 0.f;
	int32 BuyStreak = 0;
	float AppliedSoundVolume = 1.f;
	double LastBuyTime = -10.0;
	double HitStopEndRealTime = 0.0;
};
