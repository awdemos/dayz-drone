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
        return ctx.Write(fwd) && ctx.Write(strafe) && ctx.Write(climb) && ctx.Write(yawRate) && ctx.Write(action) && ctx.Write(param);
    }

    override bool Deserializer(Serializer ctx)
    {
        return ctx.Read(fwd) && ctx.Read(strafe) && ctx.Read(climb) && ctx.Read(yawRate) && ctx.Read(action) && ctx.Read(param);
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

    void ODStatusParam()
    {
    }

    override bool Serialize(Serializer ctx)
    {
        return ctx.Write(x) && ctx.Write(y) && ctx.Write(z) && ctx.Write(yaw) && ctx.Write(battery) && ctx.Write(altAgl) && ctx.Write(speed) && ctx.Write(droneId) && ctx.Write(mode) && ctx.Write(camMode) && ctx.Write(classLabel) && ctx.Write(tier) && ctx.Write(mortarCount) && ctx.Write(mortarMax) && ctx.Write(bodyScale);
    }

    override bool Deserializer(Serializer ctx)
    {
        return ctx.Read(x) && ctx.Read(y) && ctx.Read(z) && ctx.Read(yaw) && ctx.Read(battery) && ctx.Read(altAgl) && ctx.Read(speed) && ctx.Read(droneId) && ctx.Read(mode) && ctx.Read(camMode) && ctx.Read(classLabel) && ctx.Read(tier) && ctx.Read(mortarCount) && ctx.Read(mortarMax) && ctx.Read(bodyScale);
    }
}
