class ODDroneManager
{
    protected static ref ODDroneManager s_Instance;
    protected ref array<ref ODDroneFlight> m_Drones = new array<ref ODDroneFlight>();
    protected ref ODConfigData m_Cfg;
    protected ref Timer m_TickTimer;
    protected ref Timer m_CmdTimer;
    protected ref Timer m_StateTimer;
    protected bool m_Initialized = false;
    protected int m_NextDroneNum = 1;
    protected int m_LastBridgeSeq = 0;
    protected int m_TickCount = 0;
    protected float m_LastTickMs = 0.0;
    protected string m_LastBridgeResult = "idle";

    static ODDroneManager GetInstance()
    {
        if (!s_Instance)
            s_Instance = new ODDroneManager();
        return s_Instance;
    }

    void InitServer()
    {
        if (!GetGame().IsServer() || m_Initialized)
            return;
        m_Initialized = true;
        MakeDirectory(ODConfigData.ConfigDir());
        m_Cfg = ODConfigData.LoadOrCreate();

        DayZGame dz = DayZGame.Cast(GetGame());
        if (dz)
            dz.Event_OnRPC.Insert(ODRpcBridge.OnServerRpc);

        if (!m_TickTimer)
            m_TickTimer = new Timer(CALL_CATEGORY_SYSTEM);
        m_TickTimer.Run(0.1, this, "TickFlight", null, true);

        if (!m_CmdTimer)
            m_CmdTimer = new Timer(CALL_CATEGORY_SYSTEM);
        m_CmdTimer.Run(0.5, this, "ReadBridgeCommand", null, true);

        if (!m_StateTimer)
            m_StateTimer = new Timer(CALL_CATEGORY_SYSTEM);
        m_StateTimer.Run(m_Cfg.exportIntervalSec, this, "ExportState", null, true);

        m_LastTickMs = GetGame().GetTime();
        ExportState();
        Print("[DayZOpenDrone] Server drone manager started (0.1s flight tick, bridge at $profile:DayZDrone/)");
    }

    ODConfigData Cfg()
    {
        return m_Cfg;
    }

    ODDroneFlight FindDroneById(string id)
    {
        for (int i = 0; i < m_Drones.Count(); i++)
        {
            ODDroneFlight d = m_Drones.Get(i);
            if (d && d.id == id)
                return d;
        }
        return null;
    }

    ODDroneFlight FindDroneForOwner(string ownerTag)
    {
        for (int i = 0; i < m_Drones.Count(); i++)
        {
            ODDroneFlight d = m_Drones.Get(i);
            if (d && d.pilotId == ownerTag && d.mode != "landed")
                return d;
        }
        return null;
    }

    ODDroneFlight ResolveTargetDrone(string droneId, string ownerTag)
    {
        if (droneId != "")
            return FindDroneById(droneId);
        return FindDroneForOwner(ownerTag);
    }

    ODDroneFlight LaunchDrone(vector pos, string pilotId, string pilotName, string initialMode, bool isHumanPilot)
    {
        string droneId = "odrone_" + m_NextDroneNum.ToString();
        m_NextDroneNum = m_NextDroneNum + 1;

        float sy = GetGame().SurfaceY(pos[0], pos[2]);
        vector sp = Vector(pos[0], sy + 1.2, pos[2]);
        EntityAI ent = EntityAI.Cast(GetGame().CreateObject("OD_Drone", sp, false, true));
        if (!ent)
        {
            Print("[DayZOpenDrone] ERROR: CreateObject OD_Drone failed");
            return null;
        }
        ent.SetPosition(sp);
        ent.SetDirection(Vector(0, 0, 1));

        ODDroneFlight d = new ODDroneFlight();
        d.Init(droneId, pilotId, pilotName, sp);
        d.entity = ent;
        d.isHumanPilot = isHumanPilot;
        d.targetAltAgl = 8.0;
        d.mode = initialMode;
        d.lastResult = "launched drone " + droneId;
        m_Drones.Insert(d);
        Print("[DayZOpenDrone] Launched " + droneId + " for " + pilotName + " at " + sp.ToString());
        return d;
    }

