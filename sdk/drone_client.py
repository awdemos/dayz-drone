#!/usr/bin/env python3
"""Python bridge SDK and CLI for DayZ Open Drone.

Uses the JSON file bridge written by the server-side ODDroneManager:
- Commands: $profile:DayZDrone/drone_cmd.json (atomic write, sequence acked)
- State:    $profile:DayZDrone/drone_state.json (flat parallel arrays)

Can be imported by AI controllers (DayZ AI puppets, bots, autonomous scouts) or run
from the command line.
"""

from __future__ import annotations

import argparse
import json
import os
import time
from dataclasses import asdict, dataclass, is_dataclass
from pathlib import Path
from typing import Any


@dataclass
class DroneInfo:
    id: str
    pilot: str
    mode: str
    x: float
    y: float
    z: float
    alt_agl: float
    yaw: float
    battery: float
    speed: float
    last_result: str
    tier: str = "recon"
    cam_mode: str = "day"
    mortars: int = 0
    mortar_max: int = 0

    @property
    def position(self) -> tuple[float, float, float]:
        return (self.x, self.y, self.z)


class DroneBridgeClient:
    def __init__(
        self,
        profile_dir: str = "/var/home/a/dayz-server/profiles/DayZDrone",
        max_state_age_s: float = 10.0,
    ) -> None:
        self.profile_dir = Path(profile_dir)
        self.cmd_path = self.profile_dir / "drone_cmd.json"
        self.state_path = self.profile_dir / "drone_state.json"
        self.pilot_gear_path = self.profile_dir / "pilot_gear.json"
        self.max_state_age_s = max_state_age_s
        self._seq = self._load_seq()

    def _load_seq(self) -> int:
        seq = int(time.time() * 1000) % 2_000_000_000
        if self.cmd_path.exists():
            try:
                prev_seq = int(json.loads(self.cmd_path.read_text()).get("seq", 0))
                seq = max(seq % 1_000_000_000, prev_seq)
            except Exception:
                pass
        return seq

    def send(
        self,
        action: str,
        *,
        owner: str = "",
        drone_id: str = "",
        param: str = "",
        x: float = 0.0,
        y: float = 0.0,
        z: float = 0.0,
        value: float = 0.0,
        fwd: float = 0.0,
        strafe: float = 0.0,
        climb: float = 0.0,
        yaw_rate: float = 0.0,
        timeout_s: float = 12.0,
    ) -> dict[str, Any]:
        self._seq = (self._seq % 2_000_000_000) + 1
        payload = {
            "seq": self._seq,
            "owner": owner,
            "action": action,
            "droneId": drone_id,
            "param": param,
            "x": round(float(x), 3),
            "y": round(float(y), 3),
            "z": round(float(z), 3),
            "value": float(value),
            "fwd": float(fwd),
            "strafe": float(strafe),
            "climb": float(climb),
            "yawRate": float(yaw_rate),
        }
        self.profile_dir.mkdir(parents=True, exist_ok=True)
        tmp = self.cmd_path.with_name(f"drone_cmd.{os.getpid()}.{self._seq}.tmp")
        tmp.write_text(json.dumps(payload, ensure_ascii=False), encoding="utf-8")
        tmp.replace(self.cmd_path)

        if timeout_s > 0:
            deadline = time.time() + timeout_s
            while time.time() < deadline:
                raw = self._read_raw_state()
                if raw and int(raw.get("bridgeSeq", 0)) >= self._seq:
                    return {"ok": True, "seq": self._seq, "state": self.parse_state(raw)}
                time.sleep(0.15)
            return {"ok": False, "seq": self._seq, "error": "command ack timeout"}
        return {"ok": True, "seq": self._seq}

    def _read_raw_state(self) -> dict[str, Any] | None:
        try:
            if not self.state_path.exists():
                return None
            age = time.time() - self.state_path.stat().st_mtime
            if self.max_state_age_s > 0 and age > self.max_state_age_s:
                return None
            return json.loads(self.state_path.read_text(encoding="utf-8"))
        except (json.JSONDecodeError, OSError):
            return None

    def state_age_s(self) -> float | None:
        try:
            return time.time() - self.state_path.stat().st_mtime
        except OSError:
            return None

    @staticmethod
    def parse_state(raw: dict[str, Any]) -> list[DroneInfo]:
        out: list[DroneInfo] = []
        for i, did in enumerate(raw.get("ids") or []):

            def g(key: str, default: Any) -> Any:
                arr = raw.get(key)
                return arr[i] if isinstance(arr, list) and i < len(arr) else default

            out.append(
                DroneInfo(
                    id=str(did),
                    pilot=str(g("pilots", "")),
                    mode=str(g("modes", "")),
                    x=float(g("x", 0.0)),
                    y=float(g("y", 0.0)),
                    z=float(g("z", 0.0)),
                    alt_agl=float(g("altAgl", 0.0)),
                    yaw=float(g("yaw", 0.0)),
                    battery=float(g("battery", 0.0)),
                    speed=float(g("speed", 0.0)),
                    last_result=str(g("lastResult", "")),
                    tier=str(g("classes", "recon")),
                    cam_mode=str(g("camModes", "day")),
                    mortars=int(g("mortars", 0)),
                    mortar_max=int(g("mortarMax", 0)),
                )
            )
        return out

    def state(self) -> dict[str, Any]:
        return self._read_raw_state() or {}

    def spawn_drone(self, tier: str, x: float, z: float) -> dict[str, Any]:
        return self.send("spawn_drone", param=tier, x=x, z=z)

    def claim_nearby(self, owner: str, x: float, z: float, radius: float = 40.0) -> dict[str, Any]:
        return self.send("claim_nearby", owner=owner, x=x, z=z, value=radius)

    def pilot_gear(self) -> list[dict[str, Any]]:
        if not self.pilot_gear_path.exists():
            return []
        try:
            data = json.loads(self.pilot_gear_path.read_text(encoding="utf-8"))
            players = data.get("players")
            return players if isinstance(players, list) else []
        except (json.JSONDecodeError, OSError):
            return []

    def give_gear(self, plain_id: str, with_batteries: bool = True) -> dict[str, Any]:
        param = "" if with_batteries else "nobat"
        return self.send("give_gear", owner=plain_id, param=param)

    def give_headset(self, plain_id: str, with_battery: bool = True) -> dict[str, Any]:
        param = "" if with_battery else "nobat"
        return self.send("give_headset", owner=plain_id, param=param)

    def set_battery(self, kind: str, pct: float, plain_id: str) -> dict[str, Any]:
        return self.send("set_battery", owner=plain_id, param=kind, value=pct)

    def drones(self) -> list[DroneInfo]:
        raw = self._read_raw_state()
        return self.parse_state(raw) if raw else []

    def find(self, drone_id: str) -> DroneInfo | None:
        for d in self.drones():
            if d.id == drone_id:
                return d
        return None

    def deploy_ai(
        self, owner_tag: str, x: float, z: float, cruise_alt: float = 8.0
    ) -> dict[str, Any]:
        return self.send("deploy_ai", owner=owner_tag, x=x, z=z, value=cruise_alt)

    def deploy_class(
        self, owner_tag: str, tier: str, x: float, z: float, cruise_alt: float = 8.0
    ) -> dict[str, Any]:
        return self.send("deploy_ai", owner=owner_tag, param=tier, x=x, z=z, value=cruise_alt)

    def deploy_human(
        self, plain_id: str, tier: str = "recon", x: float = 0.0, z: float = 0.0
    ) -> dict[str, Any]:
        return self.send("deploy_human", owner=plain_id, param=tier, x=x, z=z)

    def return_land(
        self, drone_id: str = "", owner: str = "", x: float = 0.0, z: float = 0.0
    ) -> dict[str, Any]:
        return self.send("return_land", drone_id=drone_id, owner=owner, x=x, z=z)

    def drop_mortar(self, drone_id: str = "", owner: str = "") -> dict[str, Any]:
        return self.send("drop_mortar", drone_id=drone_id, owner=owner)

    def set_camera(self, mode: str, drone_id: str = "", owner: str = "") -> dict[str, Any]:
        return self.send("set_camera", param=mode, drone_id=drone_id, owner=owner)

    def move(
        self,
        drone_id: str,
        fwd: float = 1.0,
        strafe: float = 0.0,
        climb: float = 0.0,
        yaw_rate: float = 0.0,
        duration_s: float = 2.0,
    ) -> dict[str, Any]:
        return self.send(
            "move",
            drone_id=drone_id,
            fwd=fwd,
            strafe=strafe,
            climb=climb,
            yaw_rate=yaw_rate,
            value=duration_s,
        )


