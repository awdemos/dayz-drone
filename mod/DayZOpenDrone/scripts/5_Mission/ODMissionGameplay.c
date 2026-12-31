
class ODLocalDroneVis
{
    string id = "";
    Object body = null;
    Object seat = null;
    ref array<Object> bladesA = new array<Object>();
    ref array<Object> bladesB = new array<Object>();
    ref array<Object> pods = new array<Object>();
    ref array<Object> spokes = new array<Object>();
    vector curPos = vector.Zero;
    float curYaw = 0.0;
    bool inited = false;
    int builtCount = 0;
    int builtTier = -1;
    float m_RawMinY = 0.0;
    float m_RawMaxY = 1.0;
    float m_Scale = 1.0;

    void ClearParts(bool alsoBody)
    {
        for (int a = 0; a < bladesA.Count(); a++)
        {
            if (bladesA.Get(a))
                GetGame().ObjectDelete(bladesA.Get(a));
        }
        for (int b = 0; b < bladesB.Count(); b++)
        {
            if (bladesB.Get(b))
                GetGame().ObjectDelete(bladesB.Get(b));
        }
        for (int c = 0; c < pods.Count(); c++)
        {
            if (pods.Get(c))
                GetGame().ObjectDelete(pods.Get(c));
        }
        for (int e = 0; e < spokes.Count(); e++)
        {
            if (spokes.Get(e))
                GetGame().ObjectDelete(spokes.Get(e));
        }
        bladesA.Clear();
        bladesB.Clear();
        pods.Clear();
        spokes.Clear();
        builtCount = 0;
        if (alsoBody && body)
        {
            GetGame().ObjectDelete(body);
            body = null;
        }
        if (alsoBody && seat)
        {
            GetGame().ObjectDelete(seat);
            seat = null;
        }
        inited = false;
    }

    void Cleanup()
    {
        ClearParts(true);
    }

    void EnsureBuilt(int nRotors, int tierIdx)
    {
        if (builtCount == nRotors && builtTier == tierIdx && body)
            return;
        ClearParts(true);
        string bcls = "OD_Drone";
        if (tierIdx == 0)
            bcls = "OD_VisTiny";
        else if (tierIdx == 2)
            bcls = "OD_VisHeavy";
        else if (tierIdx == 3)
            bcls = "OD_VisBabaYaga";
        else
            bcls = "OD_VisRecon";
        body = GetGame().CreateObject(bcls, Vector(0, -500, 0), true, false, false);
        builtCount = nRotors;
        builtTier = tierIdx;
        float rawSpan = 0.0;
        vector cbMin = vector.Zero;
        vector cbMax = vector.Zero;
        vector cb[2];
        if (body && body.GetCollisionBox(cb))
        {
            cbMin = cb[0];
            cbMax = cb[1];
            m_RawMinY = cbMin[1];
            m_RawMaxY = cbMax[1];
            rawSpan = cbMax[0] - cbMin[0];
        }
        float wantSpan = TargetSpanForTier(tierIdx);
        if (rawSpan > 0.05)
            m_Scale = ODMath.ClampFloat(wantSpan / rawSpan, 0.1, 80.0);
        else
            m_Scale = DefaultScaleForTier(tierIdx);
        Print("[ODBOUNDS] tier=" + tierIdx.ToString() + " min=" + cbMin.ToString() + " max=" + cbMax.ToString() + " rawSpan=" + rawSpan.ToString() + " scale=" + m_Scale.ToString());
    }

    float TargetSpanForTier(int tierIdx)
    {
        if (tierIdx == 0)
            return 3.2;
        if (tierIdx == 1)
            return 4.2;
        if (tierIdx == 2)
            return 5.4;
        return 6.4;
    }

    float DefaultScaleForTier(int tierIdx)
    {
        if (tierIdx == 0)
            return 2.0;
        if (tierIdx == 1)
            return 4.0;
        if (tierIdx == 2)
            return 2.4;
        return 3.8;
    }

    float DeckY(float frac)
    {
        float bot = m_RawMinY * m_Scale;
        float h = (m_RawMaxY - m_RawMinY) * m_Scale;
        return curPos[1] + bot + (h * frac);
    }

    float podScaleInit(int t)
    {
        if (t == 0)
            return 0.28;
        if (t == 2)
            return 0.7;
        if (t == 3)
            return 1.1;
        return 0.45;
    }

