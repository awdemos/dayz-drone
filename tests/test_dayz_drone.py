from __future__ import annotations

import json
import sys
import threading
import time
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(ROOT / "sdk"))

from drone_client import DroneBridgeClient, DroneInfo  # noqa: E402
from pack_pbo import pack_pbo, read_pbo  # noqa: E402
from validate_enforce import validate_source, validate_tree  # noqa: E402


def test_pbo_pack_roundtrip_and_sha1(tmp_path: Path):
    src = tmp_path / "PBO_SRC"
    (src / "scripts" / "4_World").mkdir(parents=True)
    (src / "$PREFIX$").write_text("TestPrefix", encoding="utf-8")
    (src / "config.cpp").write_text("class CfgPatches { class Test {}; };", encoding="utf-8")
    payload = bytes(range(256)) * 3
    (src / "scripts" / "4_World" / "Data.c").write_bytes(payload)

    out = tmp_path / "Test.pbo"
    pack_pbo(src, out, "TestPrefix", {"name": "UnitTest"})
    props, files = read_pbo(out)
    assert props["prefix"] == "TestPrefix"
    assert props["name"] == "UnitTest"
    assert files["scripts\\4_World\\Data.c"] == payload
    assert "$PREFIX$" not in "".join(files.keys())

    corrupted = bytearray(out.read_bytes())
    corrupted[40] ^= 0xFF
    out.write_bytes(bytes(corrupted))
    with pytest.raises(ValueError, match="SHA-1"):
        read_pbo(out)


def test_enforce_validator_catches_traps():
    bad = (
        "class Foo {\n"
        "    int x = a % b;\n"
        "    EntityAI owned = null;\n"
        "    void Bar() {\n"
        '        string s = "unterminated;\n'
    )
    codes = {i.code for i in validate_source(bad, "bad.c")}
    assert "MODULO_OP" in codes
    assert "RESERVED_OWNED" in codes
    assert "UNCLOSED_STR" in codes
    assert "UNCLOSED_BRACKET" in codes

    clean = (
        'class Bar {\n    void Run() {\n        string s = "10%";\n        int a = 5;\n    }\n}\n'
    )
    assert validate_source(clean, "ok.c") == []


def test_repo_enforce_sources_and_config_clean():
    issues = validate_tree(ROOT / "mod" / "DayZOpenDrone")
    assert issues == [], [f"{i.file}:{i.line} {i.code} {i.message}" for i in issues]

    cfg = (ROOT / "mod" / "DayZOpenDrone" / "config.cpp").read_text(encoding="utf-8")
    assert cfg.count("{") == cfg.count("}")
    for cls in ("OD_Drone", "OD_DroneKit", "OD_DroneController"):
        assert f"class {cls} :" in cfg
    for model in (
        "dz\\gear\\containers\\Protector_Case.p3d",
        "dz\\gear\\radio\\unitra_wilga.p3d",
    ):
        assert model in cfg


def test_sdk_bridge_command_ack_and_state_parse(tmp_path: Path):
    profile = tmp_path / "DayZDrone"
    profile.mkdir()
    stop = threading.Event()

    def fake_server():
        seen = 0
        while not stop.is_set():
            cmd_p = profile / "drone_cmd.json"
            if cmd_p.exists():
                try:
                    cmd = json.loads(cmd_p.read_text())
                except json.JSONDecodeError:
                    time.sleep(0.01)
                    continue
                if cmd["seq"] != seen:
                    seen = cmd["seq"]
                    st = {
                        "count": 1,
                        "bridgeSeq": seen,
                        "ids": ["odrone_1"],
                        "pilots": [cmd["owner"] or "ai:scout"],
                        "modes": ["hover" if cmd["action"] != "deploy_ai" else "takeoff"],
                        "x": [cmd["x"] or 10640.0],
                        "y": [12.0],
                        "z": [cmd["z"] or 2420.0],
                        "altAgl": [8.0],
                        "yaw": [45.0],
                        "battery": [99.5],
                        "speed": [3.2],
                        "lastResult": f"handled {cmd['action']}",
                    }
                    tmp = profile / "state.tmp"
                    tmp.write_text(json.dumps(st))
                    tmp.replace(profile / "drone_state.json")
            time.sleep(0.02)

    t = threading.Thread(target=fake_server, daemon=True)
    t.start()
    try:
        client = DroneBridgeClient(str(profile))
        r = client.deploy_ai("ai:scout", 10650.0, 2430.0, 10.0)
        assert r["ok"] is True
        drones = client.drones()
        assert len(drones) == 1 and isinstance(drones[0], DroneInfo)
        assert drones[0].pilot == "ai:scout" and drones[0].position == (10650.0, 12.0, 2430.0)
        r2 = client.move("odrone_1", fwd=1.0, duration_s=2.5)
        assert r2["ok"] is True
    finally:
        stop.set()
        t.join(timeout=2)


