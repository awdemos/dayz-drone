class ODDroneFlight
{
    string id = "";
    string pilotId = "";
    string pilotName = "";
    string mode = "hover";
    string lastResult = "spawned";
    string payload = "";
    EntityAI entity = null;
    vector launchPos = Vector(0, 0, 0);
    vector targetPos = Vector(0, 0, 0);
    float targetAltAgl = 8.0;
    float yaw = 0.0;
    float vx = 0.0;
    float vy = 0.0;
    float vz = 0.0;
    float battery = 100.0;
    float cmdFwd = 0.0;
    float cmdStrafe = 0.0;
    float cmdClimb = 0.0;
    float cmdYawRate = 0.0;
    float manualUntilMs = 0.0;
    float landedAtMs = 0.0;
    float speedMs = 0.0;
    bool despawnOnLand = false;
    bool isHumanPilot = false;
    string tier = "recon";
    string droneClass = "OD_Drone";
    string camMode = "day";
    int mortarMax = 2;
    int mortarCount = 2;
    string mortarAmmo = "M67Grenade_Ammo";
    float bodyScale = 0.9;
    float maxSpeedMs = 14.0;
    float maxClimbMs = 6.0;
    float maxYawRate = 95.0;
    float minAltAgl = 1.4;
    float maxAltAgl = 45.0;
    float controlRange = 350.0;

    int rotorCount = 4;
    float rotorRing = 1.05;
    float bladeScale = 0.85;
    float podScale = 0.45;
    float riderHeight = 0.45;
    float riderYOffset = 0.02;
    float riderBackOff = 0.0;
    float rotorPhase = 0.0;
    float hoverAbsY = 0.0;
    string riderPlainId = "";
    Object seatVeh = null;
    Object pilotNpc = null;
    vector riderStartPos = Vector(0, 0, 0);

    string fleetAnchorPlainId = "";
    float orbitRadius = 11.0;
    float orbitHeightOff = 4.0;
    float orbitPhaseDeg = 0.0;
    float orbitSpeedDeg = 10.0;

    ref array<EntityAI> rotorBlades = new array<EntityAI>();
    ref array<EntityAI> rotorBladesB = new array<EntityAI>();
    ref array<EntityAI> rotorPods = new array<EntityAI>();
    ref array<EntityAI> rotorSpokes = new array<EntityAI>();

    void Init(string idIn, string pilotIn, string pilotNameIn, vector spawnPos)
    {
        id = idIn;
        pilotId = pilotIn;
        pilotName = pilotNameIn;
        launchPos = spawnPos;
        targetPos = spawnPos;
        yaw = 0.0;
    }

    void SpawnRotorVisuals()
    {
        if (GetGame().IsServer())
            return;
        if (rotorBlades.Count() > 0)
            return;
        for (int i = 0; i < rotorCount; i++)
        {
            rotorBlades.Insert(EntityAI.Cast(GetGame().CreateObject("OD_RotorBlade", launchPos, false, true)));
            rotorBladesB.Insert(EntityAI.Cast(GetGame().CreateObject("OD_RotorBlade", launchPos, false, true)));
            rotorPods.Insert(EntityAI.Cast(GetGame().CreateObject("OD_RotorPod", launchPos, false, true)));
            rotorSpokes.Insert(EntityAI.Cast(GetGame().CreateObject("OD_RotorBlade", launchPos, false, true)));
        }
        UpdateRotorVisuals();
    }

    void UpdateRotorVisuals()
    {
        if (!entity)
            return;
        vector p = entity.GetPosition();
        float bodyScaleY = bodyScale * 0.22;
        for (int i = 0; i < rotorBlades.Count(); i++)
        {
            float ang = yaw + ((i * 360.0) / rotorCount);
            float dx = ODMath.SinDeg(ang);
            float dz = ODMath.CosDeg(ang);
            vector podP = Vector(p[0] + (dx * rotorRing), p[1] + bodyScaleY * 0.5, p[2] + (dz * rotorRing));

            EntityAI pod = rotorPods.Get(i);
            if (pod)
            {
                pod.SetScale(podScale);
                pod.SetPosition(podP);
                pod.SetDirection(Vector(dx, 0.0, dz));
            }
            if (i < rotorSpokes.Count())
            {
                EntityAI sp = rotorSpokes.Get(i);
                if (sp)
                {
                    float halfR = rotorRing * 0.52;
                    vector midP = Vector(p[0] + (dx * halfR), p[1] + bodyScaleY * 0.35, p[2] + (dz * halfR));
                    sp.SetScale(rotorRing * 1.2);
                    sp.SetPosition(midP);
                    sp.SetAngles(Vector(ang, 0.0, 0.0));
                }
            }
            EntityAI bl = rotorBlades.Get(i);
            if (bl)
            {
                vector bp = Vector(podP[0], podP[1] + (podScale * 0.42), podP[2]);
                float ph = ODMath.Wrap360(rotorPhase + (i * 19.0));
                bl.SetScale(bladeScale);
                bl.SetPosition(bp);
                bl.SetAngles(Vector(ph, 0.0, 0.0));
            }
            if (i < rotorBladesB.Count())
            {
                EntityAI bl2 = rotorBladesB.Get(i);
                if (bl2)
                {
                    vector bp2 = Vector(podP[0], podP[1] + (podScale * 0.42) + 0.05, podP[2]);
                    float ph2 = ODMath.Wrap360(rotorPhase + (i * 19.0) + 90.0);
                    bl2.SetScale(bladeScale);
                    bl2.SetPosition(bp2);
                    bl2.SetAngles(Vector(ph2, 0.0, 0.0));
                }
            }
        }
    }

    void DeleteRotorVisuals()
    {
        for (int i = 0; i < rotorBlades.Count(); i++)
        {
            if (rotorBlades.Get(i))
                GetGame().ObjectDelete(rotorBlades.Get(i));
        }
        for (int j = 0; j < rotorPods.Count(); j++)
        {
            if (rotorPods.Get(j))
                GetGame().ObjectDelete(rotorPods.Get(j));
        }
        for (int k = 0; k < rotorSpokes.Count(); k++)
        {
            if (rotorSpokes.Get(k))
                GetGame().ObjectDelete(rotorSpokes.Get(k));
        }
        for (int j2 = 0; j2 < rotorBladesB.Count(); j2++)
        {
            if (rotorBladesB.Get(j2))
                GetGame().ObjectDelete(rotorBladesB.Get(j2));
        }
        rotorBladesB.Clear();
        rotorBlades.Clear();
        rotorPods.Clear();
        rotorSpokes.Clear();
    }
}

class ODMortarDrop
{
    EntityAI visual = null;
    EntityAI sourceEntity = null;
    vector pos = Vector(0, 0, 0);
    vector vel = Vector(0, 0, 0);
    string ammoType = "M67Grenade_Ammo";
    float ageSec = 0.0;
}
