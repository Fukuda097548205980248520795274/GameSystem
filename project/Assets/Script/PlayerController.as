class PlayerController
{
	// コンストラクタ
	PlayerController()
	{

	}

	// 初期化
	void Initialize()
	{
		
	}

	// 更新処理
	void Update(float moveSpeed, float turnSpeed, Entity playerCamera)
	{
		// 移動入力を取得
		Vector2 inputMove = InputMove();

		// 移動入力がない場合は処理を抜ける
		if (inputMove.x == 0.0f && inputMove.y == 0.0f)
		{
			return;
		}

		// プレイヤーとカメラのコンポーネントを取得
		TransformComponent playerTransform = GetTransformComponent();
		TransformComponent cameraTransform = GetTransformComponent(playerCamera);
		PivotPointComponent cameraPivot = GetPivotPointComponent(playerCamera);

		// カメラの向いている方向（カメラ位置 -> 注視点）を計算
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

		// カメラの右方向ベクトル
		Vector3 cameraRight = Vector3(cameraForward.z, 0.0f, -cameraForward.x);

		// カメラ基準の移動方向を合成して正規化
		Vector3 moveDir = (cameraForward * inputMove.y + cameraRight * inputMove.x).Normalize();

		float dt = GetDeltaTime();

		// 進行方向へ滑らかに回転
		float targetYaw = atan2(moveDir.x, moveDir.z);
		playerTransform.rotation.y = LerpAngle(playerTransform.rotation.y, targetYaw, turnSpeed * dt);

		// 位置を更新
		playerTransform.position += moveDir * moveSpeed * dt;
		SetTransformComponent(playerTransform);
	}

	// 最短経路で角度を補間するヘルパー
	private float LerpAngle(float current, float target, float t)
	{
		float diff = target - current;
		const float kPI = 3.14159265f;

		// -PI ～ PI の範囲に正規化（逆回りを防止）
		while (diff > kPI)  { diff -= kPI * 2.0f; }
		while (diff < -kPI) { diff += kPI * 2.0f; }

		if (t > 1.0f) { t = 1.0f; }
		return current + diff * t;
	}

	// 移動入力
	Vector2 InputMove()
	{
		Vector2 move = Vector2(0.0f, 0.0f);

		// ゲームパッド操作
		if(Input::IsGamepadEnable())
		{
			// 左スティックの入力を取得
			move = Input::GetGamepadLeftStick();
		}
		else
		{
			// キーボード操作

			// W/S（前後）
			if (Input::GetKeyPress(Key::W)) { move.y += 1.0f; }
			if (Input::GetKeyPress(Key::S)) { move.y -= 1.0f; }

			// A/D（左右）
			if (Input::GetKeyPress(Key::A)) { move.x -= 1.0f; }
			if (Input::GetKeyPress(Key::D)) { move.x += 1.0f; }
		}

		return move;
	}
}
