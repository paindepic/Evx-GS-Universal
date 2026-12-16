#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
cd "$root"

out="$(mktemp -d)"
trap 'rm -rf "$out"' EXIT

cxx="${CXX:-g++}"
"$cxx" -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Werror \
    -I tools/tests/custombots/stubs \
    -I Engine/Source/Runtime/Core/Public \
    -I Server \
    tools/tests/custombots/test_custombots.cpp \
    Server/CustomBots/CustomBotsTypes.cpp \
    Server/CustomBots/CustomBotsBrain.cpp \
    Server/CustomBots/CustomBotsNavigation.cpp \
    Server/CustomBots/CustomBotsCombat.cpp \
    Server/CustomBots/CustomBotsSurvival.cpp \
    Server/CustomBots/CustomBotsTeam.cpp \
    Server/CustomBots/CustomBotsBuildFight.cpp \
    -o "$out/custombots_tests"

"$out/custombots_tests"

python3 - Server/CustomBots/bots_config.example.json <<'PY'
import json
import sys

with open(sys.argv[1], encoding="utf-8") as handle:
    config = json.load(handle)

if not isinstance(config, dict):
    raise SystemExit("bots_config.example.json: root is not an object")
for section in ("bots", "brain", "difficulty", "navigation", "combat", "survival", "team"):
    if not isinstance(config.get(section), dict):
        raise SystemExit(f"bots_config.example.json: missing section {section}")
if config["combat"].get("boxEditEnabled") is not True:
    raise SystemExit("bots_config.example.json: boxEditEnabled must be true (enabled by default; false disables wall edit)")
if config["combat"].get("shotReactionRadius") != 2500.0:
    raise SystemExit("bots_config.example.json: shotReactionRadius must be 2500.0")
if config["combat"].get("meleeJump") is not True:
    raise SystemExit("bots_config.example.json: meleeJump must be true")
if config["combat"].get("earlyGameBuildChance") != 0.0:
    raise SystemExit("bots_config.example.json: earlyGameBuildChance must be 0.0 (no build at the start of the match)")
print("bots_config.example.json OK")
PY
