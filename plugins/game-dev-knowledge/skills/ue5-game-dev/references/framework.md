# UE5 game framework: boot order and ownership

Source: Alex Forsythe, "The Unreal Engine Game Framework: From int main() to BeginPlay"; Taken Grace, "Must know facts on UE5's framework".

## Boot sequence

1. **PreInit**: modules load by loading phase. Your game module registers its UObject classes (constructors build CDOs). `StartupModule()` is the first hook (bind delegates here).
2. **Init**: engine class from config is created (`GEngine`). It creates `UGameInstance`, `UGameViewportClient`, `ULocalPlayer`.
3. **LoadMap** (default map from DefaultEngine.ini, or a URL with `?options`):
   - World + persistent level + always-loaded sublevels + referenced assets load.
   - Components register. GameMode is spawned (server), which spawns GameSession and GameState.
   - `InitializeActorsForPlay`: `PreInitializeComponents` → `InitializeComponents` → `PostInitializeComponents` per actor.
   - Per local player: `Login` spawns the PlayerController → `PostLogin` → `RestartPlayer` picks a PlayerStart, decides the pawn class, spawns and **possesses** the pawn.
   - `BeginPlay` cascades: World → GameMode → WorldSettings → every actor → its components.
4. Hard travel (open a new map, connect to a server, back to menu) destroys every actor and the world. **Seamless travel** keeps selected actors. GameInstance and its subsystems always survive.

`AGameMode` (vs `AGameModeBase`) adds MatchState: WaitingToStart → InProgress → WaitingPostMatch → LeavingMap. Use it for match-based multiplayer.

## Quick quiz answers

- Total gold across all levels → GameInstance (or a GameInstanceSubsystem), saved via `USaveGame`.
- Gold this match, visible to all → GameState / PlayerState.
- Player opened a menu → PlayerController.
- Sword swing, hit points this life → Pawn/Character.
- Rule "need 200 gold to open door" → GameMode decides; GameState broadcasts the change (clients can't talk to GameMode).

## Patterns

- Talk across classes with **interfaces** or **event dispatchers/delegates**, not casts to BP classes.
- Bind in BeginPlay, **unbind in EndPlay**, clear cached pointers.
- Before `OpenLevel`, broadcast "level changing", wait one tick (`Delay Until Next Tick`) so listeners can push data to the GameInstance.
- Make a separate PlayerController per control scheme (on foot vs vehicle) when inputs differ a lot.
- Single-player games may use only GameModeBase + Pawn + PlayerController; the framework is opt-in, but data placement still matters.