    void Place(vector targetP, float targetYaw, float bodyScale, float rotorRing, float podScale, float spinDeg, float timeslice)
    {
        if (!body)
            return;
        float aLerp = ODMath.ClampFloat(timeslice * 18.0, 0.0, 1.0);
        if (!inited)
        {
            curPos = targetP;
            curYaw = targetYaw;
            inited = true;
        }
        else
        {
            curPos = curPos + (targetP - curPos) * aLerp;
            float yd = ODMath.Wrap360(targetYaw - curYaw);
            if (yd > 180.0)
                yd = yd - 360.0;
            curYaw = ODMath.Wrap360(curYaw + (yd * aLerp));
        }
        body.SetPosition(curPos);
        body.SetDirection(Vector(ODMath.SinDeg(curYaw), 0.0, ODMath.CosDeg(curYaw)));
        body.SetScale(m_Scale);
    }

    float VisScaleForTier()
    {
        return m_Scale;
    }
}

class ODRiderSitScript : HumanCommandScript
{
    vector seatPos = vector.Zero;
    float seatYaw = 0.0;

    void ODRiderSitScript(Human pHuman)
    {
    }

    override int GetCurrentStance()
    {
        return DayZPlayerConstants.STANCEIDX_CROUCH;
    }

    override int GetCurrentMovement()
    {
        return DayZPlayerConstants.MOVEMENT_IDLE;
    }

    override void PreAnimUpdate(float pDt)
    {
        PreAnim_CallCommand(DayZPlayerConstants.CMD_GESTUREFB_SITA, 0, 0.0);
        SetHeading(seatYaw);
    }

    override bool PostPhysUpdate(float pDt)
    {
        PostPhys_SetPosition(seatPos);
        PostPhys_LockRotation();
        return true;
    }
}

class ODClientController
{
    static ref ODClientController s_Instance = null;
    protected bool m_RpcRegistered = false;
    protected Camera m_FpvCam = null;
    protected bool m_FpvActive = false;
    protected ref array<ref TextWidget> m_HudLines = new array<ref TextWidget>();
    protected bool m_HudReady = false;
    protected bool m_PrevF = false;
    protected bool m_PrevG = false;
    protected bool m_PrevN = false;
    protected bool m_PrevT = false;
    protected string m_AppliedCamMode = "day";
    protected string m_LocalTier = "recon";
    protected float m_LastInputMs = 0.0;
    protected float m_LastStatusMs = 0.0;
    protected ref ODFleetSyncParam m_FleetPkt;
    protected float m_FleetLastMs = 0.0;
    protected ref array<ref ODLocalDroneVis> m_LocalViss = new array<ref ODLocalDroneVis>();
    protected float m_BladeSpinDeg = 0.0;
    protected bool m_ChaseHudHidden = false;
    protected float m_Dx = 0.0;
    protected float m_Dy = 0.0;
    protected float m_Dz = 0.0;
    protected float m_DYaw = 0.0;
    protected float m_DBatt = 100.0;
    protected float m_DAlt = 0.0;
    protected float m_DSpeed = 0.0;
    protected float m_DBodyScale = 0.9;
    protected float m_CtrlBattPct = -1.0;
    protected float m_HeadsetBattPct = -1.0;
    protected int m_DMortars = 0;
    protected int m_DMortarMax = 0;
    protected bool m_DControlOk = false;
    protected bool m_DSpectate = false;
    protected bool m_DChaseCam = false;
    protected bool m_SitOnMount = false;
    protected float m_LastSitTryMs = 0.0;
    protected bool m_LastSitPlayOk = false;
    protected bool m_ChaseUiClean = false;
    protected ref ODRiderSitScript m_SitScriptCmd;
    protected float m_LastRiderLogMs = 0.0;
    protected bool m_SmoothCamInit = false;
    protected float m_DYawOffT = 0.0;
    protected float m_DDistT = 24.0;
    protected float m_DHeightT = 4.0;
    protected float m_SmX = 0.0;
    protected float m_SmY = 0.0;
    protected float m_SmZ = 0.0;
    protected float m_SmYawOff = 0.0;
    protected float m_SmDist = 24.0;
    protected float m_SmHeight = 4.0;
    Object m_PilotObj = null;
    protected bool m_PilotDressed = false;
    protected float m_PilotLogMs = 0.0;
    protected float m_SeatFrac = 1.0;
    protected float m_SeatExtraY = -0.05;
    protected string m_DBlockReason = "";
    protected string m_DMode = "";
    protected string m_DId = "";
    protected string m_DCamMode = "day";
    protected string m_DClassLabel = "";

