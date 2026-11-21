#!/usr/bin/env bash
# Reproduce the full Claude Code skill/plugin setup on any machine.
# Usage: ./setup.sh            (run from a clone of this repo)
set -euo pipefail
HUB="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
command -v claude >/dev/null || { echo "claude CLI not found" >&2; exit 1; }

# owner/repo -> plugin@marketplace (third-party marketplaces)
declare -A MARKETPLACES=(
  [AvdLee/SwiftUI-Agent-Skill]="swiftui-expert@swiftui-expert-skill"
  [DietrichGebert/ponytail]="ponytail@ponytail"
  [Egonex-AI/Understand-Anything]="understand-anything@understand-anything"
  [Motionsites-AI/claude-skill]="motionsites-web-builder@motionsites"
  [affaan-m/ECC]="ecc@ecc"
  [anthropics/skills]="document-skills@anthropic-agent-skills example-skills@anthropic-agent-skills claude-api@anthropic-agent-skills"
  [anthropics/claude-plugins-official]=""
  [ayghri/i-have-adhd]="i-have-adhd@i-have-adhd"
  [blader/humanizer]="humanizer@humanizer"
  [cathrynlavery/diagram-design]="diagram-design@diagram-design"
  [coreyhaines31/marketingskills]="marketing-skills@marketingskills"
  [higgsfield-ai/skills]="higgsfield@higgsfield"
  [lemomo-ai/lemo-opuscar]="lemo-opuscar@lemolab"
  [mattpocock/skills]="mattpocock-skills@mattpocock"
  [mksglu/context-mode]="context-mode@context-mode"
  [nextlevelbuilder/ui-ux-pro-max-skill]="ui-ux-pro-max@ui-ux-pro-max-skill"
  [obsidianmd/obsidian-skills]="obsidian@obsidian-skills"
  [pbakaus/impeccable]="impeccable@impeccable"
  [zarazhangrui/frontend-slides]="frontend-slides@frontend-slides"
)
failed=()
for repo in "${!MARKETPLACES[@]}"; do
  claude plugin marketplace add "$repo" || { failed+=("marketplace $repo"); continue; }
  for p in ${MARKETPLACES[$repo]}; do claude plugin install "$p" --scope user || failed+=("$p"); done
done

# This repo's own marketplace (standalone skills wrapped as plugins)
claude plugin marketplace add "$HUB"
for p in $(python3 -c 'import json,sys;print(" ".join(x["name"] for x in json.load(open(sys.argv[1]))["plugins"]))' "$HUB/.claude-plugin/marketplace.json"); do
  claude plugin install "$p@skill-hub" --scope user || failed+=("$p@skill-hub")
done

# Tool-based integrations
if command -v pip >/dev/null; then
  pip install -q markitdown-mcp graphifyy && {
    claude mcp add --scope user markitdown -- markitdown-mcp || failed+=("markitdown mcp")
    graphify install || failed+=("graphify")
  }
else failed+=("pip missing: markitdown-mcp, graphify"); fi

if ((${#failed[@]})); then printf 'FAILED: %s\n' "${failed[@]}" >&2; exit 1; fi
echo "All done. Restart Claude Code."
