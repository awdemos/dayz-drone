class ODInputParam : Param
{
    float fwd;
    float strafe;
    float climb;
    float yawRate;
    string action;
    string param;

    void ODInputParam(float f = 0.0, float s = 0.0, float c = 0.0, float y = 0.0, string act = "", string p = "")
    {
        fwd = f;
        strafe = s;
        climb = c;
        yawRate = y;
        action = act;
        param = p;
    }

    override bool Serialize(Serializer ctx)
    {
        if (!ctx.Write(fwd))
            return false;
        if (!ctx.Write(strafe))
            return false;
        if (!ctx.Write(climb))
            return false;
        if (!ctx.Write(yawRate))
            return false;
        if (!ctx.Write(action))
            return false;
        return ctx.Write(param);
    }

    override bool Deserializer(Serializer ctx)
    {
        if (!ctx.Read(fwd))
            return false;
        if (!ctx.Read(strafe))
            return false;
        if (!ctx.Read(climb))
            return false;
        if (!ctx.Read(yawRate))
            return false;
        if (!ctx.Read(action))
            return false;
        return ctx.Read(param);
    }
}

class ODStatusParam : Param
{
    float x;
    float y;
    float z;
    float yaw;
    float battery;
    float altAgl;
    float speed;
    string droneId;
    string mode;
    string camMode;
    string classLabel;
    string tier;
    int mortarCount;
    int mortarMax;
    float bodyScale;
    float ctrlBattPct = -1.0;
    float headsetBattPct = -1.0;
    bool controlOk = false;
    string blockReason = "";
    bool spectate = false;
    bool chaseCam = false;
    float camYawOff = 0.0;
    float camDist = 22.0;
    float camHeight = 4.0;
    bool sitOnMount = false;

    void ODStatusParam()
    {
    }

    override bool Serialize(Serializer ctx)
    {
        if (!ctx.Write(x))
            return false;
        if (!ctx.Write(y))
            return false;
        if (!ctx.Write(z))
            return false;
        if (!ctx.Write(yaw))
            return false;
        if (!ctx.Write(battery))
            return false;
        if (!ctx.Write(altAgl))
            return false;
        if (!ctx.Write(speed))
            return false;
        if (!ctx.Write(droneId))
            return false;
        if (!ctx.Write(mode))
            return false;
        if (!ctx.Write(camMode))
            return false;
        if (!ctx.Write(classLabel))
            return false;
        if (!ctx.Write(tier))
            return false;
        if (!ctx.Write(mortarCount))
            return false;
        if (!ctx.Write(mortarMax))
            return false;
        if (!ctx.Write(bodyScale))
            return false;
        if (!ctx.Write(ctrlBattPct))
            return false;
        if (!ctx.Write(headsetBattPct))
            return false;
        if (!ctx.Write(controlOk))
            return false;
        if (!ctx.Write(blockReason))
            return false;
        if (!ctx.Write(spectate))
            return false;
        if (!ctx.Write(chaseCam))
            return false;
        if (!ctx.Write(camYawOff))
            return false;
        if (!ctx.Write(camDist))
            return false;
        if (!ctx.Write(camHeight))
            return false;
        return ctx.Write(sitOnMount);
    }

    override bool Deserializer(Serializer ctx)
    {
        if (!ctx.Read(x))
            return false;
        if (!ctx.Read(y))
            return false;
        if (!ctx.Read(z))
            return false;
        if (!ctx.Read(yaw))
            return false;
        if (!ctx.Read(battery))
            return false;
        if (!ctx.Read(altAgl))
            return false;
        if (!ctx.Read(speed))
            return false;
        if (!ctx.Read(droneId))
            return false;
        if (!ctx.Read(mode))
            return false;
        if (!ctx.Read(camMode))
            return false;
        if (!ctx.Read(classLabel))
            return false;
        if (!ctx.Read(tier))
            return false;
        if (!ctx.Read(mortarCount))
            return false;
        if (!ctx.Read(mortarMax))
            return false;
        if (!ctx.Read(bodyScale))
            return false;
        if (!ctx.Read(ctrlBattPct))
            return false;
        if (!ctx.Read(headsetBattPct))
            return false;
        if (!ctx.Read(controlOk))
            return false;
        if (!ctx.Read(blockReason))
            return false;
        if (!ctx.Read(spectate))
            return false;
        if (!ctx.Read(chaseCam))
            return false;
        if (!ctx.Read(camYawOff))
            return false;
        if (!ctx.Read(camDist))
            return false;
        if (!ctx.Read(camHeight))
            return false;
        return ctx.Read(sitOnMount);
    }
}

