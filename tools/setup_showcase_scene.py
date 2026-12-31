#!/usr/bin/env python3
"""Set up the DayZ Open Drone live showcase scene on a running server.

Steps:
- disables drone battery drain so the fleet hovers indefinitely (set_battery_drain off)
- releases any player hold and despawns all old drones cleanly
- teleports the pilot player to the hotel roof and spawns the Baba Yaga
  mother ship hovering above it, with the player mounted (ride_drone)
- spawns the escort formation at exact camera-framed world positions
- enables chase cam on the mother ship
- points the live showcase camera at the hero preset via POST /api/camera
  (respecting the async camera ack rule: waits for the bridge to report
  "camera orbit updated" before sending any further bridge commands)
- optionally captures stills with ffmpeg (--capture-dir) and leaves the
  live camera on the hero preset

Standard library plus the repo SDK (sdk/drone_client.py) only.
"""

from __future__ import annotations

import argparse
import json
import math
import os
import re
import subprocess
import sys
import time
import urllib.request
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(REPO_ROOT / "sdk"))

from drone_client import DroneBridgeClient  # noqa: E402

FROST_PID = os.environ.get("OD_FROST_PID", "76561198083401731")
STATE_PATH = Path(
    os.environ.get(
        "OD_DRONE_STATE",
        "/var/home/a/dayz-server/profiles/DayZDrone/drone_state.json",
    )
)
SHOWCASE_URL = os.environ.get("OD_SHOWCASE_URL", "http://127.0.0.1:8794")
DISPLAY = os.environ.get("OD_DISPLAY", ":99")

# Hotel roof park spot used before/after scene setup.
ROOF_PARAM = "Land_Hotel_Damaged"
ROOF_X = 6564.2
ROOF_Z = 2327.0

# Calibrated camera framing constants (matches the verified hero recipe).
BASE_YAW = 300.0
TAN_H = 1.12
TAN_V = 0.575
DECK_OFF = 2.245

# Escort formation in screen space: (dx px from 797, dy px from 424, depth zc, tier).
FORM_F = [
    (-335, -60, 19.0, "heavy"),
    (335, -65, 20.0, "heavy"),
    (-150, -205, 21.5, "tiny"),
    (160, -210, 22.0, "tiny"),
    (-515, -155, 23.0, "heavy"),
    (515, -160, 23.5, "heavy"),
    (-280, 55, 19.0, "recon"),
    (285, 50, 19.5, "recon"),
    (-665, -35, 23.0, "tiny"),
    (665, -40, 23.0, "tiny"),
]
FORM_CLOSE = [
    (-380, -165, 15.0, "recon"),
    (380, -165, 15.0, "recon"),
    (0, -275, 18.0, "heavy"),
]

# Camera presets: viewYaw is world bearing; /api/camera yaw = wrap180(viewYaw - BASE_YAW).
HERO = {"viewYaw": 286.0, "dist": 17.5, "height": 2.8, "form": FORM_F}
ALT = {"viewYaw": 283.0, "dist": 16.8, "height": 2.6, "form": FORM_F}
CLOSE = {"viewYaw": 280.0, "dist": 10.5, "height": 1.3, "form": FORM_CLOSE}


def log(msg: str) -> None:
    print(f"[{time.strftime('%H:%M:%S')}] {msg}", flush=True)


def read_state() -> dict:
    return json.loads(STATE_PATH.read_text())


def wrap180(a: float) -> float:
    while a > 180.0:
        a -= 360.0
    while a < -180.0:
        a += 360.0
    return a


def cam_basis(
    view_yaw: float, mx: float, my: float, mz: float, dist: float, height: float
):
    rad = math.radians(view_yaw)
    fx0, fz0 = math.sin(rad), math.cos(rad)
    target = (mx, my + DECK_OFF, mz)
    cam_p = (mx - fx0 * dist, target[1] + height, mz - fz0 * dist)
    lx = target[0] - cam_p[0]
    ly = target[1] - cam_p[1]
    lz = target[2] - cam_p[2]
    look_yaw = math.atan2(lx, lz)
    look_pitch = math.atan2(ly, math.hypot(lx, lz))
    F = (
        math.sin(look_yaw) * math.cos(look_pitch),
        math.sin(look_pitch),
        math.cos(look_yaw) * math.cos(look_pitch),
    )
    R = (math.cos(look_yaw), 0.0, -math.sin(look_yaw))
    U = (
        F[1] * R[2] - F[2] * R[1],
        F[2] * R[0] - F[0] * R[2],
        F[0] * R[1] - F[1] * R[0],
    )
    return cam_p, target, F, R, U


