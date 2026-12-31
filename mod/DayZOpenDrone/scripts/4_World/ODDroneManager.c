class ODFollowBotBatch
{
    ref array<string> ids = new array<string>();
    ref array<float> posX = new array<float>();
    ref array<float> posY = new array<float>();
    ref array<float> posZ = new array<float>();
}

class ODDroneManager
{
    protected static ref ODDroneManager s_Instance;
    protected ref array<ref ODDroneFlight> m_Drones = new array<ref ODDroneFlight>();
    protected ref array<ref ODMortarDrop> m_Drops = new array<ref ODMortarDrop>();
    protected ref array<ref ODRidableMount> m_Mounts = new array<ref ODRidableMount>();
    protected int m_NextMountNum = 1;
    protected bool m_ChaseCamEnabled = false;
    protected string m_ChaseMountId = "";
    protected float m_ChaseCamYaw = 180.0;
    protected float m_LastWeatherKeepMs = 0.0;
    protected float m_CamYawOff = 0.0;
    protected float m_CamDist = 22.0;
    protected float m_CamHeight = 4.0;
    protected bool m_ClearSkyEnabled = false;
    protected float m_ClearSkyHour = 15.4;
    protected ref map<string, string> m_PilotTiers = new map<string, string>();
    protected ref map<string, string> m_AiOwnerBind = new map<string, string>();
    protected ref ODConfigData m_Cfg;
    protected ref Timer m_TickTimer;
    protected ref Timer m_CmdTimer;
    protected ref Timer m_StateTimer;
    protected bool m_Initialized = false;
    protected int m_NextDroneNum = 1;
    protected int m_LastBridgeSeq = 0;
    protected int m_TickCount = 0;
    protected float m_LastTickMs = 0.0;
    protected float m_LastBatteryMs = 0.0;
    protected float m_LastGearStatusMs = 0.0;
    protected float m_LastBlockLogMs = 0.0;
    protected string m_SpectatorPlainId = "";
    protected float m_LastNpcLogMs = 0.0;
    protected string m_SpectatorDroneId = "";
    protected string m_SpectatorTarget = "auto";
    protected float m_LastSpectatorIdleMs = 0.0;
    protected bool m_BatteryDrainEnabled = true;
    protected string m_FollowBotId = "";
    protected float m_FollowLastReadMs = 0.0;
    protected vector m_FollowCachedPos = Vector(0, 0, 0);
    protected bool m_HoldEnabled = false;
    protected string m_HoldPlainId = "";
    protected vector m_HoldPos = Vector(0, 0, 0);
    protected float m_HoldYaw = 0.0;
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
        m_TickTimer.Run(0.05, this, "TickFlight", null, true);

        if (!m_CmdTimer)
            m_CmdTimer = new Timer(CALL_CATEGORY_SYSTEM);
        m_CmdTimer.Run(0.25, this, "ReadBridgeCommand", null, true);

        if (!m_StateTimer)
            m_StateTimer = new Timer(CALL_CATEGORY_SYSTEM);
        m_StateTimer.Run(m_Cfg.exportIntervalSec, this, "ExportState", null, true);

