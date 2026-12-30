class ODDroneSpec
{
    static array<string> Tiers()
    {
        array<string> t = new array<string>();
        t.Insert("tiny");
        t.Insert("recon");
        t.Insert("heavy");
        t.Insert("babayaga");
        return t;
    }

    static string NormalizeTier(string key)
    {
        string k = key;
        k.ToLower();
        if (k == "tiny" || k == "micro" || k == "od_drone_tiny" || k == "od_dronetiny")
            return "tiny";
        if (k == "heavy" || k == "hexa" || k == "od_drone_heavy" || k == "od_droneheavy")
            return "heavy";
        if (k == "babayaga" || k == "baba_yaga" || k == "baba" || k == "yaga" || k == "od_dronebabayaga" || k == "od_drone_babayaga")
            return "babayaga";
        return "recon";
    }

    static string ClassForTier(string tier)
    {
        string t = NormalizeTier(tier);
        if (t == "tiny")
            return "OD_DroneTiny";
        if (t == "heavy")
            return "OD_DroneHeavy";
        if (t == "babayaga")
            return "OD_DroneBabaYaga";
        return "OD_Drone";
    }

    static string LabelForTier(string tier)
    {
        string t = NormalizeTier(tier);
        if (t == "tiny")
            return "Tiny Micro";
        if (t == "heavy")
            return "Heavy Hexa";
        if (t == "babayaga")
            return "Baba Yaga";
        return "Recon Quad";
    }

    static float ScaleFor(string tier)
    {
        string t = NormalizeTier(tier);
        if (t == "tiny")
            return 0.32;
        if (t == "heavy")
            return 1.6;
        if (t == "babayaga")
            return 2.7;
        return 0.9;
    }

    static float SpeedFor(string tier)
    {
        string t = NormalizeTier(tier);
        if (t == "tiny")
            return 16.0;
        if (t == "heavy")
            return 10.0;
        if (t == "babayaga")
            return 8.0;
        return 14.0;
    }

    static float ClimbFor(string tier)
    {
        string t = NormalizeTier(tier);
        if (t == "tiny")
            return 5.5;
        if (t == "heavy")
            return 4.5;
        if (t == "babayaga")
            return 3.8;
        return 6.0;
    }

    static float YawFor(string tier)
    {
        string t = NormalizeTier(tier);
        if (t == "tiny")
            return 140.0;
        if (t == "heavy")
            return 70.0;
        if (t == "babayaga")
            return 50.0;
        return 95.0;
    }

    static float MinAltFor(string tier)
    {
        string t = NormalizeTier(tier);
        if (t == "tiny")
            return 0.7;
        if (t == "heavy")
            return 2.2;
        if (t == "babayaga")
            return 3.5;
        return 1.4;
    }

    static float MaxAltFor(string tier)
    {
        string t = NormalizeTier(tier);
        if (t == "tiny")
            return 45.0;
        if (t == "heavy")
            return 60.0;
        if (t == "babayaga")
            return 85.0;
        return 45.0;
    }

    static float RangeFor(string tier)
    {
        string t = NormalizeTier(tier);
        if (t == "tiny")
            return 250.0;
        if (t == "heavy")
            return 500.0;
        if (t == "babayaga")
            return 900.0;
        return 350.0;
    }

    static int MortarsFor(string tier)
    {
        string t = NormalizeTier(tier);
        if (t == "tiny")
            return 1;
        if (t == "heavy")
            return 4;
        if (t == "babayaga")
            return 8;
        return 2;
    }

    static string MortarAmmoFor(string tier)
    {
        string t = NormalizeTier(tier);
        if (t == "heavy" || t == "babayaga")
            return "Plastic_Explosive_Ammo";
        return "M67Grenade_Ammo";
    }

    static string NextCameraMode(string mode)
    {
        if (mode == "day")
            return "night";
        if (mode == "night")
            return "thermal";
        return "day";
    }
}
