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

    // 各段のダメージ量
    int oneDamage_   = 15;
    int twoDamage_   = 20;
    int threeDamage_ = 35;

    // 攻撃判定の有効時間（振り始めからの経過秒数）
    float oneHitStart_   = 0.08f;
    float oneHitEnd_     = 0.25f;
    float twoHitStart_   = 0.08f;
    float twoHitEnd_     = 0.25f;
    float threeHitStart_ = 0.12f;
    float threeHitEnd_   = 0.38f;

    // 攻撃判定の位置・サイズ（プレイヤー前方距離・高さオフセット・球の半径）
    float hitForwardOffset_ = 1.4f;
    float hitHeightOffset_  = 1.0f;
    float oneHitRadius_     = 1.1f;
    float twoHitRadius_     = 1.2f;
    float threeHitRadius_   = 1.6f; // 3段目は広め

    // 各段のノックバック距離（3段目を強めに設定）
    float oneKnockbackDistance_   = 0.8f;
    float twoKnockbackDistance_   = 1.0f;
    float threeKnockbackDistance_ = 2.5f;


    // ==========================================
    // サウンド関連
    // ==========================================

    string swingSePath_     = "Assets/Sound/Sword_Combo.mp3";
    string hitSePath_       = "Assets/Sound/Sword_Hit.mp3"; // ヒット音があれば設定
    float swingSeVolume_    = 0.5f;
    float hitSeVolume_      = 0.7f;
    float oneSwingPitch_    = 1.0f;
    float twoSwingPitch_    = 1.1f;
    float threeSwingPitch_  = 0.85f;

    // ==========================================
    // 内部状態
    // ==========================================

    private float comboDuration_ = 0.0f;
    private float comboTimer_    = 0.0f;
    private float stepTimer_     = 0.0f;
    private float stepDuration_  = 0.0f;
    private Vector3 stepStartPos_ = Vector3(0.0f, 0.0f, 0.0f);
    private Vector3 stepEndPos_   = Vector3(0.0f, 0.0f, 0.0f);

    // 現在の振りの攻撃判定パラメータ
    private int currentDamage_     = 0;
    private float currentHitStart_ = 0.0f;
    private float currentHitEnd_   = 0.0f;
    private float currentHitRadius_ = 1.0f;

    // 現在の振りで適用するノックバック距離
    private float currentKnockbackDistance_ = 0.0f;

    // この1振りで既にヒットした敵の一覧（多段ヒット防止）
    private array<Entity> hitEntities_;

    SwordCombo() {}

    void Initialize()
    {
        ResetState();
    }

    // ==========================================
    // コンボ開始・遷移判定
    // ==========================================

    bool CanStartCombo()
    {
        return IsAttackTriggered();
    }

    bool IsNextInputTriggered()
    {
        return IsAttackTriggered();
    }

    // ==========================================
    // 1段目：素振り1
    // ==========================================

    void OneCombo_Enter()
    {
        StartSwing(
            oneComboDuration_, oneStepDuration_, oneStepDistance_, oneSwingPitch_,
            oneDamage_, oneHitStart_, oneHitEnd_, oneHitRadius_, oneKnockbackDistance_
        );
    }

    int OneCombo_Combo() { return UpdateSwing(); }
    void OneCombo_Exit() { ResetState(); }

    // ==========================================
    // 2段目：素振り2
    // ==========================================

    void TwoCombo_Enter()
    {
        StartSwing(
            twoComboDuration_, twoStepDuration_, twoStepDistance_, twoSwingPitch_,
            twoDamage_, twoHitStart_, twoHitEnd_, twoHitRadius_, twoKnockbackDistance_
        );
    }

    int TwoCombo_Combo() { return UpdateSwing(); }
    void TwoCombo_Exit() { ResetState(); }

    // ==========================================
    // 3段目：素振り3（フィニッシュ）
    // ==========================================

    void ThreeCombo_Enter()
    {
        StartSwing(
            threeComboDuration_, threeStepDuration_, threeStepDistance_, threeSwingPitch_,
            threeDamage_, threeHitStart_, threeHitEnd_, threeHitRadius_, threeKnockbackDistance_
        );
    }

    int ThreeCombo_Combo() { return UpdateSwing(); }
    void ThreeCombo_Exit() { ResetState(); }

    // ==========================================
    // 内部ヘルパー
    // ==========================================

    private bool IsAttackTriggered()
    {
        return ComboTree::ConsumeInput("Sword");
    }

    // コンボ開始時に振りの状態を初期化して、踏み込み移動と攻撃判定のパラメータを設定する
    private void StartSwing(float duration, float stepDuration, float stepDistance, float sePitch,int damage, float hitStart, float hitEnd, float hitRadius, float knockbackDistance)
    {
        comboDuration_   = duration;
        comboTimer_      = duration;
        stepDuration_    = stepDuration;
        stepTimer_       = stepDuration;
        currentDamage_   = damage;
        currentHitStart_ = hitStart;
        currentHitEnd_   = hitEnd;
        currentHitRadius_ = hitRadius;
        currentKnockbackDistance_ = knockbackDistance;
        hitEntities_.resize(0);

        if (swingSePath_ != "")
        {
            Audio::PlayOneShot(swingSePath_, swingSeVolume_, sePitch);
        }

        TransformComponent transform = GetTransformComponent();
        stepStartPos_ = transform.position;

        float yaw = transform.rotation.y;
        Vector3 forward = Vector3(sin(yaw), 0.0f, cos(yaw));
        stepEndPos_ = stepStartPos_ + forward * stepDistance;
    }

    private int UpdateSwing()
    {
        float dt = GetDeltaTime();

        // 1. 踏み込み移動の更新
        if (stepTimer_ > 0.0f)
        {
            stepTimer_ -= dt;
            if (stepTimer_ < 0.0f) { stepTimer_ = 0.0f; }

            float t = (stepDuration_ > 0.0f) ? (1.0f - (stepTimer_ / stepDuration_)) : 1.0f;
            float easing = 1.0f - (1.0f - t) * (1.0f - t);

            TransformComponent transform = GetTransformComponent();
            transform.position = (1.0f - easing) * stepStartPos_ + easing * stepEndPos_;
            SetTransformComponent(transform);
        }

        // 2. 攻撃判定（発生〜持続の間だけ実行）
        float elapsed = comboDuration_ - comboTimer_;
        if (elapsed >= currentHitStart_ && elapsed <= currentHitEnd_)
        {
            CheckSwordHit();
        }

        // 3. コンボタイマーの更新
        comboTimer_ -= dt;
        if (comboTimer_ <= 0.0f)
        {
            return ComboState::Success;
        }

        return ComboState::Running;
    }

    // 剣の当たり判定を実行し、未ヒットの敵にダメージを与える
    private void CheckSwordHit()
    {
        TransformComponent tf = GetTransformComponent();
        float yaw = tf.rotation.y;
        Vector3 forward = Vector3(sin(yaw), 0.0f, cos(yaw));

        // プレイヤー前方＋高さオフセットに判定球を配置
        Vector3 hitCenter = tf.position + forward * hitForwardOffset_ + Vector3(0.0f, hitHeightOffset_, 0.0f);

        // Enemy レイヤーのコライダーのみを検索
        array<Entity>@ hits = Collider::OverlapSphere(hitCenter, currentHitRadius_, CollisionLayer::Enemy);
        if (hits is null) { return; }

        for (uint i = 0; i < hits.length(); i++)
        {
            Entity target = hits[i];
            if (HasAlreadyHit(target)) { continue; }

            // ヒット済みとして登録
            hitEntities_.insertLast(target);

            // ダメージを通知（敵側の TakeDamage(int) が呼ばれる）
            Collider::ApplyDamage(target, currentDamage_);

            // プレイヤーから敵への水平方向を計算してノックバックを適用
            TransformComponent targetTf = GetTransformComponent(target);
            Vector3 diff = targetTf.position - tf.position;
            diff.y = 0.0f;

            // ノックバック方向を計算（プレイヤーから敵への方向、距離がほぼゼロの場合は前方方向を使用）
            Vector3 knockbackDir = (diff.x * diff.x + diff.z * diff.z > 0.0001f) ? diff.Normalize() : forward;

            // ノックバックを適用（敵側の OnKnockback(Vector3) が呼ばれる）
            Collider::ApplyKnockback(target, knockbackDir * currentKnockbackDistance_);

            
            if (hitSePath_ != "")
            {
                Audio::PlayOneShot(hitSePath_, hitSeVolume_, 1.0f);
            }

            Log("剣がヒット: " + GetTag(target) + " (" + currentDamage_ + " ダメージ)");
        }
    }

    private bool HasAlreadyHit(Entity target) const
    {
        for (uint i = 0; i < hitEntities_.length(); i++)
        {
            if (hitEntities_[i] == target) { return true; }
        }
        return false;
    }

    private void ResetState()
    {
        comboDuration_   = 0.0f;
        comboTimer_      = 0.0f;
        stepTimer_       = 0.0f;
        stepDuration_    = 0.0f;
        currentDamage_   = 0;
        currentHitStart_ = 0.0f;
        currentHitEnd_   = 0.0f;
        hitEntities_.resize(0);
    }
}