def main() -> None:
    ap = argparse.ArgumentParser(description="DayZ Open Drone bridge CLI")
    default_prof = os.environ.get(
        "DAYZ_DRONE_PROFILE", "/var/home/a/dayz-server/profiles/DayZDrone"
    )
    ap.add_argument("--profile", default=default_prof)
    sub = ap.add_subparsers(dest="cmd_name", required=True)
    sub.add_parser("list")
    p_send = sub.add_parser("send")
    p_send.add_argument("action")
    p_send.add_argument("--owner", default="")
    p_send.add_argument("--drone-id", default="")
    p_send.add_argument("--param", default="")
    p_send.add_argument("--x", type=float, default=0.0)
    p_send.add_argument("--y", type=float, default=0.0)
    p_send.add_argument("--z", type=float, default=0.0)
    p_send.add_argument("--value", type=float, default=0.0)
    p_send.add_argument("--fwd", type=float, default=0.0)
    p_send.add_argument("--strafe", type=float, default=0.0)
    p_send.add_argument("--climb", type=float, default=0.0)
    p_send.add_argument("--yaw-rate", type=float, default=0.0)
    p_send.add_argument("--no-wait", action="store_true")
    args = ap.parse_args()

    client = DroneBridgeClient(args.profile)
    if args.cmd_name == "list":
        for d in client.drones():
            print(
                f"{d.id} pilot={d.pilot} mode={d.mode} pos=({d.x:.1f},{d.y:.1f},{d.z:.1f}) "
                f"agl={d.alt_agl:.1f}m spd={d.speed:.1f} "
                f"batt={d.battery:.1f}% class={d.tier} mortars={d.mortars}/{d.mortar_max} "
                f"cam={d.cam_mode}, result={d.last_result}"
            )
        return

    res = client.send(
        args.action,
        owner=args.owner,
        drone_id=args.drone_id,
        param=args.param,
        x=args.x,
        y=args.y,
        z=args.z,
        value=args.value,
        fwd=args.fwd,
        strafe=args.strafe,
        climb=args.climb,
        yaw_rate=args.yaw_rate,
        timeout_s=0.0 if args.no_wait else 12.0,
    )

    def _default(o: Any) -> Any:
        return asdict(o) if is_dataclass(o) else str(o)

    print(json.dumps(res, ensure_ascii=False, default=_default))


if __name__ == "__main__":
    main()
