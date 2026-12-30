#!/usr/bin/env python3
"""Live web viewer and continuous LLM AI drone showcase runner for DayZ Open Drone."""

from __future__ import annotations

import json
import math
import os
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
AUDIT_PATH = PUPPET_DIR / "live_runtime.jsonl"
FROST_STATUS_URL = os.environ.get("FROST_STATUS_URL", "http://127.0.0.1:8765/status")
FROST_PLAIN_ID = os.environ.get("FROST_PLAIN_ID", "76561198083401731")
DISPLAY = os.environ.get("DRONE_SHOWCASE_DISPLAY", ":99")
XDOTOOL = os.environ.get("XDOTOOL", "/var/home/a/.linuxbrew/bin/xdotool")
PORT = int(os.environ.get("DRONE_SHOWCASE_PORT", "8794"))
HOST = os.environ.get("DRONE_SHOWCASE_HOST", "0.0.0.0")
WATCH_AI_TAG = "ai:Frost"

HTML = """<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>DayZ AI Drone Live Showcase</title>
<style>
  body { margin:0; background:#0f131a; color:#e8eef6; font-family:system-ui,sans-serif; }
  header { padding:12px 18px; background:#171e2b; display:flex; flex-wrap:wrap; gap:14px; align-items:center; }
  header h1 { font-size:18px; margin:0; color:#7ee787; }
  .badge { padding:3px 9px; border-radius:5px; background:#243049; font-size:13px; }
  main { display:grid; grid-template-columns: minmax(0, 2fr) minmax(300px, 1fr); gap:14px; padding:14px; }
  @media (max-width: 980px) { main { grid-template-columns: 1fr; } }
  .panel { background:#171e2b; border:1px solid #28344a; border-radius:8px; padding:12px; margin-bottom:12px; }
  img.feed { width:100%; border-radius:8px; background:#000; border:1px solid #28344a; display:block; }
  .drone { border-left:4px solid #7ee787; background:#101621; padding:8px 10px; margin:8px 0; border-radius:5px; font-size:13px; }
  .muted { color:#9aa7b8; font-size:12px; }
  code { color:#a5d6ff; }
  ul { margin:6px 0 0 16px; padding:0; }
  li { margin:4px 0; font-size:12px; }
  .small { font-size:12px; line-height:1.45; }
</style>
</head>
<body>
<header>
  <h1>DayZ AI Drone Live Showcase</h1>
  <span class="badge" id="round">connecting...</span>
  <span class="badge" id="frostmode">-</span>
  <span class="badge">Left: live game feed (drone FPV camera when flying)</span>
</header>
<main>
  <section>
    <img class="feed" src="/stream.mjpg" alt="Live DayZ feed">
    <div class="panel small" id="mission" style="margin-top:12px"></div>
    <div class="panel" id="drones"></div>
  </section>
  <aside>
    <div class="panel small" id="llm"></div>
    <div class="panel"><b style="font-size:13px">AI drone decisions</b><ul id="events"></ul></div>
    <div class="panel"><b style="font-size:13px">Server drone log</b><ul id="logs"></ul></div>
  </aside>
</main>
<script>
const esc = s => String(s ?? '').replace(/[&<>"]/g, c => ({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));
async function poll() {
  try {
    const r = await fetch('/api/status');
    const d = await r.json();
    document.getElementById('round').textContent = `Round ${d.round} - ${d.phase}`;
    document.getElementById('frostmode').textContent = `Frost: ${d.frost.mode || '-'}`;
    document.getElementById('mission').innerHTML =
      `<b>Current goal:</b> ${esc(d.goal)}<br><span class="muted">Style: ${esc(d.style)} | Tier: ${esc(d.tier)} | Spectated drone: ${esc(d.spectatorId || '-')}</span>`;
    const dronesHtml = d.drones.length ? d.drones.map(x =>
      `<div class="drone"><b>${esc(x.id)}</b> (${esc(x.tier)}) pilot=<code>${esc(x.pilot || 'unclaimed')}</code><br>
       mode=<b>${esc(x.mode)}</b> | agl=${esc(x.agl)}m | pos=(${esc(x.x)}, ${esc(x.z)})<br>
       cam=<b>${esc(x.cam)}</b> | mortars=${esc(x.mortars)} | drone batt=${esc(x.batt)}%<br>
       <span class="muted">${esc(x.result)}</span></div>`
    ).join('') : '<div class="muted">No drones on field right now</div>';
    document.getElementById('drones').innerHTML = `<b>Drones (${d.drones.length})</b>` + dronesHtml;
    document.getElementById('llm').innerHTML =
      `<b>Frost LLM last action:</b> <code>${esc(JSON.stringify(d.frost.llm))}</code><br>` +
      `<span class="muted">Position: ${esc(d.frost.pos)} | Last bridge result:</span><br><code>${esc(d.lastBridgeResult)}</code>`;
    document.getElementById('events').innerHTML = d.events.slice(-14).reverse().map(e =>
      `<li><span class="muted">${esc(e.time)}</span> <code>${esc(e.text)}</code></li>`).join('');
    document.getElementById('logs').innerHTML = d.logs.slice(-12).reverse().map(l =>
      `<li class="muted">${esc(l)}</li>`).join('');
  } catch (e) {}
}
setInterval(poll, 1000);
poll();
</script>
</body>
</html>
"""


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
                    "960x540",
                    "xc:#121822",
                    "-fill",
                    "#9aa7b8",
                    "-pointsize",
                    "24",
                    "-gravity",
                    "center",
                    "-annotate",
                    "0",
                    "Starting DayZ window capture...",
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
                subprocess.check_output([XDOTOOL, "search", "--name", "DayZ"], env=env, timeout=5)
                .decode()
                .split()
            )
            if not out:
                return None
            wid = out[-1]
            geo = subprocess.check_output(
                [XDOTOOL, "getwindowgeometry", "--shell", wid], env=env, timeout=5
            ).decode()
            vals = dict(line.split("=", 1) for line in geo.splitlines() if "=" in line)
            return int(vals["X"]), int(vals["Y"]), int(vals["WIDTH"]), int(vals["HEIGHT"])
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
                f"{w}x{h}",
                "-framerate",
                "8",
                "-i",
                f"{DISPLAY}+{x}+{y}",
                "-vf",
                "scale=960:-2",
                "-q:v",
                "5",
                "-c:v",
                "mjpeg",
                "-f",
                "image2pipe",
                "pipe:1",
            ]
            proc = subprocess.Popen(cmd, stdout=subprocess.PIPE, bufsize=0)
            buf = bytearray()
            last_geo_check = time.time()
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
                    if time.time() - last_geo_check > 15.0:
                        last_geo_check = time.time()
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
        self.seq = self._initial_seq()

    def _initial_seq(self) -> int:
        try:
            s = int(json.loads(CMD_PATH.read_text()).get("seq", 0))
        except Exception:
            s = 0
        return min(s, 2_000_000_000)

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
                st = self.read_state()
                if int(st.get("bridgeSeq", 0)) >= seq:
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
                "x": round(float(g("x", i, 0.0)), 1),
                "z": round(float(g("z", i, 0.0)), 1),
                "agl": round(float(g("altAgl", i, 0.0)), 1),
                "cam": str(g("camModes", i, "day")),
                "mortars": f"{g('mortars', i, 0)}/{g('mortarMax', i, 0)}",
                "batt": round(float(g("battery", i, 0.0)), 1),
                "result": str(g("lastResult", i, "")),
            }
        )
    return out


