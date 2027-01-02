class PlayerController
{
	// 回避状態（差分移動用）
	private float avoidTimer_ = 0.0f;
	private float avoidDuration_ = 0.0f;
	private Vector3 avoidTotalMove_ = Vector3(0.0f, 0.0f, 0.0f);
	private float prevAvoidEasing_ = 0.0f;

	// ロックオン状態
	private bool isLockOn_ = false;
	private Entity lockOnTarget_;
	private bool prevLockOnPressed_ = false;

	// 左トリガーの押下判定閾値
	private float lockOnTriggerThreshold_ = 0.3f;

	PlayerController()
	{
	}

	// 初期化
	void Initialize()
	{
		avoidTimer_ = 0.0f;
		avoidDuration_ = 0.0f;
		avoidTotalMove_ = Vector3(0.0f, 0.0f, 0.0f);
		prevAvoidEasing_ = 0.0f;

		ClearLockOn();
		prevLockOnPressed_ = false;
	}

	// 更新処理
	void Update(
		float moveSpeed,
		float turnSpeed,
		float avoidTime,
		float avoidDistance,
		Entity playerCamera,
		float lockOnRange,
		float lockOnBreakRange,
		float lockOnMoveSpeedRate,
		float lockOnDistanceTieThreshold)
	{
		float dt = GetDeltaTime();
		Transform3DComponent playerTransform = GetTransform3DComponent();

		// ロックオン状態の更新（入力チェック・ターゲットの生存/距離チェック）
		UpdateLockOn(playerTransform, lockOnRange, lockOnBreakRange, lockOnDistanceTieThreshold);

		// すでに回避中なら回避の更新のみ行う
		if (IsAvoiding())
		{
			UpdateAvoid(playerTransform, dt);
			SetTransform3DComponent(playerTransform);
			return;
		}

		// 移動入力を取得
		Vector2 inputMove = GetMoveInput();
		bool hasMoveInput = (inputMove.x != 0.0f || inputMove.y != 0.0f);

		// 移動入力がない場合
		if (!hasMoveInput)
		{
			// ロックオン中かつ攻撃中でなければ、その場でターゲットの方を向き続ける
			if (isLockOn_ && !ComboTree::IsAttacking())
			{
				FaceTarget(playerTransform, lockOnTarget_, turnSpeed, dt);
				SetTransform3DComponent(playerTransform);
			}
			return;
		}

		// カメラ基準の移動方向を計算
		Vector3 moveDir = CalculateMoveDirection(inputMove, playerCamera);

		// 接地中かつ回避トリガーが押されたら回避を開始（攻撃中ならコンボをキャンセル）
		if (Gravity::IsGrounded() && IsAvoidTriggered() && avoidTime > 0.0f)
		{
			if (ComboTree::IsAttacking())
			{
				ComboTree::Reset();
			}

			StartAvoid(playerTransform, moveDir, avoidTime, avoidDistance);
			UpdateAvoid(playerTransform, dt);
			SetTransform3DComponent(playerTransform);
			return;
		}

		// 攻撃（コンボ）実行中は通常移動を行わない
		if (ComboTree::IsAttacking())
		{
			return;
		}

		// 移動・旋回を更新
		if (isLockOn_)
		{
			// ロックオン中：ターゲットの方を向きながらストレイフ移動
			UpdateLockOnMove(playerTransform, moveDir, moveSpeed * lockOnMoveSpeedRate, turnSpeed, dt);
		}
		else
		{
			// 通常時：移動方向へ旋回しながら移動
			UpdateMove(playerTransform, moveDir, moveSpeed, turnSpeed, dt);
		}

		// 更新したTransformComponentを反映
		SetTransform3DComponent(playerTransform);
	}

	// 回避中かどうか
	bool IsAvoiding() const
	{
		return avoidTimer_ > 0.0f;
	}

	// ロックオン中かどうか
	bool IsLockingOn() const
	{
		return isLockOn_;
	}

	// 現在のロックオン対象を取得
	Entity GetLockOnTarget() const
	{
		return lockOnTarget_;
	}

	// ロックオンを解除
	void ClearLockOn()
	{
		isLockOn_ = false;
		lockOnTarget_ = Entity();
	}



	// ==========================================
	// ロックオン処理
	// ==========================================

	// ロックオン入力とターゲット状態の更新
	private void UpdateLockOn(const Transform3DComponent &in playerTransform,float lockOnRange,float lockOnBreakRange,float distanceTieThreshold)
	{
		bool isPressed = IsLockOnPressed();
		bool isTriggered = (isPressed && !prevLockOnPressed_);
		prevLockOnPressed_ = isPressed;

		// トリガーを離したらロックオン解除
		if (!isPressed)
		{
			if (isLockOn_)
			{
				ClearLockOn();
			}
			return;
		}

		// トリガーを押した瞬間にターゲットを検索してロックオン
		if (isTriggered)
		{
			Entity found;
			if (FindBestLockOnTarget(playerTransform, lockOnRange, distanceTieThreshold, found))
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

		// 押し続けている間は、ターゲットがまだ生存かつ解除距離内にあるか確認
		if (isLockOn_)
		{
			if (!IsTargetStillValid(playerTransform.position, lockOnTarget_, lockOnBreakRange))
			{
				ClearLockOn();
			}
		}
	}

	// 最も近く、次に視線方向に近い敵を検索する
	private bool FindBestLockOnTarget(const Transform3DComponent &in playerTransform,float lockOnRange,float distanceTieThreshold,Entity &out bestTarget)
	{
		// ロックオン範囲内の敵を検索
		array<Entity>@ candidates = Collider::OverlapSphere(playerTransform.position,lockOnRange,CollisionLayer::Enemy);

		// 候補がいない場合は失敗
		if (candidates is null || candidates.length() == 0)
		{
			return false;
		}

		// プレイヤーの現在の視線方向（水平面）
		float yaw = playerTransform.rotation.y;
		Vector3 forward = Vector3(sin(yaw), 0.0f, cos(yaw));

		bool foundAny = false;
		float bestDist = 0.0f;
		float bestDot = -2.0f;

		for (uint i = 0; i < candidates.length(); ++i)
		{
			Entity candidate = candidates[i];
			Transform3DComponent targetTransform = GetTransform3DComponent(candidate);

			Vector3 toTarget = targetTransform.position - playerTransform.position;
			toTarget.y = 0.0f;

			float distSq = toTarget.x * toTarget.x + toTarget.z * toTarget.z;
			float dist = sqrt(distSq);

			// 視線方向との一致度（-1.0 ～ 1.0、大きいほど視線方向に近い）
			float dot = 1.0f;
			if (dist > 0.0001f)
			{
				dot = (toTarget.x * forward.x + toTarget.z * forward.z) / dist;
			}

			// 候補がまだ見つかっていない場合は、最初の候補を暫定的に採用
			if (!foundAny)
			{
				foundAny = true;
				bestTarget = candidate;
				bestDist = dist;
				bestDot = dot;
				continue;
			}

			
			// 距離の差を計算
			float distDiff = dist - bestDist;

			// 距離優先でターゲットを選択するが、距離がほぼ同じ場合は視線方向を優先する
			if (distDiff < -distanceTieThreshold)
			{
				bestTarget = candidate;
				bestDist = dist;
				bestDot = dot;
			}
			else if (distDiff <= distanceTieThreshold && dot > bestDot)
			{
				// 距離がほぼ同じ場合は視線方向を優先
				bestTarget = candidate;
				bestDist = dist;
				bestDot = dot;
			}
		}

		return foundAny;
	}

	// ターゲットが破棄されておらず、解除距離内にいるか確認する
	private bool IsTargetStillValid(const Vector3 &in playerPos, Entity target, float breakRange)
	{
		array<Entity>@ hits = Collider::OverlapSphere(playerPos, breakRange, CollisionLayer::Enemy);
		if (hits is null)
		{
			return false;
		}

		// ターゲットがまだヒットリストに含まれているか確認
		for (uint i = 0; i < hits.length(); ++i)
		{
			if (hits[i] == target)
			{
				return true;
			}
		}

		return false;
	}

	// ターゲットの方向へ滑らかに旋回する
	private void FaceTarget(Transform3DComponent &inout transform, Entity target, float turnSpeed, float dt)
	{
		Transform3DComponent targetTransform = GetTransform3DComponent(target);
		Vector3 toTarget = targetTransform.position - transform.position;
		toTarget.y = 0.0f;

		if (toTarget.x * toTarget.x + toTarget.z * toTarget.z <= 0.0001f)
		{
			return;
		}

		float targetYaw = atan2(toTarget.x, toTarget.z);
		transform.rotation.y = LerpAngle(transform.rotation.y, targetYaw, turnSpeed * dt);
	}



	// ==========================================
	// 移動・回避処理
	// ==========================================

	// 回避の開始
	private void StartAvoid(Transform3DComponent &inout transform, const Vector3 &in moveDir, float avoidTime, float avoidDistance)
	{
		avoidDuration_ = avoidTime;
		avoidTimer_ = avoidTime;
		avoidTotalMove_ = Vector3(moveDir.x, 0.0f, moveDir.z) * avoidDistance;
		prevAvoidEasing_ = 0.0f;

		// 回避方向へ即座に向きを合わせる
		transform.rotation.y = atan2(moveDir.x, moveDir.z);
	}

	// 回避中の位置更新
	private void UpdateAvoid(Transform3DComponent &inout transform, float dt)
	{
		if (dt <= 0.0f) { return; }

		// 回避タイマーを減算
		avoidTimer_ -= dt;
		if (avoidTimer_ < 0.0f)
		{
			avoidTimer_ = 0.0f;
		}

		// 回避の進行度を計算（0.0～1.0）
		float t = (avoidDuration_ > 0.0f) ? (1.0f - (avoidTimer_ / avoidDuration_)) : 1.0f;
		float easing = 1.0f - (1.0f - t) * (1.0f - t);

		// 回避の差分移動量を計算
		float deltaEasing = easing - prevAvoidEasing_;
		prevAvoidEasing_ = easing;

		// 回避の差分移動を適用
		transform.position += avoidTotalMove_ * deltaEasing;
	}

	// 通常時の移動・旋回更新
	private void UpdateMove(Transform3DComponent &inout transform, const Vector3 &in moveDir, float moveSpeed, float turnSpeed, float dt)
	{
		float targetYaw = atan2(moveDir.x, moveDir.z);
		transform.rotation.y = LerpAngle(transform.rotation.y, targetYaw, turnSpeed * dt);

		// 地面に沿った移動方向ベクトルを計算して移動
		transform.position += ProjectOnGround(moveDir) * moveSpeed * dt;
	}

	// ロックオン中のストレイフ移動・旋回更新
	private void UpdateLockOnMove(Transform3DComponent &inout transform, const Vector3 &in moveDir, float moveSpeed, float turnSpeed, float dt)
	{
		FaceTarget(transform, lockOnTarget_, turnSpeed, dt);

		// 地面に沿った移動方向ベクトルを計算して移動
		transform.position += ProjectOnGround(moveDir) * moveSpeed * dt;
	}

	// カメラ基準の移動方向ベクトルを計算
	private Vector3 CalculateMoveDirection(const Vector2 &in inputMove, Entity playerCamera)
	{
		Transform3DComponent cameraTransform = GetTransform3DComponent(playerCamera);
		PivotPointComponent cameraPivot = GetPivotPointComponent(playerCamera);

		Vector3 cameraForward = cameraPivot.pivotPoint - cameraTransform.position;
		cameraForward.y = 0.0f;

		if (cameraForward.x == 0.0f && cameraForward.z == 0.0f)
		{
			cameraForward = Vector3(0.0f, 0.0f, 1.0f);
		}
		else
		{
			cameraForward = cameraForward.Normalize();
		}

		Vector3 cameraRight = Vector3(cameraForward.z, 0.0f, -cameraForward.x);
		return (cameraForward * inputMove.y + cameraRight * inputMove.x).Normalize();
	}



	// ==========================================
	// 入力ヘルパー
	// ==========================================

	// 移動入力の取得
	private Vector2 GetMoveInput()
	{
		if (Input::IsGamepadEnable())
		{
			return Input::GetGamepadLeftStick();
		}

		Vector2 move = Vector2(0.0f, 0.0f);
		if (Input::GetKeyPress(Key::W)) { move.y += 1.0f; }
		if (Input::GetKeyPress(Key::S)) { move.y -= 1.0f; }
		if (Input::GetKeyPress(Key::A)) { move.x -= 1.0f; }
		if (Input::GetKeyPress(Key::D)) { move.x += 1.0f; }

		return move;
	}

	// 回避ボタンのトリガー判定
	private bool IsAvoidTriggered()
	{
		if (Input::IsGamepadEnable())
		{
			return Input::GetGamepadButtonTrigger(GamepadButton::A);
		}

		return Input::GetKeyTrigger(Key::Space);
	}

	// ロックオン入力の押下判定（ゲームパッド：左トリガー、キーボード：左Shift）
	private bool IsLockOnPressed()
	{
		if (Input::IsGamepadEnable())
		{
			return Input::GetGamepadLeftTrigger() >= lockOnTriggerThreshold_;
		}

		return Input::GetKeyPress(Key::LShift);
	}

	// 最短経路で角度を補間するヘルパー
	private float LerpAngle(float current, float target, float t)
	{
		const float kPI = 3.14159265f;
		float diff = target - current;

		while (diff > kPI)  { diff -= kPI * 2.0f; }
		while (diff < -kPI) { diff += kPI * 2.0f; }

		if (t > 1.0f) { t = 1.0f; }
		return current + diff * t;
	}

	// 地面に沿った移動方向ベクトルを計算（接地していない場合はそのまま返す）
	private Vector3 ProjectOnGround(const Vector3 &in moveDir)
	{
    	if (!Gravity::IsGrounded())
    	{
        	return moveDir;
    	}

		// 接地している場合は、地面の法線ベクトルを取得
    	Vector3 n = Gravity::GetGroundNormal();

    	// 移動ベクトルと法線の内積を引いて坂の面に沿わせる
    	float dot = moveDir.x * n.x + moveDir.y * n.y + moveDir.z * n.z;
    	Vector3 projected = moveDir - n * dot;

    	float lenSq = projected.x * projected.x + projected.y * projected.y + projected.z * projected.z;
    	if (lenSq > 0.0001f)
    	{
        	return projected.Normalize();
    	}
    	return moveDir;
	}
	
}
