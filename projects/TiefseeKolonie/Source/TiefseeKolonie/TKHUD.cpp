#include "TKHUD.h"

#include "TKDiver.h"
#include "TKPlayerController.h"
#include "TKCatch.h"
#include "TKEconomySubsystem.h"
#include "TKOceanDirector.h"
#include "Engine/GameInstance.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"

void ATKHUD::AddPopup(const FVector& WorldPos, const FString& Text, const FLinearColor& Color, float Scale)
{
	if (Popups.Num() >= MaxPopups)
	{
		Popups.RemoveAt(0); // oldest goes first; never grows unbounded
	}
	FTKPopup& P = Popups.AddDefaulted_GetRef();
	P.WorldPos = WorldPos;
	P.Text = Text;
	P.Color = Color;
	P.Scale = Scale;
	P.XJitter = FMath::FRandRange(-25.f, 25.f);
}

void ATKHUD::Flash(const FLinearColor& Color, float Alpha)
{
	if (bIntenseEffects)
	{
		FlashColor = Color;
		FlashAlpha = FMath::Max(FlashAlpha, Alpha);
	}
}

void ATKHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas)
	{
		return;
	}
	const float Dt = GetWorld() ? GetWorld()->GetDeltaSeconds() : 0.016f;

	if (FlashAlpha > 0.f)
	{
		FLinearColor C = FlashColor;
		C.A = FlashAlpha;
		DrawRect(C, 0.f, 0.f, static_cast<float>(Canvas->SizeX), static_cast<float>(Canvas->SizeY));
		FlashAlpha = FMath::Max(0.f, FlashAlpha - Dt * 2.5f);
	}

	// Crosshair: a small ring of four ticks; opens up and takes the target's color when something is usable.
	const ATKDiver* Diver = Cast<ATKDiver>(GetOwningPawn());
	const ATKPlayerController* PC = Cast<ATKPlayerController>(GetOwningPlayerController());
	if (Diver && !(PC && PC->IsMenuOpen()))
	{
		const bool bFocus = Diver->HasFocus();
		CrossOpen = FMath::FInterpTo(CrossOpen, bFocus ? 1.f : 0.f, Dt, 14.f);
		const float Cx = Canvas->SizeX * 0.5f;
		const float Cy = Canvas->SizeY * 0.5f;
		const float Gap = 4.f + 6.f * CrossOpen;
		const float Len = 6.f + 3.f * CrossOpen;
		FLinearColor C = FLinearColor::LerpUsingHSV(FLinearColor(0.85f, 0.95f, 1.f), Diver->GetFocusColor(), CrossOpen);
		C.A = 0.9f;
		DrawLine(Cx - Gap - Len, Cy, Cx - Gap, Cy, C, 2.f);
		DrawLine(Cx + Gap, Cy, Cx + Gap + Len, Cy, C, 2.f);
		DrawLine(Cx, Cy - Gap - Len, Cx, Cy - Gap, C, 2.f);
		DrawLine(Cx, Cy + Gap, Cx, Cy + Gap + Len, C, 2.f);
		DrawRect(C, Cx - 1.f, Cy - 1.f, 2.f, 2.f);
	}

	UFont* Font = GEngine ? GEngine->GetLargeFont() : nullptr;
	if (Diver && !(PC && PC->IsMenuOpen()))
	{
		DrawWaypoints(Font);
	}
	for (int32 i = Popups.Num() - 1; i >= 0; --i)
	{
		FTKPopup& P = Popups[i];
		P.Age += Dt;
		if (P.Age >= PopupLife)
		{
			Popups.RemoveAtSwap(i);
			continue;
		}
		const FVector Screen = Project(P.WorldPos, true);
		if (Screen.Z <= 0.f)
		{
			continue; // behind the camera
		}
		const float T = P.Age / PopupLife;
		// Pop in fast (overshoot), rise, fade in the last 40%.
		const float Pop = T < 0.12f ? FMath::Lerp(0.4f, 1.25f, T / 0.12f) : FMath::Lerp(1.25f, 1.f, FMath::Min(1.f, (T - 0.12f) / 0.15f));
		FLinearColor C = P.Color;
		C.A = T < 0.6f ? 1.f : 1.f - (T - 0.6f) / 0.4f;
		const float Size = 1.6f * P.Scale * Pop;
		const FString& Text = P.Text;
		float W = 0.f, H = 0.f;
		GetTextSize(Text, W, H, Font, Size);
		const float X = Screen.X + P.XJitter * T - W * 0.5f;
		const float Y = Screen.Y - 110.f * T - H * 0.5f;
		DrawText(Text, FLinearColor(0.f, 0.f, 0.f, C.A * 0.6f), X + 2.f, Y + 2.f, Font, Size); // shadow
		DrawText(Text, C, X, Y, Font, Size);
	}
}