    static ODClientController Get()
    {
        if (!s_Instance)
            s_Instance = new ODClientController();
        return s_Instance;
    }

    static void OnRpc(PlayerIdentity sender, Object target, int rpc_type, ParamsReadContext ctx)
    {
        if (GetGame().IsServer())
            return;
        if (rpc_type == OD_RPC_STATUS)
            ODClientController.Get().ReceiveStatus(ctx);
        else if (rpc_type == OD_RPC_FLEET_SYNC)
            ODClientController.Get().ReceiveFleetSync(ctx);
    }

    void EnsureInit()
    {
        if (m_RpcRegistered)
            return;
        DayZGame dz = DayZGame.Cast(GetGame());
        if (dz)
        {
            dz.Event_OnRPC.Insert(ODClientController.OnRpc);
            m_RpcRegistered = true;
        }
    }

    void EnsureHud()
    {
        if (m_HudReady)
            return;
        for (int i = 0; i < 7; i++)
        {
            int top = 132 + (i * 23);
            Widget w = GetGame().GetWorkspace().CreateWidget(TextWidgetTypeID, 10, top, 760, 22, WidgetFlags.VISIBLE | WidgetFlags.HEXACTPOS | WidgetFlags.VEXACTPOS | WidgetFlags.HEXACTSIZE | WidgetFlags.VEXACTSIZE | WidgetFlags.BLEND, 0xFFFFFFFF, 90 + i);
            TextWidget tw = TextWidget.Cast(w);
            if (tw)
            {
                tw.SetTextProportion(0.72);
                tw.SetColor(0xFFFFFFFF);
                tw.SetOutline(2, 0xFF000000);
                tw.SetShadow(2, 0xFF000000, 0.85, 1.0, 1.0);
                tw.SetText("");
                tw.Show(false);
            }
            m_HudLines.Insert(tw);
        }
        m_HudReady = true;
    }

    void ReceiveStatus(ParamsReadContext ctx)
    {
        ODStatusParam st = new ODStatusParam();
        if (!ctx.Read(st))
            return;
        m_Dx = st.x;
        m_Dy = st.y;
        m_Dz = st.z;
        m_DYaw = st.yaw;
        m_DBatt = st.battery;
        m_DAlt = st.altAgl;
        m_DSpeed = st.speed;
        m_DMode = st.mode;
        m_DId = st.droneId;
        m_DCamMode = st.camMode;
        m_DClassLabel = st.classLabel;
        m_DMortars = st.mortarCount;
        m_DMortarMax = st.mortarMax;
        m_DBodyScale = st.bodyScale;
        m_CtrlBattPct = st.ctrlBattPct;
        m_HeadsetBattPct = st.headsetBattPct;
        m_DControlOk = st.controlOk;
        m_DSpectate = st.spectate;
        m_DChaseCam = st.chaseCam;
        m_SitOnMount = st.sitOnMount;
        m_DYawOffT = st.camYawOff;
        if (st.camDist > 0.5)
            m_DDistT = st.camDist;
        m_DHeightT = st.camHeight;
        m_DBlockReason = st.blockReason;
        if (st.tier != "")
            m_LocalTier = st.tier;
        m_LastStatusMs = GetGame().GetTime();
    }

    void ReceiveFleetSync(ParamsReadContext ctx)
    {
        ODFleetSyncParam pkt = new ODFleetSyncParam();
        if (!ctx.Read(pkt))
            return;
        m_FleetPkt = pkt;
        m_FleetLastMs = GetGame().GetTime();
    }

