class Enemy
{
    int hp_ = 100;

    // ノックバックにかける時間（秒）
    float knockbackDuration_ = 0.2f;

    // ノックバック内部状態
    private float knockbackTimer_ = 0.0f;
    private Vector3 knockbackStartPos_ = Vector3(0.0f, 0.0f, 0.0f);
    private Vector3 knockbackEndPos_   = Vector3(0.0f, 0.0f, 0.0f);

    Enemy()
    {
    }

    // 初期化処理
    void Initialize()
    {
    }

    // 毎フレームの更新処理
    void Update()
    {
        // ノックバックの更新処理
        UpdateKnockback();
    }

    // ダメージ処理
    void TakeDamage(int amount)
    {
        hp_ -= amount;
        Log("敵がダメージを受けた: -" + amount + " (残りHP: " + hp_ + ")");

        if (hp_ <= 0)
        {
            Destroy(GetSelfEntity());
        }
    }

    // 攻撃側から呼ばれるノックバック処理（impulse = 方向 × 距離）
    void OnKnockback(const Vector3 &in impulse)
    {
        Transform3DComponent tf = GetTransform3DComponent();
        knockbackStartPos_ = tf.position;
        knockbackEndPos_   = tf.position + impulse;
        knockbackTimer_    = knockbackDuration_;
    }

    // ノックバックの更新処理
    private void UpdateKnockback()
    {
        if (knockbackTimer_ <= 0.0f) { return; }

        // ノックバックの補間処理
        float dt = GetDeltaTime();
        knockbackTimer_ -= dt;
        if (knockbackTimer_ < 0.0f) { knockbackTimer_ = 0.0f; }

        // EaseOutQuad（最初は速く、徐々に減速して止まる）
        float t = (knockbackDuration_ > 0.0f) ? (1.0f - (knockbackTimer_ / knockbackDuration_)) : 1.0f;
        float easing = 1.0f - (1.0f - t) * (1.0f - t);

        // ノックバックの位置を補間して更新
        Transform3DComponent tf = GetTransform3DComponent();
        tf.position = (1.0f - easing) * knockbackStartPos_ + easing * knockbackEndPos_;
        SetTransform3DComponent(tf);
    }
}