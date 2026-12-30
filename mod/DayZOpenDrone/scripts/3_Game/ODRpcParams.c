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
        return ctx.Write(camHeight);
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
        return ctx.Read(camHeight);
    }
}
