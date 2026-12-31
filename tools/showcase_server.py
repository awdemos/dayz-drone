#!/usr/bin/env python3
"""Live web viewer, browser camera orbit controls, and full-fleet drone scene for DayZ Open Drone."""

from __future__ import annotations

import json
import math
import os
import re
import signal
import subprocess
import threading
import time
import urllib.request
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from typing import Any

PROFILE_DIR = Path(os.environ.get("DAYZ_PROFILE_DIR", "/var/home/a/dayz-server/profiles"))
DRONE_DIR = Path(os.environ.get("DAYZ_DRONE_PROFILE", str(PROFILE_DIR / "DayZDrone")))
PUPPET_DIR = PROFILE_DIR / "DayZAIPuppet"
CMD_PATH = DRONE_DIR / "drone_cmd.json"
STATE_PATH = DRONE_DIR / "drone_state.json"
GOAL_PATH = PUPPET_DIR / "agent_goal.json"
HOLD_FLAG_PATH = PUPPET_DIR / "drone_mount_hold.flag"
FROST_STATUS_URL = os.environ.get("FROST_STATUS_URL", "http://127.0.0.1:8765/status")
FROST_PLAIN_ID = os.environ.get("FROST_PLAIN_ID", "76561198083401731")
DISPLAY = os.environ.get("DRONE_SHOWCASE_DISPLAY", ":99")
XDOTOOL = os.environ.get("XDOTOOL", "/var/home/a/.linuxbrew/bin/xdotool")
PORT = int(os.environ.get("DRONE_SHOWCASE_PORT", "8794"))
HOST = os.environ.get("DRONE_SHOWCASE_HOST", "0.0.0.0")
STREAM_WIDTH = os.environ.get("DRONE_SHOWCASE_STREAM_WIDTH", "1280")
HOTEL_SPOT = (6562.0, 2325.0)
BASE_VIEW_YAW = float(os.environ.get("DRONE_SHOWCASE_VIEW_YAW", "162.0"))
MOTHER_YAW = float(os.environ.get("DRONE_SHOWCASE_RIDE_YAW", "182.0"))