def test_no_em_dash_in_project_files():
    for rel in ("README.md", "LICENSE", "types.xml", "pyproject.toml"):
        p = ROOT / rel
        if p.exists():
            assert "\u2014" not in p.read_text(encoding="utf-8"), rel
    for folder in ("mod", "tools", "sdk"):
        for p in (ROOT / folder).rglob("*"):
            if p.is_file() and p.suffix in (".c", ".cpp", ".py"):
                assert "\u2014" not in p.read_text(encoding="utf-8"), str(p)


def test_validator_flags_ref_rules_correctly():
    missing = "class T {\n    TextWidget w;\n    static Thing s;\n}\n"
    codes = {i.code for i in validate_source(missing, "missing.c")}
    assert "MISSING_REF" in codes
    bad_entity = "class T {\n    ref EntityAI e;\n}\n"
    assert "BAD_STRONG_REF_ENTITY" in {i.code for i in validate_source(bad_entity, "badref.c")}
    good = "class T {\n    EntityAI e;\n    ref TextWidget w;\n    vector v;\n}\n"
    codes_ok = {i.code for i in validate_source(good, "okref.c")}
    assert "MISSING_REF" not in codes_ok and "BAD_STRONG_REF_ENTITY" not in codes_ok


def test_cli_send_prints_json_with_drone_info_state(tmp_path, monkeypatch, capsys):
    import json

    from sdk import drone_client
    from sdk.drone_client import DroneBridgeClient, DroneInfo

    monkeypatch.setattr(
        DroneBridgeClient,
        "send",
        lambda self, action, **kwargs: {
            "ok": True,
            "seq": 42,
            "state": [DroneInfo("odrone_1", "ai:t", "hover", 1, 2, 3, 4, 0, 99, 0, "ok")],
        },
    )
    monkeypatch.setattr(
        "sys.argv",
        ["drone_client.py", "--profile", str(tmp_path), "send", "land", "--drone-id", "odrone_1"],
    )
    drone_client.main()
    data = json.loads(capsys.readouterr().out)
    assert data["ok"] is True
    assert data["state"][0]["id"] == "odrone_1"


def test_parse_state_reads_tier_mortar_and_camera_fields():
    from sdk.drone_client import DroneBridgeClient

    raw = {
        "ids": ["odrone_9"],
        "pilots": ["ai:by"],
        "modes": ["hover"],
        "classes": ["babayaga"],
        "camModes": ["thermal"],
        "mortars": [7],
        "mortarMax": [8],
    }
    drones = DroneBridgeClient.parse_state(raw)
    assert drones[0].tier == "babayaga"
    assert drones[0].cam_mode == "thermal"
    assert drones[0].mortars == 7
    assert drones[0].mortar_max == 8


def test_pilot_gear_and_battery_sdk(tmp_path, monkeypatch):
    import json

    from sdk.drone_client import DroneBridgeClient

    (tmp_path / "pilot_gear.json").write_text(
        json.dumps(
            {
                "serverTimeMs": 1.0,
                "players": [
                    {
                        "plainId": "123",
                        "headsetWorn": True,
                        "headsetBattPct": 97.0,
                        "ctrlBattPct": 98.0,
                    }
                ],
            }
        )
    )
    client = DroneBridgeClient(str(tmp_path), max_state_age_s=0)
    gear = client.pilot_gear()
    assert gear[0]["headsetWorn"] is True
    assert gear[0]["headsetBattPct"] < gear[0]["ctrlBattPct"]

    seen = {}
    monkeypatch.setattr(
        client, "send", lambda action, **kw: seen.update(action=action, **kw) or {"ok": True}
    )
    client.set_battery("headset", 0, "123")
    assert seen["action"] == "set_battery" and seen["param"] == "headset" and seen["value"] == 0
    client.give_gear("123")
    assert seen["action"] == "give_gear" and seen["owner"] == "123"


def test_complex_formula_and_chain_flagged():
    from tools.validate_enforce import validate_source

    bad = (
        "class X { override bool Serialize(Serializer ctx) { return "
        + " && ".join(f"ctx.Write(a{i})" for i in range(12))
        + "; } }"
    )
    codes = [i.code for i in validate_source(bad, "test.c")]
    assert "COMPLEX_FORMULA" in codes

    good_lines = "\n".join(f"if (!ctx.Write(a{i})) return false;" for i in range(19))
    good = "class X { bool F() {\n" + good_lines + "\nreturn true; } }"
    assert "COMPLEX_FORMULA" not in [i.code for i in validate_source(good, "test.c")]


def test_dup_local_var_flagged():
    from tools.validate_enforce import validate_source

    src = (
        "class A {\n    void F()\n    {\n"
        "        float x = 1.0;\n        vector x = Vector(0, 0, 0);\n    }\n}\n"
    )
    codes = [i.code for i in validate_source(src, "a.c")]
    assert "DUP_LOCAL" in codes
