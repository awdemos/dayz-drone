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
    protected float m_Dx = 0.0;
    protected float m_Dy = 0.0;
    protected float m_Dz = 0.0;
    protected float m_DYaw = 0.0;
    protected float m_DBatt = 100.0;
    protected float m_DAlt = 0.0;
    protected float m_DSpeed = 0.0;
    protected float m_DBodyScale = 0.9;
    protected int m_DMortars = 0;
    protected int m_DMortarMax = 0;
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
        if (rpc_type != OD_RPC_STATUS)
            return;
        if (GetGame().IsServer())
            return;
        ODClientController.Get().ReceiveStatus(ctx);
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
        for (int i = 0; i < 6; i++)
        {
            int top = 142 + (i * 25);
            Widget w = GetGame().GetWorkspace().CreateWidget(TextWidgetTypeID, 10, top, 760, 24, WidgetFlags.VISIBLE | WidgetFlags.HEXACTPOS | WidgetFlags.VEXACTPOS | WidgetFlags.HEXACTSIZE | WidgetFlags.VEXACTSIZE | WidgetFlags.BLEND, 0xFFFFFFFF, 90 + i);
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
        if (st.tier != "")
            m_LocalTier = st.tier;
        m_LastStatusMs = GetGame().GetTime();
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
        float nowMs = GetGame().GetTime();
        bool uiBusy = GetGame().GetUIManager().IsDialogVisible() || GetGame().GetUIManager().GetMenu() != null || GetGame().GetUIManager().IsCursorVisible();
        bool nowF = KeyState(KeyCode.KC_F) != 0;
        bool nowG = KeyState(KeyCode.KC_G) != 0;
        bool nowN = KeyState(KeyCode.KC_N) != 0;
        bool nowT = KeyState(KeyCode.KC_T) != 0;

        if (holding && !uiBusy)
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

        bool freshStatus = (nowMs - m_LastStatusMs) < 1200.0;
        if (m_FpvActive)
        {
            if (!freshStatus || m_DMode == "landed" || m_DMode == "")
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

        bool showHud = holding || m_FpvActive;
        string camTxt = m_DCamMode;
        camTxt.ToUpper();
        string modeTxt = m_DMode;
        string titleTxt = "DAYZ DRONE [" + m_DId + "] " + m_DClassLabel;
        if (!freshStatus)
        {
            modeTxt = "no active drone (R deploy)";
            titleTxt = "DAYZ DRONE CONTROLLER - selected: " + ODDroneSpec.LabelForTier(m_LocalTier);
        }
        string l0 = titleTxt;
        string l1 = "Mode: " + modeTxt + "   CAM: " + camTxt;
        string l2 = "Mortars: " + m_DMortars.ToString() + "/" + m_DMortarMax.ToString() + "   Batt: " + Math.Round(m_DBatt).ToString() + "%   Alt: " + Math.Round(m_DAlt).ToString() + "m   Spd: " + Math.Round(m_DSpeed).ToString() + "m/s";
        string fpvTxt = "OFF";
        if (m_FpvActive)
            fpvTxt = "ON";
        string l3 = "FPV: " + fpvTxt + " (V)   G mortar drop   N cam day/NV/thermal";
        string l4 = "R deploy/recall   T class (" + ODDroneSpec.LabelForTier(m_LocalTier) + ")   F mode";
        string l5 = "WASD fly   Q/E yaw   Space climb   Ctrl/C descend";
        array<string> hudVals = new array<string>();
        hudVals.Insert(l0);
        hudVals.Insert(l1);
        hudVals.Insert(l2);
        hudVals.Insert(l3);
        hudVals.Insert(l4);
        hudVals.Insert(l5);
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
        ODClientController.Get().OnFrame(timeslice);
    }
}
