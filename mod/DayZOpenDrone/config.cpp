class CfgPatches
{
    class DayZOpenDrone
    {
        units[] = {"OD_Drone", "OD_DroneTiny", "OD_DroneHeavy", "OD_DroneBabaYaga", "OD_DroneHeadset", "OD_RideBody", "OD_RidePod", "OD_RideArm", "OD_RideBlade"};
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
        version = "0.2.0";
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
        displayName = "Recon Quadcopter Drone";
        descriptionShort = "Standard recon and delivery quadcopter (2 mortar rounds, day/NV/thermal pod).";
        model = "dz\gear\containers\Protector_Case.p3d";
        hiddenSelectionsTextures[] = {};
    };

    class OD_DroneTiny : OD_Drone
    {
        displayName = "Tiny Handheld Micro Drone";
        descriptionShort = "Palm-sized micro quad (1 light mortar round, fast and nimble, day/NV/thermal pod).";
    };

    class OD_DroneHeavy : OD_Drone
    {
        displayName = "Heavy Hexacopter Bomber";
        descriptionShort = "Heavy-lift cargo hexacopter (4 heavy mortar rounds, day/NV/thermal pod).";
    };

    class OD_DroneBabaYaga : OD_Drone
    {
        displayName = "Baba Yaga Heavy Drone";
        descriptionShort = "Heavy bomber drone class carrying 8 heavy mortar rounds with long-range payload camera.";
    };

    class OD_VisTiny : House
    {
        scope = 1;
        model = "evg_drones\Data\SimpleDrone\simpleDrone.p3d";
    };

    class OD_VisRecon : House
    {
        scope = 1;
        model = "evg_drones\Data\ReconnaissanceDrone\reconDrone.p3d";
    };

    class OD_VisHeavy : House
    {
        scope = 1;
        model = "evg_drones\Data\CargoDrone\cargoDrone.p3d";
    };

    class OD_VisBabaYaga : House
    {
        scope = 1;
        model = "evg_drones\Data\CargoDrone\cargoDrone.p3d";
    };

    class OD_RotorPod : House
    {
        scope = 1;
        model = "dz\gear\containers\Protector_Case.p3d";
    };

    class OD_RotorBlade : House
    {
        scope = 1;
        model = "dz\gear\tools\Crowbar.p3d";
    };

    class OD_RideSeat : House
    {
        scope = 1;
        model = "dz\structures\residential\misc\Misc_Chair_Plastic.p3d";
    };

    class OD_RideBody : House
    {
        scope = 1;
        model = "dz\gear\camping\wooden_case.p3d";
    };

    class OD_RidePod : House
    {
        scope = 1;
        model = "dz\gear\containers\Protector_Case.p3d";
    };

    class OD_RideArm : House
    {
        scope = 1;
        model = "dz\gear\consumables\single_plank.p3d";
    };

    class OD_RideBlade : House
    {
        scope = 1;
        model = "dz\gear\consumables\single_plank.p3d";
    };

    class OD_MortarRound : Inventory_Base
    {
        scope = 1;
        model = "dz\weapons\ammunition\40mm_grenade.p3d";
        itemSize[] = {1, 1};
        weight = 1200;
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
        descriptionShort = "Requires Battery9V and worn OD_DroneHeadset (with Battery9V). Hold in hands: R deploy, G mortar, V FPV.";
        model = "dz\gear\radio\unitra_wilga.p3d";
        itemSize[] = {2, 2};
        weight = 450;
        attachments[] = {"BatteryD"};
    };

    class OD_DroneHeadset : Inventory_Base
    {
        scope = 2;
        displayName = "Quadcopter Pilot Headset";
        descriptionShort = "Wear in Eyewear slot with a Battery9V. Required with controller for drone flight; battery lasts ~30 minutes.";
        model = "dz\gear\radio\WalkieTalkie.p3d";
        inventorySlot[] = {"Eyewear"};
        itemSize[] = {2, 1};
        weight = 320;
        attachments[] = {"BatteryD"};
    };
}
