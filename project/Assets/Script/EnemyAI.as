class EnemyAI
{
    // ========================================================
    // インスペクターからプレハブごとに調整するパラメータ
    // ========================================================

    // 索敵範囲
    float detectRange = 12.0f;

    // 攻撃射程
    float attackRange = 2.0f;

    // 移動速度
    float moveSpeed = 3.0f;

    // 旋回速度（ラジアン/秒）
    float turnSpeed = 8.0f;

    // 巡回半径
    float patrolRadius = 5.0f;


    // 攻撃前の予備動作（溜め時間）
    float attackWindup = 0.4f;

    // 攻撃判定が出ている時間
    float attackDuration = 0.2f;

    // 攻撃後の硬直時間
    float attackRecovery = 0.6f;

    // 次の攻撃までのクールダウン
    float attackCooldown = 1.5f;


    // ========================================================
    // 内部状態（private にしてインスペクター露出を防ぐ）
    // ========================================================

    // 追跡対象のプレイヤー
    private Entity targetPlayer_;

    // 巡回の基準点（スポーン位置）
    private Vector3 spawnPosition_;

    // 巡回の目標地点
    private Vector3 patrolTarget_;


    // 行動中のタイマー
    private float actionTimer_ = 0.0f;

    // 攻撃クールダウンタイマー
    private float cooldownTimer_ = 0.0f;

    // 0:予備動作, 1:攻撃判定中, 2:硬直
    private int attackPhase_ = 0;

    // 行動結果の定数（0: Success, 1: Failure, 2: Running）
    private int kSuccess = 0;
    private int kFailure = 1;
    private int kRunning = 2;

    EnemyAI()
    {
    }

    // 初期化
    void Initialize()
    {
        // 初期位置を記憶（巡回などの基準点にする）
        spawnPosition_ = GetTransformComponent().position;
        patrolTarget_ = spawnPosition_;

        // タグ検索でプレイヤーを取得
        array<Entity>@ players = FindEntitiesWithTag("Player");
        if (players.length() > 0)
        {
            targetPlayer_ = players[0];
        }
    }

    // ========================================================
    // Condition ノード用 (戻り値: bool)
    // ========================================================

    // プレイヤーが索敵範囲内にいるか
    bool IsPlayerInDetectRange()
    {
        return GetDistanceSqToPlayer() <= (detectRange * detectRange);
    }

    // プレイヤーが攻撃射程内にいるか
    bool IsPlayerInAttackRange()
    {
        return GetDistanceSqToPlayer() <= (attackRange * attackRange);
    }

    // 攻撃クールダウンが終わっているか
    bool CanAttack()
    {
        cooldownTimer_ -= GetDeltaTime();
        return cooldownTimer_ <= 0.0f;
    }

    // ========================================================
    // UtilitySelector ノード用 (戻り値: float スコア)
    // ========================================================

    // 距離が近いほど「近接攻撃」の優先度スコアを高くする
    float CalcMeleeAttackUtility()
    {
        float distSq = GetDistanceSqToPlayer();
        float maxRangeSq = attackRange * attackRange;
        if (distSq > maxRangeSq) return 0.0f;

        // 射程内なら 0.5 ～ 1.0 のスコアを返す
        return 1.0f - (distSq / maxRangeSq) * 0.5f;
    }

    // 少し離れているときは「突進・追跡」のスコアを高くする
    float CalcChaseUtility()
    {
        float distSq = GetDistanceSqToPlayer();
        if (distSq > detectRange * detectRange) return 0.0f;
        if (distSq <= attackRange * attackRange) return 0.2f;
        return 0.8f;
    }

    // ========================================================
    // Action 1: プレイヤーを追跡する (Chase)
    // ========================================================
    
    // 追跡開始時に呼ばれる
    void Chase_Exec()
    {
    }

    // 追跡中に毎フレーム呼ばれる
    int Chase_Update()
    {
        // 索敵範囲外に出たら追跡失敗としてツリーを切り替える
        if (!IsPlayerInDetectRange())
        {
            return kFailure;
        }

        // 攻撃射程に入ったら追跡完了
        if (IsPlayerInAttackRange())
        {
            return kSuccess;
        }

        TransformComponent targetTrans = GetTransformComponent(targetPlayer_);
        MoveTowards(targetTrans.position, moveSpeed);

        return kRunning; // まだ近づいている途中
    }

    // 追跡終了時に呼ばれる
    void Chase_Exit()
    {
    }

    // ========================================================
    // Action 2: 近接攻撃 (MeleeAttack)
    // ========================================================

    // 攻撃開始時に呼ばれる
    void MeleeAttack_Exec()
    {
        actionTimer_ = 0.0f;
        attackPhase_ = 0;

        // 攻撃開始時にプレイヤーの方を向く
        TransformComponent targetTrans = GetTransformComponent(targetPlayer_);
        LookAt(targetTrans.position, 1.0f);
    }

    // 攻撃中に毎フレーム呼ばれる
    int MeleeAttack_Update()
    {
        float dt = GetDeltaTime();
        actionTimer_ += dt;

        if (attackPhase_ == 0)
        {
            // フェーズ0: 予備動作（溜め）
            if (actionTimer_ >= attackWindup)
            {
                actionTimer_ = 0.0f;
                attackPhase_ = 1;
                Collider::SetEnabled(true); // 攻撃用コライダーを有効化（または前方に踏み込む）
            }
            return kRunning;
        }
        else if (attackPhase_ == 1)
        {
            // フェーズ1: 攻撃判定中（少し前進しながら攻撃）
            TransformComponent myTrans = GetTransformComponent();
            Vector3 forward = Vector3(sin(myTrans.rotation.y), 0.0f, cos(myTrans.rotation.y));
            myTrans.position += forward * (moveSpeed * 1.5f) * dt;
            SetTransformComponent(myTrans);

            if (actionTimer_ >= attackDuration)
            {
                actionTimer_ = 0.0f;
                attackPhase_ = 2;
                Collider::SetEnabled(false); // 判定を戻す
            }
            return kRunning;
        }
        else
        {
            // フェーズ2: 攻撃後の隙（硬直）
            if (actionTimer_ >= attackRecovery)
            {
                cooldownTimer_ = attackCooldown;
                return kSuccess; // 一連の攻撃アクション完了
            }
            return kRunning;
        }
    }

    // 攻撃終了時に呼ばれる
    void MeleeAttack_Exit()
    {
        // 途中で中断（Abort）された場合でも安全に判定をリセットする
        Collider::SetEnabled(false);
    }

    // ========================================================
    // Action 3: 初期位置の周囲を巡回する (Patrol)
    // ========================================================

    // 巡回開始時に呼ばれる
    void Patrol_Exec()
    {
        actionTimer_ = 0.0f;
        // 簡易的に左右へ目標地点を切り替え
        float offsetX = (patrolTarget_.x >= spawnPosition_.x) ? -patrolRadius : patrolRadius;
        patrolTarget_ = Vector3(spawnPosition_.x + offsetX, spawnPosition_.y, spawnPosition_.z);
    }

    // 巡回中に毎フレーム呼ばれる
    int Patrol_Update()
    {
        // 巡回中にプレイヤーを見つけたら即座に中断して追跡へ移るため Failure を返す
        if (IsPlayerInDetectRange())
        {
            return kFailure;
        }

        Vector3 myPos = GetTransformComponent().position;
        Vector3 diff = patrolTarget_ - myPos;
        diff.y = 0.0f;

        if ((diff.x * diff.x + diff.z * diff.z) < 0.25f)
        {
            return kSuccess; // 目的地到着
        }

        MoveTowards(patrolTarget_, moveSpeed * 0.5f); // 巡回時は半分の速度
        return kRunning;
    }

    // 巡回終了時に呼ばれる
    void Patrol_Exit()
    {
    }

    // ========================================================
    // 内部ヘルパー関数
    // ========================================================

    // プレイヤーまでの距離の二乗を返す（平方根を取らないことで計算コストを削減）
    private float GetDistanceSqToPlayer()
    {
        Vector3 myPos = GetTransformComponent().position;
        Vector3 targetPos = GetTransformComponent(targetPlayer_).position;
        Vector3 diff = targetPos - myPos;
        diff.y = 0.0f;
        return diff.x * diff.x + diff.z * diff.z;
    }

    // ターゲットの位置に向かって移動する（Y軸は無視）
    private void MoveTowards(const Vector3 &in targetPos, float speed)
    {
        float dt = GetDeltaTime();
        TransformComponent myTrans = GetTransformComponent();
        Vector3 dir = targetPos - myTrans.position;
        dir.y = 0.0f;

        if (dir.x != 0.0f || dir.z != 0.0f)
        {
            dir = dir.Normalize();
            LookAt(targetPos, turnSpeed * dt);
            myTrans = GetTransformComponent();
            myTrans.position += dir * speed * dt;
            SetTransformComponent(myTrans);
        }
    }

    private void LookAt(const Vector3 &in targetPos, float t)
    {
        TransformComponent myTrans = GetTransformComponent();
        Vector3 dir = targetPos - myTrans.position;
        if (dir.x == 0.0f && dir.z == 0.0f) return;

        float targetYaw = atan2(dir.x, dir.z);
        float diff = targetYaw - myTrans.rotation.y;
        const float kPI = 3.14159265f;
        while (diff > kPI)  { diff -= kPI * 2.0f; }
        while (diff < -kPI) { diff += kPI * 2.0f; }
        if (t > 1.0f) t = 1.0f;

        myTrans.rotation.y += diff * t;
        SetTransformComponent(myTrans);
    }
}
