class PlayerCamera
{
	// プレイヤーエンティティ
	Entity playerEntity;


	// プレイヤーの足元からのオフセット
    Vector3 targetOffset = Vector3(0.0f, 1.5f, 0.0f);

	// 追従の滑らかさ（大きいほど即座に追従）
    float followSmoothness = 10.0f;

    // 制限値
    float minPhi = -0.4f;  // 見上げ限界（ラジアン）
    float maxPhi = 1.2f;   // 見下ろし限界（ラジアン）


    // ロックオン可能な最大距離
	float lockOnRange = 15.0f;

	// ロックオンが自動解除される距離
	float lockOnBreakRange = 20.0f;

	// ほぼ同じ距離とみなして視線方向を優先する許容幅
	float lockOnDistanceTieThreshold = 1.0f;

	// 注視点をターゲット側へ寄せる割合（0.0 = プレイヤー基準, 0.5 = ちょうど中間）
	float lockOnFocusWeight = 0.35f;

	// プレイヤーから注視点をずらす最大距離（プレイヤーが画面外へ出るのを防ぐ）
	float maxLockOnOffset = 4.0f;

	// ロックオン中の追従の滑らかさ
	float lockOnFollowSmoothness = 8.0f;

	// ロックオン内部状態
	private bool isLockOn_ = false;
	private Entity lockOnTarget_;
	private bool prevLockOnPressed_ = false;
	private float lockOnTriggerThreshold_ = 0.3f;



	PlayerCamera()
	{
		// コンストラクタ
	}

	void Initialize()
	{
		// コンポーネントを取得
        TransformComponent playerTransform = GetTransformComponent(playerEntity);
        PivotPointComponent cameraPivot = GetPivotPointComponent();

		// カメラのピボットポイントをプレイヤーの位置に設定
        cameraPivot.pivotPoint = playerTransform.position + targetOffset;
        SetPivotPointComponent(cameraPivot);

        // ロックオン状態を初期化
        ClearLockOn();
		prevLockOnPressed_ = false;
	}

	void Update()
	{
		// デルタタイムを取得
		float dt = GetDeltaTime();

        // コンポーネント取得
        TransformComponent cameraTransform = GetTransformComponent();
        PivotPointComponent cameraPivot = GetPivotPointComponent();
        TransformComponent playerTransform = GetTransformComponent(playerEntity);

        // ロックオン状態の更新
		UpdateLockOn(playerTransform);

        // 上下角度（Pitch）のクランプ（反転防止）
        if (cameraPivot.phi < minPhi) cameraPivot.phi = minPhi;
        if (cameraPivot.phi > maxPhi) cameraPivot.phi = maxPhi;

        // 目標の注視点を計算（ロックオン中はプレイヤーと敵の中間あたりへ寄せる）
		Vector3 targetPos = CalculateTargetPivotPoint(playerTransform);

		// ピボット位置を目標位置へ滑らかに追従
		float smoothness = isLockOn_ ? lockOnFollowSmoothness : followSmoothness;
		float t = smoothness * dt;
		if (t > 1.0f) t = 1.0f;
		cameraPivot.pivotPoint += (targetPos - cameraPivot.pivotPoint) * t;

        // 球面座標からカメラの位置と回転を反映
        cameraTransform.position = cameraPivot.GetSphericalCoordinates();
        cameraTransform.rotation = cameraPivot.GetEulerAngles();

        // コンポーネントを適用（CameraComponentは変更していないため省略可）
        SetTransformComponent(cameraTransform);
        SetPivotPointComponent(cameraPivot);
	}


    // ==========================================
	// 注視点計算
	// ==========================================

    // 注視点を計算する（ロックオン中はプレイヤーと敵の中間あたりへ寄せる）
	private Vector3 CalculateTargetPivotPoint(const TransformComponent &in playerTransform)
	{
        // プレイヤーの注視点を計算
		Vector3 playerFocusPos = playerTransform.position + targetOffset;

        // ロックオンしていない場合はプレイヤーの注視点を返す
		if (!isLockOn_)
		{
			return playerFocusPos;
		}

        // 敵の注視点を計算
		TransformComponent enemyTransform = GetTransformComponent(lockOnTarget_);
		Vector3 enemyFocusPos = enemyTransform.position + targetOffset;

		// プレイヤーから敵へ向かうベクトルに重みを掛ける
		Vector3 offset = (enemyFocusPos - playerFocusPos) * lockOnFocusWeight;

		// 敵が遠いときにプレイヤーが画面外へ押し出されないよう最大オフセットで制限
		float offsetLenSq = offset.x * offset.x + offset.y * offset.y + offset.z * offset.z;
		if (maxLockOnOffset > 0.0f && offsetLenSq > maxLockOnOffset * maxLockOnOffset)
		{
			float offsetLen = sqrt(offsetLenSq);
			offset = offset * (maxLockOnOffset / offsetLen);
		}

		return playerFocusPos + offset;
	}



