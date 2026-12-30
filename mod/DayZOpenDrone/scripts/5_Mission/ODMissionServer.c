modded class MissionServer
{
    override void OnInit()
    {
        super.OnInit();
        ODDroneManager.GetInstance().InitServer();
    }
}
