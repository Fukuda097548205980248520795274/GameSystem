class aiTest
{
    // public 変数はインスペクターから編集・保存できます
    // float detectRange = 10.0f;

    aiTest()
    {
    }

    void Initialize()
    {
    }

    // ==========================================
    // Condition ノード用 (戻り値: bool)
    // ==========================================
    bool IsTargetFound()
    {
        return false;
    }

    // ==========================================
    // UtilitySelector ノード用 (戻り値: float スコア)
    // ==========================================
    float CalcAttackUtility()
    {
        return 0.0f;
    }

    // ==========================================
    // Action ノード用 (<ActionName>_Exec / _Update / _Exit)
    // _Update 戻り値 -> 0: Success, 1: Failure, 2: Running
    // ==========================================
    void SampleAction_Exec()
    {
    }

    int SampleAction_Update()
    {
        return 0;
    }

    void SampleAction_Exit()
    {
    }
}
