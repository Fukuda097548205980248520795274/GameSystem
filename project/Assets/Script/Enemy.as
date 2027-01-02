class Enemy
{
    // 敵のHP
    int hp_ = 100;

    // ノックバックにかける時間（秒）
    float knockbackDuration_ = 0.2f;

    // ノックバック内部状態（差分移動用）
    private float knockbackTimer_ = 0.0f;
    private Vector3 knockbackImpulse_ = Vector3(0.0f, 0.0f, 0.0f);
    private float prevEasing_ = 0.0f;

    Enemy()
    {
    }

    void Initialize()
    {
    }

    void Update()
    {
        UpdateKnockback();
    }

    void TakeDamage(int amount)
    {
        hp_ -= amount;
        Log("敵がダメージを受けた: -" + amount + " (残りHP: " + hp_ + ")");

        if (hp_ <= 0)
        {
            Destroy(GetSelfEntity());
        }
    }

    // 攻撃側から呼ばれるノックバック処理（x, z = 水平移動量 / y > 0 なら軽い打ち上げ）
    void OnKnockback(const Vector3 &in impulse)
    {
        // ノックバックのインパルスを設定
        knockbackImpulse_ = Vector3(impulse.x, 0.0f, impulse.z);
        prevEasing_ = 0.0f;
        knockbackTimer_ = knockbackDuration_;

        // y方向の打ち上げは即座に加算する
        if (impulse.y > 0.0f)
        {
            Gravity::AddVelocityY(impulse.y);
        }
    }

    private void UpdateKnockback()
    {
        if (knockbackTimer_ <= 0.0f) { return; }

        // デルタタイムを取得
        float dt = GetDeltaTime();
        if (dt <= 0.0f) { return; }

        // ノックバックタイマーを減算
        knockbackTimer_ -= dt;
        if (knockbackTimer_ < 0.0f) { knockbackTimer_ = 0.0f; }

        // ノックバックの進行度を計算（0.0～1.0）
        float t = (knockbackDuration_ > 0.0f) ? (1.0f - (knockbackTimer_ / knockbackDuration_)) : 1.0f;
        float easing = 1.0f - (1.0f - t) * (1.0f - t);

        // ノックバックの差分移動量を計算
        float deltaEasing = easing - prevEasing_;
        prevEasing_ = easing;

        // ノックバックの差分移動を適用
        Transform3DComponent tf = GetTransform3DComponent();
        tf.position += knockbackImpulse_ * deltaEasing;
        SetTransform3DComponent(tf);
    }
}