    PlayerBase FindHumanByPlainId(string plainId)
    {
        array<Man> players = new array<Man>();
        GetGame().GetPlayers(players);
        for (int i = 0; i < players.Count(); i++)
        {
            PlayerBase pb = PlayerBase.Cast(players.Get(i));
            if (pb && pb.GetIdentity() && pb.GetIdentity().GetPlainId() == plainId)
                return pb;
        }
        return null;
    }

    ODDroneFlight LaunchForPlayer(PlayerBase pb)
    {
        if (!pb)
            return null;
        vector pos = pb.GetPosition();
        vector dir = pb.GetDirection();
        vector spawnPos = Vector(pos[0] + dir[0] * 3.0, pos[1] + 1.5, pos[2] + dir[2] * 3.0);
        ODDroneFlight existing = FindDroneForOwner(pb.GetIdentity().GetPlainId());
        if (existing)
        {
            existing.mode = "hover";
            existing.despawnOnLand = false;
            existing.lastResult = "already flying; hovering";
            return existing;
        }
        return LaunchDrone(spawnPos, pb.GetIdentity().GetPlainId(), pb.GetIdentity().GetPlainName(), "takeoff", true);
    }

    void HandleControlRpc(PlayerIdentity sender, ParamsReadContext ctx)
    {
        if (!GetGame().IsServer() || !sender)
            return;
        PlayerBase pb = PlayerBase.Cast(sender.GetPlayer());
        if (!pb)
            return;
        ODInputParam inP = new ODInputParam();
        if (!ctx.Read(inP))
            return;

        if (inP.action != "")
        {
            ApplyPilotAction(pb, inP.action, inP.param);
            return;
        }

        string pid = pb.GetIdentity().GetPlainId();
        ODDroneFlight d = FindDroneForOwner(pid);
        if (!d)
            return;
        ApplyManualAxes(d, inP.fwd, inP.strafe, inP.climb, inP.yawRate, 0.35);
    }

    void ApplyManualAxes(ODDroneFlight d, float fwd, float strafe, float climb, float yawRate, float holdSec)
    {
        if (!d)
            return;
        d.cmdFwd = ODMath.ClampFloat(fwd, -1.0, 1.0);
        d.cmdStrafe = ODMath.ClampFloat(strafe, -1.0, 1.0);
        d.cmdClimb = ODMath.ClampFloat(climb, -1.0, 1.0);
        d.cmdYawRate = ODMath.ClampFloat(yawRate, -1.0, 1.0);
        d.manualUntilMs = GetGame().GetTime() + (holdSec * 1000.0);
        if (d.mode == "hover" || d.mode == "fly")
            d.mode = "fly";
    }

    void ApplyPilotAction(PlayerBase pb, string action, string param)
    {
        string pid = pb.GetIdentity().GetPlainId();
        if (action == "toggle_deploy")
        {
            ODDroneFlight ex = FindDroneForOwner(pid);
            if (!ex)
            {
                for (int i = 0; i < m_Drones.Count(); i++)
                {
                    ODDroneFlight landed = m_Drones.Get(i);
                    if (landed && landed.pilotId == pid && landed.mode == "landed")
                    {
                        landed.despawnOnLand = false;
                        landed.targetAltAgl = 8.0;
                        landed.mode = "takeoff";
                        landed.landedAtMs = 0.0;
                        landed.lastResult = "relaunching to 8m AGL";
                        return;
                    }
                }
                LaunchForPlayer(pb);
                return;
            }
            ex.mode = "land";
            ex.despawnOnLand = true;
            ex.lastResult = "recalling drone to land";
            return;
        }
        if (action == "deploy")
        {
            LaunchForPlayer(pb);
            return;
        }
        if (action == "give_controller")
        {
            GiveControllerToPlayer(pb);
            return;
        }
        ODDroneFlight d = FindDroneForOwner(pid);
        if (!d)
            return;
        ApplyModeAction(d, action, param);
    }

