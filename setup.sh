#!/usr/bin/env bash
# Install the full Claude Code skill/plugin setup. Safe to re-run (every step is idempotent).
# Works from a clone (./setup.sh) and as a cloud-environment setup script (finds ./skill-hub).
# Always exits 0 so a cloud session still starts; failures are listed at the end.
set -uo pipefail
command -v claude >/dev/null || { echo "skill-hub: claude CLI not found, skipping"; exit 0; }
failed=()
try() { "$@" >/dev/null 2>&1 || failed+=("$*"); }
plugin_names() { python3 -c 'import json,sys;print(" ".join(x["name"] for x in json.load(open(sys.argv[1]))["plugins"]))' "$1"; }

# Public third-party marketplaces: "owner/repo plugin@marketplace ..." ("*@mkt" = every plugin it lists)
MARKETPLACES=(
  "AvdLee/SwiftUI-Agent-Skill swiftui-expert@swiftui-expert-skill"
  "DietrichGebert/ponytail ponytail@ponytail"
  "Egonex-AI/Understand-Anything understand-anything@understand-anything"
  "Motionsites-AI/claude-skill motionsites-web-builder@motionsites"
  "affaan-m/ECC ecc@ecc"
  "anthropics/skills document-skills@anthropic-agent-skills example-skills@anthropic-agent-skills claude-api@anthropic-agent-skills"
  "anthropics/claude-plugins-official"
  "ayghri/i-have-adhd i-have-adhd@i-have-adhd"
  "blader/humanizer humanizer@humanizer"
  "cathrynlavery/diagram-design diagram-design@diagram-design"
  "coreyhaines31/marketingskills marketing-skills@marketingskills"
  "higgsfield-ai/skills higgsfield@higgsfield"
  "lemomo-ai/lemo-opuscar lemo-opuscar@lemolab"
  "mattpocock/skills mattpocock-skills@mattpocock"
  "mksglu/context-mode context-mode@context-mode"
  "nextlevelbuilder/ui-ux-pro-max-skill ui-ux-pro-max@ui-ux-pro-max-skill"
  "obsidianmd/obsidian-skills obsidian@obsidian-skills"
  "pbakaus/impeccable impeccable@impeccable"
  "zarazhangrui/frontend-slides frontend-slides@frontend-slides"
  "supabase/agent-skills supabase@supabase-agent-skills postgres-best-practices@supabase-agent-skills"
  "wshobson/agents *@claude-code-workflows"
)
for entry in "${MARKETPLACES[@]}"; do
  read -r repo plugins <<<"$entry"
  claude plugin marketplace add "$repo" >/dev/null 2>&1 || { failed+=("marketplace $repo"); continue; }
  if [[ $plugins == \*@* ]]; then
    mkt=${plugins#*@}
    plugins=$(plugin_names "$HOME/.claude/plugins/marketplaces/$mkt/.claude-plugin/marketplace.json" | sed "s/[^ ]*/&@$mkt/g")
  fi
  for p in $plugins; do try claude plugin install "$p" --scope user; done
done

# This repo's own marketplace, if a checkout is present.
HUB=""
for d in "$(cd "$(dirname "${BASH_SOURCE[0]:-$0}")" 2>/dev/null && pwd)" "$PWD/skill-hub"; do
  [ -f "$d/.claude-plugin/marketplace.json" ] && { HUB="$d"; break; }
done
if [ -n "$HUB" ]; then
  if claude plugin marketplace add "$HUB" >/dev/null 2>&1; then
    for p in $(plugin_names "$HUB/.claude-plugin/marketplace.json"); do
      try claude plugin install "$p@skill-hub" --scope user
    done
  else failed+=("marketplace $HUB"); fi
else
  echo "skill-hub: no skill-hub checkout found, skipping its plugins"
fi

# Tool-based integrations: MarkItDown MCP server and Graphify skill.
if pip install -q markitdown-mcp graphifyy >/dev/null 2>&1 \
   || pip install -q --break-system-packages markitdown-mcp graphifyy >/dev/null 2>&1; then
  claude mcp get markitdown >/dev/null 2>&1 || try claude mcp add --scope user markitdown -- markitdown-mcp
  try graphify install
else failed+=("pip install markitdown-mcp graphifyy"); fi

# YouTube research: yt-dlp CLI (youtube-search skill) and Agent-Reach (generates its own skill on setup).
# Agent-Reach's PyPI name is a different project, so install only from its GitHub release.
if command -v uv >/dev/null; then
  command -v yt-dlp >/dev/null || try uv tool install yt-dlp
  ar_zip=https://github.com/Panniantong/Agent-Reach/releases/latest/download/agent-reach.zip
  if ! command -v agent-reach >/dev/null; then
    if uv tool install "$ar_zip" >/dev/null 2>&1; then try "$(uv tool dir --bin)/agent-reach" setup
    else failed+=("uv tool install agent-reach"); fi
  fi
else failed+=("uv missing: yt-dlp, agent-reach"); fi

# Godot MCP only where a Godot binary exists (your PC, not the cloud).
if command -v godot >/dev/null && ! claude mcp get godot >/dev/null 2>&1; then
  try claude mcp add --scope user godot -e GODOT_PATH="$(command -v godot)" -- npx -y @coding-solo/godot-mcp
fi

if ((${#failed[@]})); then printf 'skill-hub FAILED: %s\n' "${failed[@]}"; else echo "skill-hub: all installed"; fi
exit 0
