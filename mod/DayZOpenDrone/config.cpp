class CfgPatches
{
    class DayZOpenDrone
    {
        units[] = {"OD_Drone"};
        weapons[] = {};
        requiredVersion = 0.1;
        requiredAddons[] = {"DZ_Data", "DZ_Scripts"};
    };
};

class CfgMods
{
    class DayZOpenDrone
    {
        dir = "@DayZOpenDrone";
        name = "DayZ Open Drone";
        author = "Andrew White";
        version = "0.1.0";
        type = "mod";
        dependencies[] = {"Game", "World", "Mission"};
        class defs
        {
            class gameScriptModule
            {
                value = "";
                files[] = {"DayZOpenDrone/scripts/3_Game"};
            };
            class worldScriptModule
            {
                value = "";
                files[] = {"DayZOpenDrone/scripts/4_World"};
            };
            class missionScriptModule
            {
                value = "";
                files[] = {"DayZOpenDrone/scripts/5_Mission"};
            };
        };
    };
};

class CfgVehicles
{
    class House;
    class Inventory_Base;

    class OD_Drone : House
    {
        scope = 2;
        displayName = "Open Quadcopter Drone";
        descriptionShort = "Server-authoritative quadcopter UAV from DayZ Open Drone.";
        model = "dz\gear\tools\electronicCase.p3d";
        hiddenSelectionsTextures[] = {};
    };

    class OD_DroneKit : Inventory_Base
    {
        scope = 2;
        displayName = "Quadcopter Drone Kit (Deployable)";
        descriptionShort = "Deployable quadcopter case. Pair with a Field Controller in hands to launch.";
        model = "dz\gear\containers\Protector_Case.p3d";
        itemSize[] = {3, 3};
        weight = 1800;
    };

    class OD_DroneController : Inventory_Base
    {
        scope = 2;
        displayName = "Quadcopter Field Controller";
        descriptionShort = "Hold in hands: R deploy/recall, V FPV, F cycle mode, WASD fly, Q/E yaw, Space climb, Ctrl/C descend.";
        model = "dz\gear\radio\unitra_wilga.p3d";
        itemSize[] = {2, 2};
        weight = 450;
    };
}