        m_LastTickMs = GetGame().GetTime();
        m_LastBatteryMs = m_LastTickMs;
        m_LastGearStatusMs = m_LastTickMs;
        ExportState();
        Print("[DayZOpenDrone] Server drone manager started (0.05s flight tick, bridge at $profile:DayZDrone/)");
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
        ODDroneFlight active = FindDroneForOwner(ownerTag);
        if (active)
            return active;
        for (int i = m_Drones.Count() - 1; i >= 0; i--)
        {
            ODDroneFlight d = m_Drones.Get(i);
            if (d && d.pilotId == ownerTag)
                return d;
        }
        return null;
    }

    string GetSelectedTier(string ownerTag)
    {
        string tier = m_PilotTiers.Get(ownerTag);
        if (tier == "")
            return "recon";
        return tier;
    }

    void SetSelectedTier(string ownerTag, string tierIn)
    {
        if (ownerTag == "")
            return;
        m_PilotTiers.Set(ownerTag, ODDroneSpec.NormalizeTier(tierIn));
    }

    void ApplySpecToDrone(ODDroneFlight d, string tierIn)
    {
        string tier = ODDroneSpec.NormalizeTier(tierIn);
        d.tier = tier;
        d.droneClass = ODDroneSpec.ClassForTier(tier);
        d.bodyScale = ODDroneSpec.ScaleFor(tier);
        d.maxSpeedMs = ODDroneSpec.SpeedFor(tier);
        d.maxClimbMs = ODDroneSpec.ClimbFor(tier);
        d.maxYawRate = ODDroneSpec.YawFor(tier);
        d.minAltAgl = ODDroneSpec.MinAltFor(tier);
        d.maxAltAgl = ODDroneSpec.MaxAltFor(tier);
        d.controlRange = ODDroneSpec.RangeFor(tier);
        d.mortarMax = ODDroneSpec.MortarsFor(tier);
        d.mortarCount = d.mortarMax;
        d.mortarAmmo = ODDroneSpec.MortarAmmoFor(tier);
        d.rotorCount = 4;
        d.rotorRing = 1.9;
        d.bladeScale = 1.0;
        d.podScale = 0.65;
        d.riderHeight = 0.4;
        d.bodyScale = 1.5;
        if (tier == "tiny")
            d.bodyScale = 1.1;
        else if (tier == "heavy")
            d.bodyScale = 2.2;
        if (tier == "tiny")
        {
            d.rotorCount = 4;
            d.rotorRing = 1.35;
            d.bladeScale = 0.8;
            d.podScale = 0.5;
            d.riderHeight = 0.25;
        }
        else if (tier == "heavy")
        {
            d.rotorCount = 6;
            d.rotorRing = 2.7;
            d.bladeScale = 1.3;
            d.podScale = 0.85;
            d.riderHeight = 0.65;
        }
        if (tier == "babayaga")
        {
            d.bodyScale = 3.6;
            d.rotorCount = 8;
            d.rotorRing = 3.7;
            d.bladeScale = 1.35;
            d.podScale = 1.1;
            d.riderHeight = 0.42;
        }
    }

    ODDroneFlight LaunchDrone(vector pos, string pilotId, string pilotName, string initialMode, bool isHumanPilot, string tierIn = "recon")
    {
        string tier = ODDroneSpec.NormalizeTier(tierIn);
        string className = ODDroneSpec.ClassForTier(tier);
        float scale = ODDroneSpec.ScaleFor(tier);
        string droneId = "odrone_" + m_NextDroneNum.ToString();
        m_NextDroneNum = m_NextDroneNum + 1;

        float sy = GetGame().SurfaceY(pos[0], pos[2]);
        vector sp = Vector(pos[0], sy + 0.8 + (scale * 0.5), pos[2]);
        EntityAI ent = EntityAI.Cast(GetGame().CreateObject(className, sp, true, true, true));
        if (!ent)
        {
            Print("[DayZOpenDrone] ERROR: CreateObject " + className + " failed; falling back to OD_Drone");
            ent = EntityAI.Cast(GetGame().CreateObject("OD_Drone", sp, true, true, true));
        }
        if (!ent)
        {
            Print("[DayZOpenDrone] ERROR: CreateObject OD_Drone fallback failed");
            return null;
        }
        ent.SetScale(scale);
        ent.SetPosition(sp);
        ent.SetDirection(Vector(0, 0, 1));

        ODDroneFlight d = new ODDroneFlight();
        d.Init(droneId, pilotId, pilotName, sp);
        ApplySpecToDrone(d, tier);
        ent.SetScale(d.bodyScale);
        ent.SetPosition(sp);
        d.entity = ent;
        d.isHumanPilot = isHumanPilot;
        d.targetAltAgl = 8.0;
        d.mode = initialMode;
        d.lastResult = "launched " + ODDroneSpec.LabelForTier(tier) + " drone " + droneId;
        m_Drones.Insert(d);
        d.SpawnRotorVisuals();
        Print("[DayZOpenDrone] Launched " + droneId + " (" + d.droneClass + ", scale " + scale.ToString() + ", mortars " + d.mortarCount.ToString() + ") for " + pilotName + " at " + sp.ToString());
        return d;
    }

    ODDroneFlight SpawnParkedDrone(vector pos, string tierIn, float explicitY = 0.0)
    {
        string tier = ODDroneSpec.NormalizeTier(tierIn);
        string className = ODDroneSpec.ClassForTier(tier);
        float scale = ODDroneSpec.ScaleFor(tier);
        string droneId = "odrone_" + m_NextDroneNum.ToString();
        m_NextDroneNum = m_NextDroneNum + 1;

        float sy = GetGame().SurfaceY(pos[0], pos[2]);
        float spY = sy + 0.35;
        if (explicitY > 0.5)
            spY = explicitY;
        vector sp = Vector(pos[0], spY, pos[2]);
        EntityAI ent = EntityAI.Cast(GetGame().CreateObject(className, sp, true, true, true));
        if (!ent)
        {
            m_LastBridgeResult = "spawn_drone failed to create " + className;
            return null;
        }
        ent.SetScale(scale);
        ent.SetPosition(sp);
        ent.SetDirection(Vector(0, 0, 1));

        ODDroneFlight d = new ODDroneFlight();
        d.Init(droneId, "", "unclaimed", sp);
        ApplySpecToDrone(d, tier);
        ent.SetScale(d.bodyScale);
        ent.SetPosition(sp);
        d.entity = ent;
        d.isHumanPilot = false;
        d.mode = "landed";
        d.landedAtMs = 0.0;
        d.despawnOnLand = false;
        d.targetAltAgl = 8.0;
        d.lastResult = "parked on ground; unclaimed";
        m_Drones.Insert(d);
        d.SpawnRotorVisuals();
        Print("[DayZOpenDrone] Spawned parked drone " + droneId + " (" + d.droneClass + ") at " + sp.ToString());
        return d;
    }

    ODDroneFlight ClaimNearbyParked(string ownerTag, vector center, float radius)
    {
        string owner = ownerTag;
        if (owner == "")
            owner = "ai:drone";
        float r = radius;
        if (r < 2.0)
            r = 40.0;
        ODDroneFlight best = null;
        float bestDist = r;
        for (int i = 0; i < m_Drones.Count(); i++)
        {
            ODDroneFlight d = m_Drones.Get(i);
            if (!d || !d.entity || d.pilotId != "")
                continue;
            float dist = ODMath.Dist2D(d.entity.GetPosition(), center);
            if (dist <= bestDist)
            {
                bestDist = dist;
                best = d;
            }
        }
        if (!best)
        {
            m_LastBridgeResult = "no unclaimed parked drone within " + r.ToString() + "m of " + center.ToString();
            Print("[DayZOpenDrone] Claim failed for " + owner + ": " + m_LastBridgeResult);
            return null;
        }
        best.pilotId = owner;
        best.pilotName = owner;
        best.isHumanPilot = false;
        best.mode = "takeoff";
        vector bp = best.entity.GetPosition();
        float claimGnd = GetGame().SurfaceY(bp[0], bp[2]);
        float claimAbv = bp[1] - claimGnd;
        best.targetAltAgl = Math.Max(8.0, claimAbv + 5.0);
        best.despawnOnLand = false;
        best.landedAtMs = 0.0;
        best.launchPos = Vector(bp[0], GetGame().SurfaceY(bp[0], bp[2]), bp[2]);
        best.lastResult = "claimed by " + owner + " from ground; taking off";
        Print("[DayZOpenDrone] " + owner + " claimed parked drone " + best.id + " at distance " + bestDist.ToString() + "m");
        return best;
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
        return LaunchDrone(spawnPos, pb.GetIdentity().GetPlainId(), pb.GetIdentity().GetPlainName(), "takeoff", true, GetSelectedTier(pb.GetIdentity().GetPlainId()));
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

        ODDroneFlight rDrone = FindMountedDroneForRider(pb.GetIdentity().GetPlainId());
        if (rDrone)
        {
            ApplyManualAxes(rDrone, inP.fwd, inP.strafe, inP.climb, inP.yawRate, 0.35);
            return;
        }

        ODRidableMount ridden = FindMountByRider(pb.GetIdentity().GetPlainId());
        if (ridden)
        {
            ApplyMountMove(ridden, inP.fwd, inP.strafe, inP.climb, inP.yawRate, 0.35);
            return;
        }

        string blockWhy = "";
        if (!CanPilotHuman(pb, blockWhy))
        {
            ODDroneFlight bDrone = FindDroneForOwner(pb.GetIdentity().GetPlainId());
            if (bDrone)
            {
                bDrone.lastResult = "control blocked: " + blockWhy;
                SendPilotStatus(bDrone);
            }
            else
            {
                SendIdleStatusToPlayer(pb);
            }
            if (GetGame().GetTime() - m_LastBlockLogMs > 4000.0)
            {
                m_LastBlockLogMs = GetGame().GetTime();
                Print("[DayZOpenDrone] Pilot " + pb.GetIdentity().GetPlainName() + " control blocked: " + blockWhy);
            }
            return;
        }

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
        d.hoverAbsY = 0.0;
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
        if (action == "set_class")
        {
            SetSelectedTier(pid, param);
            ODDroneFlight sd = FindDroneForOwner(pid);
            if (sd)
                sd.lastResult = "next drone class: " + ODDroneSpec.LabelForTier(GetSelectedTier(pid));
            Print("[DayZOpenDrone] " + pid + " selected class " + GetSelectedTier(pid));
            return;
        }
        if (action == "cycle_class")
        {
            string cur = GetSelectedTier(pid);
            string next = "tiny";
            if (cur == "tiny")
                next = "recon";
            else if (cur == "recon")
                next = "heavy";
            else if (cur == "heavy")
                next = "babayaga";
            SetSelectedTier(pid, next);
            ODDroneFlight cd = FindDroneForOwner(pid);
            if (cd)
                cd.lastResult = "next drone class: " + ODDroneSpec.LabelForTier(next);
            Print("[DayZOpenDrone] " + pid + " cycled class to " + next);
            return;
        }
        ODDroneFlight d = FindDroneForOwner(pid);
        if (!d)
            return;
        ApplyModeAction(d, action, param);
        SendPilotStatus(d);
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
            d.targetAltAgl = ODMath.ClampFloat(curAlt, d.minAltAgl, d.maxAltAgl);
            d.mode = "hover";
            d.lastResult = "holding hover";
        }
        else if (action == "return_land")
        {
            d.despawnOnLand = false;
            if (d.targetPos[0] == 0.0 && d.targetPos[2] == 0.0)
                d.targetPos = Vector(d.launchPos[0], d.launchPos[1], d.launchPos[2]);
            d.mode = "return_land";
            d.lastResult = "returning to owner position to land";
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
            if (param == "mortars")
            {
                d.mortarCount = d.mortarMax;
                d.lastResult = "mortar rack refilled: " + d.mortarCount.ToString() + " rounds";
            }
            else
            {
                d.payload = param;
                d.lastResult = "payload loaded: " + param;
            }
        }
        else if (action == "drop_mortar")
        {
            DropMortar(d);
        }
        else if (action == "set_camera")
        {
            string cm = param;
            cm.ToLower();
            if (cm == "night" || cm == "nv")
                d.camMode = "night";
            else if (cm == "thermal" || cm == "flir" || cm == "heat")
                d.camMode = "thermal";
            else
                d.camMode = "day";
            d.lastResult = "camera pod set to " + d.camMode;
        }
        else if (action == "cycle_camera")
        {
            d.camMode = ODDroneSpec.NextCameraMode(d.camMode);
            d.lastResult = "camera pod switched to " + d.camMode;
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

    void DropMortar(ODDroneFlight d)
    {
        if (!d || !d.entity)
            return;
        if (d.mortarCount <= 0)
        {
            d.lastResult = "no mortar rounds remaining on board";
            return;
        }
        vector p = d.entity.GetPosition();
        vector startPos = Vector(p[0], p[1] - 0.6 - (d.bodyScale * 0.2), p[2]);
        EntityAI vis = EntityAI.Cast(GetGame().CreateObject("OD_MortarRound", startPos, false, true));
        d.mortarCount = d.mortarCount - 1;
        if (vis)
        {
            vis.SetScale(2.4);
            ODMortarDrop drop = new ODMortarDrop();
            drop.visual = vis;
            drop.sourceEntity = d.entity;
            drop.pos = startPos;
            drop.vel = Vector(d.vx, -5.0, d.vz);
            drop.ammoType = d.mortarAmmo;
            m_Drops.Insert(drop);
            d.lastResult = "mortar round away (" + d.mortarCount.ToString() + " left)";
            Print("[DayZOpenDrone] Drone " + d.id + " (" + d.tier + ") released mortar round at " + startPos.ToString() + ", remaining " + d.mortarCount.ToString());
        }
        else
        {
            d.lastResult = "mortar spawn failed";
        }
    }

    void StepDrops(float dt)
    {
        int n = m_Drops.Count();
        for (int i = n - 1; i >= 0; i--)
        {
            ODMortarDrop b = m_Drops.Get(i);
            if (!b || !b.visual)
            {
                m_Drops.Remove(i);
                continue;
            }
            bool detonated = false;
            int steps = 4;
            float h = dt / steps;
            for (int k = 0; k < steps; k++)
            {
                b.ageSec = b.ageSec + h;
                float vy = Math.Max(b.vel[1] - (9.81 * h), -75.0);
                b.vel = Vector(b.vel[0], vy, b.vel[2]);
                vector next = Vector(b.pos[0] + (b.vel[0] * h), b.pos[1] + (b.vel[1] * h), b.pos[2] + (b.vel[2] * h));
                float gy = GetGame().SurfaceY(next[0], next[2]);
                if (next[1] <= gy + 0.25)
                {
                    vector cp = Vector(next[0], gy + 0.3, next[2]);
                    if (b.sourceEntity)
                        DamageSystem.ExplosionDamage(b.sourceEntity, null, b.ammoType, cp, DamageType.EXPLOSION);
                    Print("[DayZOpenDrone] Mortar impact explosion at " + cp.ToString() + " ammo=" + b.ammoType);
                    detonated = true;
                    break;
                }
                b.pos = next;
            }
            if (detonated || b.ageSec > 35.0)
            {
                GetGame().ObjectDelete(b.visual);
                m_Drops.Remove(i);
                continue;
            }
            b.visual.SetPosition(b.pos);
            b.visual.SetDirection(b.vel);
        }
    }

    EntityAI FindAttachedBattery(EntityAI item)
    {
        if (!item || !item.GetInventory())
            return null;
        return item.GetInventory().FindAttachment(InventorySlots.GetSlotIdFromString("BatteryD"));
    }

    float BatteryPctOf(EntityAI item)
    {
        EntityAI batt = FindAttachedBattery(item);
        if (!batt || !batt.GetCompEM())
            return -1.0;
        return batt.GetCompEM().GetEnergy0To1() * 100.0;
    }

    void DrainBatteryOfItem(EntityAI item, float lifeSec, float elapsedSec)
    {
        if (!m_Cfg.gearBatteryDrainEnabled || lifeSec <= 1.0)
            return;
        EntityAI batt = FindAttachedBattery(item);
        if (!batt || !batt.GetCompEM())
            return;
        float maxE = batt.GetCompEM().GetEnergyMax();
        if (maxE <= 0.0 || batt.GetCompEM().GetEnergy() <= 0.0)
            return;
        batt.GetCompEM().ConsumeEnergy(maxE * (elapsedSec / lifeSec));
    }

    EntityAI FindWornHeadset(PlayerBase pb)
    {
        if (!pb || !pb.GetInventory())
            return null;
        return pb.GetInventory().FindAttachment(InventorySlots.GetSlotIdFromString(OD_HEADSET_SLOT));
    }

    EntityAI FindControllerOnPlayer(PlayerBase pb)
    {
        if (!pb || !pb.GetInventory())
            return null;
        EntityAI hands = pb.GetHumanInventory().GetEntityInHands();
        if (hands && hands.GetType() == "OD_DroneController")
            return hands;
        array<EntityAI> items = new array<EntityAI>();
        pb.GetInventory().EnumerateInventory(InventoryTraversalType.PREORDER, items);
        for (int i = 0; i < items.Count(); i++)
        {
            EntityAI it = items.Get(i);
            if (it && it.GetType() == "OD_DroneController")
                return it;
        }
        return null;
    }

    bool CanPilotHuman(PlayerBase pb, out string reason)
    {
        reason = "";
        if (!pb || !pb.GetInventory())
        {
            reason = "Player unavailable";
            return false;
        }
        EntityAI hands = pb.GetHumanInventory().GetEntityInHands();
        if (!hands || hands.GetType() != "OD_DroneController")
        {
            reason = "Hold controller in hands";
            return false;
        }
        EntityAI hs = FindWornHeadset(pb);
        if (!hs)
        {
            reason = "Wear pilot headset in Eyewear slot";
            return false;
        }
        EntityAI cBatt = FindAttachedBattery(hands);
        if (!cBatt)
        {
            reason = "Controller battery missing";
            return false;
        }
        EntityAI hBatt = FindAttachedBattery(hs);
        if (!hBatt)
        {
            reason = "Headset battery missing";
            return false;
        }
        if (cBatt.GetCompEM() && cBatt.GetCompEM().GetEnergy() <= 0.0)
        {
            reason = "Controller battery dead";
            return false;
        }
        if (hBatt.GetCompEM() && hBatt.GetCompEM().GetEnergy() <= 0.0)
        {
            reason = "Headset battery dead";
            return false;
        }
        return true;
    }

    void FillGearOnStatus(PlayerBase pb, ODStatusParam st)
    {
        string reason = "";
        bool ok = CanPilotHuman(pb, reason);
        EntityAI hands = pb.GetHumanInventory().GetEntityInHands();
        EntityAI hs = FindWornHeadset(pb);
        st.ctrlBattPct = BatteryPctOf(hands);
        if (st.ctrlBattPct < 0.0 && hands && hands.GetType() != "OD_DroneController")
            st.ctrlBattPct = BatteryPctOf(FindControllerOnPlayer(pb));
        st.headsetBattPct = BatteryPctOf(hs);
        st.controlOk = ok;
        st.blockReason = reason;
    }

    void SendIdleStatusToPlayer(PlayerBase pb)
    {
        if (!pb || !pb.GetIdentity())
            return;
        ODStatusParam st = new ODStatusParam();
        st.droneId = "";
        st.mode = "idle";
        st.camMode = "day";
        st.tier = GetSelectedTier(pb.GetIdentity().GetPlainId());
        st.classLabel = ODDroneSpec.LabelForTier(st.tier);
        st.mortarCount = 0;
        st.mortarMax = 0;
        FillGearOnStatus(pb, st);
        GetGame().RPCSingleParam(pb, OD_RPC_STATUS, st, false, pb.GetIdentity());
    }

    void TickPilotGear(float nowMs)
    {
        if (m_LastBatteryMs <= 0.0)
            m_LastBatteryMs = nowMs;
        if (nowMs - m_LastBatteryMs >= 1000.0)
        {
            float elapsed = (nowMs - m_LastBatteryMs) * 0.001;
            elapsed = ODMath.ClampFloat(elapsed, 0.05, 3.0);
            m_LastBatteryMs = nowMs;
            array<Man> all = new array<Man>();
            GetGame().GetPlayers(all);
            for (int i = 0; i < all.Count(); i++)
            {
                PlayerBase pb = PlayerBase.Cast(all.Get(i));
                if (!pb)
                    continue;
                DrainBatteryOfItem(FindControllerOnPlayer(pb), m_Cfg.controllerBatteryLifeSec, elapsed);
                DrainBatteryOfItem(FindWornHeadset(pb), m_Cfg.headsetBatteryLifeSec, elapsed);
            }
        }
        if (nowMs - m_LastGearStatusMs >= 1000.0)
        {
            m_LastGearStatusMs = nowMs;
            array<Man> players = new array<Man>();
            GetGame().GetPlayers(players);
            for (int j = 0; j < players.Count(); j++)
            {
                PlayerBase p2 = PlayerBase.Cast(players.Get(j));
                if (!p2 || !p2.GetIdentity())
                    continue;
                if (FindDroneForOwner(p2.GetIdentity().GetPlainId()) == null)
                {
                    if (FindControllerOnPlayer(p2) || FindWornHeadset(p2))
                        SendIdleStatusToPlayer(p2);
                }
            }
        }
    }

    void GiveControllerToPlayer(PlayerBase pb, bool withBattery = true)
    {
        if (!pb)
            return;
        EntityAI existingOnPlayer = null;
        array<EntityAI> items = new array<EntityAI>();
        pb.GetInventory().EnumerateInventory(InventoryTraversalType.PREORDER, items);
        for (int i = 0; i < items.Count(); i++)
        {
            if (items.Get(i) && items.Get(i).GetType() == "OD_DroneController")
            {
                existingOnPlayer = items.Get(i);
                break;
            }
        }
        EntityAI kit = existingOnPlayer;
        if (kit && !FindAttachedBattery(kit))
        {
            kit.GetInventory().CreateAttachment("Battery9V");
            if (!FindAttachedBattery(kit))
            {
                GetGame().ObjectDelete(kit);
                kit = null;
            }
        }
        if (!kit)
        {
            vector pos = pb.GetPosition();
            kit = EntityAI.Cast(GetGame().CreateObject("OD_DroneController", Vector(pos[0], pos[1] + 0.5, pos[2]), false, true));
        }
        bool inHands = false;
        if (kit)
        {
            if (withBattery && !FindAttachedBattery(kit))
                kit.GetInventory().CreateAttachment("Battery9V");
            pb.ServerTakeEntityToHands(kit);
            EntityAI afterHands = pb.GetHumanInventory().GetEntityInHands();
            inHands = afterHands == kit;
        }
        Print("[DayZOpenDrone] Gave OD_DroneController to " + pb.GetIdentity().GetPlainName() + " withBattery=" + withBattery.ToString());
        SendIdleStatusToPlayer(pb);
    }

    void GiveHeadsetToPlayer(PlayerBase pb, bool withBattery = true)
    {
        if (!pb)
            return;
        EntityAI hs = FindWornHeadset(pb);
        if (!hs)
        {
            int slotId = InventorySlots.GetSlotIdFromString(OD_HEADSET_SLOT);
            EntityAI curInSlot = pb.GetInventory().FindAttachment(slotId);
            if (curInSlot)
            {
                vector dp = pb.GetPosition();
                Object spare = GetGame().CreateObject(curInSlot.GetType(), Vector(dp[0] + 0.6, dp[1] + 0.3, dp[2] + 0.6), false, true);
                if (spare)
                    GetGame().ObjectDelete(curInSlot);
            }
            hs = pb.GetInventory().CreateAttachmentEx("OD_DroneHeadset", slotId);
        }
        if (hs && withBattery && !FindAttachedBattery(hs))
            hs.GetInventory().CreateAttachment("Battery9V");
        string wornStr = "false";
        if (hs)
            wornStr = "true";
        Print("[DayZOpenDrone] Gave OD_DroneHeadset to " + pb.GetIdentity().GetPlainName() + " worn=" + wornStr + " slotId=" + InventorySlots.GetSlotIdFromString(OD_HEADSET_SLOT).ToString());
        SendIdleStatusToPlayer(pb);
    }

    bool SetGearBatteryPct(PlayerBase pb, string kind, float pct)
    {
        if (!pb)
            return false;
        string k = kind;
        k.ToLower();
        EntityAI item = null;
        if (k == "headset" || k == "hs")
            item = FindWornHeadset(pb);
        else
            item = FindControllerOnPlayer(pb);
        EntityAI batt = FindAttachedBattery(item);
        if (!batt || !batt.GetCompEM())
            return false;
        float maxE = batt.GetCompEM().GetEnergyMax();
        float targetE = maxE * ODMath.ClampFloat(pct, 0.0, 100.0) / 100.0;
        float curE = batt.GetCompEM().GetEnergy();
        batt.GetCompEM().AddEnergy(targetE - curE);
        Print("[DayZOpenDrone] Set " + k + " battery for " + pb.GetIdentity().GetPlainName() + " to " + pct.ToString() + "% (now " + batt.GetCompEM().GetEnergy0To100().ToString() + "%)");
        return true;
    }

    int SetDroneBatteryPct(string droneId, float pct)
    {
        int n = 0;
        for (int i = 0; i < m_Drones.Count(); i++)
        {
            ODDroneFlight d = m_Drones.Get(i);
            if (!d)
                continue;
            if (droneId != "" && droneId != "all" && d.id != droneId)
                continue;
            d.battery = ODMath.ClampFloat(pct, 0.0, 100.0);
            n++;
        }
        return n;
    }

    void GiveGearToPlayer(PlayerBase pb, bool withBatteries = true)
    {
        if (!pb)
            return;
        GiveHeadsetToPlayer(pb, withBatteries);
        GiveControllerToPlayer(pb, withBatteries);
        SendIdleStatusToPlayer(pb);
    }

    ODRidableMount FindMountById(string id)
    {
        for (int i = 0; i < m_Mounts.Count(); i++)
        {
            ODRidableMount m = m_Mounts.Get(i);
            if (m && m.id == id)
                return m;
        }
        return null;
    }

    ODRidableMount FindMountByRider(string plainId)
    {
        for (int i = 0; i < m_Mounts.Count(); i++)
        {
            ODRidableMount m = m_Mounts.Get(i);
            if (m && m.riderPlainId == plainId && m.riderPlainId != "")
                return m;
        }
        return null;
    }

    void ApplyMountMove(ODRidableMount m, float f, float s, float c, float yr, float dur)
    {
        if (!m)
            return;
        m.cmdFwd = ODMath.ClampFloat(f, -1.0, 1.0);
        m.cmdStrafe = ODMath.ClampFloat(s, -1.0, 1.0);
        m.cmdClimb = ODMath.ClampFloat(c, -1.0, 1.0);
        m.cmdYawRate = ODMath.ClampFloat(yr, -1.0, 1.0);
        m.manualUntilMs = GetGame().GetTime() + (dur * 1000.0);
        m.mode = "fly";
        m.lastResult = "flying manual mount segment";
    }

    ODRidableMount SpawnRidableMount(vector pos, float explicitY)
    {
        string id = "mount_" + m_NextMountNum.ToString();
        m_NextMountNum = m_NextMountNum + 1;
        float sy = GetGame().SurfaceY(pos[0], pos[2]);
        float py = sy + 0.8;
        if (explicitY > 0.5)
            py = explicitY;
        ODRidableMount m = new ODRidableMount();
        m.id = id;
        m.pos = Vector(pos[0], py, pos[2]);
        m.yaw = 0.0;
        m.hoverY = py + 5.0;
        m.targetY = py + 5.0;
        m.mode = "landed";
        m.lastResult = "8-blade rideable drone parked";
        m.SpawnParts();
        m_Mounts.Insert(m);
        Print("[DayZOpenDrone] Spawned 8-blade rideable mount " + id + " at " + m.pos.ToString());
        return m;
    }

    void DismountMount(ODRidableMount m)
    {
        if (!m || m.riderPlainId == "")
            return;
        PlayerBase pb = FindHumanByPlainId(m.riderPlainId);
        if (pb)
        {
            float gy = GetGame().SurfaceY(m.pos[0], m.pos[2]);
            float footY = Math.Max(gy + 0.3, m.pos[1]);
            pb.SetPosition(Vector(m.pos[0] + 3.5, footY, m.pos[2] + 2.0));
        }
        Print("[DayZOpenDrone] Dismounted rider from mount " + m.id);
        m.riderPlainId = "";
        m.mode = "land";
        m.lastResult = "dismounted; landing mount";
    }

    void StepMounts(float dt, float nowMs)
    {
        for (int i = m_Mounts.Count() - 1; i >= 0; i--)
        {
            ODRidableMount m = m_Mounts.Get(i);
            if (!m)
            {
                m_Mounts.Remove(i);
                continue;
            }
            bool flying = m.mode != "landed" && m.mode != "parked";
            float spin = 25.0;
            if (flying)
                spin = 560.0;
            m.rotorPhase = ODMath.Wrap360(m.rotorPhase + (spin * dt));

            float maxSpd = 13.0;
            float maxClimb = 5.0;
            float desVx = 0.0;
            float desVy = 0.0;
            float desVz = 0.0;

            if (m.mode == "takeoff")
            {
                desVy = ODMath.ClampFloat((m.targetY - m.pos[1]) * 1.6, -maxClimb, maxClimb);
                desVx = m.vx * 0.85;
                desVz = m.vz * 0.85;
                if (Math.AbsFloat(m.targetY - m.pos[1]) < 0.5)
                {
                    m.mode = "hover";
                    m.hoverY = m.pos[1];
                    m.lastResult = "8-blade drone airborne hover";
                    Print("[DayZOpenDrone] Mount " + m.id + " airborne at " + m.pos.ToString());
                }
            }
            else if (m.mode == "hover")
            {
                float bob = ODMath.SinDeg(nowMs * 0.12) * 0.22;
                float ty = m.hoverY + bob;
                desVy = ODMath.ClampFloat((ty - m.pos[1]) * 2.2, -maxClimb, maxClimb);
                desVx = m.vx * 0.85;
                desVz = m.vz * 0.85;
            }
            else if (m.mode == "fly")
            {
                float sinY = ODMath.SinDeg(m.yaw);
                float cosY = ODMath.CosDeg(m.yaw);
                desVx = (m.cmdFwd * sinY + m.cmdStrafe * cosY) * maxSpd;
                desVz = (m.cmdFwd * cosY - m.cmdStrafe * sinY) * maxSpd;
                desVy = m.cmdClimb * maxClimb;
                m.yaw = ODMath.Wrap360(m.yaw + (m.cmdYawRate * 45.0 * dt));
                if (nowMs > m.manualUntilMs)
                {
                    m.cmdFwd = 0.0;
                    m.cmdStrafe = 0.0;
                    m.cmdClimb = 0.0;
                    m.hoverY = m.pos[1];
                    m.mode = "hover";
                    m.lastResult = "manual segment done; hovering";
                }
            }
            else if (m.mode == "land")
            {
                float gy = GetGame().SurfaceY(m.pos[0], m.pos[2]);
                desVy = -3.5;
                desVx = m.vx * 0.8;
                desVz = m.vz * 0.8;
                if (m.pos[1] <= gy + 0.6)
                {
                    m.pos = Vector(m.pos[0], gy + 0.5, m.pos[2]);
                    m.mode = "landed";
                    m.vy = 0.0;
                    m.lastResult = "8-blade mount landed";
                    m.ApplyVisuals();
                    continue;
                }
            }

            m.vx = m.vx + ((desVx - m.vx) * 0.35);
            m.vz = m.vz + ((desVz - m.vz) * 0.35);
            m.vy = m.vy + ((desVy - m.vy) * 0.45);
            float nx = m.pos[0] + (m.vx * dt);
            float nz = m.pos[2] + (m.vz * dt);
            float ny = m.pos[1] + (m.vy * dt);
            if (m.mode != "landed" && m.mode != "land")
            {
                float nsy = GetGame().SurfaceY(nx, nz);
                if (ny < nsy + 2.0)
                    ny = nsy + 2.0;
            }
            m.pos = Vector(nx, ny, nz);
            m.ApplyVisuals();

            if (m.riderPlainId != "")
            {
                PlayerBase rp = FindHumanByPlainId(m.riderPlainId);
                if (rp)
                {
                    vector seatPos = Vector(m.pos[0], m.pos[1] + 1.35, m.pos[2]);
                    rp.SetPosition(seatPos);
                    rp.SetDirection(Vector(ODMath.SinDeg(m.yaw), 0.0, ODMath.CosDeg(m.yaw)));
                }
                else
                {
                    m.riderPlainId = "";
                }
            }
        }
    }

    void SetClearSky(float hour)
    {
        int y, mo, d, h, mi;
        GetGame().GetWorld().GetDate(y, mo, d, h, mi);
        int hi = Math.Round(hour);
        int mif = Math.Round((hour - hi) * 60.0);
        GetGame().GetWorld().SetDate(y, mo, d, hi, mif);
        Weather w = GetGame().GetWeather();
        if (w)
        {
            if (w.GetRain())
            {
                w.GetRain().SetLimits(0.0, 0.0);
                w.GetRain().Set(0.0, 0.0, 0.0);
            }
            if (w.GetOvercast())
            {
                w.GetOvercast().SetLimits(0.05, 0.18);
                w.GetOvercast().Set(0.1, 0.0, 0.0);
            }
        }
        m_LastWeatherKeepMs = GetGame().GetTime();
        Print("[DayZOpenDrone] Cleared sky and set hour=" + hour.ToString());
    }

    PlayerBase EnsureLivingProtected(PlayerBase srcPb, vector desiredPos)
    {
        if (srcPb && srcPb.GetIdentity() && srcPb.IsAlive())
        {
            srcPb.SetAllowDamage(false);
            srcPb.SetHealth("", "Health", 100.0);
            srcPb.SetHealth("", "Blood", 5000.0);
            return srcPb;
        }
        PlayerIdentity idt = null;
        string cname = "Survivor";
        if (srcPb && srcPb.GetIdentity())
        {
            idt = srcPb.GetIdentity();
            cname = idt.GetPlainName();
        }
        if (!idt)
            return null;
        vector spv = desiredPos;
        if (spv[0] == 0.0 && spv[2] == 0.0)
            spv = Vector(6563.0, 47.0, 2323.0);
        Entity newEnt = GetGame().CreatePlayer(idt, cname, spv, 0.0, "NONE");
        if (!newEnt)
            return null;
        PlayerBase npb = PlayerBase.Cast(newEnt);
        if (!npb)
            return null;
        GetGame().SelectPlayer(idt, npb);
        npb.SetAllowDamage(false);
        npb.SetHealth("", "Health", 100.0);
        npb.SetHealth("", "Blood", 5000.0);
        if (srcPb && srcPb != npb)
            GetGame().ObjectDelete(srcPb);
        Print("[DayZOpenDrone] Revived and protected player " + cname + " at " + spv.ToString());
        return npb;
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
        TickPilotGear(nowMs);
        TickHoldPlayer();

        for (int i = m_Drones.Count() - 1; i >= 0; i--)
        {
            ODDroneFlight d = m_Drones.Get(i);
            if (!d || !d.entity)
            {
                if (d)
                    d.DeleteRotorVisuals();
                m_Drones.Remove(i);
                continue;
            }

            if (d.isHumanPilot)
            {
                PlayerBase hp = FindHumanByPlainId(d.pilotId);
                string hwWhy = "";
                if (!CanPilotHuman(hp, hwWhy) && d.mode != "hover" && d.mode != "land" && d.mode != "landed")
                {
                    d.mode = "hover";
                    d.cmdFwd = 0.0;
                    d.cmdStrafe = 0.0;
                    d.cmdClimb = 0.0;
                    vector pcur = d.entity.GetPosition();
                    d.targetAltAgl = ODMath.ClampFloat(pcur[1] - GetGame().SurfaceY(pcur[0], pcur[2]), d.minAltAgl, d.maxAltAgl);
                    d.lastResult = "auto-hover: " + hwWhy;
                    Print("[DayZOpenDrone] Drone " + d.id + " auto-hover: " + hwWhy);
                }
            }

            StepDrone(d, dt, nowMs);
            UpdateNpcPilot(d);
            if (d.despawnOnLand && d.mode == "landed" && d.landedAtMs > 0.0 && nowMs - d.landedAtMs > 2500.0)
            {
                d.DeleteRotorVisuals();
                GetGame().ObjectDelete(d.entity);
                m_Drones.Remove(i);
                continue;
            }

            if (ODMath.ModInt(m_TickCount + i, 4) == 0)
                SendPilotStatus(d);
        }
        StepDrops(dt);
        StepMounts(dt, nowMs);
        TickSpectator(nowMs);
        if (ODMath.ModInt(m_TickCount, 2) == 0)
            BroadcastFleetSync();
        if (m_ClearSkyEnabled && nowMs - m_LastWeatherKeepMs > 20000.0)
            SetClearSky(m_ClearSkyHour);
    }

    void StepDrone(ODDroneFlight d, float dt, float nowMs)
    {
        vector pos = d.entity.GetPosition();
        float sy = GetGame().SurfaceY(pos[0], pos[2]);
        float curAlt = pos[1] - sy;
        float maxSpd = d.maxSpeedMs;
        float maxClimb = d.maxClimbMs;
        float rSpin = 24.0;
        if (d.mode != "landed")
            rSpin = 200.0;
        d.rotorPhase = ODMath.Wrap360(d.rotorPhase + (rSpin * dt));

        if (d.mode == "landed")
        {
            d.vx = 0.0;
            d.vy = 0.0;
            d.vz = 0.0;
            d.speedMs = 0.0;
            d.UpdateRotorVisuals();
            UpdateRiderOnDrone(d);
            return;
        }

        if (d.mode == "fly" && nowMs > d.manualUntilMs)
        {
            d.cmdFwd = 0.0;
            d.cmdStrafe = 0.0;
            d.cmdClimb = 0.0;
            vector hpos = d.entity.GetPosition();
            d.targetAltAgl = ODMath.ClampFloat(hpos[1] - GetGame().SurfaceY(hpos[0], hpos[2]), d.minAltAgl, d.maxAltAgl);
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
            if (d.mode == "takeoff" && d.hoverAbsY <= 0.5)
                targetAlt = d.targetAltAgl;
            if (d.hoverAbsY > 0.5)
                targetAlt = d.hoverAbsY - sy;
            desVy = ODMath.ClampFloat((targetAlt - curAlt) * 1.6, -maxClimb, maxClimb);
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
                d.targetAltAgl = ODMath.ClampFloat(pos[1] - sy, d.minAltAgl, d.maxAltAgl);
                d.lastResult = "arrived at waypoint; hovering";
            }
        }
        else if (d.mode == "follow")
        {
            PlayerBase pb = FindHumanByPlainId(d.pilotId);
            if (!pb && m_AiOwnerBind.Contains(d.pilotId))
            {
                string boundId = m_AiOwnerBind.Get(d.pilotId);
                pb = FindHumanByPlainId(boundId);
            }
            vector ownerPos = d.launchPos;
            vector fdir = Vector(0, 0, 1);
            if (pb)
            {
                ownerPos = pb.GetPosition();
                fdir = pb.GetDirection();
            }
            else if (d.targetPos[0] != 0.0 || d.targetPos[2] != 0.0)
                ownerPos = d.targetPos;

            float fhLen = Math.Sqrt((fdir[0] * fdir[0]) + (fdir[2] * fdir[2]));
            if (fhLen > 0.1)
            {
                fdir = Vector(fdir[0] / fhLen, 0.0, fdir[2] / fhLen);
            }
            float hoverX = ownerPos[0] + (fdir[0] * 8.0) + (fdir[2] * 3.0);
            float hoverZ = ownerPos[2] + (fdir[2] * 8.0) - (fdir[0] * 3.0);
            float hoverY = Math.Max(ownerPos[1] + 2.4, GetGame().SurfaceY(hoverX, hoverZ) + d.minAltAgl + 0.5);
            float dx2 = hoverX - pos[0];
            float dz2 = hoverZ - pos[2];
            desVx = ODMath.ClampFloat(dx2 * 1.6, -maxSpd, maxSpd);
            desVz = ODMath.ClampFloat(dz2 * 1.6, -maxSpd, maxSpd);
            desVy = ODMath.ClampFloat((hoverY - pos[1]) * 1.5, -maxClimb, maxClimb);
        }
        else if (d.mode == "fleet_orbit")
        {
            PlayerBase anchorPb = FindHumanByPlainId(d.fleetAnchorPlainId);
            vector anchorPos = d.launchPos;
            if (anchorPb)
                anchorPos = anchorPb.GetPosition();
            d.orbitPhaseDeg = ODMath.Wrap360(d.orbitPhaseDeg + (d.orbitSpeedDeg * dt));
            float ox = anchorPos[0] + (ODMath.SinDeg(d.orbitPhaseDeg) * d.orbitRadius);
            float oz = anchorPos[2] + (ODMath.CosDeg(d.orbitPhaseDeg) * d.orbitRadius);
            float bob = ODMath.SinDeg(d.orbitPhaseDeg * 3.0) * 0.45;
            float oy = anchorPos[1] + d.orbitHeightOff + bob;
            float tMax = maxSpd * 1.4;
            desVx = ODMath.ClampFloat((ox - pos[0]) * 2.0, -tMax, tMax);
            desVz = ODMath.ClampFloat((oz - pos[2]) * 2.0, -tMax, tMax);
            desVy = ODMath.ClampFloat((oy - pos[1]) * 2.4, -maxClimb * 1.4, maxClimb * 1.4);
            float targetYaw = ODMath.Wrap360(d.orbitPhaseDeg + 90.0);
            float ydiff = ODMath.Wrap360(targetYaw - d.yaw);
            if (ydiff > 180.0)
                ydiff = ydiff - 360.0;
            d.yaw = ODMath.Wrap360(d.yaw + (ydiff * 0.12));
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
        else if (d.mode == "return_land")
        {
            float rdx = d.targetPos[0] - pos[0];
            float rdz = d.targetPos[2] - pos[2];
            float rdist = Math.Sqrt(rdx * rdx + rdz * rdz);
            if (rdist > 0.2)
            {
                float rspd = Math.Min(maxSpd, rdist * 1.4);
                desVx = (rdx / rdist) * rspd;
                desVz = (rdz / rdist) * rspd;
            }
            float rcruise = Math.Max(d.targetPos[1] + 7.0, sy + 8.0);
            if (rdist < 6.0)
                rcruise = d.targetPos[1] + 4.0;
            desVy = ODMath.ClampFloat((rcruise - pos[1]) * 1.5, -maxClimb, maxClimb);
            if (rdist < 3.5)
            {
                d.mode = "land";
                d.despawnOnLand = false;
                d.lastResult = "returned to owner; landing beside them";
            }
        }
        else if (d.mode == "land")
        {
            d.hoverAbsY = 0.0;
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

        d.yaw = ODMath.Wrap360(d.yaw + d.cmdYawRate * d.maxYawRate * dt);
        d.cmdYawRate = d.cmdYawRate * 0.85;

        float nx = pos[0] + d.vx * dt;
        float nz = pos[2] + d.vz * dt;
        float ny = pos[1] + d.vy * dt;
        float nsy = GetGame().SurfaceY(nx, nz);
        float minY = nsy + d.minAltAgl;
        if (d.mode == "land" || d.mode == "landed")
            minY = nsy + 0.2;
        float maxY = nsy + d.maxAltAgl;
        ny = ODMath.ClampFloat(ny, minY, maxY);

        vector nextPos = Vector(nx, ny, nz);
        if (d.mode == "hover" || d.mode == "fly")
        {
            if (d.cmdClimb != 0.0 || d.mode == "hover")
                d.targetAltAgl = ODMath.ClampFloat(ny - nsy, d.minAltAgl, d.maxAltAgl);
        }

        d.entity.SetPosition(nextPos);
        d.entity.SetDirection(Vector(ODMath.SinDeg(d.yaw), 0.0, ODMath.CosDeg(d.yaw)));
        d.speedMs = Math.Sqrt(d.vx * d.vx + d.vz * d.vz);
        d.UpdateRotorVisuals();
        UpdateRiderOnDrone(d);

        if (m_BatteryDrainEnabled)
        {
            float drain = m_Cfg.batteryDrainPctPerMin * (dt / 60.0);
            d.battery = ODMath.ClampFloat(d.battery - drain, 0.0, 100.0);
            if (d.battery <= 0.01 && d.mode != "land" && d.mode != "landed")
            {
                d.mode = "land";
                d.despawnOnLand = false;
                d.lastResult = "battery empty; forced landing";
            }
        }

        if (d.pilotId != "" && d.controlRange > 10.0 && d.isHumanPilot)
        {
            PlayerBase ownerPb = FindHumanByPlainId(d.pilotId);
            if (ownerPb && ODMath.Dist2D(ownerPb.GetPosition(), nextPos) > d.controlRange)
            {
                if (d.mode != "rtl" && d.mode != "land")
                {
                    ApplyModeAction(d, "hover", "");
                    d.lastResult = "owner out of range; holding hover";
                }
            }
        }
    }

    ODDroneFlight FindMountedDroneForRider(string plainId)
    {
        for (int i = 0; i < m_Drones.Count(); i++)
        {
            ODDroneFlight d = m_Drones.Get(i);
            if (d && d.riderPlainId == plainId && d.riderPlainId != "")
                return d;
        }
        return null;
    }

    void UpdateNpcPilot(ODDroneFlight d)
    {
        if (!d || !d.pilotNpc)
            return;
        if (!d.entity)
            return;
        PlayerBase np = PlayerBase.Cast(d.pilotNpc);
        if (!np)
        {
            d.pilotNpc = null;
            return;
        }
        float nowMs = GetGame().GetTime();
        vector p = d.entity.GetPosition();
        float lidY = p[1] + 0.11;
        vector rayA = Vector(p[0], p[1] + 3.0, p[2]);
        vector rayB = Vector(p[0], p[1] - 0.4, p[2]);
        vector hitC = Vector(0, 0, 0);
        vector hitD = Vector(0, 1, 0);
        int hitComp = 0;
        bool rayOk = DayZPhysics.RaycastRV(rayA, rayB, hitC, hitD, hitComp, null, null, np, false, false, ObjIntersectView);
        if (rayOk && hitC[1] > (p[1] - 0.2) && hitC[1] < (p[1] + 1.5))
            lidY = hitC[1];
        float ny = lidY + 0.03;
        np.SetPosition(Vector(p[0], ny, p[2]));
        float dirX = ODMath.SinDeg(d.yaw);
        float dirZ = ODMath.CosDeg(d.yaw);
        np.SetDirection(Vector(dirX, 0.0, dirZ));
        EmoteManager nem = np.GetEmoteManager();
        bool emp = false;
        if (nem)
        {
            if (nowMs - m_LastNpcLogMs > 2500.0)
            {
                if (!nem.IsEmotePlaying() && np.IsAlive())
                    nem.PlayEmote(EmoteConstants.ID_EMOTE_SITA);
            }
            emp = nem.IsEmotePlaying();
        }
        if (nowMs - m_LastNpcLogMs > 3000.0)
        {
            m_LastNpcLogMs = nowMs;
            vector nppos = np.GetPosition();
            Print("[ODNPC] pos=" + nppos.ToString() + " lidY=" + lidY.ToString() + " em=" + emp.ToString() + " alive=" + np.IsAlive().ToString());
        }
    }

    void UpdateRiderOnDrone(ODDroneFlight d)
    {
        if (!d || !d.entity || d.riderPlainId == "")
            return;
        PlayerBase rp = FindHumanByPlainId(d.riderPlainId);
        if (!rp)
        {
            d.riderPlainId = "";
            return;
        }
        vector p = d.entity.GetPosition();
        float lidY = p[1] + 0.11;
        vector rayA = Vector(p[0], p[1] + 3.0, p[2]);
        vector rayB = Vector(p[0], p[1] - 0.4, p[2]);
        vector hitC = Vector(0, 0, 0);
        vector hitD = Vector(0, 1, 0);
        int hitComp = 0;
        bool rayOk = DayZPhysics.RaycastRV(rayA, rayB, hitC, hitD, hitComp, null, null, rp, false, false, ObjIntersectView);
        if (rayOk && hitC[1] > (p[1] - 0.2) && hitC[1] < (p[1] + 1.5))
            lidY = hitC[1];
        float dirX = ODMath.SinDeg(d.yaw);
        float dirZ = ODMath.CosDeg(d.yaw);
        float footY = lidY + 0.02;
        vector rtarget = Vector(p[0], footY, p[2]);
        vector rcur = rp.GetPosition();
        float rdx = rcur[0] - rtarget[0];
        float rdz = rcur[2] - rtarget[2];
        if (Math.AbsFloat(rcur[1] - rtarget[1]) > 0.3 || (rdx * rdx + rdz * rdz) > 0.09)
            rp.SetPosition(rtarget);
        rp.SetDirection(Vector(dirX, 0.0, dirZ));
    }

    void BuildStatusForDrone(ODDroneFlight d, ODStatusParam st)
    {
        vector p = d.entity.GetPosition();
        float sy = GetGame().SurfaceY(p[0], p[2]);
        st.x = p[0];
        st.y = p[1];
        st.z = p[2];
        st.yaw = d.yaw;
        st.battery = d.battery;
        st.altAgl = p[1] - sy;
        st.speed = d.speedMs;
        st.droneId = d.id;
        st.mode = d.mode;
        st.camMode = d.camMode;
        st.classLabel = ODDroneSpec.LabelForTier(d.tier);
        st.tier = d.tier;
        st.mortarCount = d.mortarCount;
        st.mortarMax = d.mortarMax;
        st.bodyScale = d.bodyScale;
        st.sitOnMount = false;
    }

    void SendPilotStatus(ODDroneFlight d)
    {
        if (!d || !d.entity)
            return;
        PlayerBase pb = FindHumanByPlainId(d.pilotId);
        if (!pb || !pb.GetIdentity())
            return;
        ODStatusParam st = new ODStatusParam();
        BuildStatusForDrone(d, st);
        FillGearOnStatus(pb, st);
        GetGame().RPCSingleParam(pb, OD_RPC_STATUS, st, false, pb.GetIdentity());
    }

    ODDroneFlight ResolveSpectatorDrone()
    {
        if (m_SpectatorDroneId != "")
            return FindDroneById(m_SpectatorDroneId);
        if (m_SpectatorTarget != "" && m_SpectatorTarget != "auto")
        {
            ODDroneFlight t = FindDroneForOwner(m_SpectatorTarget);
            if (t)
                return t;
        }
        for (int i = 0; i < m_Drones.Count(); i++)
        {
            ODDroneFlight d = m_Drones.Get(i);
            if (!d || !d.entity)
                continue;
            if (d.pilotId.Length() >= 3 && d.pilotId.Substring(0, 3) == "ai:" && d.mode != "landed")
                return d;
        }
        return null;
    }


    void BroadcastFleetSync()
    {
        ODFleetSyncParam pkt = new ODFleetSyncParam();
        for (int i = 0; i < m_Drones.Count(); i++)
        {
            ODDroneFlight d = m_Drones.Get(i);
            if (!d || !d.entity)
                continue;
            vector p = d.entity.GetPosition();
            pkt.ids.Insert(d.id);
            pkt.xs.Insert(p[0]);
            pkt.ys.Insert(p[1]);
            pkt.zs.Insert(p[2]);
            pkt.yaws.Insert(d.yaw);
            pkt.bodyScales.Insert(d.bodyScale);
            pkt.rotorRings.Insert(d.rotorRing);
            pkt.podScales.Insert(d.podScale);
            pkt.bladeScales.Insert(d.bladeScale);
            pkt.rotorCounts.Insert(d.rotorCount);
            int ti = 1;
            if (d.tier == "tiny")
                ti = 0;
            else if (d.tier == "heavy")
                ti = 2;
            else if (d.tier == "babayaga")
                ti = 3;
            pkt.tiers.Insert(ti);
        }
        pkt.count = pkt.xs.Count();
        array<Man> fplayers = new array<Man>();
        GetGame().GetPlayers(fplayers);
        for (int pi = 0; pi < fplayers.Count(); pi++)
        {
            PlayerBase fpb = PlayerBase.Cast(fplayers.Get(pi));
            if (fpb && fpb.GetIdentity())
                GetGame().RPCSingleParam(fpb, OD_RPC_FLEET_SYNC, pkt, true, fpb.GetIdentity());
        }
    }

    bool GetBotWorldPos(string bid, out vector pos)
    {
        pos = Vector(0, 0, 0);
        string bpath = "$profile:DayZAIPuppet/bots/bots_state.json";
        if (!FileExist(bpath))
            return false;
        ODFollowBotBatch bb = new ODFollowBotBatch();
        JsonFileLoader<ODFollowBotBatch>.JsonLoadFile(bpath, bb);
        if (!bb || !bb.ids || !bb.posX || !bb.posY || !bb.posZ)
            return false;
        int n = bb.ids.Count();
        if (bb.posX.Count() < n)
            n = bb.posX.Count();
        if (bb.posY.Count() < n)
            n = bb.posY.Count();
        if (bb.posZ.Count() < n)
            n = bb.posZ.Count();
        for (int i = 0; i < n; i++)
        {
            if (bb.ids.Get(i) == bid)
            {
                float bx = bb.posX.Get(i);
                float by = bb.posY.Get(i);
                float bz = bb.posZ.Get(i);
                pos = Vector(bx, by, bz);
                return true;
            }
        }
        return false;
    }

    void TickSpectator(float nowMs)
    {
        if (m_SpectatorPlainId == "")
            return;
        if (ODMath.ModInt(m_TickCount, 4) != 0)
            return;
        PlayerBase sp = FindHumanByPlainId(m_SpectatorPlainId);
        if (!sp || !sp.GetIdentity())
            return;

        if (m_FollowBotId != "" && m_ChaseCamEnabled)
        {
            if (m_FollowLastReadMs <= 0.0 || nowMs - m_FollowLastReadMs > 400.0)
            {
                vector bpNow = Vector(0, 0, 0);
                if (GetBotWorldPos(m_FollowBotId, bpNow))
                    m_FollowCachedPos = bpNow;
                m_FollowLastReadMs = nowMs;
            }
            m_ChaseCamYaw = ODMath.Wrap360(m_ChaseCamYaw + 0.5);
            ODStatusParam stf = new ODStatusParam();
            stf.x = m_FollowCachedPos[0];
            stf.y = m_FollowCachedPos[1] + 0.2;
            stf.z = m_FollowCachedPos[2];
            stf.yaw = m_ChaseCamYaw;
            stf.droneId = m_FollowBotId;
            stf.mode = "follow_bot";
            stf.camMode = "day";
            stf.tier = "recon";
            stf.spectate = true;
            stf.chaseCam = true;
            stf.sitOnMount = false;
            stf.camYawOff = m_CamYawOff;
            stf.camDist = m_CamDist;
            stf.camHeight = m_CamHeight;
            stf.controlOk = true;
            GetGame().RPCSingleParam(sp, OD_RPC_STATUS, stf, false, sp.GetIdentity());
            return;
        }

        if (m_ChaseCamEnabled && m_ChaseMountId != "")
        {
            ODDroneFlight cm = FindDroneById(m_ChaseMountId);
            if (cm && cm.entity)
            {
                ODStatusParam stc = new ODStatusParam();
                vector cp = cm.entity.GetPosition();
                stc.x = cp[0];
                stc.y = cp[1];
                stc.z = cp[2];
                stc.yaw = m_ChaseCamYaw;
                stc.battery = cm.battery;
                stc.altAgl = cp[1] - GetGame().SurfaceY(cp[0], cp[2]);
                stc.speed = cm.speedMs;
                stc.droneId = cm.id;
                stc.mode = cm.mode;
                stc.camMode = "day";
                stc.classLabel = ODDroneSpec.LabelForTier(cm.tier);
                stc.tier = cm.tier;
                stc.mortarCount = cm.mortarCount;
                stc.mortarMax = cm.mortarMax;
                stc.bodyScale = cm.bodyScale;
                stc.spectate = true;
                stc.chaseCam = true;
                stc.sitOnMount = false;
                stc.camYawOff = m_CamYawOff;
                stc.camDist = m_CamDist;
                stc.camHeight = m_CamHeight;
                stc.controlOk = true;
                stc.blockReason = "";
                GetGame().RPCSingleParam(sp, OD_RPC_STATUS, stc, false, sp.GetIdentity());
                return;
            }
        }
        ODDroneFlight target = ResolveSpectatorDrone();
        if (target && target.entity)
        {
            ODStatusParam st = new ODStatusParam();
            BuildStatusForDrone(target, st);
            st.spectate = true;
            st.controlOk = true;
            st.blockReason = "";
            st.spectate = true;
            GetGame().RPCSingleParam(sp, OD_RPC_STATUS, st, false, sp.GetIdentity());
        }
        else if (nowMs - m_LastSpectatorIdleMs > 1200.0)
        {
            m_LastSpectatorIdleMs = nowMs;
            SendIdleStatusToPlayer(sp);
        }
    }

    bool TeleportPlayerToRoof(PlayerBase pb, string classFilter, vector searchCenter, float searchRadius, float faceYawDeg)
    {
        if (!pb)
            return false;
        string cls = classFilter;
        if (cls == "")
            cls = "Land_Hotel";
        float rad = searchRadius;
        if (rad < 50.0)
            rad = 2500.0;

        array<Object> objs = new array<Object>();
        GetGame().GetObjectsAtPosition(Vector(searchCenter[0], 40.0, searchCenter[2]), rad, objs, null);
        Object bestB = null;
        float bestDist = 999999.0;
        for (int i = 0; i < objs.Count(); i++)
        {
            Object o = objs.Get(i);
            if (!o || (o.GetType() != cls && cls != "any_hotel"))
                continue;
            if (cls == "any_hotel" && o.GetType() != "Land_Hotel" && o.GetType() != "Land_Hotel_Damaged")
                continue;
            float dd = ODMath.Dist2D(o.GetPosition(), searchCenter);
            if (dd < bestDist)
            {
                bestDist = dd;
                bestB = o;
            }
        }
        if (!bestB)
        {
            m_LastBridgeResult = "no building " + cls + " found within " + rad.ToString() + "m of search center";
            Print("[DayZOpenDrone] teleport_roof failed: " + m_LastBridgeResult);
            return false;
        }

        vector hp = bestB.GetPosition();
        float gy = GetGame().SurfaceY(hp[0], hp[2]);
        ref array<float> rxs = new array<float>();
        ref array<float> rzs = new array<float>();
        ref array<float> rys = new array<float>();
        ref map<int, int> bins = new map<int, int>();
        for (float ox = -32.0; ox <= 32.01; ox = ox + 6.0)
        {
            for (float oz = -32.0; oz <= 32.01; oz = oz + 6.0)
            {
                vector a = Vector(hp[0] + ox, gy + 90.0, hp[2] + oz);
                vector b = Vector(hp[0] + ox, gy - 5.0, hp[2] + oz);
                vector cp = Vector(0, 0, 0);
                vector cd = Vector(0, 1, 0);
                int cc = 0;
                bool hit = DayZPhysics.RaycastRV(a, b, cp, cd, cc);
                if (hit && cp[1] > gy + 8.0)
                {
                    int bkey = Math.Round(cp[1] * 2.0);
                    int cnt = 0;
                    if (bins.Contains(bkey))
                        cnt = bins.Get(bkey);
                    bins.Set(bkey, cnt + 1);
                    rxs.Insert(cp[0]);
                    rzs.Insert(cp[2]);
                    rys.Insert(cp[1]);
                }
            }
        }
        if (rxs.Count() == 0)
        {
            m_LastBridgeResult = "found " + cls + " at " + hp.ToString() + " but roof raycasts found no surface above ground";
            Print("[DayZOpenDrone] " + m_LastBridgeResult);
            return false;
        }
        int bestKey = 0;
        int bestCnt = -1;
        for (int k = 0; k < bins.Count(); k++)
        {
            int cval = bins.GetElement(k);
            if (cval > bestCnt)
            {
                bestCnt = cval;
                bestKey = bins.GetKey(k);
            }
        }

        vector dir = Vector(ODMath.SinDeg(faceYawDeg), 0.0, ODMath.CosDeg(faceYawDeg));
        float sumX = 0.0;
        float sumZ = 0.0;
        int nInBin = 0;
        for (int q = 0; q < rxs.Count(); q++)
        {
            if (Math.Round(rys.Get(q) * 2.0) == bestKey)
            {
                sumX = sumX + rxs.Get(q);
                sumZ = sumZ + rzs.Get(q);
                nInBin++;
            }
        }
        vector centerRoof = Vector(sumX / nInBin, 0.0, sumZ / nInBin);
        vector chosen = Vector(rxs.Get(0), rys.Get(0), rzs.Get(0));
        float bestScore = 999999.0;
        for (int j = 0; j < rxs.Count(); j++)
        {
            if (Math.Round(rys.Get(j) * 2.0) != bestKey)
                continue;
            float cx = rxs.Get(j) - centerRoof[0];
            float cz = rzs.Get(j) - centerRoof[2];
            float dsq = (cx * cx) + (cz * cz);
            if (dsq < bestScore)
            {
                bestScore = dsq;
                chosen = Vector(rxs.Get(j), rys.Get(j), rzs.Get(j));
            }
        }
        vector tpPos = Vector(chosen[0], chosen[1] + 0.2, chosen[2]);
        pb.SetPosition(tpPos);
        pb.SetDirection(dir);
        m_LastBridgeResult = "teleported to roof of " + cls + " at " + tpPos.ToString() + " (ground Y=" + gy.ToString() + ", rooftop AGL=" + (chosen[1] - gy).ToString() + ")";
        Print("[DayZOpenDrone] " + m_LastBridgeResult);
        return true;
    }

    void ListHotelsAround(vector center, float radius)
    {
        array<Object> objs = new array<Object>();
        GetGame().GetObjectsAtPosition(Vector(center[0], 40.0, center[2]), radius, objs, null);
        ODOHotelList list = new ODOHotelList();
        string summary = "";
        for (int i = 0; i < objs.Count(); i++)
        {
            Object o = objs.Get(i);
            if (!o || (o.GetType() != "Land_Hotel" && o.GetType() != "Land_Hotel_Damaged"))
                continue;
            vector p = o.GetPosition();
            list.classes.Insert(o.GetType());
            list.xs.Insert(Math.Round(p[0] * 10.0) / 10.0);
            list.ys.Insert(Math.Round(p[1] * 10.0) / 10.0);
            list.zs.Insert(Math.Round(p[2] * 10.0) / 10.0);
            summary = summary + o.GetType() + "@(" + p[0].ToString() + "," + p[2].ToString() + ") ";
        }
        list.count = list.classes.Count();
        JsonFileLoader<ODOHotelList>.JsonSaveFile(ODConfigData.ConfigDir() + "/hotels.json", list);
        m_LastBridgeResult = "found " + list.count.ToString() + " hotels: " + summary;
        Print("[DayZOpenDrone] list_hotels: " + m_LastBridgeResult);
    }

    void TickHoldPlayer()
    {
        if (!m_HoldEnabled || m_HoldPlainId == "")
            return;
        PlayerBase pb = FindHumanByPlainId(m_HoldPlainId);
        if (!pb)
            return;
        vector cur = pb.GetPosition();
        float dx = cur[0] - m_HoldPos[0];
        float dz = cur[2] - m_HoldPos[2];
        float dy = Math.AbsFloat(cur[1] - m_HoldPos[1]);
        if (Math.Sqrt((dx * dx) + (dz * dz)) > 0.65 || dy > 1.2)
            pb.SetPosition(m_HoldPos);
        pb.SetDirection(Vector(ODMath.SinDeg(m_HoldYaw), 0.0, ODMath.CosDeg(m_HoldYaw)));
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
            string tierForDeploy = "recon";
            if (cmd.param != "")
                tierForDeploy = ODDroneSpec.NormalizeTier(cmd.param);
            ODDroneFlight d = LaunchDrone(Vector(ax, 0.0, az), owner, owner, mode, false, tierForDeploy);
            if (d)
            {
                if (cmd.value > 0.0)
                    d.targetAltAgl = ODMath.ClampFloat(cmd.value, d.minAltAgl, d.maxAltAgl);
                if (cmd.y > 1.0)
                {
                    float yGround = GetGame().SurfaceY(ax, az);
                    d.entity.SetPosition(Vector(ax, yGround + cmd.y, az));
                }
                    m_LastBridgeResult = "deployed AI drone " + d.id + " tier " + d.tier;
            }
            else
            {
                m_LastBridgeResult = "deploy_ai failed";
            }
        }
        else if (cmd.action == "spawn_drone")
        {
            float sx = cmd.x;
            float sz = cmd.z;
            if (sx == 0.0 && sz == 0.0)
            {
                sx = 10640.0;
                sz = 2420.0;
            }
            string stier = cmd.param;
            if (stier == "")
                stier = "recon";
            ODDroneFlight sd = SpawnParkedDrone(Vector(sx, 0.0, sz), stier, cmd.y);
            if (sd)
                m_LastBridgeResult = "spawned parked " + sd.tier + " drone " + sd.id + " at <" + sd.entity.GetPosition().ToString() + ">";
        }
        else if (cmd.action == "claim_nearby")
        {
            vector cc = Vector(cmd.x, 0.0, cmd.z);
            PlayerBase hpc = FindHumanByPlainId(cmd.owner);
            if (cc[0] == 0.0 && cc[2] == 0.0 && hpc)
                cc = hpc.GetPosition();
            ODDroneFlight claimed = ClaimNearbyParked(cmd.owner, cc, cmd.value);
            if (claimed)
            {
                m_LastBridgeResult = "claimed drone " + claimed.id + " (" + claimed.tier + ") for " + cmd.owner;
                SendPilotStatus(claimed);
            }
        }
        else if (cmd.action == "deploy_human")
        {
            PlayerBase hp = FindHumanByPlainId(cmd.owner);
            if (hp)
            {
                if (cmd.param != "")
                    SetSelectedTier(cmd.owner, cmd.param);
                ODDroneFlight hd = LaunchForPlayer(hp);
                if (hd)
                    m_LastBridgeResult = "deployed human drone " + hd.id + " tier " + hd.tier;
            }
            else
            {
                m_LastBridgeResult = "player not found for deploy_human";
            }
        }
        else if (cmd.action == "list_hotels")
        {
            vector hc = Vector(cmd.x, 0.0, cmd.z);
            if (hc[0] == 0.0 && hc[2] == 0.0)
                hc = Vector(6600.0, 0.0, 2600.0);
            ListHotelsAround(hc, cmd.value);
        }
        else if (cmd.action == "hold_player")
        {
            if (cmd.param == "off")
            {
                m_HoldEnabled = false;
                m_HoldPlainId = "";
                m_LastBridgeResult = "released player hold for " + cmd.owner;
            }
            else
            {
                m_HoldPlainId = cmd.owner;
                m_HoldEnabled = true;
                m_HoldYaw = cmd.yawRate;
                PlayerBase holdPb = FindHumanByPlainId(cmd.owner);
                if (cmd.x != 0.0 || cmd.z != 0.0)
                    m_HoldPos = Vector(cmd.x, cmd.y, cmd.z);
                else if (holdPb)
                    m_HoldPos = holdPb.GetPosition();
                m_LastBridgeResult = "holding player " + cmd.owner + " at " + m_HoldPos.ToString() + " yaw=" + m_HoldYaw.ToString();
                Print("[DayZOpenDrone] " + m_LastBridgeResult);
            }
        }
        else if (cmd.action == "npc_pilot_ride")
        {
            ODDroneFlight nprd = FindDroneById(cmd.droneId);
            if (!nprd && m_Drones.Count() > 0)
                nprd = m_Drones.Get(0);
            PlayerBase hideP = FindHumanByPlainId(cmd.owner);
            if (hideP)
                hideP.SetInvisible(true);
            if (nprd && nprd.entity)
            {
                if (cmd.yawRate != 0.0)
                    nprd.yaw = cmd.yawRate;
                PlayerBase npilP = PlayerBase.Cast(nprd.pilotNpc);
                if (!npilP)
                {
                    vector np0 = nprd.entity.GetPosition();
                    Object no = GetGame().CreateObject("SurvivorM_Mirek", Vector(np0[0], np0[1] + 0.3, np0[2]), false, true, true);
                    nprd.pilotNpc = no;
                    npilP = PlayerBase.Cast(no);
                }
                if (npilP)
                {
                    npilP.SetAllowDamage(false);
                    npilP.SetInvisible(false);
                    npilP.SetPosition(Vector(nprd.entity.GetPosition()[0], nprd.entity.GetPosition()[1] + 0.15, nprd.entity.GetPosition()[2]));
                    m_LastBridgeResult = "npc_pilot_ride spawned on " + nprd.id;
                }
                else
                {
                    m_LastBridgeResult = "npc_pilot_ride failed CreateObject SurvivorM_Mirek";
                }
                Print("[DayZOpenDrone] " + m_LastBridgeResult);
            }
        }
        else if (cmd.action == "ride_drone")
        {
            ODDroneFlight rd = FindDroneById(cmd.droneId);
            PlayerBase rrp = FindHumanByPlainId(cmd.owner);
            if (rd && rd.entity)
                rrp = EnsureLivingProtected(rrp, rd.entity.GetPosition());
            if (rd && rd.entity && rrp)
            {
                if (m_HoldEnabled && m_HoldPlainId == cmd.owner)
                    m_HoldEnabled = false;
                rrp.SetInvisible(true);
                rd.riderStartPos = rrp.GetPosition();
                rd.riderPlainId = cmd.owner;
                if (cmd.yawRate != 0.0)
                    rd.yaw = cmd.yawRate;
                float hoverTarget = rd.entity.GetPosition()[1] + 5.0;
                if (cmd.fwd != 0.0)
                    rd.riderYOffset = cmd.fwd;
                if (cmd.strafe != 0.0)
                    rd.riderBackOff = cmd.strafe;
                if (cmd.value > 0.5)
                    hoverTarget = cmd.value;
                rd.hoverAbsY = hoverTarget;
                rd.targetAltAgl = hoverTarget - GetGame().SurfaceY(rd.entity.GetPosition()[0], rd.entity.GetPosition()[2]);
                rd.mode = "hover";
                rd.lastResult = "player riding drone (hover)";
                m_LastBridgeResult = "rider " + cmd.owner + " mounted on " + rd.id;
                Print("[DayZOpenDrone] " + m_LastBridgeResult + " hoverY=" + hoverTarget.ToString());
            }
            else
            {
                m_LastBridgeResult = "ride_drone failed: drone or rider not found";
            }
        }
        else if (cmd.action == "dismount_drone")
        {
            ODDroneFlight dd = FindMountedDroneForRider(cmd.owner);
            if (cmd.droneId != "")
                dd = FindDroneById(cmd.droneId);
            if (dd)
            {
                Transport ddsv = Transport.Cast(dd.seatVeh);
                if (ddsv)
                {
                    ddsv.CrewGetOut(0);
                    GetGame().ObjectDelete(dd.seatVeh);
                    dd.seatVeh = null;
                }
                if (dd.riderStartPos[0] != 0.0 || dd.riderStartPos[2] != 0.0)
                {
                    PlayerBase rdp = FindHumanByPlainId(cmd.owner);
                    if (rdp)
                        rdp.SetPosition(dd.riderStartPos);
                }
                dd.riderPlainId = "";
                if (cmd.param == "land")
                    dd.mode = "land";
                m_LastBridgeResult = "dismounted rider from " + dd.id;
            }
        }
        else if (cmd.action == "fleet_spawn")
        {
            string ftier = cmd.param;
            if (ftier == "")
                ftier = "recon";
            float frad = cmd.value;
            if (frad < 2.0)
                frad = 10.0;
            float fphase = cmd.yawRate;
            vector anchorP = Vector(cmd.x, 0.0, cmd.z);
            PlayerBase apb = FindHumanByPlainId(cmd.owner);
            if (apb)
                anchorP = apb.GetPosition();
            vector startP = Vector(anchorP[0] + (ODMath.SinDeg(fphase) * frad), anchorP[1] + cmd.y, anchorP[2] + (ODMath.CosDeg(fphase) * frad));
            string tag = "ai:fleet:" + m_NextDroneNum.ToString();
            ODDroneFlight fd = LaunchDrone(startP, tag, tag, "hover", false, ftier);
            if (fd)
            {
                fd.hoverAbsY = anchorP[1] + cmd.y;
                fd.fleetAnchorPlainId = cmd.owner;
                fd.orbitRadius = frad;
                fd.orbitHeightOff = cmd.y;
                fd.orbitPhaseDeg = fphase;
                fd.orbitSpeedDeg = 10.0;
                fd.mode = "fleet_orbit";
                fd.lastResult = "flying in fleet formation";
                m_LastBridgeResult = "spawned fleet member " + fd.id + " (" + ftier + ")";
                ExportState();
            }
        }
        else if (cmd.action == "camera_orbit")
        {
            m_CamYawOff = cmd.yawRate;
            if (cmd.value >= 4.0 && cmd.value <= 60.0)
                m_CamDist = cmd.value;
            m_CamHeight = ODMath.ClampFloat(cmd.y, -6.0, 25.0);
            m_LastBridgeResult = "camera orbit updated";
        }
        else if (cmd.action == "despawn_mount")
        {
            if (cmd.droneId == "all" || cmd.droneId == "")
            {
                for (int di = m_Mounts.Count() - 1; di >= 0; di--)
                {
                    ODRidableMount dm0 = m_Mounts.Get(di);
                    if (dm0)
                        dm0.DeleteParts();
                    m_Mounts.Remove(di);
                }
            }
            else
            {
                for (int dj = m_Mounts.Count() - 1; dj >= 0; dj--)
                {
                    ODRidableMount dm1 = m_Mounts.Get(dj);
                    if (dm1 && dm1.id == cmd.droneId)
                    {
                        dm1.DeleteParts();
                        m_Mounts.Remove(dj);
                    }
                }
            }
            m_LastBridgeResult = "despawned mount(s) " + cmd.droneId;
        }
        else if (cmd.action == "spawn_mount")
        {
            ODRidableMount sm = SpawnRidableMount(Vector(cmd.x, 0.0, cmd.z), cmd.y);
            if (sm)
                m_LastBridgeResult = "spawned 8-blade mount " + sm.id;
        }
        else if (cmd.action == "mount")
        {
            ODRidableMount mm = FindMountById(cmd.droneId);
            PlayerBase riderPb = FindHumanByPlainId(cmd.owner);
            if (mm && riderPb)
            {
                if (m_HoldEnabled && m_HoldPlainId == cmd.owner)
                    m_HoldEnabled = false;
                mm.riderPlainId = cmd.owner;
                if (cmd.yawRate != 0.0)
                    mm.yaw = cmd.yawRate;
                mm.mode = "takeoff";
                mm.targetY = mm.pos[1] + 4.5;
                if (cmd.value > 0.5)
                    mm.targetY = cmd.value;
                mm.lastResult = "mounted player; 8 rotors spinning up for takeoff";
                m_LastBridgeResult = "mounted rider on " + mm.id;
                Print("[DayZOpenDrone] " + m_LastBridgeResult + " targetY=" + mm.targetY.ToString());
            }
            else
            {
                m_LastBridgeResult = "mount or rider not found for mount action";
            }
        }
        else if (cmd.action == "ride_move")
        {
            ODRidableMount rm = FindMountById(cmd.droneId);
            if (rm)
            {
                float rdur = cmd.value;
                if (rdur <= 0.0)
                    rdur = 3.0;
                ApplyMountMove(rm, cmd.fwd, cmd.strafe, cmd.climb, cmd.yawRate, rdur);
                m_LastBridgeResult = "mount manual move started";
            }
        }
        else if (cmd.action == "ride_hover")
        {
            ODRidableMount hm = FindMountById(cmd.droneId);
            if (hm)
            {
                hm.mode = "hover";
                hm.hoverY = hm.pos[1];
                hm.lastResult = "holding hover beside rider";
                m_LastBridgeResult = hm.lastResult;
            }
        }
        else if (cmd.action == "dismount")
        {
            ODRidableMount dm = FindMountById(cmd.droneId);
            if (!dm)
                dm = FindMountByRider(cmd.owner);
            if (dm)
                DismountMount(dm);
            m_LastBridgeResult = "dismounted";
        }
        else if (cmd.action == "protect_player")
        {
            PlayerBase ppb = FindHumanByPlainId(cmd.owner);
            if (ppb)
            {
                bool allowDmg = cmd.param != "off";
                ppb.SetAllowDamage(!allowDmg);
                if (!allowDmg && ppb.IsAlive())
                {
                    ppb.SetHealth("", "Health", 100.0);
                    ppb.SetHealth("", "Blood", 5000.0);
                }
                m_LastBridgeResult = "protect_player allowDamage=" + allowDmg.ToString();
            }
            else
            {
                m_LastBridgeResult = "protect_player failed: player not found";
            }
        }
        else if (cmd.action == "revive_player")
        {
            PlayerBase rpb = EnsureLivingProtected(FindHumanByPlainId(cmd.owner), Vector(cmd.x, cmd.y, cmd.z));
            if (rpb)
                m_LastBridgeResult = "revive_player ok pos=" + rpb.GetPosition().ToString();
            else
                m_LastBridgeResult = "revive_player failed";
        }
        else if (cmd.action == "clear_sky")
        {
            m_ClearSkyEnabled = true;
            m_ClearSkyHour = cmd.value;
            if (m_ClearSkyHour < 1.0 || m_ClearSkyHour > 23.0)
                m_ClearSkyHour = 15.4;
            SetClearSky(m_ClearSkyHour);
            m_LastBridgeResult = "clear sky set";
        }
        else if (cmd.action == "follow_bot")
        {
            m_FollowBotId = cmd.param;
            m_SpectatorPlainId = cmd.owner;
            if (cmd.yawRate != 0.0)
                m_ChaseCamYaw = cmd.yawRate;
            m_ChaseMountId = "";
            m_ChaseCamEnabled = m_FollowBotId != "";
            m_FollowLastReadMs = 0.0;
            m_LastBridgeResult = "follow_bot target=" + m_FollowBotId + " enabled=" + m_ChaseCamEnabled.ToString();
        }
        else if (cmd.action == "set_chase_cam")
        {
            m_FollowBotId = "";
            m_SpectatorPlainId = cmd.owner;
            m_ChaseCamEnabled = cmd.param != "off";
            m_ChaseMountId = cmd.droneId;
            if (cmd.yawRate != 0.0)
                m_ChaseCamYaw = cmd.yawRate;
            m_LastBridgeResult = "chase cam set enabled=" + m_ChaseCamEnabled.ToString() + " mount=" + m_ChaseMountId;
            if (!m_ChaseCamEnabled && cmd.owner != "")
            {
                PlayerBase csp = FindHumanByPlainId(cmd.owner);
                if (csp)
                    SendIdleStatusToPlayer(csp);
            }
        }
        else if (cmd.action == "teleport_roof")
        {
            PlayerBase tpP = FindHumanByPlainId(cmd.owner);
            if (!tpP)
            {
                array<Man> tmps = new array<Man>();
                GetGame().GetPlayers(tmps);
                if (tmps.Count() > 0)
                    tpP = PlayerBase.Cast(tmps.Get(0));
            }
            vector sc = Vector(cmd.x, 0.0, cmd.z);
            if (sc[0] == 0.0 && sc[2] == 0.0)
                sc = Vector(7000.0, 0.0, 3000.0);
            TeleportPlayerToRoof(tpP, cmd.param, sc, cmd.value, cmd.yawRate);
        }
        else if (cmd.action == "bind_ai_owner")
        {
            if (cmd.owner != "" && cmd.param != "")
                m_AiOwnerBind.Set(cmd.owner, cmd.param);
            m_LastBridgeResult = "bound AI tag " + cmd.owner + " to player " + cmd.param;
        }
        else if (cmd.action == "set_spectator")
        {
            string oldSpId = m_SpectatorPlainId;
            m_SpectatorPlainId = cmd.owner;
            m_SpectatorDroneId = cmd.droneId;
            m_SpectatorTarget = cmd.param;
            if (m_SpectatorTarget == "")
                m_SpectatorTarget = "auto";
            if (m_SpectatorPlainId == "" && oldSpId != "")
            {
                PlayerBase oldSp = FindHumanByPlainId(oldSpId);
                if (oldSp)
                    SendIdleStatusToPlayer(oldSp);
            }
            m_LastBridgeResult = "spectator configured for " + m_SpectatorPlainId + " target drone=" + m_SpectatorDroneId;
        }
        else if (cmd.action == "set_battery")
        {
            if (cmd.param == "drone")
            {
                int nDb = SetDroneBatteryPct(cmd.droneId, cmd.value);
                if (nDb > 0)
                    m_LastBridgeResult = "drone battery set to " + cmd.value.ToString() + " for " + nDb.ToString() + " drone(s)";
                else
                    m_LastBridgeResult = "no drone matched for set_battery drone";
            }
            else
            {
                PlayerBase sbp = FindHumanByPlainId(cmd.owner);
                if (sbp)
                {
                    if (SetGearBatteryPct(sbp, cmd.param, cmd.value))
                        m_LastBridgeResult = "battery set for " + cmd.param;
                    else
                        m_LastBridgeResult = "battery not found for " + cmd.param;
                    SendIdleStatusToPlayer(sbp);
                }
                else
                {
                    m_LastBridgeResult = "player not found for set_battery";
                }
            }
        }
        else if (cmd.action == "set_battery_drain")
        {
            m_BatteryDrainEnabled = cmd.param != "off";
            if (m_BatteryDrainEnabled)
            {
                m_LastBridgeResult = "battery drain on";
            }
            else
            {
                int nCharged = SetDroneBatteryPct("all", 100.0);
                m_LastBridgeResult = "battery drain off; charged " + nCharged.ToString() + " drone(s) to 100";
            }
        }
        else if (cmd.action == "set_class")
        {
            SetSelectedTier(cmd.owner, cmd.param);
            m_LastBridgeResult = "selected drone class: " + GetSelectedTier(cmd.owner);
        }
        else if (cmd.action == "give_gear")
        {
            PlayerBase gg = FindHumanByPlainId(cmd.owner);
            if (gg)
            {
                GiveGearToPlayer(gg, cmd.param != "nobat");
                m_LastBridgeResult = "gave controller, headset, and batteries";
            }
            else
            {
                m_LastBridgeResult = "player not found for give_gear";
            }
        }
        else if (cmd.action == "give_headset")
        {
            PlayerBase gh = FindHumanByPlainId(cmd.owner);
            if (gh)
            {
                GiveHeadsetToPlayer(gh, cmd.param != "nobat");
                m_LastBridgeResult = "gave headset with battery";
            }
            else
            {
                m_LastBridgeResult = "player not found for give_headset";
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
            else if (cmd.action == "despawn")
            {
                m_LastBridgeResult = "despawned drone " + target.id;
                Transport tdsv = Transport.Cast(target.seatVeh);
                if (tdsv)
                    tdsv.CrewGetOut(0);
                if (target.seatVeh)
                    GetGame().ObjectDelete(target.seatVeh);
                target.seatVeh = null;
                if (target.pilotNpc)
                    GetGame().ObjectDelete(target.pilotNpc);
                target.pilotNpc = null;
                target.DeleteRotorVisuals();
                if (target.entity)
                    GetGame().ObjectDelete(target.entity);
                target.entity = null;
                for (int ri = 0; ri < m_Drones.Count(); ri++)
                {
                    if (m_Drones.Get(ri) == target)
                    {
                        m_Drones.Remove(ri);
                        break;
                    }
                }
            }
            else
            {
                if (target.isHumanPilot && cmd.action != "land" && cmd.action != "hover" && cmd.action != "rtl")
                {
                    PlayerBase hOwner = FindHumanByPlainId(target.pilotId);
                    string hbWhy = "";
                    if (!CanPilotHuman(hOwner, hbWhy))
                    {
                        target.lastResult = "control blocked: " + hbWhy;
                        m_LastBridgeResult = target.lastResult;
                        ExportState();
                        return;
                    }
                }
                if (cmd.action == "move")
                {
                    if (target.mode == "landed")
                    {
                        target.mode = "takeoff";
                        target.targetAltAgl = 8.0;
                        target.despawnOnLand = false;
                    }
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
                else if (cmd.action == "return_land")
                {
                    if (cmd.x != 0.0 || cmd.z != 0.0)
                        target.targetPos = Vector(cmd.x, GetGame().SurfaceY(cmd.x, cmd.z), cmd.z);
                    target.despawnOnLand = false;
                    target.mode = "return_land";
                    target.lastResult = "returning to owner position to land";
                    m_LastBridgeResult = target.lastResult;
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
            batch.classes.Insert(d.tier);
            batch.camModes.Insert(d.camMode);
            batch.mortars.Insert(d.mortarCount);
            batch.mortarMax.Insert(d.mortarMax);
        }
        batch.count = batch.ids.Count();
        batch.bridgeSeq = m_LastBridgeSeq;
        batch.lastBridgeResult = m_LastBridgeResult;
        batch.moveTicks = m_TickCount;
        batch.serverTimeMs = GetGame().GetTime();
        JsonFileLoader<ODBatchDroneState>.JsonSaveFile(ODConfigData.ConfigDir() + "/drone_state.json", batch);

        ODPilotGearBatch gearBatch = new ODPilotGearBatch();
        gearBatch.serverTimeMs = GetGame().GetTime();
        array<Man> gearPlayers = new array<Man>();
        GetGame().GetPlayers(gearPlayers);
        for (int g = 0; g < gearPlayers.Count(); g++)
        {
            PlayerBase gp = PlayerBase.Cast(gearPlayers.Get(g));
            if (!gp || !gp.GetIdentity())
                continue;
            EntityAI ctrl = FindControllerOnPlayer(gp);
            EntityAI hs = FindWornHeadset(gp);
            if (!ctrl && !hs && !FindDroneForOwner(gp.GetIdentity().GetPlainId()))
                continue;
            ODPilotGearEntry entry = new ODPilotGearEntry();
            entry.plainId = gp.GetIdentity().GetPlainId();
            entry.name = gp.GetIdentity().GetPlainName();
            entry.controllerOnPlayer = ctrl != null;
            entry.headsetWorn = hs != null;
            entry.controllerInHands = gp.GetHumanInventory().GetEntityInHands() != null && gp.GetHumanInventory().GetEntityInHands().GetType() == "OD_DroneController";
            entry.ctrlBattPct = BatteryPctOf(ctrl);
            entry.headsetBattPct = BatteryPctOf(hs);
            string why = "";
            entry.controlOk = CanPilotHuman(gp, why);
            entry.blockReason = why;
            gearBatch.players.Insert(entry);
        }
        JsonFileLoader<ODPilotGearBatch>.JsonSaveFile(ODConfigData.ConfigDir() + "/pilot_gear.json", gearBatch);

        ODMountStateList msList = new ODMountStateList();
        for (int mi = 0; mi < m_Mounts.Count(); mi++)
        {
            ODRidableMount mm2 = m_Mounts.Get(mi);
            if (!mm2)
                continue;
            msList.ids.Insert(mm2.id);
            msList.modes.Insert(mm2.mode);
            msList.riders.Insert(mm2.riderPlainId);
            msList.xs.Insert(Math.Round(mm2.pos[0] * 10.0) / 10.0);
            msList.ys.Insert(Math.Round(mm2.pos[1] * 10.0) / 10.0);
            msList.zs.Insert(Math.Round(mm2.pos[2] * 10.0) / 10.0);
            msList.yaws.Insert(Math.Round(mm2.yaw * 10.0) / 10.0);
            msList.results.Insert(mm2.lastResult);
        }
        msList.count = msList.ids.Count();
        JsonFileLoader<ODMountStateList>.JsonSaveFile(ODConfigData.ConfigDir() + "/mounts.json", msList);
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