    void ApplyModeAction(ODDroneFlight d, string action, string param)
    {
        if (!d)
            return;
        if (action == "takeoff")
        {
            if (d.mode == "landed")
            {
                vector p = d.entity.GetPosition();
                d.launchPos = Vector(p[0], GetGame().SurfaceY(p[0], p[2]), p[2]);
            }
            d.despawnOnLand = false;
            d.targetAltAgl = 8.0;
            d.mode = "takeoff";
            d.lastResult = "taking off to 8m AGL";
        }
        else if (action == "hover")
        {
            d.cmdFwd = 0.0;
            d.cmdStrafe = 0.0;
            d.cmdClimb = 0.0;
            vector pos = d.entity.GetPosition();
            float curAlt = pos[1] - GetGame().SurfaceY(pos[0], pos[2]);
            d.targetAltAgl = ODMath.ClampFloat(curAlt, m_Cfg.minAltAgl, m_Cfg.maxAltAgl);
            d.mode = "hover";
            d.lastResult = "holding hover";
        }
        else if (action == "land")
        {
            d.despawnOnLand = false;
            d.mode = "land";
            d.lastResult = "landing";
        }
        else if (action == "rtl" || action == "return")
        {
            d.despawnOnLand = false;
            d.mode = "rtl";
            d.lastResult = "returning to launch point";
        }
        else if (action == "follow")
        {
            d.despawnOnLand = false;
            d.mode = "follow";
            d.lastResult = "following owner";
        }
        else if (action == "goto")
        {
            if (param != "")
            {
                array<string> parts = new array<string>();
                param.Split(",", parts);
                if (parts.Count() >= 3)
                    d.targetPos = Vector(parts[0].ToFloat(), parts[1].ToFloat(), parts[2].ToFloat());
            }
            d.mode = "goto";
            d.lastResult = "flying to target waypoint";
        }
        else if (action == "cycle_mode")
        {
            if (d.mode == "follow")
            {
                ApplyModeAction(d, "rtl", "");
            }
            else if (d.mode == "rtl")
            {
                ApplyModeAction(d, "hover", "");
            }
            else
            {
                ApplyModeAction(d, "follow", "");
            }
        }
        else if (action == "drop_payload")
        {
            DropPayload(d, param);
        }
        else if (action == "load_payload")
        {
            d.payload = param;
            d.lastResult = "payload loaded: " + param;
        }
    }

    void DropPayload(ODDroneFlight d, string requestedType)
    {
        string itemType = requestedType;
        if (itemType == "")
            itemType = d.payload;
        if (itemType == "")
            itemType = "Pear";

        vector p = d.entity.GetPosition();
        float gx = p[0];
        float gz = p[2];
        float gy = GetGame().SurfaceY(gx, gz);
        Object gift = GetGame().CreateObject(itemType, Vector(gx, gy + 0.4, gz), false, true);
        if (gift)
        {
            d.payload = "";
            d.lastResult = "dropped payload on ground: " + itemType;
            Print("[DayZOpenDrone] Drone " + d.id + " dropped payload " + itemType + " at " + Vector(gx, gy, gz).ToString());
        }
        else
        {
            d.lastResult = "payload drop failed for class: " + itemType;
        }
    }

    void GiveControllerToPlayer(PlayerBase pb)
    {
        if (!pb)
            return;
        EntityAI curHands = pb.GetHumanInventory().GetEntityInHands();
        if (curHands)
        {
            vector dropPos = pb.GetPosition();
            Object spare = GetGame().CreateObject(curHands.GetType(), Vector(dropPos[0] + 0.6, dropPos[1] + 0.3, dropPos[2] + 0.6), false, true);
            if (spare)
                GetGame().ObjectDelete(curHands);
        }
        vector pos = pb.GetPosition();
        EntityAI kit = EntityAI.Cast(GetGame().CreateObject("OD_DroneController", Vector(pos[0], pos[1] + 0.5, pos[2]), false, true));
        bool inHands = false;
        if (kit)
        {
            pb.ServerTakeEntityToHands(kit);
            EntityAI afterHands = pb.GetHumanInventory().GetEntityInHands();
            inHands = afterHands == kit;
        }
        Print("[DayZOpenDrone] Gave OD_DroneController to " + pb.GetIdentity().GetPlainName() + " inHands=" + inHands.ToString());
    }