def world_from_px(px: float, py: float, zc: float, cam_p, F, R, U):
    sx = (px - 797.0) / 797.0
    sy_up = (424.0 - py) / 424.0
    xc = sx * zc * TAN_H
    yc = sy_up * zc * TAN_V
    return (
        cam_p[0] + F[0] * zc + R[0] * xc + U[0] * yc,
        cam_p[1] + F[1] * zc + R[1] * xc + U[1] * yc,
        cam_p[2] + F[2] * zc + R[2] * xc + U[2] * yc,
    )


def wait_for_result(c: DroneBridgeClient, needle: str, timeout_s: float = 15.0) -> str:
    deadline = time.time() + timeout_s
    last = ""
    while time.time() < deadline:
        last = str(read_state().get("lastBridgeResult", ""))
        if needle in last:
            return last
        time.sleep(0.4)
    raise RuntimeError(f"timed out waiting for bridge result {needle!r}, last={last!r}")


def set_camera(c: DroneBridgeClient, preset: dict, settle_s: float = 6.0) -> None:
    seq_before = int(read_state().get("bridgeSeq", 0))
    yaw = round(wrap180(preset["viewYaw"] - BASE_YAW), 2)
    body = json.dumps(
        {"yaw": yaw, "height": preset["height"], "dist": preset["dist"]}
    ).encode()
    req = urllib.request.Request(
        f"{SHOWCASE_URL}/api/camera",
        data=body,
        headers={"Content-Type": "application/json"},
    )
    urllib.request.urlopen(req, timeout=10).read()
    # The showcase server posts camera_orbit asynchronously; never send another
    # bridge command until the server bridge acks it.
    time.sleep(2.0)
    deadline = time.time() + 20.0
    while time.time() < deadline:
        st = read_state()
        if (
            int(st.get("bridgeSeq", 0)) > seq_before
            and "camera orbit updated" in str(st.get("lastBridgeResult", ""))
        ):
            log(f"camera acked preset yaw={yaw} dist={preset['dist']} h={preset['height']}")
            time.sleep(settle_s)
            return
        time.sleep(1.0)
    raise RuntimeError("camera_orbit was not acked by the server bridge in time")


def despawn_all(c: DroneBridgeClient, keep_id: str = "", unmount: bool = True) -> None:
    if unmount:
        c.send("despawn_mount", drone_id="all", timeout_s=12)
    for _ in range(3):
        ds = read_state()
        ids = [i for i in (ds.get("ids") or []) if i != keep_id]
        if not ids:
            return
        for did in ids:
            c.send("despawn", drone_id=did, timeout_s=12)
        time.sleep(1.2)
    raise RuntimeError("could not despawn all drones")


def find_mother_id() -> str:
    ds = read_state()
    for i, cls in enumerate(ds.get("classes") or []):
        if cls == "babayaga":
            return str(ds["ids"][i])
    raise RuntimeError("no babayaga drone found in bridge state")


def place_formation(c: DroneBridgeClient, preset: dict, m: tuple) -> None:
    despawn_all(c, keep_id=find_mother_id(), unmount=False)
    cam_p, target, F, R, U = cam_basis(
        preset["viewYaw"], m[0], m[1], m[2], preset["dist"], preset["height"]
    )
    for dx, dy, zc, tier in preset["form"]:
        pos = world_from_px(797.0 + dx, 424.0 + dy, zc, cam_p, F, R, U)
        c.send(
            "spawn_drone",
            param=tier,
            x=round(pos[0], 3),
            y=round(pos[1], 3),
            z=round(pos[2], 3),
            timeout_s=15,
        )
    time.sleep(1.0)
    want = 1 + len(preset["form"])
    ds = read_state()
    log(f"formation placed: count={ds.get('count')} (want {want})")
    if int(ds.get("count", 0)) != want:
        raise RuntimeError(f"drone count {ds.get('count')} != {want} after formation")


