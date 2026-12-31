const int OD_RPC_CONTROL = 8821001;
const int OD_RPC_STATUS = 8821002;
const int OD_RPC_FLEET_SYNC = 8821003;
const string OD_HEADSET_SLOT = "Eyewear";

class ODMath
{
    protected static int s_AngleUnit = 0;

    static float CosDeg(float deg)
    {
        if (s_AngleUnit == 0)
        {
            float probe = Math.Cos(60.0);
            if (Math.AbsFloat(probe - 0.5) < 0.05)
                s_AngleUnit = 1;
            else
                s_AngleUnit = 2;
        }
        if (s_AngleUnit == 1)
            return Math.Cos(deg);
        return Math.Cos(deg * Math.DEG2RAD);
    }

    static float SinDeg(float deg)
    {
        if (s_AngleUnit == 0)
            CosDeg(60.0);
        if (s_AngleUnit == 1)
            return Math.Sin(deg);
        return Math.Sin(deg * Math.DEG2RAD);
    }

    static float ModInt(int a, int b)
    {
        if (b <= 0)
            return 0;
        int q = (int)Math.Floor(a / b);
        return a - (q * b);
    }

    static float ClampFloat(float v, float lo, float hi)
    {
        if (v < lo)
            return lo;
        if (v > hi)
            return hi;
        return v;
    }

    static float Wrap360(float deg)
    {
        while (deg < 0.0)
            deg += 360.0;
        while (deg >= 360.0)
            deg -= 360.0;
        return deg;
    }

    static float Dist2D(vector a, vector b)
    {
        float dx = a[0] - b[0];
        float dz = a[2] - b[2];
        return Math.Sqrt(dx * dx + dz * dz);
    }

    static vector ForwardFromYaw(float yawDeg)
    {
        return Vector(SinDeg(yawDeg), 0.0, CosDeg(yawDeg));
    }
}
