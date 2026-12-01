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

**Tools:** MarkItDown as an MCP server (`markitdown-mcp`), Graphify via `graphify install`.

**Not installable as skills** (these are standalone apps; run them yourself): dyad, Flowise, Hexabot, Compositor (macOS app), AutoHedge, FinceptTerminal, OpenMontage, freellmapi, openai/codex (a separate CLI agent).

Upstream skills are snapshots from 2026-11-21. Re-copy them from source to update.
