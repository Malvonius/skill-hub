# Building an incremental game in Unreal Engine 5

## Architecture

| Piece | UE5 class |
|---|---|
| Generator definitions (name, icon, base cost, rate, production, unlock at) | `UPrimaryDataAsset` subclass `UGeneratorDef`, or a Data Table row struct |
| Economy state + tick | `UGameInstanceSubsystem` `UIdleEconomySubsystem` (survives level loads, no subclassing) |
| Save data | `UIdleSaveGame : USaveGame` with `TMap<FName,int32> Owned`, `double Cash`, `double LifetimeCash`, `double PrestigePoints`, `FDateTime LastSaveUtc` |
| UI | UMG widgets that bind to subsystem delegates |

## Tick on a timer, not per frame

```cpp
void UIdleEconomySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    LoadOrCreate();
    ApplyOfflineProgress();
    // 10 Hz is plenty for economy math; UI interpolates between updates.
    GetGameInstance()->GetTimerManager().SetTimer(EconomyTimer, this, &ThisClass::Step, 0.1f, true);
    GetGameInstance()->GetTimerManager().SetTimer(AutosaveTimer, this, &ThisClass::SaveAsync, 30.f, true);
}

void UIdleEconomySubsystem::Step()
{
    const double Gain = IncomePerSecond * 0.1;
    Cash += Gain; LifetimeCash += Gain;
    OnCashChanged.Broadcast(Cash); // UI listens; no per-frame property bindings
}
```

## Offline progress

```cpp
void UIdleEconomySubsystem::ApplyOfflineProgress()
{
    const double Seconds = (FDateTime::UtcNow() - Save->LastSaveUtc).GetTotalSeconds();
    const double Clamped = FMath::Clamp(Seconds, 0.0, MaxOfflineSeconds); // no reward for clock rollback
    OfflineGain = IncomePerSecond * Clamped * OfflineRate;
    Cash += OfflineGain; LifetimeCash += OfflineGain;
    // show "While you were away" widget if OfflineGain > 0
}
```

Save on `ApplicationWillDeactivateDelegate` / `ApplicationWillEnterBackgroundDelegate` (mobile) and on quit, plus the autosave timer. Use `UGameplayStatics::AsyncSaveGameToSlot` to avoid hitches. Note: offline time comes from the device clock; for competitive or paid content, verify with a server time.

## Numbers

- `double` covers up to ~1.8e308. Use it in C++ and expose to BP (BP float is double in UE5).
- Beyond that: a `USTRUCT` with `double Mantissa; int64 Exponent;` and operators; keep plain doubles below 1e300 to avoid drift.
- Formatting helper (BlueprintPure): suffix table `K M B T Qa Qi...` then `aa ab...`, or scientific `1.23e45`; three significant digits; FText via `FText::AsNumber` for small values (locale-aware).
- Affordability: compare with tolerance or in log space to avoid "can't afford exactly enough".

## Juice in UMG

- Count-up animation: interpolate displayed value toward real value (`FMath::FInterpTo`) in the widget's NativeTick only for that text block.
- "+N" popups: pooled widgets with a UMG animation (float up + fade).
- Button press: scale animation 0.95 → 1.0; MetaSound with pitch rising during buy streaks.
- Niagara UI particles (Niagara UI Renderer plugin) or simple image animations for purchases.

## Platforms

- Steam (premium): Steamworks achievements map naturally to milestones; Steam Cloud for saves.
- Mobile F2P: rewarded ads via platform SDK plugins; keep them opt-in.
- A tiny UE build is still big (~100 MB+); for pure UI idlers consider whether UE is the right tool, or use the optimized base project settings (see ue5-game-dev skill).
