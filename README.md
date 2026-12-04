# skill-hub

My Claude Code skill and plugin setup. Run `./setup.sh` to reproduce it. It is safe to re-run, and it also runs as the cloud environment setup script.

## What's installed

**Third-party plugin marketplaces (installed as-is):** SwiftUI-Agent-Skill, ponytail, Understand-Anything, Motionsites, ECC, anthropics/skills (document-skills, example-skills, claude-api), claude-plugins-official (marketplace only, 300+ plugins to browse with `/plugin`), i-have-adhd, humanizer, diagram-design, marketingskills, higgsfield, lemo-opuscar, mattpocock/skills (includes `grill-me`), context-mode, ui-ux-pro-max, obsidian-skills, impeccable, frontend-slides, supabase/agent-skills (supabase, postgres-best-practices), wshobson/agents (all 93 plugins, ~45k always-on tokens).

**This repo's `skill-hub` marketplace** wraps repos that ship skills but no plugin manifest, one toggleable plugin per source:

| Plugin | Source |
|---|---|
| scrapling | D4Vinci/Scrapling |
| second-brain | NicholasSpisak/second-brain |
| ai-second-brain | charlie947/ai-second-brain |
| learnharness | amosblomqvist/learnharness |
| emil-design-eng | emilkowalski/skills |
| agent-desktop | vercel-labs/agent-desktop |
| stop-slop | hardikpandya/stop-slop |
| moneyprinterturbo | harry0703/MoneyPrinterTurbo |
| prompt-master | nidhinjs/prompt-master |
| find-skills | vercel-labs/skills |
| omniroute | cheaper-inference/OmniRoute |
| vibe-trading | HKUDS/Vibe-Trading |
| gsap | greensock/gsap (skill authored here, no upstream skill) |
| lenis | darkroomengineering/lenis (authored here) |
| react-bits | DavidHDev/react-bits (authored here) |
| planetscale-database | planetscale/database-skills |
| youtube-watch | mathews-tom/armory (`watch`, `youtube-search`) |
| extract-wisdom | sammcj/agentic-coding |
| game-dev-knowledge | authored here (UE5, game feel, incremental games) |

**Tools:** MarkItDown as an MCP server (`markitdown-mcp`), Graphify via `graphify install`, yt-dlp, and Agent-Reach (Panniantong/Agent-Reach, read-only research across YouTube, Reddit, X, GitHub and more; `agent-reach setup` installs its own skill).

## YouTube research

| Need | Use |
|---|---|
| Find videos by keyword | `youtube-search` (yt-dlp, no key) |
| Summarize a video, answer a question about it, read slides/code on screen | `watch`: timestamped transcript, plus key frames with `--engine local` (needs FFmpeg) |
| Research notes with insights, quotes, takeaways, PDF/EPUB export | `extract-wisdom` |
| Research across YouTube, Reddit, X, GitHub, Bilibili | `agent-reach` |

**Not installable as skills** (these are standalone apps; run them yourself): dyad, Flowise, Hexabot, Compositor (macOS app), AutoHedge, FinceptTerminal, OpenMontage, freellmapi, openai/codex (a separate CLI agent).

Upstream skills are snapshots from 2026-11-21. Re-copy them from source to update.

## Game dev

| Repo | Where it runs | How |
|---|---|---|
| ACE-Step 1.5 | anywhere | `ace-step` plugin (6 skills). Generation needs api.acemusic.ai or a local ACE-Step server (GPU, 4 GB+ VRAM). |
| claude-code-game-studios | inside a game project | Project template, not a global plugin: its skills read `.claude/docs` of the project. Start a game: `cp -r templates/claude-code-game-studios/. my-game/` |
| godot-mcp | your PC with Godot | `setup.sh` adds the MCP server automatically when `godot` is on PATH. |
| game-dev-knowledge | anywhere | Plugin authored here from research of 19 UE5 YouTube talk transcripts and ~105 min of incremental-game talks: `ue5-game-dev` (framework, C++/BP, GAS, performance), `game-feel` (juice catalog + UE5 tools), `incremental-game-design` (math, prestige, pacing, monetization, UE5 implementation, `simulate.py` balance simulator). |
| [Tiefsee-Kolonie](projects/TiefseeKolonie/README.md) | your PC with Unreal Engine 5.7 | Incremental game built with `game-dev-knowledge`: all-code UE5 C++ project (procedural scene, synthesized sound, Slate UI). Copy the folder, open the `.uproject`, rebuild. Not compiled yet. |
| UnrealClaude | your PC with Unreal Engine 5.7 | Editor plugin (C++). Clone https://github.com/Natfii/UnrealClaude into `YourProject/Plugins/UnrealClaude`, rebuild the project, then follow its README. |
