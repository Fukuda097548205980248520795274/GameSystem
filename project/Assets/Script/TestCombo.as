class TestCombo
{
    float timer = 0.0f;

    // 行動結果の定数
    private int kSuccess = 0;
    private int kFailure = 1;
    private int kRunning = 2;
    private int kCancelable = 3;

    TestCombo() {}
    void Initialize() {}

    // ========================================================
    // NextInput ノード用 (戻り値: bool)
    // ========================================================

    bool IsInitialInput()
    {
        return true;
    }

    bool IsWeakAttackTriggered()
    {
        // InputComponent や Input API からトリガー入力を取得して返す
        return Input::GetKeyTrigger(Key::J);
    }

    bool IsHeavyAttackTriggered()
    {
        return Input::GetKeyTrigger(Key::E);
    }

    // ========================================================
    // Combo ノード用 (戻り値: int)
    // ========================================================

    void Combo1_Enter()
    {
        timer = 0.0f;
        // ここでCombo1のアニメーション再生や攻撃判定の有効化を行う
    }

    int Combo1_Combo()
    {
        timer += GetDeltaTime();

        if (timer < 0.25f)
        {
            // 攻撃発生〜硬直前半はキャンセル不可
            return kRunning;
        }
        else if (timer < 0.50f)
        {
            // 0.25秒以降は次のコンボ入力があれば即派生可能（先行入力もここで消費される）
            return kCancelable;
        }

        // 0.50秒経過でモーション完了（派生入力がなければ待機状態へ戻る）
        return kSuccess;
    }

    void Combo1_Exit()
    {
        // 攻撃判定の無効化など後処理
    }


    

    void Combo2_Enter()
    {
        timer = 0.0f;
    }

    int Combo2_Combo()
    {
        timer += GetDeltaTime();
        if (timer < 0.60f)
        {
            return kRunning;
        }
        return kSuccess;
    }

    void Combo2_Exit()
    {
        // ここでCombo2の後処理を行う
    }
}