    void TickFlight()
    {
        if (!m_Initialized)
            return;
        m_TickCount++;
        float nowMs = GetGame().GetTime();
        float dt = (nowMs - m_LastTickMs) * 0.001;
        m_LastTickMs = nowMs;
        dt = ODMath.ClampFloat(dt, 0.02, 0.5);

        for (int i = m_Drones.Count() - 1; i >= 0; i--)
        {
            ODDroneFlight d = m_Drones.Get(i);
            if (!d || !d.entity)
            {
                m_Drones.Remove(i);
                continue;
            }

            StepDrone(d, dt, nowMs);
            if (d.despawnOnLand && d.mode == "landed" && d.landedAtMs > 0.0 && nowMs - d.landedAtMs > 2500.0)
            {
                GetGame().ObjectDelete(d.entity);
                m_Drones.Remove(i);
                continue;
            }

            if (ODMath.ModInt(m_TickCount + i, 2) == 0)
                SendPilotStatus(d);
        }
    }

    void StepDrone(ODDroneFlight d, float dt, float nowMs)
    {
        vector pos = d.entity.GetPosition();
        float sy = GetGame().SurfaceY(pos[0], pos[2]);
        float curAlt = pos[1] - sy;
        float maxSpd = m_Cfg.maxSpeedMs;
        float maxClimb = m_Cfg.maxClimbMs;

        if (d.mode == "landed")
        {
            d.vx = 0.0;
            d.vy = 0.0;
            d.vz = 0.0;
            d.speedMs = 0.0;
            return;
        }

        if (d.mode == "fly" && nowMs > d.manualUntilMs)
        {
            d.cmdFwd = 0.0;
            d.cmdStrafe = 0.0;
            d.cmdClimb = 0.0;
            vector hpos = d.entity.GetPosition();
            d.targetAltAgl = ODMath.ClampFloat(hpos[1] - GetGame().SurfaceY(hpos[0], hpos[2]), m_Cfg.minAltAgl, m_Cfg.maxAltAgl);
            d.mode = "hover";
        }

        float desVx = 0.0;
        float desVy = 0.0;
        float desVz = 0.0;

        if (d.mode == "fly")
        {
            float sinY = ODMath.SinDeg(d.yaw);
            float cosY = ODMath.CosDeg(d.yaw);
            desVx = (d.cmdFwd * sinY + d.cmdStrafe * cosY) * maxSpd;
            desVz = (d.cmdFwd * cosY - d.cmdStrafe * sinY) * maxSpd;
            desVy = d.cmdClimb * maxClimb;
        }
        else if (d.mode == "takeoff" || d.mode == "hover")
        {
            float targetAlt = d.targetAltAgl;
            if (d.mode == "takeoff")
                targetAlt = d.targetAltAgl;
            desVy = ODMath.ClampFloat((targetAlt - curAlt) * 1.8, -maxClimb, maxClimb);
            if (d.mode == "takeoff" && Math.AbsFloat(curAlt - targetAlt) < 0.4)
            {
                d.mode = "hover";
                d.lastResult = "hovering at cruise altitude";
            }
            d.vx = d.vx * m_Cfg.hoverDampFactor;
            d.vz = d.vz * m_Cfg.hoverDampFactor;
        }
        else if (d.mode == "goto")
        {
            float dx = d.targetPos[0] - pos[0];
            float dz = d.targetPos[2] - pos[2];
            float dist = Math.Sqrt(dx * dx + dz * dz);
            if (dist > 0.2)
            {
                float spd = Math.Min(maxSpd, dist * 1.4);
                desVx = (dx / dist) * spd;
                desVz = (dz / dist) * spd;
            }
            float ty = d.targetPos[1];
            desVy = ODMath.ClampFloat((ty - pos[1]) * 1.2, -maxClimb, maxClimb);
            if (dist < 2.0 && Math.AbsFloat(ty - pos[1]) < 1.5)
            {
                d.mode = "hover";
                d.targetAltAgl = ODMath.ClampFloat(pos[1] - sy, m_Cfg.minAltAgl, m_Cfg.maxAltAgl);
                d.lastResult = "arrived at waypoint; hovering";
            }
        }
        else if (d.mode == "follow")
        {
            PlayerBase pb = FindHumanByPlainId(d.pilotId);
            vector ownerPos = d.launchPos;
            if (pb)
                ownerPos = pb.GetPosition();
            else if (d.targetPos[0] != 0.0 || d.targetPos[2] != 0.0)
                ownerPos = d.targetPos;

            float hoverX = ownerPos[0] + 3.0;
            float hoverZ = ownerPos[2] + 3.0;
            float hoverY = Math.Max(ownerPos[1] + 4.0, GetGame().SurfaceY(hoverX, hoverZ) + 5.0);
            float dx2 = hoverX - pos[0];
            float dz2 = hoverZ - pos[2];
            desVx = ODMath.ClampFloat(dx2 * 1.6, -maxSpd, maxSpd);
            desVz = ODMath.ClampFloat(dz2 * 1.6, -maxSpd, maxSpd);
            desVy = ODMath.ClampFloat((hoverY - pos[1]) * 1.5, -maxClimb, maxClimb);
        }
        else if (d.mode == "rtl")
        {
            float dx3 = d.launchPos[0] - pos[0];
            float dz3 = d.launchPos[2] - pos[2];
            float dist3 = Math.Sqrt(dx3 * dx3 + dz3 * dz3);
            if (dist3 > 0.1)
            {
                float spd3 = Math.Min(maxSpd, dist3 * 1.4);
                desVx = (dx3 / dist3) * spd3;
                desVz = (dz3 / dist3) * spd3;
            }
            float cruiseY = Math.Max(d.launchPos[1] + 8.0, sy + 6.0);
            if (dist3 < 4.0)
                cruiseY = d.launchPos[1];
            desVy = ODMath.ClampFloat((cruiseY - pos[1]) * 1.2, -maxClimb, maxClimb);
            if (dist3 < 2.5 && pos[1] - d.launchPos[1] < 2.5)
            {
                d.mode = "land";
                d.lastResult = "returned to launch; landing";
            }
        }
        else if (d.mode == "land")
        {
            desVy = -maxClimb * 0.55;
            d.vx = d.vx * 0.7;
            d.vz = d.vz * 0.7;
            if (pos[1] - sy <= 0.55)
            {
                d.mode = "landed";
                d.landedAtMs = nowMs;
                d.vx = 0.0;
                d.vz = 0.0;
                d.speedMs = 0.0;
                d.lastResult = "landed safely";
                vector lp = Vector(pos[0], sy + 0.25, pos[2]);
                d.entity.SetPosition(lp);
                if (!d.despawnOnLand)
                    d.lastResult = "landed safely; press R to relaunch";
                return;
            }
        }

        if (d.mode != "land")
        {
            d.vx = d.vx + (desVx - d.vx) * 0.35;
            d.vz = d.vz + (desVz - d.vz) * 0.35;
            d.vy = d.vy + (desVy - d.vy) * 0.4;
        }
        else
        {
            d.vy = desVy;
        }

        d.yaw = ODMath.Wrap360(d.yaw + d.cmdYawRate * m_Cfg.maxYawDegPerSec * dt);
        d.cmdYawRate = d.cmdYawRate * 0.85;

        float nx = pos[0] + d.vx * dt;
        float nz = pos[2] + d.vz * dt;
        float ny = pos[1] + d.vy * dt;
        float nsy = GetGame().SurfaceY(nx, nz);
        float minY = nsy + m_Cfg.minAltAgl;
        if (d.mode == "land" || d.mode == "landed")
            minY = nsy + 0.2;
        float maxY = nsy + m_Cfg.maxAltAgl;
        ny = ODMath.ClampFloat(ny, minY, maxY);

        vector nextPos = Vector(nx, ny, nz);
        if (d.mode == "hover" || d.mode == "fly")
        {
            if (d.cmdClimb != 0.0 || d.mode == "hover")
                d.targetAltAgl = ODMath.ClampFloat(ny - nsy, m_Cfg.minAltAgl, m_Cfg.maxAltAgl);
        }

        d.entity.SetPosition(nextPos);
        d.entity.SetDirection(Vector(ODMath.SinDeg(d.yaw), 0.0, ODMath.CosDeg(d.yaw)));
        d.speedMs = Math.Sqrt(d.vx * d.vx + d.vz * d.vz);

        float drain = m_Cfg.batteryDrainPctPerMin * (dt / 60.0);
        d.battery = ODMath.ClampFloat(d.battery - drain, 0.0, 100.0);
        if (d.battery <= 0.01 && d.mode != "land" && d.mode != "landed")
        {
            d.mode = "land";
            d.despawnOnLand = false;
            d.lastResult = "battery empty; forced landing";
        }

        if (d.pilotId != "" && m_Cfg.controlRangeMeters > 10.0 && d.isHumanPilot)
        {
            PlayerBase ownerPb = FindHumanByPlainId(d.pilotId);
            if (ownerPb && ODMath.Dist2D(ownerPb.GetPosition(), nextPos) > m_Cfg.controlRangeMeters)
            {
                if (d.mode != "rtl" && d.mode != "land")
                {
                    ApplyModeAction(d, "hover", "");
                    d.lastResult = "owner out of range; holding hover";
                }
            }
        }
    }

