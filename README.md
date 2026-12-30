# DayZ Open Drone

An open-source (MIT) pilotable quadcopter drone mod for **DayZ** (tested against DayZ 1.30) with **native AI and server automation support** through a JSON file bridge and Python SDK.

## Why this mod exists

Existing drone mods on the DayZ Steam Workshop (`Drones`, `Jets & Drones`, `Oblivion Drone`, `DeliveryDrone`, and others) are closed-source compiled PBOs. The most subscribed one (`Drones`, ID 2988099206) explicitly warns: *"This mod is no longer being developed or updated, I recommend not using it."* GitHub searches (`dayz drone`, `dayz uav`, `dayz quadcopter`, and code searches for `CfgMods`/`CfgPatches` drone classes) find only XML loot snippets, private server configs, and closed delivery-drone packs, with no open-source pilotable quadcopter mod.

DayZ Open Drone fills that gap:
- **MIT licensed source code**, buildable PBO from source, no custom binary `.p3d` assets needed (uses vanilla models bundled with DayZ).
- **Pilotable by human players** from the game with a handheld Field Controller: WASD movement, climb/descend, yaw, live HUD, and a first-person FPV camera view.
- **Pilotable by AI agents and Python scripts** via a simple atomic JSON command/state bridge (`drone_cmd.json` and `drone_state.json`) and a ready-to-use Python SDK (`sdk/drone_client.py`).
- **Delivery payload support:** load a payload item class and drop it from the air to a point on the ground (delivery runs, supply drops).
- **Autonomous modes:** takeoff and altitude-hold hover, waypoint `goto`, pilot `follow`, return-to-launch (`rtl`), smooth landing (`land`), and battery drain with forced auto-land at 0% battery.

## Features

- Two in-game items plus the flying drone entity:
  - `OD_DroneController` ("Quadcopter Field Controller") - handheld controller radio; hold it in hands to fly.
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
- **Live on-screen drone HUD (client-side):** 5-row outlined `TextWidgetTypeID` overlay showing drone ID, mode, battery %, altitude AGL, speed m/s, and FPV state.
- **Loot table snippet:** `types.xml` included for loot distribution (`OD_DroneKit` and `OD_DroneController`).

## Live screenshots (DayZ 1.30 local server + client)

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
      3_Game/                     # ODMath, ODConfigData, ODInputParam/ODStatusParam, bridge JSON classes
      4_World/                    # ODDroneFlight state, ODDroneManager flight server, bridge and RPC
      5_Mission/                  # MissionServer hook, MissionGameplay client input/FPV/HUD loop
sdk/
  drone_client.py                 # Python bridge client + CLI (no external dependencies)
tools/
  pack_pbo.py                     # PBO packer with SHA-1 trailer + reader verifier
  validate_enforce.py             # Static Enforce syntax trap checker
  build_mod.py                    # Builds dist/@DayZOpenDrone with validation and PBO verification
tests/
  test_dayz_drone.py              # Unit tests for PBO roundtrip, validator, SDK acks, safety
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

## Player controls (hold `OD_DroneController` in hands)

| Key | Binding mechanism | Effect |
|---|---|---|
| `R` (reload key) | `UAReloadMagazine.LocalPress()` | Deploy a new drone if none active; otherwise recall and land (recalled drones despawn ~2.5s after touchdown) |
| `W` / `S` | `UAMoveForward` / `UAMoveBack` | Fly forward / backward relative to current heading |
| `A` / `D` | `UAMoveLeft` / `UAMoveRight` | Strafe left / right |
| Space / Left Ctrl or `C` | `KeyState(KC_SPACE)` / `KeyState(KC_LCONTROL)`, `KeyState(KC_C)` | Climb / descend |
| `Q` / `E` | `KeyState(KC_Q)` / `KeyState(KC_E)` | Yaw left / right |
| `V` (person view) | `UAPersonView.LocalPress()` | Toggle drone FPV camera view on/off |
| `F` | `KeyState(KC_F)` edge-detected | Cycle autopilot mode (`follow` -> `rtl` -> `hover`) |