    void UpdateSeatedPilot(ODLocalDroneVis mvis)
    {
        if (!mvis)
            return;
        float seatY = mvis.DeckY(m_SeatFrac) + m_SeatExtraY;
        vector seatW = Vector(mvis.curPos[0], seatY, mvis.curPos[2]);
        float syaw = ODMath.Wrap360(mvis.curYaw);
        if (!m_PilotObj)
        {
            m_PilotObj = GetGame().CreateObject("SurvivorM_Mirek", seatW, true, false, false);
            m_PilotDressed = false;
        }
        PlayerBase pPilot = PlayerBase.Cast(m_PilotObj);
        if (!pPilot)
            return;
        if (!m_PilotDressed)
        {
            m_PilotDressed = true;
            pPilot.SetAllowDamage(false);
            pPilot.SetHealth("", "Health", 100.0);
            pPilot.SetOrientation(Vector(syaw, 0.0, 0.0));
            EntityAI attLegs = pPilot.GetInventory().CreateAttachment("CargoPants_Black");
            EntityAI attTop = pPilot.GetInventory().CreateAttachment("Hoodie_Black");
            EntityAI attBoots = pPilot.GetInventory().CreateAttachment("CombatBoots_Black");
            Print("[ODPILOT] dressed legs=" + (attLegs != null).ToString() + " top=" + (attTop != null).ToString() + " boots=" + (attBoots != null).ToString());
        }
        vector curP = pPilot.GetPosition();
        float dxp = curP[0] - seatW[0];
        float dyp = curP[1] - seatW[1];
        float dzp = curP[2] - seatW[2];
        float d2 = (dxp * dxp) + (dyp * dyp) + (dzp * dzp);
        if (pPilot.GetCommand_Action() == null)
        {
            EmoteCB newCb = EmoteCB.Cast(pPilot.StartCommand_Action(DayZPlayerConstants.CMD_GESTUREFB_SITA, EmoteCB, DayZPlayerConstants.STANCEMASK_CROUCH));
            if (newCb)
            {
                newCb.m_IsFullbody = true;
                newCb.EnableCancelCondition(false);
            }
        }
        // Hard position lock: SetAligning alone does not translate the pilot root while
        // the SITA action is running, so drive SetPosition directly whenever the seat moves.
        if (d2 > 0.04)
            pPilot.SetPosition(seatW);
        EmoteCB actCb = EmoteCB.Cast(pPilot.GetCommand_Action());
        if (actCb)
        {
            vector dirW = Vector(ODMath.SinDeg(syaw), 0.0, ODMath.CosDeg(syaw));
            actCb.SetAligning(seatW, dirW);
        }
        float nowMs = GetGame().GetTime();
        if (nowMs - m_PilotLogMs > 3000.0)
        {
            m_PilotLogMs = nowMs;
            vector ppNow = pPilot.GetPosition();
            bool hasAct = pPilot.GetCommand_Action() != null;
            Print("[ODPILOT] act=" + hasAct.ToString() + " cmdId=" + pPilot.GetCurrentCommandID().ToString() + " pos=" + ppNow.ToString() + " seat=" + seatW.ToString() + " seatFrac=" + m_SeatFrac.ToString() + " scale=" + mvis.VisScaleForTier().ToString());
        }
    }

    void ClearDarkenPPE()
    {
        PPERequesterBase dd = PPERequesterBank.GetRequester(PPERequester_DeathDarkening);
        if (dd && dd.IsRequesterRunning())
            dd.Stop();
        PPEffects.SetDeathDarkening(0.0);
        GetGame().SetEVValue(0.0);
        UIManager uimClear = GetGame().GetUIManager();
        if (uimClear)
            uimClear.ScreenFadeOut(0);
    }

    void ClearSeatedPilot()
    {
        if (m_PilotObj)
        {
            GetGame().ObjectDelete(m_PilotObj);
            m_PilotObj = null;
        }
        m_PilotDressed = false;
    }

    ODLocalDroneVis FindVis(string vid)
    {
        for (int i = 0; i < m_LocalViss.Count(); i++)
        {
            if (m_LocalViss.Get(i).id == vid)
                return m_LocalViss.Get(i);
        }
        return null;
    }

    ODLocalDroneVis FindMotherLocalVis()
    {
        for (int mi = 0; mi < m_LocalViss.Count(); mi++)
        {
            ODLocalDroneVis v = m_LocalViss.Get(mi);
            if (v.builtTier == 3)
                return v;
        }
        return null;
    }

