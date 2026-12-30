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

    void Init(string idIn, string pilotIn, string pilotNameIn, vector spawnPos)
    {
        id = idIn;
        pilotId = pilotIn;
        pilotName = pilotNameIn;
        launchPos = spawnPos;
        targetPos = spawnPos;
        yaw = 0.0;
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
