class ODClientController
{
    static ref ODClientController s_Instance = null;
    protected bool m_RpcRegistered = false;
    protected Camera m_FpvCam = null;
    protected bool m_FpvActive = false;
    protected ref array<ref TextWidget> m_HudLines = new array<ref TextWidget>();
    protected bool m_HudReady = false;
    protected bool m_PrevF = false;
    protected float m_LastInputMs = 0.0;
    protected float m_LastStatusMs = 0.0;
    protected float m_Dx = 0.0;
    protected float m_Dy = 0.0;
    protected float m_Dz = 0.0;
    protected float m_DYaw = 0.0;
    protected float m_DBatt = 100.0;
    protected float m_DAlt = 0.0;
    protected float m_DSpeed = 0.0;
    protected string m_DMode = "";
    protected string m_DId = "";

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
        for (int i = 0; i < 5; i++)
        {
            int top = 150 + (i * 26);
            Widget w = GetGame().GetWorkspace().CreateWidget(TextWidgetTypeID, 16, top, 680, 24, WidgetFlags.VISIBLE | WidgetFlags.HEXACTPOS | WidgetFlags.VEXACTPOS | WidgetFlags.HEXACTSIZE | WidgetFlags.VEXACTSIZE | WidgetFlags.BLEND, 0xFF9BE015, 90 + i);
            TextWidget tw = TextWidget.Cast(w);
            if (tw)
            {
                tw.SetTextProportion(0.78);
                tw.SetColor(0xFF9BE015);
                tw.SetOutline(2, 0xFF000000);
                tw.SetShadow(2, 0xFF000000, 0.8, 1.0, 1.0);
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
        m_LastStatusMs = GetGame().GetTime();
    }

    void SetFpv(bool active)
    {
        m_FpvActive = active;
        if (m_FpvActive)
        {
            if (!m_FpvCam)
            {
                vector startPos = Vector(m_Dx, m_Dy - 0.3, m_Dz);
                m_FpvCam = Camera.Cast(GetGame().CreateObject("staticcamera", startPos, true));
            }
            if (m_FpvCam)
            {
                m_FpvCam.SetPosition(Vector(m_Dx, m_Dy - 0.3, m_Dz));
                m_FpvCam.SetOrientation(Vector(m_DYaw, -12.0, 0.0));
                m_FpvCam.SetFOV(1.15);
                m_FpvCam.SetActive(true);
            }
        }
        else
        {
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
        if (holding && !uiBusy)
        {
            if (nowF && !m_PrevF)
                SendAction("cycle_mode");

            if (GetUApi().GetInputByID(UAReloadMagazine).LocalPress())
                SendAction("toggle_deploy");
            if (GetUApi().GetInputByID(UAPersonView).LocalPress())
                ToggleFpv();

            if (nowMs - m_LastInputMs >= 100.0)
            {
                m_LastInputMs = nowMs;
                float fwd = GetUApi().GetInputByID(UAMoveForward).LocalValue() - GetUApi().GetInputByID(UAMoveBack).LocalValue();
                float strafe = GetUApi().GetInputByID(UAMoveRight).LocalValue() - GetUApi().GetInputByID(UAMoveLeft).LocalValue();
                float climb = 0.0;
                if (KeyState(KeyCode.KC_SPACE) != 0) climb = climb + 1.0;
                if (KeyState(KeyCode.KC_LCONTROL) != 0 || KeyState(KeyCode.KC_C) != 0) climb = climb - 1.0;
                float yawRate = 0.0;
                if (KeyState(KeyCode.KC_E) != 0) yawRate = yawRate + 1.0;
                if (KeyState(KeyCode.KC_Q) != 0) yawRate = yawRate - 1.0;
                ODInputParam inp = new ODInputParam(fwd, strafe, climb, yawRate, "", "");
                GetGame().RPCSingleParam(pb, OD_RPC_CONTROL, inp, false, null);
            }
        }

        m_PrevF = nowF;

        bool freshStatus = (nowMs - m_LastStatusMs) < 1200.0;
        if (m_FpvActive)
        {
            if (!freshStatus || m_DMode == "landed" || m_DMode == "")
            {
                SetFpv(false);
            }
            else if (m_FpvCam)
            {
                m_FpvCam.SetPosition(Vector(m_Dx, m_Dy - 0.25, m_Dz));
                m_FpvCam.SetOrientation(Vector(m_DYaw, -12.0, 0.0));
            }
        }

        bool showHud = holding || m_FpvActive;
        string l0 = "DAYZ OPEN DRONE [" + m_DId + "]";
        string modeTxt = m_DMode;
        if (!freshStatus)
            modeTxt = "no drone link (press R to deploy)";
        string l1 = "Mode: " + modeTxt;
        string l2 = "Battery: " + Math.Round(m_DBatt).ToString() + "%   Alt AGL: " + Math.Round(m_DAlt).ToString() + "m   Speed: " + Math.Round(m_DSpeed).ToString() + "m/s";
        string fpvTxt = "OFF";
        if (m_FpvActive)
            fpvTxt = "ON";
        string l3 = "FPV: " + fpvTxt + " (V toggle)   R deploy/recall";
        string l4 = "WASD fly, Q/E yaw, Space climb, Ctrl/C descend, F mode";
        array<string> hudVals = new array<string>();
        hudVals.Insert(l0);
        hudVals.Insert(l1);
        hudVals.Insert(l2);
        hudVals.Insert(l3);
        hudVals.Insert(l4);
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
