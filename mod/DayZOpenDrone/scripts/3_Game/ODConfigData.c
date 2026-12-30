class ODConfigData
{
    float maxSpeedMs = 14.0;
    float maxClimbMs = 6.0;
    float maxYawDegPerSec = 95.0;
    float maxAltAgl = 45.0;
    float minAltAgl = 1.4;
    float controlRangeMeters = 300.0;
    float batteryDrainPctPerMin = 1.5;
    float hoverDampFactor = 0.80;
    float maxManualDurationSec = 12.0;
    bool bridgeEnabled = true;
    bool allowBridgeGiftKits = true;
    float exportIntervalSec = 2.0;
    string profileDir = "$profile:DayZDrone";

    static string ConfigDir()
    {
        return "$profile:DayZDrone";
    }

    static ODConfigData LoadOrCreate()
    {
        string dir = ConfigDir();
        MakeDirectory(dir);
        string path = dir + "/config.json";
        ODConfigData cfg = new ODConfigData();
        if (FileExist(path))
        {
            JsonFileLoader<ODConfigData>.JsonLoadFile(path, cfg);
            return cfg;
        }
        JsonFileLoader<ODConfigData>.JsonSaveFile(path, cfg);
        return cfg;
    }
}
