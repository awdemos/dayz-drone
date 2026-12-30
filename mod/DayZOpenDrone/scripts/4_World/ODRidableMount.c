class ODRidableMount
{
    string id = "";
    string riderPlainId = "";
    string mode = "landed";
    vector pos = Vector(0, 0, 0);
    float yaw = 0.0;
    float vx = 0.0;
    float vy = 0.0;
    float vz = 0.0;
    float hoverY = 0.0;
    float targetY = 0.0;
    float rotorPhase = 0.0;
    float cmdFwd = 0.0;
    float cmdStrafe = 0.0;
    float cmdClimb = 0.0;
    float cmdYawRate = 0.0;
    float manualUntilMs = 0.0;
    string lastResult = "parked 8-blade mount";

    EntityAI body = null;
    ref array<EntityAI> pods = new array<EntityAI>();
    ref array<EntityAI> arms = new array<EntityAI>();
    ref array<EntityAI> bladesA = new array<EntityAI>();
    ref array<EntityAI> bladesB = new array<EntityAI>();

    void SpawnParts()
    {
        vector dir = Vector(0, 0, 1);
        body = EntityAI.Cast(GetGame().CreateObject("OD_RideBody", pos, false, true));
        for (int i = 0; i < 8; i++)
        {
            pods.Insert(EntityAI.Cast(GetGame().CreateObject("OD_RidePod", pos, false, true)));
            arms.Insert(EntityAI.Cast(GetGame().CreateObject("OD_RideArm", pos, false, true)));
            bladesA.Insert(EntityAI.Cast(GetGame().CreateObject("OD_RideBlade", pos, false, true)));
            bladesB.Insert(EntityAI.Cast(GetGame().CreateObject("OD_RideBlade", pos, false, true)));
        }
        ApplyVisuals();
    }

    void ApplyVisuals()
    {
        if (!body)
            return;
        body.SetScale(4.0);
        body.SetPosition(pos);
        body.SetDirection(Vector(ODMath.SinDeg(yaw), 0.0, ODMath.CosDeg(yaw)));

        float radius = 3.4;
        for (int i = 0; i < 8; i++)
        {
            float ang = yaw + (i * 45.0);
            float dx = ODMath.SinDeg(ang);
            float dz = ODMath.CosDeg(ang);
            vector podP = Vector(pos[0] + (dx * radius), pos[1] + 0.2, pos[2] + (dz * radius));
            if (pods.Get(i))
            {
                pods.Get(i).SetScale(1.8);
                pods.Get(i).SetPosition(podP);
                pods.Get(i).SetDirection(Vector(dx, 0.0, dz));
            }
            if (arms.Get(i))
            {
                vector midP = Vector(pos[0] + (dx * (radius * 0.5)), pos[1] + 0.05, pos[2] + (dz * (radius * 0.5)));
                arms.Get(i).SetScale(2.3);
                arms.Get(i).SetPosition(midP);
                arms.Get(i).SetAngles(Vector(ang + 90.0, 0.0, 0.0));
            }
            float phA = ODMath.Wrap360(rotorPhase + (i * 29.0));
            float phB = ODMath.Wrap360(phA + 90.0);
            vector bladePA = Vector(podP[0], podP[1] + 0.58, podP[2]);
            vector bladePB = Vector(podP[0], podP[1] + 0.66, podP[2]);
            if (bladesA.Get(i))
            {
                bladesA.Get(i).SetScale(2.3);
                bladesA.Get(i).SetPosition(bladePA);
                bladesA.Get(i).SetAngles(Vector(phA, 0.0, 0.0));
            }
            if (bladesB.Get(i))
            {
                bladesB.Get(i).SetScale(2.3);
                bladesB.Get(i).SetPosition(bladePB);
                bladesB.Get(i).SetAngles(Vector(phB, 0.0, 0.0));
            }
        }
    }

    void DeleteParts()
    {
        if (body)
            GetGame().ObjectDelete(body);
        body = null;
        for (int i = 0; i < pods.Count(); i++)
        {
            if (pods.Get(i))
                GetGame().ObjectDelete(pods.Get(i));
            if (i < arms.Count() && arms.Get(i))
                GetGame().ObjectDelete(arms.Get(i));
            if (i < bladesA.Count() && bladesA.Get(i))
                GetGame().ObjectDelete(bladesA.Get(i));
            if (i < bladesB.Count() && bladesB.Get(i))
                GetGame().ObjectDelete(bladesB.Get(i));
        }
        pods.Clear();
        arms.Clear();
        bladesA.Clear();
        bladesB.Clear();
    }
}
