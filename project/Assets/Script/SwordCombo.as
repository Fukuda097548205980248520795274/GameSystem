class SwordCombo
{
    // ==========================================
    // インスペクタから調整可能なパラメータ
    // ==========================================

    // 各段の攻撃全体の時間（秒）
    float oneComboDuration_   = 0.45f;
    float twoComboDuration_   = 0.45f;
    float threeComboDuration_ = 0.65f;

    // 各段で前に踏み込む距離
    float oneStepDistance_   = 1.2f;
    float twoStepDistance_   = 1.5f;
    float threeStepDistance_ = 2.2f;

    // 各段の踏み込みにかける時間（秒）
    float oneStepDuration_   = 0.18f;
    float twoStepDuration_   = 0.18f;
    float threeStepDuration_ = 0.25f;

    // ==========================================
    // 内部状態
    // ==========================================

    private float comboTimer_   = 0.0f;
    private float stepTimer_    = 0.0f;
    private float stepDuration_ = 0.0f;
    private Vector3 stepStartPos_ = Vector3(0.0f, 0.0f, 0.0f);
    private Vector3 stepEndPos_   = Vector3(0.0f, 0.0f, 0.0f);



    SwordCombo()
    {
    }

    // 初期化
    void Initialize()
    {
        // 内部状態のリセット
        ResetState();
    }

    // ==========================================
    // コンボ開始判定用 (戻り値: bool)
    // ==========================================

    // コンボ開始可能かどうかを判定する
    bool CanStartCombo()
    {
        return IsAttackTriggered();
    }

    // ==========================================
    // NextInput ノード用 (戻り値: bool)
    // ==========================================

    // 次の入力がトリガーされたかどうかを判定する
    bool IsNextInputTriggered()
    {
        return IsAttackTriggered();
    }

    // ==========================================
    // 1段目：素振り1
    // ==========================================

    // 1段目の素振り開始時に呼ばれる
    void OneCombo_Enter()
    {
        // 素振り開始時のセットアップ
        StartSwing(oneComboDuration_, oneStepDuration_, oneStepDistance_);
    }

    // 素振り中の毎フレーム更新
    int OneCombo_Combo()
    {
        // 素振り中の毎フレーム更新
        return UpdateSwing();
    }

    // 1段目の素振り終了時に呼ばれる
    void OneCombo_Exit()
    {
        // 内部状態のリセット
        ResetState();
    }

    // ==========================================
    // 2段目：素振り2
    // ==========================================

    // 2段目の素振り開始時に呼ばれる
    void TwoCombo_Enter()
    {
        // 素振り開始時のセットアップ
        StartSwing(twoComboDuration_, twoStepDuration_, twoStepDistance_);
    }

    // 素振り中の毎フレーム更新
    int TwoCombo_Combo()
    {
        // 素振り中の毎フレーム更新
        return UpdateSwing();
    }

    // 2段目の素振り終了時に呼ばれる
    void TwoCombo_Exit()
    {
        // 内部状態のリセット
        ResetState();
    }

    // ==========================================
    // 3段目：素振り3（フィニッシュ）
    // ==========================================

    // 3段目の素振り開始時に呼ばれる（フィニッシュ）
    void ThreeCombo_Enter()
    {
        // 素振り開始時のセットアップ
        StartSwing(threeComboDuration_, threeStepDuration_, threeStepDistance_);
    }

    // 素振り中の毎フレーム更新
    int ThreeCombo_Combo()
    {
        // 素振り中の毎フレーム更新
        return UpdateSwing();
    }

    // 3段目の素振り終了時に呼ばれる（フィニッシュ）
    void ThreeCombo_Exit()
    {
        // 内部状態のリセット
        ResetState();
    }



    // ==========================================
    // 内部ヘルパー
    // ==========================================

    // 攻撃入力の判定
    private bool IsAttackTriggered()
    {
        // 剣が装備されている場合のみ攻撃入力を受け付ける
        return ComboTree::ConsumeInput("Sword");
    }

    // 素振り開始時のセットアップ（タイマーと踏み込み座標の計算）
    private void StartSwing(float duration, float stepDuration, float stepDistance)
    {
        comboTimer_ = duration;
        stepDuration_ = stepDuration;
        stepTimer_ = stepDuration;

        // 踏み込みの開始位置と終了位置を計算
        TransformComponent transform = GetTransformComponent();
        stepStartPos_ = transform.position;

        // プレイヤーの向いている正面方向を計算
        float yaw = transform.rotation.y;
        Vector3 forward = Vector3(sin(yaw), 0.0f, cos(yaw));

        // 踏み込みの終了位置を計算
        stepEndPos_ = stepStartPos_ + forward * stepDistance;
    }

    // 素振り中の毎フレーム更新
    private int UpdateSwing()
    {
        float dt = GetDeltaTime();

        // 踏み込み移動の更新
        if (stepTimer_ > 0.0f)
        {
            stepTimer_ -= dt;
            if (stepTimer_ < 0.0f) { stepTimer_ = 0.0f; }

            float t = (stepDuration_ > 0.0f) ? (1.0f - (stepTimer_ / stepDuration_)) : 1.0f;

            // Ease-Out（初速が速く、終盤で減速する）
            float easing = 1.0f - (1.0f - t) * (1.0f - t);

            // 踏み込み移動の適用
            TransformComponent transform = GetTransformComponent();
            transform.position = (1.0f - easing) * stepStartPos_ + easing * stepEndPos_;
            SetTransformComponent(transform);
        }

        // コンボタイマーの更新
        comboTimer_ -= dt;
        if (comboTimer_ <= 0.0f)
        {
            return ComboState::Success;
        }

        // コンボ継続中
        return ComboState::Running;
    }

    // 内部状態のリセット
    private void ResetState()
    {
        comboTimer_ = 0.0f;
        stepTimer_ = 0.0f;
        stepDuration_ = 0.0f;
    }
}
