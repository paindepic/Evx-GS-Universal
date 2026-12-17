#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
cd "$root"

out="$(mktemp -d)"
trap 'rm -rf "$out"' EXIT

cxx="${CXX:-g++}"
"$cxx" -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Werror \
    -I tools/tests/custombots/stubs \
    -I Core/Public \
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
if config["combat"].get("reactionDelaySeconds") != 0.5:
    raise SystemExit("bots_config.example.json: reactionDelaySeconds must be 0.50")
if config["combat"].get("meleeJump") is not True:
    raise SystemExit("bots_config.example.json: meleeJump must be true")
if config["combat"].get("buildFightTurtleHealth") != 25.0:
    raise SystemExit("bots_config.example.json: buildFightTurtleHealth must be 25.0")
if config["combat"].get("buildFightBoxChance") != 0.12:
    raise SystemExit("bots_config.example.json: buildFightBoxChance must be 0.12")
if config["combat"].get("buildSeed") != 0:
    raise SystemExit("bots_config.example.json: buildSeed must be 0")
if config["combat"].get("buildPhaseLightAlive") != 50:
    raise SystemExit("bots_config.example.json: buildPhaseLightAlive must be 50")
if config["combat"].get("buildPhaseFullAlive") != 20:
    raise SystemExit("bots_config.example.json: buildPhaseFullAlive must be 20")
if config["combat"].get("unarmedMeleeRange") != 600.0:
    raise SystemExit("bots_config.example.json: unarmedMeleeRange must be 600.0")
if config["survival"].get("healBandageThreshold") != 50.0:
    raise SystemExit("bots_config.example.json: healBandageThreshold must be 50.0")
if config["survival"].get("healMedkitThreshold") != 35.0:
    raise SystemExit("bots_config.example.json: healMedkitThreshold must be 35.0")
if config["survival"].get("shieldPotionThreshold") != 40.0:
    raise SystemExit("bots_config.example.json: shieldPotionThreshold must be 40.0")
if config["survival"].get("criticalRetreatHealth") != 40.0:
    raise SystemExit("bots_config.example.json: criticalRetreatHealth must be 40.0")
if config["survival"].get("criticalRetreatShield") != 0.0:
    raise SystemExit("bots_config.example.json: criticalRetreatShield must be 0.0")
if config["survival"].get("stormContactDistance") != 600.0:
    raise SystemExit("bots_config.example.json: stormContactDistance must be 600.0")
if config["brain"].get("maxBots") != 100:
    raise SystemExit("bots_config.example.json: brain.maxBots must be 100 (covers 100 native Phoebe bots)")
if config["team"].get("teamSize") != 2:
    raise SystemExit("bots_config.example.json: teamSize must be 2 (duos by default)")
if config["team"].get("reviveSafeEnemyDistance") != 5000.0:
    raise SystemExit("bots_config.example.json: reviveSafeEnemyDistance must be 5000.0")
if config["team"].get("downedGraceSeconds") != 8.0:
    raise SystemExit("bots_config.example.json: downedGraceSeconds must be 8.0")
if config["team"].get("downedReviveGraceSeconds") != 20.0:
    raise SystemExit("bots_config.example.json: downedReviveGraceSeconds must be 20.0")
if "earlyGameBuildChance" in config["combat"]:
    raise SystemExit("bots_config.example.json: earlyGameBuildChance was removed (phases use living players)")
print("bots_config.example.json OK")
PY