HTML = """<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>DayZ Full Drone Fleet + 8-Blade Rider</title>
<style>
body{margin:0;background:#0f131a;color:#e8eef6;font-family:system-ui,sans-serif}
header{padding:12px 18px;background:#171e2b;display:flex;flex-wrap:wrap;gap:14px;align-items:center}
header h1{font-size:18px;margin:0;color:#7ee787}
.badge{padding:3px 9px;border-radius:5px;background:#243049;font-size:13px}
main{display:grid;grid-template-columns:minmax(0,2fr) minmax(310px,1fr);gap:14px;padding:14px}
@media(max-width:980px){main{grid-template-columns:1fr}}
.panel{background:#171e2b;border:1px solid #28344a;border-radius:8px;padding:12px;margin-bottom:12px}
img.feed{width:100%;border-radius:8px;background:#000;border:1px solid #28344a;display:block}
.drone{border-left:4px solid #7ee787;background:#101621;padding:8px 10px;margin:8px 0;border-radius:5px;font-size:13px}
.muted{color:#9aa7b8;font-size:12px}
code{color:#a5d6ff}
ul{margin:6px 0 0 16px;padding:0}
li{margin:4px 0;font-size:12px}
.small{font-size:12px;line-height:1.45}
label{display:block;font-size:13px;margin:10px 0 4px}
input[type=range]{width:100%}
button{background:#24324a;color:#e8eef6;border:1px solid #3b4d6d;border-radius:6px;padding:6px 10px;margin:4px 4px 0 0;cursor:pointer}
button:hover{background:#314568}
a.btn{color:#7ee787;font-weight:bold;text-decoration:none;border:1px solid #2f5d40;padding:6px 10px;border-radius:6px}
</style>
</head>
<body>
<header>
<h1>DayZ Full Fleet + 8-Blade Rider (International Hotel)</h1>
<span class="badge" id="round">connecting...</span>
<a class="btn" href="/snapshot.jpg" target="_blank">Open full screenshot</a>
</header>
<main>
<section>
<img class="feed" src="/stream.mjpg" alt="Live DayZ feed">
<div class="panel" style="margin-top:12px">
<b>Camera angle controls (drag sliders; scene updates smoothly)</b>
<label>Orbit angle: <span id="yawv">0</span> deg</label>
<input type="range" id="yaw" min="-180" max="180" step="1" value="0">
<label>Elevation / camera height offset: <span id="hv">4</span> m</label>
<input type="range" id="h" min="-3" max="20" step="0.5" value="4">
<label>Distance / zoom: <span id="dv">26</span> m</label>
<input type="range" id="d" min="6" max="48" step="0.5" value="26">
<div>
<button onclick="preset(0,3,24)">Hero angle</button>
<button onclick="preset(45,4,25)">Side orbit</button>
<button onclick="preset(-55,2,20)">Other side</button>
<button onclick="preset(180,6,28)">Reverse view</button>
<button onclick="preset(15,18,30)">High aerial</button>
<button onclick="preset(0,1.5,11)">Close rider</button>
<label style="display:inline-block;margin-left:10px">
<input type="checkbox" id="autoorbit"> Auto-orbit slowly
</label>
</div>
</div>
<div class="panel" id="drones"></div>
</section>
<aside>
<div class="panel small" id="llm"></div>
<div class="panel"><b style="font-size:13px">Scene events</b><ul id="events"></ul></div>
<div class="panel"><b style="font-size:13px">Server log</b><ul id="logs"></ul></div>
</aside>
</main>
<script>
const esc = s => String(s ?? '').replace(/[&<>"]/g, c => ({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));
const yawEl = document.getElementById('yaw'), hEl = document.getElementById('h'), dEl = document.getElementById('d');
let timer = null;
function sendCam() {
  document.getElementById('yawv').textContent = yawEl.value;
  document.getElementById('hv').textContent = hEl.value;
  document.getElementById('dv').textContent = dEl.value;
  clearTimeout(timer);
  timer = setTimeout(() => {
    fetch('/api/camera', {
      method: 'POST',
      headers: {'Content-Type': 'application/json'},
      body: JSON.stringify({yaw: parseFloat(yawEl.value), height: parseFloat(hEl.value), dist: parseFloat(dEl.value)})
    }).catch(() => {});
  }, 60);
}
yawEl.addEventListener('input', sendCam);
hEl.addEventListener('input', sendCam);
dEl.addEventListener('input', sendCam);
function preset(y, h, d) {
  yawEl.value = y; hEl.value = h; dEl.value = d;
  sendCam();
}
setInterval(() => {
  if (!document.getElementById('autoorbit').checked) return;
  let y = parseFloat(yawEl.value) + 2.5;
  if (y > 180) y -= 360;
  yawEl.value = y.toFixed(0);
  document.getElementById('yawv').textContent = yawEl.value;
  fetch('/api/camera', {
    method: 'POST', headers: {'Content-Type': 'application/json'},
    body: JSON.stringify({yaw: parseFloat(yawEl.value), height: parseFloat(hEl.value), dist: parseFloat(dEl.value)})
  }).catch(() => {});
}, 400);
async function poll() {
  try {
    const r = await fetch('/api/status');
    const d = await r.json();
    document.getElementById('round').textContent = `${d.phase}`;
    document.getElementById('mission').innerHTML =
      `<b>Scene:</b> ${esc(d.goal)}<br><span class="muted">${esc(d.style)} | Center mount: ${esc(d.spectatorId || '-')}</span>`;
    const list = d.drones.map(x =>
      `<div class="drone"><b>${esc(x.id)}</b> (${esc(x.tier)}) pilot=${esc(x.pilot || 'unclaimed')}<br>
       mode=${esc(x.mode)} | agl=${esc(x.agl)}m | cam=${esc(x.cam)}<br>
       <span class="muted">${esc(x.result)}</span></div>`).join('');
    document.getElementById('drones').innerHTML = `<b>Flying drones (${d.drones.length})</b>` + (list || '<div class="muted">spawning...</div>');
    document.getElementById('llm').innerHTML =
      `<b>Frost pos:</b> ${esc(d.frost.pos)}<br><span class="muted">Last bridge result:</span><br><code>${esc(d.lastBridgeResult)}</code>`;
    document.getElementById('events').innerHTML = d.events.slice(-12).reverse().map(e =>
      `<li><span class="muted">${esc(e.time)}</span> ${esc(e.text)}</li>`).join('');
    document.getElementById('logs').innerHTML = d.logs.slice(-10).reverse().map(l =>
      `<li class="muted">${esc(l)}</li>`).join('');
  } catch (e) {}
}
setInterval(poll, 1000);
poll();
</script>
</body>
</html>
"""