Notes:
- Release movement keys and the drone settles into altitude-hold hover within ~0.35s. FPV camera turns off automatically when the drone lands or status stops updating (link lost >1.2s).
- Inputs are ignored while a game dialog, menu, or cursor overlay is open. Pressing `R` when no active drone exists also relaunches an existing landed (non-despawned) drone owned by that pilot.
- Pressing vanilla `V` may also toggle DayZ's own person view; while FPV is active the drone camera stays bound to the drone's position and heading.

## AI and automation JSON bridge

Runtime directory: `$profile:DayZDrone/` (on this host `/var/home/a/dayz-server/profiles/DayZDrone/`).

Files:
- `config.json`: generated on server start. Tunable fields:
  `maxSpeedMs` (14), `maxClimbMs` (6), `maxYawDegPerSec` (95), `maxAltAgl` (45), `minAltAgl` (1.4), `controlRangeMeters` (300), `batteryDrainPctPerMin` (1.5), `hoverDampFactor` (0.8), `maxManualDurationSec` (12), `bridgeEnabled` (true), `allowBridgeGiftKits` (true), `exportIntervalSec` (2.0). Edit and restart the server (or reload) to apply.
- `drone_cmd.json` (input, atomic replace): one `ODBridgeCommand` object per write with monotonically increasing `seq`:
  - Fields: `seq` (int), `owner` (string: pilot plainId for humans, or any logical tag like `"ai:scout1"` for AI drones), `action` (string), `droneId` (string, optional specific drone ID), `param` (string), `x`, `y`, `z` (floats), `value` (float), `fwd`, `strafe`, `climb`, `yawRate` (floats, -1..1).
- `drone_state.json` (output, written every `exportIntervalSec`): flat parallel arrays `ids`, `pilots`, `modes`, `x`, `y`, `z`, `altAgl`, `yaw`, `battery`, `speed`, `lastResult`, plus `count`, `bridgeSeq` (ack of last processed command), `moveTicks`, `serverTimeMs`.

### Supported bridge actions

| Action | Targeting | Extra fields | Result |
|---|---|---|---|
| `deploy_ai` | `owner` = AI tag (`"ai:Ember"`) | `x`, `z` spawn coords, `value` = cruise AGL | Spawns and launches an AI-owned drone in `takeoff` to cruise altitude |
| `give_controller` | `owner` = human plainId | none | Puts an `OD_DroneController` into the player's hands (spawns a ground copy of any currently held item and clears hands first) |
| `takeoff` | `droneId` or `owner` | none | Takes off to 8m AGL and hovers |
| `move` | `droneId` or `owner` | `fwd`, `strafe`, `climb`, `yawRate`, `value` = duration seconds | Flies manual velocity segment then settles to hover |
| `goto` | `droneId` or `owner` | `x`, `y`, `z` waypoint (`y <= 0.5` means ground + 10m) | Flies to waypoint and hovers on arrival |
| `hover` | `droneId` or `owner` | none | Holds current altitude AGL |
| `follow` | `droneId` or `owner` | none | Follows owner (humans by live position; AI tags use last target pos) |
| `rtl` / `return` | `droneId` or `owner` | none | Flies back to launch point and lands |
| `land` | `droneId` or `owner` | none | Descends and lands (stays on ground until `takeoff`) |
| `load_payload` | `droneId` or `owner` | `param` = item class name | Stores payload class label on the drone |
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

## Known limitations

- Model reuse: the drone body uses a vanilla hard electronics case model (`electronicCase.p3d`) so the mod builds and runs without proprietary `.p3d` binaries. A custom quad model with rotors can be dropped into `config.cpp` by replacing `model` in `OD_Drone` (and retargeting `scope`/bounds). The controller uses the vanilla Wilga radio model and the kit uses `Protector_Case.p3d`.
- Visual rotors are not separate animated child entities yet (avoids extra replicated entities per drone at scale).
- Bridge `goto` accepts `x`, `y`, `z` explicitly; batch multiple waypoint segments by sending `goto` on each waypoint arrival.
- Payload drop spawns a fresh item of `param` class on the ground rather than detaching a physical backpack object; use standard consumable/gear class names (`Pear`, `BandageDressing`, etc.).

## License

MIT License. See `LICENSE`. DayZ is a trademark of Bohemia Interactive a.s.; this mod is an independent community project not affiliated with Bohemia Interactive.