def latest_server_log_lines(limit: int = 12) -> list[str]:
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


ROUND_STYLES = [
    (
        "recon",
        "scout_thermal",
        "Scout + thermal camera",
        "1) claim (op claim). 2) Fly away with op goto heading_bearing {b1} and distance 65. "
        "3) Switch camera to thermal (op camera mode thermal). 4) Fly a second short waypoint with "
        "op move forward 0.8 duration 4. 5) Land (op land).",
    ),
    (
        "babayaga",
        "mortar_strike",
        "Baba Yaga mortar drop + night cam",
        "1) claim (op claim). 2) Fly far from yourself first: op goto heading_bearing {b1} distance 65. "
        "3) Only after that goto (so drone is 50m+ from you), drop ONE mortar with op mortar. "
        "4) Switch camera to night (op camera mode night), then back to day (op camera mode day). "
        "5) Land (op land). Never drop a mortar near your own position.",
    ),
    (
        "tiny",
        "micro_delivery",
        "Tiny micro quad delivery + day FPV",
        "1) claim (op claim). 2) Fly forward with op move forward 0.8 duration 4. "
        "3) Fly to a waypoint with op goto heading_bearing {b2} distance 45. "
        "4) Deliver a food parcel with op payload and item Pear. 5) Land (op land).",
    ),
    (
        "heavy",
        "heavy_survey",
        "Heavy hexacopter survey",
        "1) claim (op claim). 2) Fly to waypoint op goto heading_bearing {b1} distance 70. "
        "3) Switch camera to night (op camera mode night) then fly op move forward 0.8 duration 4. "
        "4) Switch camera back to day (op camera mode day). 5) Land (op land).",
    ),
]


