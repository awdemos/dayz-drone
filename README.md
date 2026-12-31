# DayZ Open Drone

[![Sponsor on GitHub](https://img.shields.io/badge/Sponsor-GitHub%20Sponsors-ea4aaa?logo=githubsponsors&logoColor=white)](https://github.com/sponsors/awdemos)

An open-source (MIT) pilotable quadcopter drone mod for **DayZ** (tested against DayZ 1.30) with **native AI and server automation support** through a JSON file bridge and Python SDK.

## Why this mod exists

Existing drone mods on the DayZ Steam Workshop (`Drones`, `Jets & Drones`, `Oblivion Drone`, `DeliveryDrone`, and others) are closed-source compiled PBOs. The most subscribed one (`Drones`, ID 2988099206) explicitly warns: *"This mod is no longer being developed or updated, I recommend not using it."* GitHub searches (`dayz drone`, `dayz uav`, `dayz quadcopter`, and code searches for `CfgMods`/`CfgPatches` drone classes) find only XML loot snippets, private server configs, and closed delivery-drone packs, with no open-source pilotable quadcopter mod.

DayZ Open Drone fills that gap:
- **MIT licensed source code**, buildable PBO from source, no custom binary `.p3d` assets needed (uses vanilla models bundled with DayZ).
- **Pilotable by human players** from the game with a handheld Field Controller: WASD movement, climb/descend, yaw, live HUD, and a first-person FPV camera view.
- **Pilotable by AI agents and Python scripts** via a simple atomic JSON command/state bridge (`drone_cmd.json` and `drone_state.json`) and a ready-to-use Python SDK (`sdk/drone_client.py`).
- **Four drone classes from handheld micro to heavy Baba Yaga** with distinct size, speed, climb, ceiling, range, and mortar payload capacity.
- **Ballistic mortar round drops:** physical falling mortar rounds with gravity that explode on ground impact (`M67Grenade_Ammo` or `Plastic_Explosive_Ammo` warheads depending on class).
- **Three camera payload modes:** standard day RGB, night-vision (`PPERequester_CameraNV` green NVG), and white-hot thermal (`ODPPEThermal` custom FLIR post-process), switchable live on FPV.
- **Item delivery payload support:** also supports loading and dropping arbitrary item classes (`Pear`, `BandageDressing`, etc.) to ground coordinates.
- **Autonomous modes:** takeoff and altitude-hold hover, waypoint `goto`, pilot `follow`, return-to-launch (`rtl`), smooth landing (`land`), and battery drain with forced auto-land at 0% battery.

## Features

- Two in-game items plus the flying drone entity:
  - `OD_DroneController` ("Quadcopter Field Controller") - handheld controller radio with `BatteryD` battery slot; hold in hands with a `Battery9V` installed.
  - `OD_DroneHeadset` ("Quadcopter Pilot Headset") - worn pilot headset with `BatteryD` battery slot; equip in the character's native `Eyewear` slot with a `Battery9V` installed.
  - `OD_DroneKit` ("Quadcopter Drone Kit") - deployable hard case for loot tables and kits.
  - `OD_Drone` - the actual quadcopter entity (`House`-based static physics body positioned by the server at 10 Hz with smooth velocity interpolation).
- **Server-authoritative physics and safety:**
  - Smooth velocity lerp (`0.35` blend factor) and hover damping so motion feels like a quadcopter, not teleport steps.
  - Altitude-hold hover (`targetAltAgl`) that follows terrain height, min AGL (`1.4m` default), and max AGL ceiling (`45m` default).
  - Automatic hover fallback when manual stick input stops (0.35s stick timeout).
  - Owner out-of-range protection (`300m` default): transitions to hover rather than wandering off.
  - Battery drain while airborne and forced landing at 0%.
  - Return-to-launch (`rtl`) flies back to launch point at safe cruise height and lands.
- **First-person FPV camera (client-side):** creates a native `staticcamera` entity on the client and positions it at the drone's live position/orientation every frame, with smooth exit and cleanup on landing, disconnection, or toggle.
- **Live on-screen drone HUD (client-side):** 6-row outlined `TextWidgetTypeID` overlay showing drone class, mode, camera mode (`DAY`/`NIGHT`/`THERMAL`), mortar count, battery %, altitude AGL, speed m/s, and FPV state.
- **Loot table snippet:** `types.xml` included for loot distribution (`OD_DroneKit` and `OD_DroneController`).

## Live screenshots (DayZ 1.30 local server + client)

Dual gear powered: controller battery and headset battery percentages on HUD (`Ctrl batt: 94%`, `Headset batt: 97%`), flying FPV:

![Powered controller and headset FPV with battery HUD](docs/screenshots/dual-gear-fpv-batteries.jpg)

Headset battery dies mid-flight: drone auto-hovers, FPV camera exits, HUD shows `LOCKED: Headset battery dead` and `Headset batt: 0%`:

![Headset battery dead lockout and FPV exit](docs/screenshots/dual-gear-headset-dead-locked.jpg)

Baba Yaga FPV with the day camera (`Mortars: 8/8` on HUD):

![Baba Yaga day FPV with mortar count HUD](docs/screenshots/baba-yaga-fpv-day.jpg)

Baba Yaga night-vision camera payload (vanilla `PPERequester_CameraNV` NVG post-process):

![Baba Yaga night vision FPV](docs/screenshots/baba-yaga-fpv-night-nvg.jpg)

Baba Yaga thermal camera payload (`ODPPEThermal` custom high-contrast FLIR post-process):

![Baba Yaga thermal camera FPV](docs/screenshots/baba-yaga-fpv-thermal.jpg)

![Drone FPV at 8m altitude with live HUD](docs/screenshots/fpv-8m.jpg)

![Drone FPV after W forward and Space climb to 29m](docs/screenshots/fpv-climb.jpg)

![Follow mode active in FPV view](docs/screenshots/follow-mode-fpv.jpg)

## Repository layout

```text
mod/
  mod.cpp                         # Mod metadata copied to @DayZOpenDrone/
  DayZOpenDrone/
    config.cpp                    # CfgPatches, CfgMods, CfgVehicles (OD_Drone, OD_DroneKit, OD_DroneController)
    $PREFIX$                      # PBO prefix: DayZOpenDrone
    scripts/
      3_Game/                     # ODMath, ODDroneSpec tiers, ODConfigData, RPC/bridge params, ODPPEThermal PPE
      4_World/                    # ODDroneFlight state, ODDroneManager flight server, bridge and RPC
      5_Mission/                  # MissionServer hook, MissionGameplay client input/FPV/HUD loop
sdk/
  drone_client.py                 # Python bridge client + CLI (no external dependencies)
tools/
  pack_pbo.py                     # PBO packer with SHA-1 trailer + reader verifier
  validate_enforce.py             # Static Enforce syntax trap checker
  build_mod.py                    # Builds dist/@DayZOpenDrone with validation and PBO verification
tests/
  test_dayz_drone.py              # Unit tests for PBO roundtrip, validator, SDK acks, tier/camera fields
types.xml                         # DayZ mission loot XML snippet
LICENSE                           # MIT License
```

## Build

Requires Python 3.11+. No third-party Python packages needed to build the mod.

```bash
cd ~/code/dayz-drone
python3 tools/validate_enforce.py mod/DayZOpenDrone
python3 tools/build_mod.py
```

Output is produced at:

```text
dist/@DayZOpenDrone/
  mod.cpp
  Addons/DayZOpenDrone.pbo
```

Chase-camera visuals use real multirotor models from workshop item `2988099206` (EVG Drones) rather than composite parts. Download that item in Steam, then generate the asset-only PBO (models, materials, and textures only, original `evg_drones` prefix kept) with:

```bash
python3 tools/extract_drone_assets.py --src-pbo /path/to/2988099206/Addons/evg_drones.pbo
python3 tools/build_mod.py
```

`build_mod.py` copies `assets/OD_EVGModels.pbo` (gitignored) into `dist/@DayZOpenDrone/Addons/` alongside `DayZOpenDrone.pbo`. Copy both PBOs into the client and server `@DayZOpenDrone/Addons/` folders so the multirotor models and their textures load.

## Install on a DayZ server and client

### Server (server admin)

1. Copy `dist/@DayZOpenDrone` into your DayZServer directory (next to `@DayZ` or other mods).
2. Load `@DayZOpenDrone` in `-mod` (so its `CfgVehicles` classes and `4_World`/`5_Mission` scripts run on the server), keeping other server mods in `-serverMod`:
   ```bash
   ./DayZServer -config=serverDZ.cfg -port=2302 -profiles=profiles \
     -mod=@DayZOpenDrone -serverMod=@DayZAIPuppet -dologs -adminlog -netlog
   ```
   You can also list it together with other `-mod` entries: `-mod=@DayZOpenDrone,@OtherMod`. Do not put custom `CfgVehicles` classes only in `-serverMod` if clients do not load the mod: clients need `OD_Drone` config when the entity is networked.
3. Add `types.xml` entries to your mission's `db/types.xml` (merge the two `<type>` blocks in the included `types.xml`) if you want natural loot spawning.
4. `verifySignatures` must allow your mod signature on real servers (sign the PBO with DayZ Tools `DSUtils` and distribute the `.bisign` and public key in `keys/`). On local test servers with `verifySignatures = 0` unsigned PBOs load directly.

### Client (each player connecting)

1. Install `DayZ Open Drone` from Steam Workshop or copy `@DayZOpenDrone` into your DayZ installation.
2. Launch DayZ with `-mod=@DayZOpenDrone` (or enable the mod in the DayZ Launcher Parameters tab). Client scripts, HUD, keyboard input, and FPV camera require the mod on the client.

   **Linux Steam note (verified):** Steam's Linux client strips `-mod` out of extra `-applaunch` command-line arguments, so `steam -applaunch 221100 -mod=@DayZOpenDrone` launches vanilla DayZ without the mod. Put the flag in the game's Steam Launch Options (`localconfig.vdf` `LaunchOptions`) **after** `%command%`:
   ```text
   PROTON_USE_XALIA=0 %command% -mod=@DayZOpenDrone
   ```
   Do not place `-mod=` before `%command%`: Launch Options runs through `/bin/sh -c` where `VAR=1` prefix assignments must precede the command binary, so `-mod=` there is executed as a program and exits immediately.

### Getting the controller in game for testing

Option A: let it spawn from loot per `types.xml`.

Option B (local admin / test server): use the Python SDK or CLI to give a controller to a connected player by their Steam plain ID:
```bash
python3 sdk/drone_client.py send give_controller --owner 76561198000000000
```

## Required control gear and batteries (human pilots)

Human piloting requires **both** pieces of gear with live batteries at the same time:

1. **`OD_DroneController`** held **in hands**, with a vanilla **`Battery9V`** attached (`BatteryD` attachment slot).
2. **`OD_DroneHeadset`** equipped/worn in the character's native **`Eyewear` slot**, with a vanilla **`Battery9V`** attached (`BatteryD` attachment slot). It uses `Eyewear` rather than `Headgear` so it can be worn together with helmets, and because native DayZ `PlayerBase` inventories reject custom `CfgSlots` attachment slots.

Both items appear in `types.xml` for loot spawning (`OD_DroneController`, `OD_DroneHeadset`). `Battery9V` is a standard vanilla DayZ battery item found on loot routes; players insert or remove it in inventory like any radio/optics battery.

### Battery drain lifetimes
- **Headset battery max lifetime: ~30 minutes (1800s)** from a full `Battery9V`, draining while the headset is worn.
- **Controller battery max lifetime: ~40 minutes (2400s)** from a full `Battery9V`, draining while the controller is on the player (in hands or in inventory, so pocketing it does not pause drain).
- Partially used batteries last proportionally less (drain consumes a fixed fraction of each battery's max energy per real second via `Battery9V.GetCompEM().ConsumeEnergy(...)`). Items lying on the ground (not carried by a player) do not drain.
- Server config fields in `$profile:DayZDrone/config.json` (written with these defaults and re-saved on startup):
  - `gearBatteryDrainEnabled` (`true`)
  - `headsetBatteryLifeSec` (`1800.0`, clamped to >=60s)
  - `controllerBatteryLifeSec` (`2400.0`, clamped to >=60s)

### Lockout and fail-safe behavior
- Deploy, recall, manual flight axes, FPV camera, mortar drops, autopilot mode changes, and camera pod changes are **all blocked** unless both items and both charged batteries are present (checked on both client input and authoritative server RPC).
- If either headset or controller loses power, runs out of battery, or is removed mid-flight, the server immediately switches the human's active drone to altitude-hold **`hover`**, records `lastResult = "auto-hover: <reason>"`, pushes a status update, and the client **exits FPV camera view** and disables flight keys.
- The HUD shows a 7-line panel whenever the controller is held or headset worn:
  - `Ctrl batt` and `Headset batt` percentages (or `missing`)
  - `LOCKED: <reason>` when control is blocked (for example `LOCKED: Headset battery dead` or `LOCKED: Hold controller in hands`), or live mode and camera mode when ready
- Replacing a battery or re-equipping gear restores `controlOk` on the next status push (under a second); the hovering drone can then be flown or recalled again without losing it.
- Pure AI drones launched over the bridge (`deploy_ai` or claimed via `claim_nearby` with an `ai:` tag) fly via server autopilot and do not need human gear items. Human-owned drones (`deploy_human`, `isHumanPilot = true`) enforce `CanPilotHuman` on bridge control commands too (`move`, `goto`, `drop_mortar`, etc. are refused with `lastResult = "control blocked: <reason>"` unless controller and headset with charged batteries are equipped; `land`, `hover`, and `rtl` stay allowed for safety). Bridge `ResolveTargetDrone` targets active owned drones first and falls back to a landed owned drone so bridge `takeoff`, `goto`, or `move` (auto-takes off to 8m AGL from `landed`) can relaunch it.

### Gear and battery bridge administration

| Action | Targeting | Extra fields | Result |
|---|---|---|---|
| `give_gear` | `owner` = human plainId | `param` optional `"nobat"` to omit batteries | Equips headset in `Eyewear` slot and puts controller in hands, each with a fresh `Battery9V` by default |
| `give_headset` | `owner` = human plainId | `param` optional `"nobat"` | Equips `OD_DroneHeadset` with battery |
| `give_controller` | `owner` = human plainId | none | Puts `OD_DroneController` in hands (with a fresh `Battery9V` attached by default) |
| `set_battery` | `owner` = human plainId | `param` = `"headset"` or `"controller"`, `value` = percent `0..100` | Sets attached battery charge to exact percent (0 simulates a dead battery immediately) |

Runtime telemetry: `$profile:DayZDrone/pilot_gear.json` is exported every `exportIntervalSec` (2s) with `players` array entries: `plainId`, `name`, `controllerOnPlayer`, `controllerInHands`, `headsetWorn`, `ctrlBattPct` (fractional float), `headsetBattPct` (fractional float), `controlOk` (0/1 in DayZ JSON), and `blockReason`.

Python SDK helpers: `bridge.give_gear(plain_id)`, `bridge.give_headset(plain_id)`, `bridge.set_battery("headset", 0, plain_id)`, `bridge.pilot_gear()`.

## Drone classes (tiers)

Select a tier on a handheld controller with `T` (takes effect on the next `R` deploy), or pass `param` as tier name (`tiny`, `recon`, `heavy`, `babayaga`) to bridge `deploy_ai` or `deploy_human`.

| Tier (`param`) | CfgVehicles class | Model scale | Max speed / climb | Max AGL | Control range | Mortar payload | Warhead (`CfgAmmo`) |
|---|---|---|---|---|---|---|---|
| `tiny` | `OD_DroneTiny` | 0.32 | 16 m/s / 5.5 m/s | 45 m | 250 m | 1 round | `M67Grenade_Ammo` |
| `recon` (default) | `OD_Drone` | 0.9 | 14 m/s / 6.0 m/s | 45 m | 350 m | 2 rounds | `M67Grenade_Ammo` |
| `heavy` | `OD_DroneHeavy` | 1.6 | 10 m/s / 4.5 m/s | 60 m | 500 m | 4 rounds | `Plastic_Explosive_Ammo` |
| `babayaga` | `OD_DroneBabaYaga` | 2.7 | 8 m/s / 3.8 m/s | 85 m | 900 m | 8 rounds | `Plastic_Explosive_Ammo` |

Flight dynamics (max speed, climb rate, yaw rate, min/max altitude AGL, and range limit) are per drone class. Tier specs live in `scripts/3_Game/ODDroneSpec.c` and mortar ammo defaults in `MortarAmmoFor`.

## Mortar rounds and camera payloads

### Mortar drops
- Each drone spawns with a full rack of mortar rounds for its class (`mortarCount`).
- Dropping a round (`G` on controller or bridge `drop_mortar`) decrements `mortarCount`, spawns an `OD_MortarRound` visual (`dz\weapons\ammunition\40mm_grenade.p3d`, `Inventory_Base` physics layer so it matches the model's `ITEM_LARGE` layer, scaled 2.4) below the drone, and simulates gravity at 9.81 m/s^2 (initial downward velocity -5 m/s, horizontal velocity inherited from drone, terminal velocity -75 m/s, 4 integration substeps per 0.1s tick).
- When a round reaches `SurfaceY + 0.25m` (or age exceeds 35s, where it is cleaned up without detonating), the server runs `DamageSystem.ExplosionDamage(droneEntity, null, mortarAmmo, impactPos, DamageType.EXPLOSION)` and deletes the round visual. Explosions deal real engine damage and play native explosion effects and sound.
- Refill a rack via bridge `load_payload` with `param="mortars"`. `load_payload` with any other `param` still loads a general item label for `drop_payload`.

### Night-vision and thermal camera pods
- Every drone class supports three camera pod modes: `day`, `night`, and `thermal`.
- Switch on a handheld controller with `N` (`day` -> `night` -> `thermal` -> `day`) or via bridge `set_camera` (`param` = `day`/`night`/`thermal`) or `cycle_camera`.
- Camera pod mode is authoritative on the server per drone and pushed to the owning pilot in `ODStatusParam.camMode` (HUD shows `CAM: DAY`, `CAM: NIGHT`, or `CAM: THERMAL`).
- The client applies post-processing only while the FPV camera is active and clears it on FPV exit, drone landing, link loss, or player leave:
  - `night` starts vanilla `PPERequester_CameraNV` with `NV_DEFAULT_OPTICS` (classic green NVG tuned for dark/nighttime scenes; in bright daylight its 7.0 exposure boost naturally overexposes the sky).
  - `thermal` starts `ODPPEThermal` (custom `PPERequester_GameplayBase` registered via `modded class PPERequesterRegistrations` using `PPEColors` saturation 0 / high contrast and `PPEGlow` bloom/grain for a white-hot FLIR look).

## Player controls (hold `OD_DroneController` in hands)

| Key | Binding mechanism | Effect |
|---|---|---|
| `R` (reload key) | `UAReloadMagazine.LocalPress()` | Deploy selected class (or relaunch landed owned drone) if none active; otherwise recall and land (recalled drones despawn ~2.5s after touchdown) |
| `T` | `KeyState(KC_T)` edge-detected | Cycle selected next-deploy drone class (`tiny` -> `recon` -> `heavy` -> `babayaga`) |
| `W` / `S` | `UAMoveForward` / `UAMoveBack` | Fly forward / backward relative to current heading |
| `A` / `D` | `UAMoveLeft` / `UAMoveRight` | Strafe left / right |
| Space / Left Ctrl or `C` | `KeyState(KC_SPACE)` / `KeyState(KC_LCONTROL)`, `KeyState(KC_C)` | Climb / descend |
| `Q` / `E` | `KeyState(KC_Q)` / `KeyState(KC_E)` | Yaw left / right |
| `V` (person view) | `UAPersonView.LocalPress()` | Toggle drone FPV camera view on/off |
| `G` | `KeyState(KC_G)` edge-detected | Drop one mortar round from active drone |
| `N` | `KeyState(KC_N)` edge-detected | Cycle camera pod (`day` -> `night` -> `thermal`) |
| `F` | `KeyState(KC_F)` edge-detected | Cycle autopilot mode (`follow` -> `rtl` -> `hover`) |

Notes:
- Release movement keys and the drone settles into altitude-hold hover within ~0.35s. FPV camera turns off automatically when the drone lands or status stops updating (link lost >1.2s).
- Inputs are ignored while a game dialog, menu, or cursor overlay is open. Pressing `R` when no active drone exists also relaunches an existing landed (non-despawned) drone owned by that pilot.
- Pressing vanilla `V` may also toggle DayZ's own person view; while FPV is active the drone camera stays bound to the drone's position and heading.

## AI and automation JSON bridge

Runtime directory: `$profile:DayZDrone/` (on this host `/var/home/a/dayz-server/profiles/DayZDrone/`).

Files:
- `config.json`: generated on server start. Tunable fields:
  `maxSpeedMs` (14), `maxClimbMs` (6), `maxYawDegPerSec` (95), `maxAltAgl` (45), `minAltAgl` (1.4), `controlRangeMeters` (300), `gearBatteryDrainEnabled` (true), `headsetBatteryLifeSec` (1800), `controllerBatteryLifeSec` (2400), `batteryDrainPctPerMin` (1.5, drone onboard battery), `hoverDampFactor` (0.8), `maxManualDurationSec` (12), `bridgeEnabled` (true), `allowBridgeGiftKits` (true), `exportIntervalSec` (2.0). Edit and restart the server (or reload) to apply.
- `drone_cmd.json` (input, atomic replace): one `ODBridgeCommand` object per write with monotonically increasing `seq`:
  - Single-slot mailbox: each command is a single JSON object that stays on disk until replaced. Always wait for `bridgeSeq` ack (the SDK `send` does this) before sending the next command; do not send commands while the server main thread is blocked during startup CE initialization.
  - Fields: `seq` (int), `owner` (string: pilot plainId for humans, or any logical tag like `"ai:scout1"` for AI drones), `action` (string), `droneId` (string, optional specific drone ID), `param` (string), `x`, `y`, `z` (floats), `value` (float), `fwd`, `strafe`, `climb`, `yawRate` (floats, -1..1).
- `drone_state.json` (output, written every `exportIntervalSec`): flat parallel arrays `ids`, `pilots`, `modes`, `x`, `y`, `z`, `altAgl`, `yaw`, `battery`, `speed`, `lastResult`, `classes` (tier), `camModes`, `mortars`, `mortarMax`, plus `count`, `bridgeSeq` (ack of last processed command), `moveTicks`, `serverTimeMs`, `lastBridgeResult` (last bridge command outcome for AI feedback).

### Supported bridge actions

| Action | Targeting | Extra fields | Result |
|---|---|---|---|
| `deploy_ai` | `owner` = AI tag (`"ai:Ember"`) | `x`, `z` spawn coords, `value` = cruise AGL, `param` = optional tier (`tiny`/`recon`/`heavy`/`babayaga`) | Spawns and launches an AI-owned drone of that tier in `takeoff` to cruise altitude |
| `spawn_drone` | none (`pilot` empty) | `x`, `z` ground coords, `param` = tier | Spawns a **parked physical drone entity on the ground** in `landed` mode, unclaimed, with a full mortar rack |
| `claim_nearby` | `owner` = AI tag (or human plainId) | `x`, `z` search center, `value` = radius meters (default 40m) | Claims the nearest unclaimed parked drone within radius, assigns it to `owner`, and takes off to 8m AGL |
| `despawn` | `droneId` or `owner` | none | Deletes a managed drone entity and removes it from the manager |
| `set_spectator` | `owner` = spectator human plainId (`""` disables) | `droneId` = specific drone ID to follow, or `param` = AI tag / `"auto"` | Streams that drone's live `ODStatusParam` (with `spectate = true`) to the spectator's client so their screen automatically renders the AI drone's FPV camera and camera pod view (`day`/`night`/`thermal`) and HUD without any keyboard input |
| `deploy_human` | `owner` = human plainId | `param` = tier | Launches the given tier for a connected human pilot |
| `set_class` | `owner` = pilot plainId | `param` = tier | Sets pilot's next `R` deploy class |
| `give_controller` | `owner` = human plainId | none | Puts an `OD_DroneController` into the player's hands (spawns a ground copy of any currently held item and clears hands first) |
| `takeoff` | `droneId` or `owner` | none | Takes off to 8m AGL and hovers |
| `move` | `droneId` or `owner` | `fwd`, `strafe`, `climb`, `yawRate`, `value` = duration seconds | Flies manual velocity segment then settles to hover |
| `goto` | `droneId` or `owner` | `x`, `y`, `z` waypoint (`y <= 0.5` means ground + 10m) | Flies to waypoint and hovers on arrival |
| `hover` | `droneId` or `owner` | none | Holds current altitude AGL |
| `follow` | `droneId` or `owner` | none | Follows owner (humans by live position; AI tags use last target pos) |
| `rtl` / `return` | `droneId` or `owner` | none | Flies back to launch point and lands |
| `land` | `droneId` or `owner` | none | Descends and lands (stays on ground until `takeoff`) |
| `drop_mortar` | `droneId` or `owner` | none | Releases one mortar round from the drone's rack; falls with gravity and explodes on ground impact |
| `set_camera` | `droneId` or `owner` | `param` = `day` / `night` / `thermal` | Sets camera pod mode (synced to pilot FPV and HUD) |
| `cycle_camera` | `droneId` or `owner` | none | Cycles camera pod `day` -> `night` -> `thermal` -> `day` |
| `set_battery` | `owner` = human plainId, or `param` = `drone` with `droneId` (`"all"` for every drone) | `value` = percent, `param` = `controller` / `headset` / `drone` | Sets gear or drone onboard battery percentage directly |
| `set_battery_drain` | none | `param` = `off` disables onboard battery drain (and charges all drones to 100%) or `on` restores normal drain | Showcase/staging helper: with drain off, drones never auto-land from low battery |
| `load_payload` | `droneId` or `owner` | `param` = item class name or `mortars` to refill mortar rack | Stores item payload label on drone, or refills mortar rounds to class max |
| `drop_payload` | `droneId` or `owner` | `param` = item class (optional override) | Spawns payload item on ground below drone and clears payload |

## Python SDK examples

```python
from sdk.drone_client import DroneBridgeClient

bridge = DroneBridgeClient("/path/to/server/profiles/DayZDrone")

# Deploy an AI scout drone at (10650, 2420) flying at 12m above ground
res = bridge.deploy_ai("ai:Ember", 10650.0, 2420.0, cruise_alt=12.0)
print(res["ok"], res.get("seq"))

# Find our drone in state
for d in bridge.drones():
    if d.pilot == "ai:Ember":
        print(d.id, d.mode, d.position, d.alt_agl, d.battery)

# Fly forward for 3 seconds at full stick
bridge.move("odrone_1", fwd=1.0, duration_s=3.0)

# Fly to a specific coordinate (y <= 0 means 10m above terrain)
bridge.send("goto", drone_id="odrone_1", x=10720.0, y=0.0, z=2475.0)

# Return to launch and land
bridge.send("rtl", drone_id="odrone_1")

# Tiered deployment, mortar drop, and camera payload selection
bridge.deploy_class("ai:Ember", "babayaga", 10650.0, 2420.0, cruise_alt=20.0)
bridge.drop_mortar(owner="ai:Ember")
bridge.set_camera("thermal", owner="ai:Ember")

# Delivery: drop a medical kit or food parcel on a ground coordinate
bridge.send("drop_payload", drone_id="odrone_1", param="BandageDressing")
```

CLI usage:
```bash
export DAYZ_DRONE_PROFILE=/path/to/server/profiles/DayZDrone
python3 sdk/drone_client.py list
python3 sdk/drone_client.py send deploy_ai --owner ai:Ember --x 10650 --z 2420 --value 10
python3 sdk/drone_client.py send move --drone-id odrone_1 --fwd 1 --value 3
python3 sdk/drone_client.py send rtl --drone-id odrone_1
python3 sdk/drone_client.py send drop_payload --drone-id odrone_1 --param Pear
```

## Testing

Static checks and unit tests (pure Python, no DayZ needed):
```bash
python3 tools/validate_enforce.py mod/DayZOpenDrone
python3 -m pytest tests/ -q
```

In-game testing checklist on a local server:
1. Confirm `script_*.log` loads `World` and `Mission` modules with zero `SCRIPT (E)` errors for `DayZOpenDrone`.
2. Confirm `$profile:DayZDrone/config.json` and `drone_state.json` exist and `drone_state.json` mtime updates every ~2s.
3. Deploy an AI drone via `deploy_ai` and verify `altAgl` rises to ~8m and `mode` becomes `hover`.
4. Send `move` with `fwd=1` and confirm horizontal position advances while hover damps after duration.
5. Send `drop_payload` with `param="Pear"` and confirm a `Pear` object is on the ground below and `lastResult` confirms the drop.
6. Send `rtl` and confirm drone returns to launch point and switches to `landed`.
7. With a human player holding `OD_DroneController`, verify HUD renders, `R` deploys/recalls, `V` opens FPV camera, and `W` flies forward in FPV view.

## Verified live on DayZ 1.30 (2026-12-30)

Tested on a local Linux `DayZServer` (1.30) and a Proton client connected with `-mod=@DayZOpenDrone`:
- All `Game`, `World`, and `Mission` modules compiled on both server and client with **zero `SCRIPT (E)` compile or runtime errors**.
- Bridge: two simultaneous AI drones (`ai:scout1`, `ai:scout2`) flown concurrently, `goto`, `move`, `rtl`, `drop_payload` (`Pear` spawned on the ground and logged by the server), and `cycle_mode` -> `follow`.
- Human player (Frost test client) with keyboard input via X11 (`xdotool`): `R` deployed to 8m AGL, `W` flew ~40-48m forward, `Space` climbed from 8m to 28.9m AGL, `E` rotated drone yaw, `F` cycled mode to `follow` (`lastResult` `following owner`), `V` toggled FPV ON/OFF (FPV view advanced over rail tracks and treetops), and `R` recalled, landed, and auto-despawned the drone.
- Landing floor bug found and fixed during live testing: `minAltAgl` used to clamp descent during `land`, preventing touchdown below 1.4m. `land` and `landed` now clamp to `surfaceY + 0.2m` so touchdown at `<= 0.55m` AGL succeeds.

## v0.2 live verification (2026-12-30, DayZ 1.30)

- Server and client compiled all modules (`Game` with `ODDroneSpec` and `ODPPEThermal`/`PPERequesterRegistrations` registration, `World` with mortar drops and 4 classes, `Mission` with camera post-process and 6-row HUD) with **zero `SCRIPT (E)` compile or runtime errors** and **zero server crashes**.
- All 4 classes launched via bridge `deploy_class` and reached cruise hover with exact mortar racks:
  - `tiny` (`OD_DroneTiny`, scale 0.32): `1/1` mortars, hover 10.0m AGL; `drop_mortar` exploded on ground (`ammo=M67Grenade_Ammo`).
  - `recon` (`OD_Drone`): `2/2` mortars, hover 12.0m AGL.
  - `heavy` (`OD_DroneHeavy`, scale 1.6): `4/4` mortars, hover 14.0m AGL; `set_camera thermal` set `camMode` to `thermal`.
  - `babayaga` (`OD_DroneBabaYaga`, scale 2.7): `8/8` mortars, hover 17.9m AGL; two `drop_mortar` calls dropped count 8 -> 6 and produced 2 logged `Mortar impact explosion` events with `ammo=Plastic_Explosive_Ammo`.
- Human keyboard on Frost client:
  - `T` twice cycled server selection `heavy` -> `babayaga`, then `R` launched `OD_DroneBabaYaga` for Frost (`Mortars: 8/8` on HUD).
  - `N` cycled `day` -> `night` -> `thermal` (confirmed in `drone_state.json` and screenshots showing green NVG view and white-hot FLIR thermal view).
  - `G` twice dropped 2 mortar rounds (`mortars` 8 -> 6, 2 `Plastic_Explosive_Ammo` ground impact explosions logged at `SurfaceY`).
  - `R` recall landed and auto-despawned the drone. Bridge `deploy_human` and `set_camera` (`night`, `thermal`) on a human pilot's drone were also verified live.

## v0.3 live verification (2026-12-30, DayZ 1.30)

Tested live on the local Linux server and Frost client:
- Server and client compiled all modules with **zero `SCRIPT (E)` compile or runtime errors**.
- `give_gear` put `OD_DroneHeadset` into the native `Eyewear` slot (`headsetWorn: 1`), controller in hands (`controllerInHands: 1`), batteries in both `BatteryD` slots, and set `controlOk: 1`.
- **Measured drain over 30s** with exact fractional percentages: headset drained at `0.05706 %/s` and controller at `0.04280 %/s` (ratio `1.333`, exact match to `2400s / 1800s` for the 30-minute headset and 40-minute controller lifetimes; both tracked ~97.3% of wall-clock dt under heavy host CPU load).
- Keyboard `R` with both gear powered launched a drone (`fly`), `V` opened FPV, and HUD showed `Ctrl batt: 94%   Headset batt: 97%` (`docs/screenshots/dual-gear-fpv-batteries.jpg`).
- Killing headset battery via bridge `set_battery headset 0` produced `controlOk: 0`, `blockReason: "Headset battery dead"`, `0.0` battery %, auto-switched the flying drone to `hover` (`auto-hover: Headset battery dead` in server log), and exited FPV on the client showing `LOCKED: Headset battery dead` (`docs/screenshots/dual-gear-headset-dead-locked.jpg`).
- Killing controller battery produced `Controller battery dead`; holding `W` for 2.5s moved the drone `0.0m` (coordinates unchanged before and after).
- Restoring both batteries returned `controlOk: 1`, and pressing `R` landed and despawned the drone cleanly (`[]` remaining for pilot).
- Also fixed Enforce `Formula too complex` compile failure when extending `ODStatusParam` `Serialize`/`Deserializer` `&&` chains past ~16 terms (now per-field `if (!ctx.Write(x)) return false;` statements, plus a `COMPLEX_FORMULA` check in `tools/validate_enforce.py`).

## LLM AI playtest: Frost claims and flies a pre-spawned drone (2026-12-30)

Integrated into `awdemos/dayz-ai-puppet` (`live/bridge.py`, `live/planner.py`, `live/supervisor.py`): the LLM planner's `drone` action writes directly to `drone_cmd.json`, and `drone_state.json` is summarized into the planner's `state.drone` observation (`parked_nearby` unclaimed drones with distance and position, `mine` owned drones with mode/AGL/mortars/camera/result, and `last_bridge_result`). `LivePlanner` also loads mission goals from `agent_goal.json`.

Full trace artifact: `docs/playtest-ai-drone.json`. In a live run on this server:
- Spawned one unclaimed `heavy` drone `odrone_1` physically on the ground at `(13054.0, 4743.5)` in front of Frost (7m ahead).
- Set a temporary mission goal in `agent_goal.json`, restored afterwards; no direct bridge calls were made by the test harness during the mission except spawning the initial parked drone. Every flight decision below came from Frost's own LLM (`ThinkingCap-Qwen4-35B-A3B` on Mac Studio):

| Offset | LLM `drone` action | Resulting server state for `odrone_1` (same entity ID throughout) |
|---|---|---|
| +4s | `{"op": "claim"}` | Claimed `odrone_1` at distance 6.16m; `mode=takeoff`, then `hover` at 7.9m AGL |
| +16s | `{"op": "goto", "heading_bearing": 154, "distance": 70}` | Flew `goto` waypoint across terrain (AGL 15.8m en route) |
| +24s | `{"op": "move", "forward": 0.8, "duration": 4}` | Manual forward flight segment, settled to hover at 15.4m AGL |
| +32s | `{"op": "camera", "mode": "thermal"}` | Camera pod set to `thermal` |
| +40s | `{"op": "land"}` | Descended 15.4m -> 6.7m -> 0.2m AGL, reached `landed` at +48s (`landed safely`) |

Summary: `claimed_same_id: true`, max horizontal displacement **63.2m** from ground spawn, max AGL **15.8m**, camera modes `["day", "thermal"]`, final mode `landed`, **5 LLM-chosen drone actions in 48 seconds**, zero script errors.

## Live web showcase (watch Frost's AI fly drones continuously)

A stdlib-only Python web viewer and looping AI mission runner lives at `tools/showcase_server.py` and can run as a systemd user service (`dayz-drone-showcase.service`):

```bash
systemctl --user start dayz-drone-showcase.service   # starts the stream and mission loop
systemctl --user stop dayz-drone-showcase.service    # restores original agent_goal.json, disables spectator FPV, cleans up drones
systemctl --user enable dayz-drone-showcase.service  # optional: auto-start on login
```

To stage the static hero showcase (battery drain off, mother ship with seated pilot over the hotel, escort formation, chase cam, hero camera preset):

```bash
python3 tools/setup_showcase_scene.py                 # set up the live scene
python3 tools/setup_showcase_scene.py --capture-dir /tmp/shots   # also capture hero/alt/close stills
```

Open in a browser on this machine:
- `http://localhost:8794` (works immediately, independent of firewalld)

LAN address is also bound on `0.0.0.0:8794` (`http://localhost:8794`); if Fedora `firewalld` is active, LAN devices need port 8794 opened (`sudo firewall-cmd --add-port=8794/tcp`) or just use `localhost` on this machine.

What you see on the page:
- **Live MJPEG feed** of Frost's DayZ window captured from display `:99` via ffmpeg. A spectator relay bridge action (`set_spectator`) streams the AI drone's position/mode/camera telemetry with `ODStatusParam.spectate = true` to Frost's client. While spectating, Frost's client locks its `staticcamera` onto the AI drone automatically (even in `landed` or `takeoff` mode) and applies the AI drone's selected camera pod (`day`, `night` NVG, or `thermal` FLIR). The HUD shows `WATCHING AI DRONE [<id>]` and mode/camera info, and blocks local keyboard flight inputs while spectating.
- **Live dashboard panels** updated every second: current round number/phase, mission goal, drone cards (ID, tier, pilot tag, mode, AGL, coordinates, camera mode, mortar count, drone battery %, last result), Frost's last LLM action, rolling list of LLM `drone` decisions, and recent server `[DayZOpenDrone]` log lines.

Rounds run continuously until stopped and rotate through:
1. `recon` scout + thermal camera sweep
2. `babayaga` heavy mortar drop (away from Frost) + night camera
3. `tiny` micro quad delivery of `Pear` payload
4. `heavy` hexacopter multi-waypoint survey

## Interactive live fleet + 8-blade rider scene

The showcase service (`dayz-drone-showcase.service`, `tools/showcase_server.py`) puts Frost on International Hotel's rooftop and mounts her onto the 8-rotor `Baba Yaga` class mother ship while 8 more drones from all other classes (`tiny`, `recon`, `heavy`) fly in a smooth circular formation around her (`fleet_orbit` mode). All four classes are airborne at once with rotor pod/blade visuals.

- Server flight physics tick at **20 Hz** (`0.05s` timer). The server sends a compact 10 Hz `OD_RPC_FLEET_SYNC` packet (positions, yaw, tier, body scale, rotor count/ring/pod scales) to clients and keeps logic bodies and rider placement on the server only, so clients do not receive lagging or mis-scaled static `House` network copies.
- Each client renders smooth 60 fps local (non-networked, collision-free) drone bodies, radial arms, and flat propeller paddles driven by the latest `OD_RPC_FLEET_SYNC` state with per-frame interpolation and blade spin. Chase camera target position and orbit parameters also interpolate every frame.
- Rider attachment belongs to `ODDroneFlight` (`ride_drone` / `dismount_drone` bridge actions mount a human onto any drone class). `ride_drone` sets `sitOnMount` in the chase status RPC, so the local client drives vanilla `CreateEmoteCBFromMenu(ID_EMOTE_SITA)` and holds the seated loop pose on the pilot's client. The mother ship carries a client-local plastic camp chair (`OD_RideSeat`, `Misc_Chair_Plastic.p3d`) on its lid; server raycasts find the lid surface and place the rider at `lidY + riderYOffset` (tunable live via `ride_drone` `fwd`) and back offset (via `strafe`). `ride_drone` grants damage immunity (`SetAllowDamage(false)`).
- `npc_pilot_ride` (`drone_id`, `owner`, `yawRate`) spawns a server-authoritative `SurvivorM_Mirek` NPC on the drone lid and keeps it in the `SITA` sit pose (`UpdateNpcPilot` places it on the raycast lid surface and re-issues server `PlayEmote` while its emote loop is not running). Human `ride_drone` sets `SetInvisible(true)` on the human rider and forces `sitOnMount=false`, so client movement/emote authority never fights position placement while the human still provides mount hover and fleet anchor state.
- Protection bridge actions: `protect_player` (`owner` plainId, `param` defaults to `"on"`, pass `"off"` to re-enable damage) and `revive_player` (`owner` plainId, optional `x`, `y`, `z` spawn hint). Both restore full health and blood on living players and prevent fall/infected/physics deaths during staging.
- Bridge formation actions: `fleet_spawn` (`owner` = anchor plainId, `param` = tier, `value` = orbit radius, `y` = height offset above anchor, `yawRate` = initial orbit phase deg), `ride_drone` (`droneId`, `owner` = rider plainId, `value` = hover altitude Y, `yawRate` = yaw), `dismount_drone` (`owner` plainId or `droneId`, optional `param="land"`), and `camera_orbit` (`yawRate` = camera orbit angle offset, `value` = distance, `y` = camera height offset).
- Browser page `http://localhost:8794` (or `http://192.168.2.5:8794` on LAN) provides:
  - Live MJPEG video feed with clean framing (debug status panel and scene HUD hidden during chase camera view).
  - Orbit angle, elevation/height, and distance/zoom sliders (`POST /api/camera` JSON `{"yaw": float, "height": float, "dist": float}`), quick angle preset buttons (`Hero angle`, `Side orbit`, `Other side`, `Reverse view`, `High aerial`, `Close rider`), and an `Auto-orbit slowly` checkbox.
  - Full screenshot frame at `http://localhost:8794/snapshot.jpg` (link in page header opens the current full-resolution frame).
  - Runner never overwrites `camera_orbit` after initial setup, so your chosen browser angle persists.

## Known limitations

- Model reuse: the drone body and flat propeller paddles use the vanilla `Protector_Case.p3d` container model, rotor motor pods use scaled `Protector_Case.p3d`, and radial arm rods use `Crowbar.p3d` rendered horizontally via `SetTransform` matrices on client-local objects so the mod builds without custom `.p3d` binaries. A custom quad model with rotors can be dropped into `config.cpp` by replacing `model` in `OD_Drone` (and retargeting `scope`/bounds). The controller uses the vanilla Wilga radio model and the kit uses `Protector_Case.p3d`.
- Rotor visuals are client-local kinematic models (zero extra replicated network entities per drone, so fleets stay cheap to network).
- Bridge `goto` accepts `x`, `y`, `z` explicitly; batch multiple waypoint segments by sending `goto` on each waypoint arrival.
- Payload drop spawns a fresh item of `param` class on the ground rather than detaching a physical backpack object; use standard consumable/gear class names (`Pear`, `BandageDressing`, etc.).
- Mortar rounds check ground impact against terrain height (`SurfaceY`); they do not raycast building roofs, so a round dropped directly above a building interior falls to terrain height before exploding.
- `night` camera pod uses vanilla night-tuned NVG exposure (`NV_DEFAULT_OPTICS`, +7.0 exposure), intended for dark/nighttime scenes.
- Headset occupies the native `Eyewear` slot, so eyewear/glasses must be removed while wearing the pilot headset (helmets in `Headgear` can be worn normally).
- Controller batteries drain whenever the controller is carried on the player; to store a controller long-term without battery drain, detach its `Battery9V` (or drop it).

## License

MIT License. See `LICENSE`. DayZ is a trademark of Bohemia Interactive a.s.; this mod is an independent community project not affiliated with Bohemia Interactive.
