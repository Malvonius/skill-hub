extends Node
## Steam layer (autoload "Platform"): achievements, daily leaderboard. Does nothing unless the
## GodotSteam addon is present and steam/app_id is set in the project settings.
## Cloud save needs no code: Steam Auto-Cloud syncs user://save.json (see README).

const SORT_DESC := 2  # k_ELeaderboardSortMethodDescending
const DISPLAY_NUMERIC := 1  # k_ELeaderboardDisplayTypeNumeric

var _steam: Object = null
var _pending_score := -1


func _ready() -> void:
	var app_id := int(ProjectSettings.get_setting("steam/app_id", 0))
	if app_id <= 0 or not Engine.has_singleton("Steam"):
		return
	var steam := Engine.get_singleton("Steam")
	var init: Dictionary = steam.steamInitEx(false, app_id)
	if int(init.get("status", -1)) != 0:
		push_warning("Platform: Steam init failed: %s" % init)
		return
	_steam = steam
	_steam.leaderboard_find_result.connect(_on_board_found)


func _process(_dt: float) -> void:
	if _steam != null:
		_steam.run_callbacks()


func active() -> bool:
	return _steam != null


## Steam API name of achievement i in GameData.ACHIEVEMENTS (append only, never reorder).
static func achievement_id(i: int) -> String:
	return "ACH_%02d" % i


## Pushes every earned achievement; Steam ignores ones already set.
func sync_achievements(earned: Array[String]) -> void:
	if _steam == null:
		return
	for i in GameData.ACHIEVEMENTS.size():
		if earned.has(GameData.ACHIEVEMENTS[i]["name"]):
			_steam.setAchievement(achievement_id(i))
	_steam.storeStats()


## Daily run: kills go to that day's board (created on first upload, best score kept).
func submit_daily(date: String, kills: int) -> void:
	if _steam == null:
		return
	_pending_score = kills
	_steam.findOrCreateLeaderboard("daily_" + date, SORT_DESC, DISPLAY_NUMERIC)


func _on_board_found(handle: int, found: int) -> void:
	if found == 0 or _pending_score < 0:
		return
	_steam.uploadLeaderboardScore(_pending_score, true, PackedInt32Array(), handle)
	_pending_score = -1