_POSITION_RE = re.compile(r"Position: ([-0-9]+),([-0-9]+).*Geometry: (\d+)x(\d+)", re.S)


class FrameGrabber:
    def __init__(self) -> None:
        self.frame = self._placeholder()
        self.cond = threading.Condition()
        self._stop = threading.Event()

    def _placeholder(self) -> bytes:
        try:
            return subprocess.run(
                [
                    "/usr/bin/magick",
                    "-size",
                    "1280x720",
                    "xc:#121822",
                    "-fill",
                    "#9aa7b8",
                    "-pointsize",
                    "26",
                    "-gravity",
                    "center",
                    "-annotate",
                    "0",
                    "Waiting for DayZ game window capture...",
                    "jpg:-",
                ],
                capture_output=True,
                check=True,
                timeout=10,
            ).stdout
        except Exception:
            return b""

    def stop(self) -> None:
        self._stop.set()
        with self.cond:
            self.cond.notify_all()

    def _find_geometry(self) -> tuple[int, int, int, int] | None:
        env = dict(os.environ, DISPLAY=DISPLAY, WAYLAND_DISPLAY="")
        try:
            out = (
                subprocess.check_output([XDOTOOL, "search", "--onlyvisible", "--name", "^DayZ$"], env=env, timeout=5)
                .decode()
                .split()
            )
            best: tuple[int, int, int, int] | None = None
            best_area = 0
            for wid in out:
                try:
                    geo = subprocess.check_output(
                        [XDOTOOL, "getwindowgeometry", wid], env=env, timeout=5
                    ).decode()
                    m = _POSITION_RE.search(geo)
                    if not m:
                        continue
                    gx, gy, gw, gh = (int(v) for v in m.groups())
                    w = min(gw - 4, int(os.environ.get("DRONE_STREAM_MAX_W", "1594")))
                    h = min(gh - 4, int(os.environ.get("DRONE_STREAM_MAX_H", "848")))
                    if w < 800 or h < 450 or gy < 30:
                        continue
                    area = w * h
                    if area > best_area:
                        best_area = area
                        best = (gx + 2, gy + 2, w, h)
                except Exception:
                    continue
            return best
        except Exception:
            return None

    def run(self) -> None:
        while not self._stop.is_set():
            geo = self._find_geometry()
            if not geo:
                self._stop.wait(3.0)
                continue
            x, y, w, h = geo
            cmd = [
                "ffmpeg",
                "-loglevel",
                "error",
                "-f",
                "x11grab",
                "-draw_mouse",
                "0",
                "-video_size",
                "1920x1080",
                "-framerate",
                "15",
                "-i",
                f"{DISPLAY}.0+0,0",
                "-vf",
                f"crop={w}:{h}:{x}:{y},scale={STREAM_WIDTH}:-2",
                "-q:v",
                "4",
                "-c:v",
                "mjpeg",
                "-f",
                "image2pipe",
                "pipe:1",
            ]
            proc = subprocess.Popen(cmd, stdout=subprocess.PIPE, bufsize=0)
            buf = bytearray()
            last_check = time.time()
            try:
                while not self._stop.is_set():
                    chunk = proc.stdout.read(65536) if proc.stdout else b""
                    if not chunk:
                        break
                    buf.extend(chunk)
                    while True:
                        start = buf.find(b"\xff\xd8")
                        if start < 0:
                            if len(buf) > 65536:
                                del buf[:-1024]
                            break
                        end = buf.find(b"\xff\xd9", start + 2)
                        if end < 0:
                            if start > 0:
                                del buf[:start]
                            break
                        jpg = bytes(buf[start : end + 2])
                        del buf[: end + 2]
                        with self.cond:
                            self.frame = jpg
                            self.cond.notify_all()
                    if time.time() - last_check > 15.0:
                        last_check = time.time()
                        new_geo = self._find_geometry()
                        if new_geo and (abs(new_geo[2] - w) > 2 or abs(new_geo[3] - h) > 2):
                            break
            finally:
                proc.kill()
                proc.wait(timeout=3)
            self._stop.wait(1.0)