void ATKHUD::DrawWaypoints(UFont* Font)
{
	const APawn* Pawn = GetOwningPawn();
	const UGameInstance* GI = GetGameInstance();
	const UTKEconomySubsystem* Econ = GI ? GI->GetSubsystem<UTKEconomySubsystem>() : nullptr;
	if (!Pawn || !Econ || !Econ->IsDiving())
	{
		return;
	}
	const FVector Me = Pawn->GetActorLocation();
	const int32 Territory = FMath::Clamp(Econ->GetGearLevel(TKCatch::Gear_Territory), 0, TKCatch::Gear(TKCatch::Gear_Territory).MaxLevel);
	const FVector Field = ATKOceanDirector::CatchFieldCenter(Territory);
	if (FVector::Dist2D(Me, Field) > ATKOceanDirector::CatchFieldRadius(Territory))
	{
		DrawWaypoint(Field + FVector(0.f, 0.f, 200.f), TEXT("FANGGRUND"), FLinearColor(1.f, 0.78f, 0.25f), Font);
	}
	int32 Ready = 0;
	for (int32 G = 0; G < TKCatch::NumGear; ++G)
	{
		Ready += Econ->IsGearOpen(G) && !TKCatch::IsMaxed(G, Econ->GetGearLevel(G)) && Econ->GetState().Cash >= Econ->GetGearCost(G) ? 1 : 0;
	}
	if (Ready > 0 && Econ->IsInSafeZone() && FVector::Dist2D(Me, ATKOceanDirector::MerfolkLocation()) > 400.f)
	{
		DrawWaypoint(ATKOceanDirector::MerfolkLocation() + FVector(0.f, 0.f, 300.f), TEXT("NEREA  ·  Upgrades"), FLinearColor(0.35f, 1.f, 0.85f), Font);
	}
	const bool bLowAir = Econ->GetAirLeft() < 0.35 * Econ->GetMaxAir();
	if (bLowAir && !Econ->IsInSafeZone())
	{
		const FVector Home = ATKOceanDirector::HeartLocation();
		// Aim at the nearest point of the ring, not the heart: that is where the air comes back.
		const FVector Edge = Home + (Me - Home).GetSafeNormal2D() * (ATKOceanDirector::SafeZoneRadius - 100.f);
		DrawWaypoint(FVector(Edge.X, Edge.Y, 150.f), TEXT("SAFE-ZONE  ·  Luft!"), FLinearColor(0.3f, 1.f, 0.55f), Font);
	}
}

void ATKHUD::DrawWaypoint(const FVector& Target, const FString& Label, const FLinearColor& Color, UFont* Font)
{
	APlayerController* PC = GetOwningPlayerController();
	const APawn* Pawn = GetOwningPawn();
	if (!PC || !Pawn || !Canvas)
	{
		return;
	}
	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	const float Margin = 70.f;
	FVector2D Screen;
	const bool bProjected = PC->ProjectWorldLocationToScreen(Target, Screen, true);
	if (!bProjected || Screen.X < Margin || Screen.X > W - Margin || Screen.Y < Margin || Screen.Y > H - Margin)
	{
		// Off screen or behind: pin to the edge in the target's direction (view space: X ahead, Y right, Z up).
		const FVector Local = PC->GetControlRotation().UnrotateVector(Target - Pawn->GetActorLocation());
		FVector2D Dir(Local.Y, -Local.Z);
		if (Local.X < 0.f && Dir.IsNearlyZero(1.f))
		{
			Dir = FVector2D(0.f, 1.f); // straight behind: show it at the bottom
		}
		Dir.Normalize();
		const float Reach = FMath::Min((W * 0.5f - Margin) / FMath::Max(FMath::Abs(Dir.X), 0.001f), (H * 0.5f - Margin) / FMath::Max(FMath::Abs(Dir.Y), 0.001f));
		Screen = FVector2D(W * 0.5f, H * 0.5f) + Dir * Reach;
	}
	const float Meters = FVector::Dist(Target, Pawn->GetActorLocation()) / 100.f;
	DrawRect(Color, Screen.X - 7.f, Screen.Y - 7.f, 14.f, 14.f);
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), Screen.X - 3.f, Screen.Y - 3.f, 6.f, 6.f);
	const FString Text = FString::Printf(TEXT("%s  %.0f m"), *Label, Meters);
	float TextW = 0.f;
	float TextH = 0.f;
	GetTextSize(Text, TextW, TextH, Font, 0.8f);
	const float TextX = Screen.X + 12.f + TextW > W - 8.f ? Screen.X - 12.f - TextW : Screen.X + 12.f; // stay on screen
	DrawText(Text, Color, TextX, Screen.Y - 10.f, Font, 0.8f);
}