class ShowcaseRunner:
    def __init__(self) -> None:
        self.stop_event = threading.Event()
        self.io = DroneBridgeIO()
        self.state_lock = threading.Lock()
        self.info: dict[str, Any] = {
            "round": 0,
            "phase": "starting up",
            "style": "",
            "tier": "",
            "spectatorId": "",
            "goal": "",
        }
        self.events: list[dict[str, str]] = []
        self.audit_offset = AUDIT_PATH.stat().st_size if AUDIT_PATH.exists() else 0
        self.orig_goal = GOAL_PATH.read_text() if GOAL_PATH.exists() else "{}"
        self.managed_ids: list[str] = []
        self._recovered = False

    def _set_info(self, **kw: Any) -> None:
        with self.state_lock:
            self.info.update(kw)

    def _event(self, text: str) -> None:
        with self.state_lock:
            self.events.append({"time": time.strftime("%H:%M:%S"), "text": text[:180]})
            self.events = self.events[-80:]

    def _read_new_audit(self) -> None:
        try:
            if not AUDIT_PATH.exists() or AUDIT_PATH.stat().st_size < self.audit_offset:
                self.audit_offset = 0
            if AUDIT_PATH.stat().st_size > self.audit_offset:
                with open(AUDIT_PATH, encoding="utf-8") as fh:
                    fh.seek(self.audit_offset)
                    chunk = fh.read()
                self.audit_offset = AUDIT_PATH.stat().st_size
                for line in chunk.splitlines():
                    if '"action": "drone"' not in line or '"source": "llm"' not in line:
                        continue
                    try:
                        rec = json.loads(line)
                    except Exception:
                        continue
                    act = rec.get("action") or {}
                    if isinstance(act, dict) and act.get("action") == "drone":
                        params = {
                            k: v
                            for k, v in (act.get("params") or {}).items()
                            if not k.startswith("_")
                        }
                        self._event("LLM -> " + json.dumps(params, separators=(",", ":")))
        except OSError:
            pass

    def public_status(self) -> dict[str, Any]:
        st = self.io.read_state()
        fs = get_frost_status()
        gs = get_frost_state_file()
        goal_txt = ""
        with self.state_lock:
            goal_txt = self.info.get("goal", "")
            info = dict(self.info)
            events = list(self.events)
        return {
            **info,
            "goal": goal_txt,
            "drones": list_drones(st),
            "lastBridgeResult": st.get("lastBridgeResult", ""),
            "frost": {
                "mode": fs.get("mode", ""),
                "llm": fs.get("last_llm_action", {}),
                "pos": gs.get("position") or fs.get("position"),
            },
            "events": events,
            "logs": latest_server_log_lines(14),
        }

    def _write_mission_goal(self, tier: str, label: str, body: str) -> None:
        goal = f"{label}: claim and fly your AI drone, then land it."
        prompt = (
            f"You are piloting an AI-tagged drone named {WATCH_AI_TAG}. A parked {tier} drone is physically on the ground near you "
            f"(see state.drone.parked_nearby). {body} "
            "Use action 'drone' for every mission step. Track your drone in state.drone.mine and read its mode, agl, pos, cam and result. "
            "Never call claim if state.drone.mine is already non-empty. Do not choose human walking move or look while you are operating your drone."
        )
        GOAL_PATH.write_text(json.dumps({"goal": goal, "prompt": prompt}), encoding="utf-8")
        self._set_info(goal=goal)

    def _cleanup_old_drones(self, keep_id: str) -> None:
        st = self.io.read_state()
        ids = st.get("ids") or []
        for did in ids:
            if did and did != keep_id:
                self.io.send("despawn", wait_s=5.0, drone_id=did)
        self.managed_ids = [keep_id]

    def _spawn_parked_ahead(self, tier: str) -> tuple[str, list[float]]:
        gs = get_frost_state_file()
        pos = gs.get("position") or [10650.0, 6.0, 2420.0]
        direc = gs.get("direction") or [0.0, 0.0, 1.0]
        dx, dz = float(direc[0]), float(direc[2])
        norm = math.hypot(dx, dz) or 1.0
        sx = round(float(pos[0]) + dx / norm * 7.0, 2)
        sz = round(float(pos[2]) + dz / norm * 7.0, 2)
        self.io.send("spawn_drone", param=tier, x=sx, z=sz)
        time.sleep(2.5)
        st = self.io.read_state()
        best_id = ""
        best_d = 25.0
        for d in list_drones(st):
            if not d["pilot"]:
                dist = math.hypot(d["x"] - sx, d["z"] - sz)
                if dist < best_d:
                    best_d = dist
                    best_id = d["id"]
        return best_id, [sx, sz]

    def _wait_for_ready(self) -> None:
        self._set_info(phase="waiting for Frost client to connect")
        while not self.stop_event.is_set():
            fs = get_frost_status()
            st = self.io.read_state()
            try:
                fresh = STATE_PATH.exists() and (time.time() - STATE_PATH.stat().st_mtime) < 4.0
            except OSError:
                fresh = False
            if fs.get("connected") and fresh and st.get("moveTicks", 0) > 0:
                time.sleep(5.0)
                return
            self.stop_event.wait(5.0)

    def run(self) -> None:
        self._wait_for_ready()
        self.io.send("set_spectator", owner=FROST_PLAIN_ID, param="auto")
        idx = 0
        try:
            while not self.stop_event.is_set():
                self._wait_for_ready()
                tier, style, label, steps_tmpl = ROUND_STYLES[idx % len(ROUND_STYLES)]
                b1 = (60 + idx * 73) % 360
                b2 = (b1 + 95) % 360
                steps = steps_tmpl.format(b1=b1, b2=b2)

                self._set_info(
                    phase="spawning drone", tier=tier, style=f"{style} ({label})", round=idx + 1
                )
                new_id, spawn_xy = self._spawn_parked_ahead(tier)
                if not new_id:
                    self._event("spawn_drone failed; retrying in 5s")
                    self.stop_event.wait(5.0)
                    continue

                self.io.send(
                    "set_spectator",
                    wait_s=5.0,
                    owner=FROST_PLAIN_ID,
                    drone_id=new_id,
                    param="auto",
                )
                self._cleanup_old_drones(new_id)
                self._write_mission_goal(tier, label, steps)
                self._set_info(
                    phase="AI flying (watch live feed)",
                    spectatorId=new_id,
                )
                self._event(f"Round {idx + 1} started: {tier} parked at {spawn_xy} ({style})")

                round_t0 = time.time()
                ever_airborne = False
                ever_moved = False
                landed_at = 0.0
                while not self.stop_event.is_set() and time.time() - round_t0 < 115.0:
                    self._read_new_audit()
                    st = self.io.read_state()
                    rows = [d for d in list_drones(st) if d["id"] == new_id]
                    now = time.time() - round_t0
                    if rows:
                        r = rows[0]
                        if r["pilot"] == WATCH_AI_TAG and r["agl"] > 4.0:
                            ever_airborne = True
                        if math.hypot(r["x"] - spawn_xy[0], r["z"] - spawn_xy[1]) > 15.0:
                            ever_moved = True
                        if ever_airborne and r["mode"] == "landed":
                            if landed_at == 0.0:
                                landed_at = now
                                self._event(f"Drone {new_id} landed safely at {now:.0f}s")
                        elif r["mode"] != "landed":
                            landed_at = 0.0
                        if landed_at and now - landed_at > 8.0:
                            break

                    if not rows and now > 20.0:
                        # Drone may have been despawned or deleted
                        break

                    # Recovery if AI never claimed (e.g. walked too far away): respawn near Frost once
                    if (
                        now > 40.0
                        and rows
                        and not ever_airborne
                        and rows[0]["pilot"] == ""
                        and not getattr(self, "_recovered", False)
                    ):
                        self._recovered = True
                        self._event("Drone still unclaimed at 40s; respawning closer to Frost")
                        if new_id:
                            self.io.send("despawn", wait_s=4.0, drone_id=new_id)
                        new_id2, spawn_xy2 = self._spawn_parked_ahead(tier)
                        if new_id2:
                            new_id = new_id2
                            self.managed_ids = [new_id]
                            self.io.send(
                                "set_spectator",
                                wait_s=4.0,
                                owner=FROST_PLAIN_ID,
                                drone_id=new_id,
                                param="auto",
                            )
                            self._set_info(spectatorId=new_id)
                    self.stop_event.wait(2.0)

                self._recovered = False
                self._set_info(phase="between rounds", round=idx + 1)
                self.io.send("set_spectator", wait_s=4.0, owner=FROST_PLAIN_ID, param="auto")
                self._event(
                    f"Round {idx + 1} finished (airborne={ever_airborne}, moved={ever_moved})"
                )
                idx += 1
                self.stop_event.wait(3.0)
        finally:
            try:
                GOAL_PATH.write_text(self.orig_goal, encoding="utf-8")
            except OSError:
                pass
            try:
                self.io.send("set_spectator", wait_s=3.0, owner="")
                for did in self.managed_ids:
                    self.io.send("despawn", wait_s=3.0, drone_id=did)
            except Exception:
                pass


class Handler(BaseHTTPRequestHandler):
    grabber: FrameGrabber
    runner: ShowcaseRunner

    def log_message(self, fmt: str, *args: Any) -> None:
        return

    def do_GET(self) -> None:
        if self.path in ("/", "/index.html"):
            body = HTML.encode()
            self.send_response(200)
            self.send_header("Content-Type", "text/html; charset=utf-8")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            return
        if self.path == "/api/status":
            body = json.dumps(self.runner.public_status()).encode()
            self.send_response(200)
            self.send_header("Content-Type", "application/json")
            self.send_header("Cache-Control", "no-store")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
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
                        f"--frame\r\nContent-Type: image/jpeg\r\nContent-Length: {len(jpg)}\r\n\r\n".encode()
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
    print(f"Serving live drone showcase on http://{HOST}:{PORT}", flush=True)
    httpd.serve_forever(poll_interval=0.5)


if __name__ == "__main__":
    main()