    void TickLocalDroneVisuals(float timeslice)
    {
        m_BladeSpinDeg = ODMath.Wrap360(m_BladeSpinDeg + timeslice * 950.0);
        float nowMs = GetGame().GetTime();
        bool live = m_FleetPkt != null && (nowMs - m_FleetLastMs) < 2500.0;
        if (!live)
        {
            for (int ci = 0; ci < m_LocalViss.Count(); ci++)
                m_LocalViss.Get(ci).Cleanup();
            m_LocalViss.Clear();
            return;
        }

        for (int vi = m_LocalViss.Count() - 1; vi >= 0; vi--)
        {
            ODLocalDroneVis vv = m_LocalViss.Get(vi);
            if (!m_FleetPkt.ids || m_FleetPkt.ids.Find(vv.id) < 0)
            {
                vv.Cleanup();
                m_LocalViss.Remove(vi);
            }
        }

        if (!m_FleetPkt.ids)
            return;
        for (int i = 0; i < m_FleetPkt.count && i < m_FleetPkt.ids.Count(); i++)
        {
            string vid = m_FleetPkt.ids.Get(i);
            ODLocalDroneVis v = FindVis(vid);
            if (!v)
            {
                v = new ODLocalDroneVis();
                v.id = vid;
                m_LocalViss.Insert(v);
            }
            v.EnsureBuilt(m_FleetPkt.rotorCounts.Get(i), m_FleetPkt.tiers.Get(i));
            v.Place(Vector(m_FleetPkt.xs.Get(i), m_FleetPkt.ys.Get(i), m_FleetPkt.zs.Get(i)), m_FleetPkt.yaws.Get(i), m_FleetPkt.bodyScales.Get(i), m_FleetPkt.rotorRings.Get(i), m_FleetPkt.podScales.Get(i), m_BladeSpinDeg, timeslice);
        }
    }

    void ApplyCameraPayload(string mode)
    {
        PPERequesterBase nv = PPERequesterBank.GetRequester(PPERequester_CameraNV);
        PPERequesterBase th = PPERequesterBank.GetRequester(ODPPEThermal);
        if (nv && nv.IsRequesterRunning())
            nv.Stop();
        if (th && th.IsRequesterRunning())
            th.Stop();
        if (mode == "night" && nv)
            nv.Start(new Param1<int>(PPERequester_CameraNV.NV_DEFAULT_OPTICS));
        else if (mode == "thermal" && th)
            th.Start(null);
        m_AppliedCamMode = mode;
    }

    vector FpvPosition()
    {
        float off = 0.2 + (m_DBodyScale * 0.35);
        return Vector(m_Dx, m_Dy + off, m_Dz);
    }

    void SetFpv(bool active)
    {
        m_FpvActive = active;
        if (m_FpvActive)
        {
            if (!m_FpvCam)
                m_FpvCam = Camera.Cast(GetGame().CreateObject("staticcamera", FpvPosition(), true));
            if (m_FpvCam)
            {
                m_FpvCam.SetPosition(FpvPosition());
                m_FpvCam.SetOrientation(Vector(m_DYaw, -12.0, 0.0));
                m_FpvCam.SetFOV(1.15);
                m_FpvCam.SetActive(true);
            }
            ApplyCameraPayload("day");
            m_DCamMode = "day";
        }
        else
        {
            ApplyCameraPayload("day");
            if (m_FpvCam)
            {
                m_FpvCam.SetActive(false);
                GetGame().ObjectDelete(m_FpvCam);
                m_FpvCam = null;
            }
        }
    }

    void ToggleFpv()
    {
        SetFpv(!m_FpvActive);
    }

    void SendAction(string action, string param = "")
    {
        PlayerBase pb = PlayerBase.Cast(GetGame().GetPlayer());
        if (!pb)
            return;
        ODInputParam p = new ODInputParam(0.0, 0.0, 0.0, 0.0, action, param);
        GetGame().RPCSingleParam(pb, OD_RPC_CONTROL, p, true, null);
    }

    bool IsHoldingController(PlayerBase pb)
    {
        if (!pb)
            return false;
        EntityAI hands = pb.GetHumanInventory().GetEntityInHands();
        if (!hands)
            return false;
        return hands.GetType() == "OD_DroneController";
    }

    bool IsWearingHeadset(PlayerBase pb)
    {
        if (!pb || !pb.GetInventory())
            return false;
        return pb.GetInventory().FindAttachment(InventorySlots.GetSlotIdFromString(OD_HEADSET_SLOT)) != null;
    }

    string PctText(float pct)
    {
        if (pct < 0.0)
            return "missing";
        return Math.Round(pct).ToString() + "%";
    }

    void CycleLocalTier()
    {
        array<string> order = ODDroneSpec.Tiers();
        int idx = 0;
        for (int i = 0; i < order.Count(); i++)
        {
            if (order.Get(i) == m_LocalTier)
                idx = i;
        }
        idx = ODMath.ModInt(idx + 1, order.Count());
        m_LocalTier = order.Get(idx);
    }

