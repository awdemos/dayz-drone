modded class MissionServer
{
    override void OnInit()
    {
        super.OnInit();
        ODDroneManager.GetInstance().InitServer();
    }

    override void OnClientPrepareEvent(PlayerIdentity identity, out bool useDB, out vector pos, out float yaw, out int preloadTimeout)
    {
        super.OnClientPrepareEvent(identity, useDB, pos, yaw, preloadTimeout);
        preloadTimeout = 600;
    }
}
