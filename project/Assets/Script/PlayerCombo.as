class PlayerCombo
{
    // public 変数はインスペクターから編集・保存できます
    // float timer = 0.0f;

    PlayerCombo()
    {
    }

    void Initialize()
    {
    }

    // ==========================================
    // コンボ開始判定用 (戻り値: bool)
    // ==========================================
    bool CanStartCombo()
    {
        return false;
    }

    // ==========================================
    // NextInput ノード用 (戻り値: bool)
    // ==========================================
    bool IsNextInputTriggered()
    {
        return false;
    }

    // ==========================================
    // Combo ノード用 (<ComboName>_Enter / _Combo / _Exit)
    // _Combo 戻り値 -> ComboState::Running / Cancelable / Success
    // ==========================================
    void SampleCombo_Enter()
    {
    }

    int SampleCombo_Combo()
    {
        return ComboState::Success;
    }

    void SampleCombo_Exit()
    {
    }
}