def capture(out_dir: Path, name: str) -> Path:
    out_dir.mkdir(parents=True, exist_ok=True)
    path = out_dir / f"{name}.jpg"
    env = dict(os.environ, DISPLAY=DISPLAY)
    subprocess.run(
        [
            "ffmpeg", "-y", "-loglevel", "error",
            "-f", "x11grab", "-draw_mouse", "0",
            "-video_size", "1920x1080", "-i", f"{DISPLAY}+0,0",
            "-frames:v", "1",
            "-vf", "crop=1594:848:25:51",
            "-q:v", "2", str(path),
        ],
        env=env, timeout=30, check=True,
    )
    log(f"captured {path}")
    return path


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--capture-dir", type=Path, default=None,
                    help="capture hero/alt/close stills into this directory")
    ap.add_argument("--warmup", type=float, default=25.0,
                    help="seconds to wait after mother spawn for client streaming")
    ap.add_argument("--no-teleport", action="store_true",
                    help="skip teleport_roof and use the current Frost position")
    args = ap.parse_args()

    c = DroneBridgeClient()

    c.send("clear_sky", value=15.4, timeout_s=8)
    r = c.send("set_battery_drain", param="off", timeout_s=10)
    wait_for_result(c, "battery drain off")
    log(f"battery drain disabled ({r.get('ok')})")

    c.send("hold_player", owner=FROST_PID, param="off", timeout_s=10)
    despawn_all(c)
    log("old drones cleared")

    if args.no_teleport:
        ps = Path("/var/home/a/dayz-server/profiles/DayZAIPuppet/state.json")
        pos = json.loads(ps.read_text()).get("position") or {}
        fpx = float(pos[0]) if len(pos) == 3 else ROOF_X
        fpy = float(pos[1]) if len(pos) == 3 else 46.0
        fpz = float(pos[2]) if len(pos) == 3 else ROOF_Z
    else:
        c.send(
            "teleport_roof", owner=FROST_PID, param=ROOF_PARAM,
            x=ROOF_X, z=ROOF_Z, value=600.0, yaw_rate=180.0, timeout_s=15,
        )
        res = wait_for_result(c, "teleported to roof")
        mt = re.search(r"at <?([-0-9.]+), ([-0-9.]+), ([-0-9.]+)", res)
        if mt:
            fpx, fpy, fpz = (float(g) for g in mt.groups())
        else:
            fpx, fpy, fpz = ROOF_X, 46.0, ROOF_Z
    log(f"roof anchor ({fpx:.1f}, {fpy:.1f}, {fpz:.1f})")

    hover_y = fpy + 18.0
    c.send("spawn_drone", param="babayaga", x=fpx, y=hover_y, z=fpz, timeout_s=15)
    mother = find_mother_id()
    log(f"mother {mother} spawned at y={hover_y:.1f}")

    r = c.send("ride_drone", owner=FROST_PID, drone_id=mother,
               value=hover_y, yaw_rate=BASE_YAW, timeout_s=15)
    wait_for_result(c, "mounted")
    log(f"pilot mounted ({r.get('ok')})")

    c.send("protect_player", owner=FROST_PID, param="on", timeout_s=10)
    c.send("set_chase_cam", owner=FROST_PID, drone_id=mother,
           param="on", yaw_rate=BASE_YAW, timeout_s=10)

    ds = read_state()
    mi = ds["ids"].index(mother)
    m = (float(ds["x"][mi]), float(ds["y"][mi]), float(ds["z"][mi]))
    log(f"mother live pos ({m[0]:.2f}, {m[1]:.2f}, {m[2]:.2f})")

    log(f"warming up {args.warmup:.0f}s for client streaming...")
    time.sleep(args.warmup)

    place_formation(c, HERO, m)
    set_camera(c, HERO)

    if args.capture_dir is not None:
        capture(args.capture_dir, "hero")
        place_formation(c, ALT, m)
        set_camera(c, ALT)
        capture(args.capture_dir, "alt")
        place_formation(c, CLOSE, m)
        set_camera(c, CLOSE)
        capture(args.capture_dir, "close")
        # Restore the verified hero scene and leave the live camera on it.
        place_formation(c, HERO, m)
        set_camera(c, HERO)

    ds = read_state()
    log(f"scene live: count={ds.get('count')} lastBridgeResult={ds.get('lastBridgeResult')!r}")
    return 0


if __name__ == "__main__":
    sys.exit(main())