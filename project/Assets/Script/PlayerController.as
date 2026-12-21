class PlayerController
{
	// 回避状態
	private float avoidTimer_ = 0.0f;
	private float avoidDuration_ = 0.0f;
	private Vector3 avoidStartPos_ = Vector3(0.0f, 0.0f, 0.0f);
	private Vector3 avoidEndPos_ = Vector3(0.0f, 0.0f, 0.0f);

	PlayerController()
	{
	}

	// 初期化
	void Initialize()
	{
		avoidTimer_ = 0.0f;
		avoidDuration_ = 0.0f;
		avoidStartPos_ = Vector3(0.0f, 0.0f, 0.0f);
		avoidEndPos_ = Vector3(0.0f, 0.0f, 0.0f);
	}

	// 更新処理
	void Update(float moveSpeed, float turnSpeed, float avoidTime, float avoidDistance, Entity playerCamera)
	{
		float dt = GetDeltaTime();
		TransformComponent playerTransform = GetTransformComponent();

		// すでに回避中なら回避の更新のみ行う
		if (IsAvoiding())
		{
			UpdateAvoid(playerTransform, dt);
			SetTransformComponent(playerTransform);
			return;
		}

		// 移動入力を取得（入力がなければ何もしない）
		Vector2 inputMove = GetMoveInput();
		if (inputMove.x == 0.0f && inputMove.y == 0.0f)
		{
			return;
		}

		// カメラ基準の移動方向を計算
		Vector3 moveDir = CalculateMoveDirection(inputMove, playerCamera);

		// 回避トリガーが押されたら回避を開始（攻撃中ならコンボをキャンセル）
		if (IsAvoidTriggered() && avoidTime > 0.0f)
		{
			if (ComboTree::IsAttacking())
			{
				ComboTree::Reset();
			}

			StartAvoid(playerTransform, moveDir, avoidTime, avoidDistance);
			UpdateAvoid(playerTransform, dt);
			SetTransformComponent(playerTransform);
			return;
		}

		// 攻撃（コンボ）実行中は通常移動を行わない
		if (ComboTree::IsAttacking())
		{
			return;
		}

		// 通常の移動・旋回を更新
		UpdateMove(playerTransform, moveDir, moveSpeed, turnSpeed, dt);

		// 更新したTransformComponentを反映
		SetTransformComponent(playerTransform);
	}

	// 回避中かどうか
	bool IsAvoiding() const
	{
		return avoidTimer_ > 0.0f;
	}



	// 回避の開始
	private void StartAvoid(TransformComponent &inout transform, const Vector3 &in moveDir, float avoidTime, float avoidDistance)
	{
		// 回避の開始位置と終了位置を設定
		avoidDuration_ = avoidTime;
		avoidTimer_ = avoidTime;
		avoidStartPos_ = transform.position;
		avoidEndPos_ = avoidStartPos_ + moveDir * avoidDistance;

		// 回避方向へ即座に向きを合わせる
		transform.rotation.y = atan2(moveDir.x, moveDir.z);
	}

	// 回避中の位置更新
	private void UpdateAvoid(TransformComponent &inout transform, float dt)
	{
		// 回避タイマーの更新
		avoidTimer_ -= dt;

		// 回避タイマーが負になった場合は0に補正
		if (avoidTimer_ < 0.0f)
		{
			avoidTimer_ = 0.0f;
		}

		const float kPI = 3.14159265f;

		// 回避の進行度を計算（0.0～1.0）
		float t = (avoidDuration_ > 0.0f) ? (1.0f - (avoidTimer_ / avoidDuration_)) : 1.0f;
		float easing = 1.0f - (1.0f - t) * (1.0f - t);

		// 回避中の位置を補間して更新
		transform.position = (1.0f - easing) * avoidStartPos_ + easing * avoidEndPos_;
	}

	// 通常時の移動・旋回更新
	private void UpdateMove(TransformComponent &inout transform, const Vector3 &in moveDir, float moveSpeed, float turnSpeed, float dt)
	{
		float targetYaw = atan2(moveDir.x, moveDir.z);
		transform.rotation.y = LerpAngle(transform.rotation.y, targetYaw, turnSpeed * dt);
		transform.position += moveDir * moveSpeed * dt;
	}

	// カメラ基準の移動方向ベクトルを計算
	private Vector3 CalculateMoveDirection(const Vector2 &in inputMove, Entity playerCamera)
	{
		TransformComponent cameraTransform = GetTransformComponent(playerCamera);
		PivotPointComponent cameraPivot = GetPivotPointComponent(playerCamera);

		// カメラの前方向ベクトルを計算（Y軸は無視）
		Vector3 cameraForward = cameraPivot.pivotPoint - cameraTransform.position;
		cameraForward.y = 0.0f;

		// カメラの前方向がゼロベクトルの場合は、ワールド座標の前方向を使用
		if (cameraForward.x == 0.0f && cameraForward.z == 0.0f)
		{
			cameraForward = Vector3(0.0f, 0.0f, 1.0f);
		}
		else
		{
			// カメラの前方向を正規化
			cameraForward = cameraForward.Normalize();
		}

		// カメラの右方向ベクトルを計算
		Vector3 cameraRight = Vector3(cameraForward.z, 0.0f, -cameraForward.x);
		return (cameraForward * inputMove.y + cameraRight * inputMove.x).Normalize();
	}

	// 移動入力の取得
	private Vector2 GetMoveInput()
	{
		// ゲームパッド入力
		if (Input::IsGamepadEnable())
		{
			return Input::GetGamepadLeftStick();
		}

		// キーボード入力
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
		// ゲームパッドのAボタンを回避ボタンとして使用
		if (Input::IsGamepadEnable())
		{
			return Input::GetGamepadButtonTrigger(GamepadButton::A);
		}

		// キーボードのSpaceキーを回避ボタンとして使用
		return Input::GetKeyTrigger(Key::Space);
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
}