    void OnFrame(float timeslice)
    {
        if (GetGame().IsServer())
            return;
        TickLocalDroneVisuals(timeslice);
        PlayerBase pb = PlayerBase.Cast(GetGame().GetPlayer());
        if (!pb || !pb.GetIdentity())
        {
            if (m_FpvActive)
                SetFpv(false);
            for (int h = 0; h < m_HudLines.Count(); h++)
            {
                if (m_HudLines.Get(h))
                    m_HudLines.Get(h).Show(false);
            }
            return;
        }

        EnsureInit();
        EnsureHud();
        bool holding = IsHoldingController(pb);
        bool headsetWorn = IsWearingHeadset(pb);
        float nowMs = GetGame().GetTime();
        bool freshStatus = (nowMs - m_LastStatusMs) < 1200.0;
        bool controlReady = freshStatus && m_DControlOk && holding && headsetWorn;
        bool uiBusy = GetGame().GetUIManager().IsDialogVisible() || GetGame().GetUIManager().GetMenu() != null || GetGame().GetUIManager().IsCursorVisible();
        bool nowF = KeyState(KeyCode.KC_F) != 0;
        bool nowG = KeyState(KeyCode.KC_G) != 0;
        bool nowN = KeyState(KeyCode.KC_N) != 0;
        bool nowT = KeyState(KeyCode.KC_T) != 0;

        if (controlReady && !m_DSpectate && !uiBusy)
        {
            if (GetUApi().GetInputByID(UAReloadMagazine).LocalPress())
                SendAction("toggle_deploy");
            if (GetUApi().GetInputByID(UAPersonView).LocalPress())
                ToggleFpv();
            if (nowF && !m_PrevF)
                SendAction("cycle_mode");
            if (nowG && !m_PrevG)
                SendAction("drop_mortar");
            if (nowN && !m_PrevN)
                SendAction("cycle_camera");
            if (nowT && !m_PrevT)
            {
                CycleLocalTier();
                SendAction("set_class", m_LocalTier);
            }

            if (nowMs - m_LastInputMs >= 100.0)
            {
                m_LastInputMs = nowMs;
                float fwd = GetUApi().GetInputByID(UAMoveForward).LocalValue() - GetUApi().GetInputByID(UAMoveBack).LocalValue();
                float strafe = GetUApi().GetInputByID(UAMoveRight).LocalValue() - GetUApi().GetInputByID(UAMoveLeft).LocalValue();
                float climb = 0.0;
                if (KeyState(KeyCode.KC_SPACE) != 0)
                    climb = climb + 1.0;
                if (KeyState(KeyCode.KC_LCONTROL) != 0 || KeyState(KeyCode.KC_C) != 0)
                    climb = climb - 1.0;
                float yawRate = 0.0;
                if (KeyState(KeyCode.KC_E) != 0)
                    yawRate = yawRate + 1.0;
                if (KeyState(KeyCode.KC_Q) != 0)
                    yawRate = yawRate - 1.0;
                ODInputParam inp = new ODInputParam(fwd, strafe, climb, yawRate, "", "");
                GetGame().RPCSingleParam(pb, OD_RPC_CONTROL, inp, false, null);
            }
        }
        m_PrevF = nowF;
        m_PrevG = nowG;
        m_PrevN = nowN;
        m_PrevT = nowT;

        if (m_SitOnMount && m_DSpectate && pb.IsAlive())
        {
            UIManager uim = GetGame().GetUIManager();
            if (uim && !m_ChaseUiClean)
            {
                m_ChaseUiClean = true;
                uim.ShowCursor(false);
                uim.ScreenFadeOut(0.5);
            }
            vector mpc = Vector(m_Dx, m_Dy, m_Dz);
            float myaw = m_DYaw;
            ODLocalDroneVis mv = FindMotherLocalVis();
            if (mv != null)
            {
                mpc = mv.curPos;
                myaw = mv.curYaw;
            }
            float sy0 = mpc[1] + 0.12;
            vector seatW = Vector(mpc[0], sy0, mpc[2]);
            HumanCommandScript curScript = pb.GetCommand_Script();
            if (!m_SitScriptCmd || curScript != m_SitScriptCmd)
            {
                if (!m_SitScriptCmd)
                    m_SitScriptCmd = new ODRiderSitScript(pb);
                m_SitScriptCmd.seatPos = seatW;
                m_SitScriptCmd.seatYaw = myaw;
                HumanCommandScript startedS = pb.StartCommand_Script(m_SitScriptCmd);
                if (startedS)
                    m_SitScriptCmd = ODRiderSitScript.Cast(startedS);
            }
            else
            {
                m_SitScriptCmd.seatPos = seatW;
                m_SitScriptCmd.seatYaw = myaw;
            }
            if (nowMs - m_LastRiderLogMs > 2000.0)
            {
                m_LastRiderLogMs = nowMs;
                vector pbvp = pb.GetPosition();
                Print("[ODSIT] scriptCmd=" + (pb.GetCommand_Script() != null).ToString() + " cmdId=" + pb.GetCurrentCommandID().ToString() + " pbY=" + pbvp[1].ToString() + " seatY=" + sy0.ToString() + " mpY=" + mpc[1].ToString());
            }
        }

        if (!m_DChaseCam)
        {
            m_SmoothCamInit = false;
            m_ChaseUiClean = false;
        }
        if (m_DSpectate)
        {
            if (m_DChaseCam)
            {
                if (!m_FpvActive || !m_FpvCam)
                    SetFpv(true);
                if (m_AppliedCamMode != "day")
                    ApplyCameraPayload("day");
                if (m_FpvCam)
                {
                    float aLerp = ODMath.ClampFloat(timeslice * 12.0, 0.0, 1.0);
                    float aimX = m_Dx;
                    float aimY = m_Dy + 0.9;
                    float aimZ = m_Dz;
                    ODLocalDroneVis cmv = FindMotherLocalVis();
                    if (cmv)
                    {
                        aimX = cmv.curPos[0];
                        aimY = cmv.DeckY(m_SeatFrac);
                        aimZ = cmv.curPos[2];
                    }
                    if (!m_SmoothCamInit)
                    {
                        m_SmX = aimX;
                        m_SmY = aimY;
                        m_SmZ = aimZ;
                        m_SmYawOff = m_DYawOffT;
                        m_SmDist = m_DDistT;
                        m_SmHeight = m_DHeightT;
                        m_SmoothCamInit = true;
                    }
                    else
                    {
                        m_SmX = m_SmX + ((aimX - m_SmX) * aLerp);
                        m_SmY = m_SmY + ((aimY - m_SmY) * aLerp);
                        m_SmZ = m_SmZ + ((aimZ - m_SmZ) * aLerp);
                        m_SmYawOff = m_SmYawOff + ((m_DYawOffT - m_SmYawOff) * aLerp);
                        m_SmDist = m_SmDist + ((m_DDistT - m_SmDist) * aLerp);
                        m_SmHeight = m_SmHeight + ((m_DHeightT - m_SmHeight) * aLerp);
                    }
                    vector targetP = Vector(m_SmX, m_SmY, m_SmZ);
                    float viewYaw = m_DYaw + m_SmYawOff;
                    vector cFwd = Vector(ODMath.SinDeg(viewYaw), 0.0, ODMath.CosDeg(viewYaw));
                    vector camP = Vector(targetP[0] - (cFwd[0] * m_SmDist), targetP[1] + m_SmHeight, targetP[2] - (cFwd[2] * m_SmDist));
                    vector lookDelta = Vector(targetP[0] - camP[0], targetP[1] - camP[1], targetP[2] - camP[2]);
                    float horizLen = Math.Sqrt((lookDelta[0] * lookDelta[0]) + (lookDelta[2] * lookDelta[2]));
                    float lookYaw = Math.Atan2(lookDelta[0], lookDelta[2]) * Math.RAD2DEG;
                    float lookPitch = Math.Atan2(lookDelta[1], horizLen) * Math.RAD2DEG;
                    m_FpvCam.SetPosition(camP);
                    m_FpvCam.SetOrientation(Vector(lookYaw, lookPitch, 0.0));
                    m_FpvCam.SetFOV(0.85);
                    m_FpvCam.SetActive(true);
                }
            }
            else if (freshStatus && m_DId != "" && m_DMode != "")
            {
                if (!m_FpvActive || !m_FpvCam)
                    SetFpv(true);
                if (m_AppliedCamMode != "day")
                    ApplyCameraPayload("day");
                if (m_FpvCam)
                {
                    m_FpvCam.SetPosition(FpvPosition());
                    m_FpvCam.SetOrientation(Vector(m_DYaw, -12.0, 0.0));
                    m_FpvCam.SetFOV(1.15);
                    m_FpvCam.SetActive(true);
                }
            }
        }
        else if (m_FpvActive)
        {
            if (!controlReady || m_DId == "" || m_DMode == "landed" || m_DMode == "")
            {
                SetFpv(false);
            }
            else
            {
                if (m_DCamMode != m_AppliedCamMode)
                    ApplyCameraPayload(m_DCamMode);
                if (m_FpvCam)
                {
                    m_FpvCam.SetPosition(FpvPosition());
                    m_FpvCam.SetOrientation(Vector(m_DYaw, -12.0, 0.0));
                }
            }
        }

        if (m_DChaseCam && m_DSpectate)
        {
            ClearDarkenPPE();
            pb.SetInvisible(true);
            ODLocalDroneVis nmv = FindMotherLocalVis();
            if (nmv != null)
                UpdateSeatedPilot(nmv);
            else
                ClearSeatedPilot();
            if (!m_ChaseHudHidden)
            {
                m_ChaseHudHidden = true;
                Hud chud = GetGame().GetMission().GetHud();
                if (chud)
                {
                    chud.ShowHudPlayer(false);
                    chud.ShowQuickbarPlayer(false);
                    chud.ShowHudUI(false);
                    chud.ShowQuickbarUI(false);
                }
            }
        }
        else if (m_ChaseHudHidden)
        {
            pb.SetInvisible(false);
            m_ChaseHudHidden = false;
            Hud rhud = GetGame().GetMission().GetHud();
            if (rhud)
            {
                rhud.ShowHudPlayer(true);
                rhud.ShowQuickbarPlayer(true);
                rhud.ShowHudUI(true);
                rhud.ShowQuickbarUI(true);
            }
        }

        if (!m_DChaseCam || !m_DSpectate)
            ClearSeatedPilot();

        bool showHud = (holding || headsetWorn || m_FpvActive || m_DSpectate) && !m_DChaseCam;
        string camTxt = m_DCamMode;
        camTxt.ToUpper();
        string l0 = "DRONE CONTROLLER - next: " + ODDroneSpec.LabelForTier(m_LocalTier);
        if (freshStatus && m_DId != "")
            l0 = "DAYZ DRONE [" + m_DId + "] " + m_DClassLabel;
        if (m_DSpectate)
            l0 = "WATCHING AI DRONE [" + m_DId + "] " + m_DClassLabel;
        string l1 = "Ctrl batt: " + PctText(m_CtrlBattPct) + "   Headset batt: " + PctText(m_HeadsetBattPct);
        string l2 = "Mode: " + m_DMode + "   CAM: " + camTxt;
        if (!freshStatus)
            l2 = "Linking gear telemetry...";
        else if (m_DSpectate)
            l2 = "Mode: " + m_DMode + "   CAM: " + camTxt;
        else if (!controlReady)
        {
            string why = m_DBlockReason;
            if (why == "")
            {
                if (!holding)
                    why = "Hold controller in hands";
                else
                    why = "Wear pilot headset";
            }
            l2 = "LOCKED: " + why;
        }
        else if (m_DId == "")
            l2 = "Ready: both batteries powered   CAM: " + camTxt;

        string l3 = "Mortars: " + m_DMortars.ToString() + "/" + m_DMortarMax.ToString() + "   Batt: " + Math.Round(m_DBatt).ToString() + "%   Alt: " + Math.Round(m_DAlt).ToString() + "m   Spd: " + Math.Round(m_DSpeed).ToString() + "m/s";
        string fpvTxt = "OFF";
        if (m_FpvActive)
            fpvTxt = "ON";
        string l4 = "FPV: " + fpvTxt + " (V)   G mortar drop   N cam day/NV/thermal";
        string l5 = "R deploy/recall   T class (" + ODDroneSpec.LabelForTier(m_LocalTier) + ")   F mode";
        string l6 = "WASD fly   Q/E yaw   Space climb   Ctrl/C descend";
        array<string> hudVals = new array<string>();
        hudVals.Insert(l0);
        hudVals.Insert(l1);
        hudVals.Insert(l2);
        hudVals.Insert(l3);
        hudVals.Insert(l4);
        hudVals.Insert(l5);
        hudVals.Insert(l6);
        for (int j = 0; j < m_HudLines.Count() && j < hudVals.Count(); j++)
        {
            TextWidget row = m_HudLines.Get(j);
            if (row)
            {
                row.Show(showHud);
                if (showHud)
                    row.SetText(hudVals.Get(j));
            }
        }
    }
}

modded class MissionGameplay
{
    override void OnUpdate(float timeslice)
    {
        super.OnUpdate(timeslice);
        if (m_DebugMonitor)
            m_DebugMonitor.Hide();
        ODClientController.Get().OnFrame(timeslice);
    }
}