class DroneBridgeIO:
    def __init__(self) -> None:
        self.lock = threading.Lock()
        self.seq = 0
        try:
            self.seq = min(int(json.loads(CMD_PATH.read_text()).get("seq", 0)), 2_000_000_000)
        except Exception:
            self.seq = 0

    def read_state(self) -> dict[str, Any]:
        try:
            if STATE_PATH.exists():
                return json.loads(STATE_PATH.read_text(encoding="utf-8"))
        except Exception:
            pass
        return {}

    def send(self, action: str, wait_s: float = 8.0, **kw: Any) -> int:
        with self.lock:
            seq = int(time.time() * 1000) % 1_000_000_000
            seq = max(seq, self.seq + 1) % 2_000_000_000
            self.seq = seq
            payload: dict[str, Any] = {
                "seq": seq,
                "owner": kw.pop("owner", ""),
                "action": action,
                "droneId": kw.pop("drone_id", ""),
                "param": kw.pop("param", ""),
                "x": float(kw.pop("x", 0.0)),
                "y": float(kw.pop("y", 0.0)),
                "z": float(kw.pop("z", 0.0)),
                "value": float(kw.pop("value", 0.0)),
                "fwd": float(kw.pop("fwd", 0.0)),
                "strafe": float(kw.pop("strafe", 0.0)),
                "climb": float(kw.pop("climb", 0.0)),
                "yawRate": float(kw.pop("yawRate", 0.0)),
            }
            tmp = CMD_PATH.with_name(f"showcase_cmd.{os.getpid()}.{seq}.tmp")
            tmp.write_text(json.dumps(payload), encoding="utf-8")
            tmp.replace(CMD_PATH)
        if wait_s > 0:
            deadline = time.time() + wait_s
            while time.time() < deadline:
                if int(self.read_state().get("bridgeSeq", 0)) >= seq:
                    break
                time.sleep(0.2)
        return seq


def get_frost_status() -> dict[str, Any]:
    try:
        with urllib.request.urlopen(FROST_STATUS_URL, timeout=3) as r:
            return json.loads(r.read().decode())
    except Exception:
        return {}


def get_frost_state_file() -> dict[str, Any]:
    try:
        return json.loads((PUPPET_DIR / "state.json").read_text())
    except Exception:
        return {}


def list_drones(st: dict[str, Any]) -> list[dict[str, Any]]:
    out = []
    ids = st.get("ids") or []
    n = min(len(ids), int(st.get("count", len(ids))))

    def g(key: str, i: int, default: Any = "") -> Any:
        arr = st.get(key) or []
        return arr[i] if i < len(arr) else default

    for i in range(n):
        out.append(
            {
                "id": str(ids[i]),
                "pilot": str(g("pilots", i, "")),
                "tier": str(g("classes", i, "recon")),
                "mode": str(g("modes", i, "")),
                "x": float(g("x", i, 0.0)),
                "z": float(g("z", i, 0.0)),
                "agl": round(float(g("altAgl", i, 0.0)), 1),
                "cam": str(g("camModes", i, "day")),
                "mortars": f"{g('mortars', i, 0)}/{g('mortarMax', i, 0)}",
                "result": str(g("lastResult", i, "")),
            }
        )
    return out


def latest_server_log_lines(limit: int = 10) -> list[str]:
    try:
        logs = sorted(PROFILE_DIR.glob("script_*.log"), key=lambda p: p.stat().st_mtime)
        if not logs:
            return []
        lines = [
            ln.strip()
            for ln in logs[-1].read_text(errors="ignore").splitlines()
            if "DayZOpenDrone" in ln
        ]
        return [ln.split(" SCRIPT       : ", 1)[-1] for ln in lines[-limit:]]
    except Exception:
        return []


FLEET_PLAN = [
    ("tiny", 6.5, 1.5),
    ("tiny", 7.5, 3.5),
    ("recon", 9.5, 2.0),
    ("recon", 10.5, 4.5),
    ("recon", 11.0, 7.0),
    ("heavy", 13.5, 3.0),
    ("heavy", 14.5, 6.0),
    ("heavy", 15.0, 9.0),
]