    void SendPilotStatus(ODDroneFlight d)
    {
        if (!d || !d.entity)
            return;
        PlayerBase pb = FindHumanByPlainId(d.pilotId);
        if (!pb || !pb.GetIdentity())
            return;
        vector p = d.entity.GetPosition();
        float sy = GetGame().SurfaceY(p[0], p[2]);

        ODStatusParam st = new ODStatusParam();
        st.x = p[0];
        st.y = p[1];
        st.z = p[2];
        st.yaw = d.yaw;
        st.battery = d.battery;
        st.altAgl = p[1] - sy;
        st.speed = d.speedMs;
        st.droneId = d.id;
        st.mode = d.mode;
        GetGame().RPCSingleParam(pb, OD_RPC_STATUS, st, false, pb.GetIdentity());
    }

    void ReadBridgeCommand()
    {
        if (!m_Initialized || !m_Cfg.bridgeEnabled)
            return;
        string path = ODConfigData.ConfigDir() + "/drone_cmd.json";
        if (!FileExist(path))
            return;
        ODBridgeCommand cmd = new ODBridgeCommand();
        JsonFileLoader<ODBridgeCommand>.JsonLoadFile(path, cmd);
        if (cmd.seq == m_LastBridgeSeq)
            return;
        m_LastBridgeSeq = cmd.seq;

        if (cmd.action == "deploy_ai")
        {
            float ax = cmd.x;
            float az = cmd.z;
            if (ax == 0.0 && az == 0.0)
            {
                vector sp = Vector(10640.0, 0.0, 2420.0);
                ax = sp[0];
                az = sp[2];
            }
            string owner = cmd.owner;
            if (owner == "")
                owner = "ai:drone";
            string mode = "takeoff";
            ODDroneFlight d = LaunchDrone(Vector(ax, 0.0, az), owner, owner, mode, false);
            if (d)
            {
                if (cmd.value > 0.0)
                    d.targetAltAgl = ODMath.ClampFloat(cmd.value, m_Cfg.minAltAgl, m_Cfg.maxAltAgl);
                if (cmd.y > 1.0)
                {
                    float yGround = GetGame().SurfaceY(ax, az);
                    d.entity.SetPosition(Vector(ax, yGround + cmd.y, az));
                }
                m_LastBridgeResult = "deployed AI drone " + d.id;
            }
            else
            {
                m_LastBridgeResult = "deploy_ai failed";
            }
        }
        else if (cmd.action == "give_controller")
        {
            PlayerBase gp = FindHumanByPlainId(cmd.owner);
            if (gp)
            {
                GiveControllerToPlayer(gp);
                m_LastBridgeResult = "gave controller to " + gp.GetIdentity().GetPlainName();
            }
            else
            {
                m_LastBridgeResult = "player not found for give_controller";
            }
        }
        else
        {
            ODDroneFlight target = ResolveTargetDrone(cmd.droneId, cmd.owner);
            if (!target)
            {
                m_LastBridgeResult = "no matching drone for command " + cmd.action;
            }
            else
            {
                if (cmd.action == "move")
                {
                    float dur = cmd.value;
                    if (dur <= 0.0)
                        dur = 3.0;
                    dur = ODMath.ClampFloat(dur, 0.5, m_Cfg.maxManualDurationSec);
                    ApplyManualAxes(target, cmd.fwd, cmd.strafe, cmd.climb, cmd.yawRate, dur);
                    m_LastBridgeResult = "manual move started";
                }
                else if (cmd.action == "goto")
                {
                    float gy = cmd.y;
                    if (gy <= 0.5)
                        gy = GetGame().SurfaceY(cmd.x, cmd.z) + 10.0;
                    target.targetPos = Vector(cmd.x, gy, cmd.z);
                    target.mode = "goto";
                    m_LastBridgeResult = "goto waypoint set";
                }
                else if (cmd.action == "load_payload")
                {
                    ApplyModeAction(target, "load_payload", cmd.param);
                    m_LastBridgeResult = target.lastResult;
                }
                else if (cmd.action == "drop_payload")
                {
                    DropPayload(target, cmd.param);
                    m_LastBridgeResult = target.lastResult;
                }
                else
                {
                    ApplyModeAction(target, cmd.action, cmd.param);
                    m_LastBridgeResult = target.lastResult;
                }
            }
        }
        ExportState();
    }

