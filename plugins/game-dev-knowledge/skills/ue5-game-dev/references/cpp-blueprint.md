# C++ and Blueprint together

Source: Epic (Alex Forsythe), "Blueprints vs. C++: How They Fit Together and Why You Should Use Both"; Epic, "Myth-busting best practices"; Unreal University.

## How they differ

- C++ compiles to machine code; the optimizer removes temporaries. Blueprint compiles to bytecode for a script VM: every node pushes and pops values and calls the native function. Same work, more instructions.
- Overhead is per node call. A BP that calls a few heavy native functions is fine. A BP loop over 10,000 elements doing math is not.
- UE draws no hard line: UHT reflection lets C++ expose anything to BP and BP extend any C++ class.

## Use C++ for

- Base classes and core systems (weapons, inventory, save, AI decision code, ability system setup)
- Hot loops, math, algorithms, data structures
- Fine network replication control (conditions, priority, relevancy)
- Third-party libraries, engine extension, editor tools
- Code review and merges: text diffs. BP assets are binary and don't merge.

## Use Blueprint for

- Asset references, VFX, SFX, animation hooks, timelines, UI widgets
- Level scripting, one-off interactions, prototyping
- Designer/artist tuning in class defaults and Data Assets
- Fast iteration without recompiling

## Canonical pattern

```cpp
UCLASS(Abstract, Blueprintable)
class AWeapon : public AActor
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable) void Fire();                 // logic in C++
protected:
    UFUNCTION(BlueprintImplementableEvent) void PlayFireEffects(); // cosmetics in BP
    UPROPERTY(EditDefaultsOnly) TSubclassOf<AProjectile> ProjectileClass; // set in BP child
    UPROPERTY(EditDefaultsOnly) float Cooldown = 0.2f;
};
```

The pawn holds a `UPROPERTY(EditDefaultsOnly) TSubclassOf<AWeapon> WeaponClass` and spawns it in BeginPlay. `BP_Rifle` is a child of `AWeapon` that sets the mesh and projectile class and implements `PlayFireEffects`.

## Dependencies

- Each type you create adds dependencies. Keep them one-way. Lower layers announce events through delegates (`DECLARE_DYNAMIC_MULTICAST_DELEGATE`) or BP event dispatchers. Higher layers bind.
- C++ modules enforce boundaries (`PublicDependencyModuleNames`, `_API` exports); they also keep build times down. Blueprints have no module boundaries, so all BPs form one big dependency web. Use Reference Viewer and Size Map.
- A cast node or typed variable of a BP class is a **hard reference**: loading A loads B and B's assets. Cast to the native parent, or use interfaces, gameplay tags, `TSoftObjectPtr` + async load.

## Moving BP to C++

Profile first (Unreal Insights, `stat game`). Move only the hot function. Expected gain is the VM overhead, often around 20%, not a miracle. If it is still slow, fix the algorithm or the call count.
