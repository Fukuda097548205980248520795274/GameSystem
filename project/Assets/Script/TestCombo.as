class TestCombo
{
    float timer = 0.0f;

    TestCombo() {}
    void Initialize() {}

    // ========================================================
    // CanStartCombo コンボ開始用 (戻り値: bool)
    // =======================================================

    bool CanStartCombo()
    {
        // 攻撃ボタンの入力や、攻撃可能な状態（接地中・非ダウン時など）を判定
        return Input::GetKeyTrigger(Key::J);
    }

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

        if (timer < 1.0f)
        {
            // 攻撃発生〜硬直前半はキャンセル不可
            return ComboState::Running;
        }
        else if (timer < 2.0f)
        {
            // 2秒以降は次のコンボ入力があれば即派生可能（先行入力もここで消費される）
            return ComboState::Cancelable;
        }

        // 2.0秒経過でモーション完了（派生入力がなければ待機状態へ戻る）
        return ComboState::Success;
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
        if (timer < 1.0f)
        {
            return ComboState::Running;
        }
        return ComboState::Success;
    }

    void Combo2_Exit()
    {
        // ここでCombo2の後処理を行う
    }


    void Combo3_Enter()
    {
        timer = 0.0f;
    }

    int Combo3_Combo()
    {
        timer += GetDeltaTime();
        if (timer < 3.0f)
        {
            return ComboState::Running;
        }
        return ComboState::Success;
    }

    void Combo3_Exit()
    {
        // ここでCombo3の後処理を行う
    }
}