class ShowcaseRunner:
    def __init__(self) -> None:
        self.stop_event = threading.Event()
        self.io = DroneBridgeIO()
        self.state_lock = threading.Lock()
        self.info: dict[str, Any] = {
            "round": 1,
            "phase": "starting up",
            "style": "All drone classes in formation around 8-blade rider",
            "tier": "fleet",
            "spectatorId": "",
            "goal": "",
        }
        self.events: list[dict[str, str]] = []
        self.orig_goal = GOAL_PATH.read_text() if GOAL_PATH.exists() else "{}"
        self.mother_id = ""

    def _set_info(self, **kw: Any) -> None:
        with self.state_lock:
            self.info.update(kw)

    def _event(self, text: str) -> None:
        with self.state_lock:
            self.events.append({"time": time.strftime("%H:%M:%S"), "text": text[:200]})
            self.events = self.events[-80:]

    def set_camera(self, yaw: float, height: float, dist: float) -> None:
        yaw_c = max(-180.0, min(180.0, yaw))
        h_c = max(-5.0, min(22.0, height))
        d_c = max(5.0, min(50.0, dist))
        self.io.send("camera_orbit", wait_s=0.0, yawRate=yaw_c, y=h_c, value=d_c)

    def public_status(self) -> dict[str, Any]:
        st = self.io.read_state()
        gs = get_frost_state_file()
        with self.state_lock:
            info = dict(self.info)
            events = list(self.events)
        return {
            **info,
            "drones": list_drones(st),
            "lastBridgeResult": st.get("lastBridgeResult", ""),
            "frost": {"pos": gs.get("position")},
            "events": events,
            "logs": latest_server_log_lines(10),
        }

    def _wait_for_ready(self) -> None:
        self._set_info(phase="waiting for Frost client to connect")
        while not self.stop_event.is_set():
            fs = get_frost_status()
            try:
                fresh = STATE_PATH.exists() and (time.time() - STATE_PATH.stat().st_mtime) < 4.0
            except OSError:
                fresh = False
            if fs.get("connected") and fresh:
                self.stop_event.wait(4.0)
                return
            self.stop_event.wait(4.0)

    def _cleanup_all_drones(self) -> None:
        self.io.send("despawn_mount", wait_s=4.0, drone_id="all")
        st = self.io.read_state()
        ids = st.get("ids") or []
        for did in ids:
            if did:
                self.io.send("despawn", wait_s=4.0, drone_id=did)

    def _hotel_list(self) -> list[dict[str, Any]]:
        try:
            data = json.loads((DRONE_DIR / "hotels.json").read_text())
            out = []
            for i, cls in enumerate(data.get("classes") or []):
                out.append(
                    {
                        "cls": cls,
                        "x": data["xs"][i],
                        "y": data["ys"][i],
                        "z": data["zs"][i],
                    }
                )
            return out
        except Exception:
            return []

    def run(self) -> None:
        flag_path = HOLD_FLAG_PATH
        try:
            self._wait_for_ready()
            self._set_info(phase="setting up International Hotel fleet scene")
            self.io.send("set_spectator", wait_s=4.0, owner="")
            self.io.send("set_chase_cam", wait_s=4.0, owner=FROST_PLAIN_ID, param="off")
            self.io.send("dismount_drone", wait_s=4.0, owner=FROST_PLAIN_ID)
            self._cleanup_all_drones()
            self.io.send("clear_sky", wait_s=5.0, value=15.5)
            self.io.send(
                "list_hotels",
                wait_s=8.0,
                x=HOTEL_SPOT[0],
                z=HOTEL_SPOT[1],
                value=600.0,
            )
            time.sleep(2.0)
            hotels = self._hotel_list()
            chosen_h = (
                min(
                    hotels,
                    key=lambda h: math.hypot(h["x"] - HOTEL_SPOT[0], h["z"] - HOTEL_SPOT[1]),
                )
                if hotels
                else {"cls": "Land_Hotel", "x": HOTEL_SPOT[0], "z": HOTEL_SPOT[1]}
            )
            self._event(
                f"International Hotel: {chosen_h['cls']} at ({chosen_h['x']:.0f}, {chosen_h['z']:.0f})"
            )

            self.io.send(
                "teleport_roof",
                wait_s=10.0,
                owner=FROST_PLAIN_ID,
                param=chosen_h["cls"],
                x=chosen_h["x"],
                z=chosen_h["z"],
                value=120.0,
                yawRate=MOTHER_YAW,
            )
            self.stop_event.wait(6.0)
            gs = get_frost_state_file()
            fp = gs.get("position") or [HOTEL_SPOT[0], 45.9, HOTEL_SPOT[1]]
            flag_path.write_text("ride", encoding="utf-8")
            self.io.send("hold_player", wait_s=4.0, owner=FROST_PLAIN_ID, param="off")

            # Spawn 8-blade mother ship (Baba Yaga class with 8 rotor assemblies) right in front of Frost on roof
            yaw_rad = math.radians(MOTHER_YAW)
            mx = round(float(fp[0]) + math.sin(yaw_rad) * 3.5, 2)
            mz = round(float(fp[2]) + math.cos(yaw_rad) * 3.5, 2)
            my = round(float(fp[1]) + 0.5, 2)
            self.io.send("spawn_drone", wait_s=6.0, param="babayaga", x=mx, z=mz, y=my)
            time.sleep(2.5)
            st = self.io.read_state()
            for d in list_drones(st):
                if not d["pilot"] and math.hypot(d["x"] - mx, d["z"] - mz) < 12.0:
                    self.mother_id = d["id"]
                    break
            self._event(f"8-blade mother ship spawned: {self.mother_id}")

            hover_y = round(float(fp[1]) + 6.5, 2)
            self.io.send(
                "ride_drone",
                wait_s=5.0,
                owner=FROST_PLAIN_ID,
                drone_id=self.mother_id,
                value=hover_y,
                yawRate=MOTHER_YAW,
            )

            # Spawn all other drone classes flying in formation around the mother ship and rider
            for idx, (tier, rad, h_off) in enumerate(FLEET_PLAN):
                if self.stop_event.is_set():
                    return
                phase = idx * 45.0
                self.io.send(
                    "fleet_spawn",
                    wait_s=4.0,
                    owner=FROST_PLAIN_ID,
                    param=tier,
                    value=rad,
                    y=h_off,
                    yawRate=phase,
                )
            self._event(
                "Spawned formation of tiny, recon, and heavy drones around the 8-blade Baba Yaga"
            )

            self.io.send(
                "set_chase_cam",
                wait_s=5.0,
                owner=FROST_PLAIN_ID,
                drone_id=self.mother_id,
                param="on",
                yawRate=BASE_VIEW_YAW,
            )
            self.set_camera(0.0, 4.5, 26.0)
            goal = (
                "Full fleet of all drone classes flying around Frost riding the 8-blade Baba Yaga "
                "over International Hotel. Use browser sliders to adjust angle, height, and zoom."
            )
            GOAL_PATH.write_text(
                json.dumps(
                    {
                        "goal": goal,
                        "prompt": "Stay seated on the drone; fleet flies under scene formation autopilot.",
                    }
                ),
                encoding="utf-8",
            )
            self._set_info(
                phase="flying full fleet + 8-blade rider (screenshot ready)",
                style=f"All classes flying over {chosen_h['cls']}",
                spectatorId=self.mother_id,
                goal=goal,
            )

            # Maintain scene without touching camera_orbit (preserves user's browser angle settings)
            while not self.stop_event.is_set():
                self.stop_event.wait(5.0)
                if not get_frost_status().get("connected"):
                    continue
                if not flag_path.exists():
                    flag_path.write_text("ride", encoding="utf-8")
                st_now = self.io.read_state()
                drones_now = list_drones(st_now)
                mom = next((d for d in drones_now if d["id"] == self.mother_id), None)
                frost_p = get_frost_state_file().get("position") or [0, 0, 0]
                away_from_mother = True
                if mom is not None and frost_p:
                    away_from_mother = (
                        math.hypot(frost_p[0] - float(mom["x"]), frost_p[2] - float(mom["z"])) > 5.0
                    )
                if mom is None or mom["mode"] in ("land", "landed") or away_from_mother:
                    self.io.send(
                        "ride_drone",
                        wait_s=4.0,
                        owner=FROST_PLAIN_ID,
                        drone_id=self.mother_id,
                        value=hover_y,
                        yawRate=MOTHER_YAW,
                    )
        finally:
            try:
                flag_path.unlink(missing_ok=True)
                self.io.send("set_chase_cam", wait_s=3.0, owner=FROST_PLAIN_ID, param="off")
                self.io.send("dismount_drone", wait_s=3.0, owner=FROST_PLAIN_ID)
                GOAL_PATH.write_text(self.orig_goal, encoding="utf-8")
            except Exception:
                pass