	// ==========================================
	// ロックオン同期処理
	// ==========================================

    // ロックオン状態を解除する
	private void ClearLockOn()
	{
		isLockOn_ = false;
		lockOnTarget_ = Entity();
	}

    // ロックオン状態の更新（ボタン入力とターゲットの有効性をチェック）
	private void UpdateLockOn(const TransformComponent &in playerTransform)
	{
		bool isPressed = IsLockOnPressed();
		bool isTriggered = (isPressed && !prevLockOnPressed_);
		prevLockOnPressed_ = isPressed;

        // ロックオンボタンが押されていない場合はロックオンを解除
		if (!isPressed)
		{
			if (isLockOn_)
			{
				ClearLockOn();
			}
			return;
		}

        // ロックオンボタンが押された瞬間にターゲットを検索してロックオンする
		if (isTriggered)
		{
			Entity found;
			if (FindBestLockOnTarget(playerTransform, found))
			{
				lockOnTarget_ = found;
				isLockOn_ = true;
			}
			else
			{
				ClearLockOn();
			}
			return;
		}

		// ロックオン中はターゲットの有効性をチェック
		if (isLockOn_)
		{
			if (!IsTargetStillValid(playerTransform.position, lockOnTarget_))
			{
				ClearLockOn();
			}
		}
	}

    // ロックオン可能なターゲットを検索して、最適なターゲットを返す
	private bool FindBestLockOnTarget(const TransformComponent &in playerTransform, Entity &out bestTarget)
	{
		array<Entity>@ candidates = Collider::OverlapSphere(playerTransform.position,lockOnRange,CollisionLayer::Enemy);

        // ロックオン可能な敵が見つからなかった場合は false を返す
		if (candidates is null || candidates.length() == 0)
		{
			return false;
		}

		float yaw = playerTransform.rotation.y;
		Vector3 forward = Vector3(sin(yaw), 0.0f, cos(yaw));

		bool foundAny = false;
		float bestDist = 0.0f;
		float bestDot = -2.0f;

        // 各候補の敵をチェックして、最適なターゲットを選ぶ
		for (uint i = 0; i < candidates.length(); ++i)
		{
			Entity candidate = candidates[i];
			TransformComponent targetTransform = GetTransformComponent(candidate);

			Vector3 toTarget = targetTransform.position - playerTransform.position;
			toTarget.y = 0.0f;

            // プレイヤーからターゲットへの距離を計算
			float distSq = toTarget.x * toTarget.x + toTarget.z * toTarget.z;
			float dist = sqrt(distSq);

            // プレイヤーからターゲットへの距離が近すぎる場合は除外
			float dot = 1.0f;
			if (dist > 0.0001f)
			{
				dot = (toTarget.x * forward.x + toTarget.z * forward.z) / dist;
			}

            // 候補が最初のターゲットの場合はそのまま登録
			if (!foundAny)
			{
				foundAny = true;
				bestTarget = candidate;
				bestDist = dist;
				bestDot = dot;
				continue;
			}

			float distDiff = dist - bestDist;

            // 距離が近い方を優先、距離がほぼ同じ場合は視線方向を優先
			if (distDiff < -lockOnDistanceTieThreshold)
			{
				bestTarget = candidate;
				bestDist = dist;
				bestDot = dot;
			}
			else if (distDiff <= lockOnDistanceTieThreshold && dot > bestDot)
			{
                // 距離がほぼ同じ場合は視線方向を優先
				bestTarget = candidate;
				bestDist = dist;
				bestDot = dot;
			}
		}

		return foundAny;
	}

    // ターゲットがまだ有効かどうかを判定（距離内にいるか）
	private bool IsTargetStillValid(const Vector3 &in playerPos, Entity target)
	{
        // ターゲットが無効な場合は false を返す
		array<Entity>@ hits = Collider::OverlapSphere(playerPos, lockOnBreakRange, CollisionLayer::Enemy);
		if (hits is null)
		{
			return false;
		}

        // ターゲットがヒットリストに含まれているかチェック
		for (uint i = 0; i < hits.length(); ++i)
		{
			if (hits[i] == target)
			{
				return true;
			}
		}

		return false;
	}

    // ロックオンボタンが押されているか判定
	private bool IsLockOnPressed()
	{
		if (Input::IsGamepadEnable())
		{
			return Input::GetGamepadLeftTrigger() >= lockOnTriggerThreshold_;
		}

		return Input::GetKeyPress(Key::LShift);
	}
}
