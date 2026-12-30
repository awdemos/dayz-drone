class ODDroneManager
{
    protected static ref ODDroneManager s_Instance;
    protected ref array<ref ODDroneFlight> m_Drones = new array<ref ODDroneFlight>();
    protected ref array<ref ODMortarDrop> m_Drops = new array<ref ODMortarDrop>();
    protected ref map<string, string> m_PilotTiers = new map<string, string>();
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
    protected string m_SpectatorDroneId = "";
    protected string m_SpectatorTarget = "auto";
    protected float m_LastSpectatorIdleMs = 0.0;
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
        m_LastBatteryMs = m_LastTickMs;
        m_LastGearStatusMs = m_LastTickMs;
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
        EntityAI ent = EntityAI.Cast(GetGame().CreateObject(className, sp, false, true));
        if (!ent)
        {
            Print("[DayZOpenDrone] ERROR: CreateObject " + className + " failed; falling back to OD_Drone");
            ent = EntityAI.Cast(GetGame().CreateObject("OD_Drone", sp, false, true));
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
        d.entity = ent;
        d.isHumanPilot = isHumanPilot;
        d.targetAltAgl = 8.0;
        d.mode = initialMode;
        d.lastResult = "launched " + ODDroneSpec.LabelForTier(tier) + " drone " + droneId;
        m_Drones.Insert(d);
        Print("[DayZOpenDrone] Launched " + droneId + " (" + d.droneClass + ", scale " + scale.ToString() + ", mortars " + d.mortarCount.ToString() + ") for " + pilotName + " at " + sp.ToString());
        return d;
    }

    ODDroneFlight SpawnParkedDrone(vector pos, string tierIn)
    {
        string tier = ODDroneSpec.NormalizeTier(tierIn);
        string className = ODDroneSpec.ClassForTier(tier);
        float scale = ODDroneSpec.ScaleFor(tier);
        string droneId = "odrone_" + m_NextDroneNum.ToString();
        m_NextDroneNum = m_NextDroneNum + 1;

        float sy = GetGame().SurfaceY(pos[0], pos[2]);
        vector sp = Vector(pos[0], sy + 0.35, pos[2]);
        EntityAI ent = EntityAI.Cast(GetGame().CreateObject(className, sp, false, true));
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
        d.entity = ent;
        d.isHumanPilot = false;
        d.mode = "landed";
        d.landedAtMs = 0.0;
        d.despawnOnLand = false;
        d.targetAltAgl = 8.0;
        d.lastResult = "parked on ground; unclaimed";
        m_Drones.Insert(d);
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
        best.targetAltAgl = 8.0;
        best.despawnOnLand = false;
        best.landedAtMs = 0.0;
        vector bp = best.entity.GetPosition();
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

    void GiveGearToPlayer(PlayerBase pb, bool withBatteries = true)
    {
        if (!pb)
            return;
        GiveHeadsetToPlayer(pb, withBatteries);
        GiveControllerToPlayer(pb, withBatteries);
        SendIdleStatusToPlayer(pb);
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

        for (int i = m_Drones.Count() - 1; i >= 0; i--)
        {
            ODDroneFlight d = m_Drones.Get(i);
            if (!d || !d.entity)
            {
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
            if (d.despawnOnLand && d.mode == "landed" && d.landedAtMs > 0.0 && nowMs - d.landedAtMs > 2500.0)
            {
                GetGame().ObjectDelete(d.entity);
                m_Drones.Remove(i);
                continue;
            }

            if (ODMath.ModInt(m_TickCount + i, 2) == 0)
                SendPilotStatus(d);
        }
        StepDrops(dt);
        TickSpectator(nowMs);
    }

    void StepDrone(ODDroneFlight d, float dt, float nowMs)
    {
        vector pos = d.entity.GetPosition();
        float sy = GetGame().SurfaceY(pos[0], pos[2]);
        float curAlt = pos[1] - sy;
        float maxSpd = d.maxSpeedMs;
        float maxClimb = d.maxClimbMs;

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
                d.targetAltAgl = ODMath.ClampFloat(pos[1] - sy, d.minAltAgl, d.maxAltAgl);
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

        float drain = m_Cfg.batteryDrainPctPerMin * (dt / 60.0);
        d.battery = ODMath.ClampFloat(d.battery - drain, 0.0, 100.0);
        if (d.battery <= 0.01 && d.mode != "land" && d.mode != "landed")
        {
            d.mode = "land";
            d.despawnOnLand = false;
            d.lastResult = "battery empty; forced landing";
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

    void TickSpectator(float nowMs)
    {
        if (m_SpectatorPlainId == "")
            return;
        if (ODMath.ModInt(m_TickCount, 2) != 0)
            return;
        PlayerBase sp = FindHumanByPlainId(m_SpectatorPlainId);
        if (!sp || !sp.GetIdentity())
            return;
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
            ODDroneFlight sd = SpawnParkedDrone(Vector(sx, 0.0, sz), stier);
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