class Handler(BaseHTTPRequestHandler):
    grabber: FrameGrabber
    runner: ShowcaseRunner

    def log_message(self, fmt: str, *args: Any) -> None:
        return

    def _send_json(self, obj: Any) -> None:
        body = json.dumps(obj).encode()
        self.send_response(200)
        self.send_header("Content-Type", "application/json")
        self.send_header("Cache-Control", "no-store")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_POST(self) -> None:
        if self.path == "/api/camera":
            try:
                length = int(self.headers.get("Content-Length", "0"))
                raw = self.rfile.read(length) if length > 0 else b"{}"
                data = json.loads(raw.decode())
                self.runner.set_camera(
                    float(data.get("yaw", 0.0)),
                    float(data.get("height", 4.0)),
                    float(data.get("dist", 26.0)),
                )
                self._send_json({"ok": True})
            except Exception:
                self._send_json({"ok": False})
            return
        self.send_response(404)
        self.end_headers()

    def do_GET(self) -> None:
        if self.path in ("/", "/index.html"):
            body = HTML.encode()
            self.send_response(200)
            self.send_header("Content-Type", "text/html; charset=utf-8")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            return
        if self.path.startswith("/snapshot.jpg"):
            with self.grabber.cond:
                jpg = self.grabber.frame
            self.send_response(200)
            self.send_header("Content-Type", "image/jpeg")
            self.send_header("Content-Disposition", 'inline; filename="dayz-fleet-rider.jpg"')
            self.send_header("Content-Length", str(len(jpg)))
            self.end_headers()
            self.wfile.write(jpg)
            return
        if self.path == "/api/status":
            self._send_json(self.runner.public_status())
            return
        if self.path == "/stream.mjpg":
            self.send_response(200)
            self.send_header("Content-Type", "multipart/x-mixed-replace; boundary=frame")
            self.send_header("Cache-Control", "no-store, no-cache, must-revalidate")
            self.send_header("Connection", "close")
            self.end_headers()
            last = None
            try:
                while True:
                    with self.grabber.cond:
                        self.grabber.cond.wait(timeout=0.5)
                        jpg = self.grabber.frame
                    if jpg is last or not jpg:
                        continue
                    last = jpg
                    self.wfile.write(
                        (
                            f"--frame\r\nContent-Type: image/jpeg\r\nContent-Length: {len(jpg)}\r\n\r\n"
                        ).encode()
                    )
                    self.wfile.write(jpg)
                    self.wfile.write(b"\r\n")
                    self.wfile.flush()
            except (BrokenPipeError, ConnectionResetError):
                return
        self.send_response(404)
        self.end_headers()


def main() -> None:
    grabber = FrameGrabber()
    runner = ShowcaseRunner()
    threading.Thread(target=grabber.run, daemon=True).start()
    if os.environ.get("DRONE_SHOWCASE_RUNNER", "1") == "1":
        threading.Thread(target=runner.run, daemon=True).start()

    Handler.grabber = grabber
    Handler.runner = runner
    httpd = ThreadingHTTPServer((HOST, PORT), Handler)

    def _sig(_signum: int, _frame: Any) -> None:
        runner.stop_event.set()
        grabber.stop()
        threading.Thread(target=httpd.shutdown, daemon=True).start()

    signal.signal(signal.SIGTERM, _sig)
    signal.signal(signal.SIGINT, _sig)
    print(f"Serving live fleet rider showcase on http://{HOST}:{PORT}", flush=True)
    httpd.serve_forever(poll_interval=0.5)


if __name__ == "__main__":
    main()
