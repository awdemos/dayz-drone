class ODBridgeCommand
{
    int seq = 0;
    string owner = "";
    string action = "";
    string droneId = "";
    string param = "";
    float x = 0.0;
    float y = 0.0;
    float z = 0.0;
    float value = 0.0;
    float fwd = 0.0;
    float strafe = 0.0;
    float climb = 0.0;
    float yawRate = 0.0;
}

class ODBatchDroneState
{
    int count = 0;
    int bridgeSeq = 0;
    int moveTicks = 0;
    string lastBridgeResult = "";
    float serverTimeMs = 0.0;
    ref array<string> ids = new array<string>();
    ref array<string> pilots = new array<string>();
    ref array<string> modes = new array<string>();
    ref array<float> x = new array<float>();
    ref array<float> y = new array<float>();
    ref array<float> z = new array<float>();
    ref array<float> altAgl = new array<float>();
    ref array<float> yaw = new array<float>();
    ref array<float> battery = new array<float>();
    ref array<float> speed = new array<float>();
    ref array<string> lastResult = new array<string>();
    ref array<string> classes = new array<string>();
    ref array<string> camModes = new array<string>();
    ref array<int> mortars = new array<int>();
    ref array<int> mortarMax = new array<int>();
}

class ODPilotGearEntry
{
    string plainId = "";
    string name = "";
    bool controllerOnPlayer = false;
    bool controllerInHands = false;
    bool headsetWorn = false;
    float ctrlBattPct = -1.0;
    float headsetBattPct = -1.0;
    bool controlOk = false;
    string blockReason = "";
}

class ODPilotGearBatch
{
    float serverTimeMs = 0.0;
    ref array<ref ODPilotGearEntry> players = new array<ref ODPilotGearEntry>();
}

class ODOHotelList
{
    int count = 0;
    ref array<string> classes = new array<string>();
    ref array<float> xs = new array<float>();
    ref array<float> ys = new array<float>();
    ref array<float> zs = new array<float>();
}

class ODMountStateList
{
    int count = 0;
    ref array<string> ids = new array<string>();
    ref array<string> modes = new array<string>();
    ref array<string> riders = new array<string>();
    ref array<float> xs = new array<float>();
    ref array<float> ys = new array<float>();
    ref array<float> zs = new array<float>();
    ref array<float> yaws = new array<float>();
    ref array<string> results = new array<string>();
}