    void ExportState()
    {
        if (!m_Initialized)
            return;
        ODBatchDroneState batch = new ODBatchDroneState();
        for (int i = 0; i < m_Drones.Count(); i++)
        {
            ODDroneFlight d = m_Drones.Get(i);
            if (!d || !d.entity)
                continue;
            vector p = d.entity.GetPosition();
            float sy = GetGame().SurfaceY(p[0], p[2]);
            batch.ids.Insert(d.id);
            batch.pilots.Insert(d.pilotId);
            batch.modes.Insert(d.mode);
            batch.x.Insert(Math.Round(p[0] * 10.0) / 10.0);
            batch.y.Insert(Math.Round(p[1] * 10.0) / 10.0);
            batch.z.Insert(Math.Round(p[2] * 10.0) / 10.0);
            batch.altAgl.Insert(Math.Round((p[1] - sy) * 10.0) / 10.0);
            batch.yaw.Insert(Math.Round(d.yaw * 10.0) / 10.0);
            batch.battery.Insert(Math.Round(d.battery * 10.0) / 10.0);
            batch.speed.Insert(Math.Round(d.speedMs * 10.0) / 10.0);
            batch.lastResult.Insert(d.lastResult);
        }
        batch.count = batch.ids.Count();
        batch.bridgeSeq = m_LastBridgeSeq;
        batch.moveTicks = m_TickCount;
        batch.serverTimeMs = GetGame().GetTime();
        JsonFileLoader<ODBatchDroneState>.JsonSaveFile(ODConfigData.ConfigDir() + "/drone_state.json", batch);
    }
}

class ODRpcBridge
{
    static void OnServerRpc(PlayerIdentity sender, Object target, int rpc_type, ParamsReadContext ctx)
    {
        if (rpc_type != OD_RPC_CONTROL)
            return;
        if (!GetGame().IsServer())
            return;
        ODDroneManager.GetInstance().HandleControlRpc(sender, ctx);
    }
}