class ODFleetSyncParam : Param
{
    int count;
    ref array<string> ids;
    ref array<float> xs;
    ref array<float> ys;
    ref array<float> zs;
    ref array<float> yaws;
    ref array<float> bodyScales;
    ref array<float> rotorRings;
    ref array<float> podScales;
    ref array<float> bladeScales;
    ref array<int> rotorCounts;
    ref array<int> tiers;

    void ODFleetSyncParam()
    {
        ids = new array<string>();
        xs = new array<float>();
        ys = new array<float>();
        zs = new array<float>();
        yaws = new array<float>();
        bodyScales = new array<float>();
        rotorRings = new array<float>();
        podScales = new array<float>();
        bladeScales = new array<float>();
        rotorCounts = new array<int>();
        tiers = new array<int>();
    }

    override bool Serialize(Serializer ctx)
    {
        if (!ctx.Write(count))
            return false;
        for (int i = 0; i < count; i++)
        {
            if (!ctx.Write(ids.Get(i)))
                return false;
            if (!ctx.Write(xs.Get(i)))
                return false;
            if (!ctx.Write(ys.Get(i)))
                return false;
            if (!ctx.Write(zs.Get(i)))
                return false;
            if (!ctx.Write(yaws.Get(i)))
                return false;
            if (!ctx.Write(bodyScales.Get(i)))
                return false;
            if (!ctx.Write(rotorRings.Get(i)))
                return false;
            if (!ctx.Write(podScales.Get(i)))
                return false;
            if (!ctx.Write(bladeScales.Get(i)))
                return false;
            if (!ctx.Write(rotorCounts.Get(i)))
                return false;
            if (!ctx.Write(tiers.Get(i)))
                return false;
        }
        return true;
    }

    override bool Deserializer(Serializer ctx)
    {
        int n = 0;
        if (!ctx.Read(n))
            return false;
        count = n;
        ids.Clear();
        xs.Clear();
        ys.Clear();
        zs.Clear();
        yaws.Clear();
        bodyScales.Clear();
        rotorRings.Clear();
        podScales.Clear();
        bladeScales.Clear();
        rotorCounts.Clear();
        tiers.Clear();
        for (int j = 0; j < n; j++)
        {
            string fsid;
            float fx, fy, fz, fyaw, fbs, frr, fps, fbl;
            int irc, iti;
            if (!ctx.Read(fsid))
                return false;
            if (!ctx.Read(fx))
                return false;
            if (!ctx.Read(fy))
                return false;
            if (!ctx.Read(fz))
                return false;
            if (!ctx.Read(fyaw))
                return false;
            if (!ctx.Read(fbs))
                return false;
            if (!ctx.Read(frr))
                return false;
            if (!ctx.Read(fps))
                return false;
            if (!ctx.Read(fbl))
                return false;
            if (!ctx.Read(irc))
                return false;
            if (!ctx.Read(iti))
                return false;
            ids.Insert(fsid);
            xs.Insert(fx);
            ys.Insert(fy);
            zs.Insert(fz);
            yaws.Insert(fyaw);
            bodyScales.Insert(fbs);
            rotorRings.Insert(frr);
            podScales.Insert(fps);
            bladeScales.Insert(fbl);
            rotorCounts.Insert(irc);
            tiers.Insert(iti);
        }
        return true;
    }
}
