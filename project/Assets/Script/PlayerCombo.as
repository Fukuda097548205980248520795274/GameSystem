class PlayerCombo
{
    // public 変数はインスペクターから編集・保存できます
    float timer_ = 0.0f;


    // 1コンボの時間（秒）
    private float kOneComboDuration = 0.5f;

    // 2コンボの時間（秒）
    private float kTwoComboDuration = 0.5f;

    // 3コンボの時間（秒）
    private float kThreeComboDuration = 0.75f;
    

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
        // コンボ開始判定
        if(Input::GetKeyTrigger(Key::J))
        {
            return true;
        }

        return false;
    }

    // ==========================================
    // NextInput ノード用 (戻り値: bool)
    // ==========================================
    bool IsNextInputTriggered()
    {
        // コンボ入力判定
        if(Input::GetKeyTrigger(Key::J))
        {
            return true;
        }

        return false;
    }


    // ==========================================
    // 1コンボの処理
    // ==========================================
    
    void OneCombo_Enter()
    {
        // タイマーをリセット
        timer_ = kOneComboDuration;
    }

    int OneCombo_Combo()
    {
        // タイマーを減算
        timer_ -= GetDeltaTime();

        // タイマーが 0 になったらコンボ成功
        if(timer_ <= 0.0f)
        {
            return ComboState::Success;
        }

        // タイマーが 0 より大きければコンボ継続
        return ComboState::Running;
    }

    void OneCombo_Exit()
    {
        timer_ = 0.0f;
    }


    // ==========================================
    // 2コンボ
    // ==========================================

    void TwoCombo_Enter()
    {
        // タイマーをリセット
        timer_ = kTwoComboDuration;
    }

    int TwoCombo_Combo()
    {
        // タイマーを減算
        timer_ -= GetDeltaTime();

        // タイマーが 0 になったらコンボ成功
        if(timer_ <= 0.0f)
        {
            return ComboState::Success;
        }

        // タイマーが 0 より大きければコンボ継続
        return ComboState::Running;
    }

    void TwoCombo_Exit()
    {
        timer_ = 0.0f;
    }


    // ==========================================
    // 3コンボ
    // ==========================================

    void ThreeCombo_Enter()
    {
        // タイマーをリセット
        timer_ = kThreeComboDuration;
    }

    int ThreeCombo_Combo()
    {
        // タイマーを減算
        timer_ -= GetDeltaTime();

        // タイマーが 0 になったらコンボ成功
        if(timer_ <= 0.0f)
        {
            return ComboState::Success;
        }

        // タイマーが 0 より大きければコンボ継続
        return ComboState::Running;
    }

    void ThreeCombo_Exit()
    {
        timer_ = 0.0f;
    }
}
