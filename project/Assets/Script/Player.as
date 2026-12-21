#include "PlayerController.as"
#include "PlayerHealth.as"
#include "PlayerInventory.as"

class Player
{
	// 移動速度
	float moveSpeed_ = 1.0f;

	// 回避時間（秒）
	float avoidTime_ = 0.35f;

	// 回避距離（単位）
	float avoidDistance_ = 4.0f;

	// 旋回速度（ラジアン/秒）
	float turnSpeed_ = 10.0f;

	// 初期HP
	int currentHp_ = 100;

	// 初期最大HP
	int maxHp_ = 100;

	// プレイヤー用カメラ
	Entity playerCamera_;

	// 体力
	private PlayerHealth health_;

	// コントローラ
	private PlayerController controller_;

	// 所持ボックス＆装備スロット管理
	private PlayerInventory inventory_;

	Player()
	{
	}

	void Initialize()
	{
		maxHp_ = health_.ClampMaxHP(maxHp_);
		currentHp_ = health_.ClampHP(currentHp_, maxHp_);
		controller_.Initialize();
		inventory_.Initialize();

		// 初期状態は素手ツリーにしておく
		ComboTree::Switch("None");
	}

	void Update()
	{
		// HPのクランプ処理
		maxHp_ = health_.ClampMaxHP(maxHp_);
		currentHp_ = health_.ClampHP(currentHp_, maxHp_);

		// プレイヤーが死亡している場合は操作を受け付けない
		if (health_.IsDead(currentHp_))
		{
			return;
		}

		// 所持ボックスの開閉トグル
		if (IsBoxToggleTriggered())
		{
			if (!inventory_.IsBoxOpen())
			{
				// ボックスを開くときは攻撃を中断
				if (ComboTree::IsAttacking()) 
				{ 
					ComboTree::Reset(); 
				}

				// 入力をクリアしておく（ボックスを開いた瞬間に攻撃入力が入るのを防ぐ）
				ComboTree::ClearInput();
			}

			// 所持ボックスの開閉
			inventory_.ToggleBox();
			return;
		}

		// 所持ボックスを開いている間はメニュー操作のみ行う
		if (inventory_.IsBoxOpen())
		{
			UpdateBoxInput();
			return;
		}

		// 通常時：X / Y / B スロットの装備使用チェック
		UpdateEquipActionInput();

		// 移動・回避の更新
		controller_.Update(moveSpeed_, turnSpeed_, avoidTime_, avoidDistance_, playerCamera_);
	}

	// ダメージ処理
	void TakeDamage(int amount)
	{
		// HPを減算
		currentHp_ = health_.TakeDamage(currentHp_, maxHp_, amount);

		// ダメージを受けたらコンボを中断する
		if (ComboTree::IsAttacking())
		{
			ComboTree::Reset();
		}

		// 入力をクリアしておく（ダメージを受けた瞬間に攻撃入力が入るのを防ぐ）
		ComboTree::ClearInput();
	}

	// 回復処理
	void Heal(int amount)
	{
		currentHp_ = health_.Heal(currentHp_, maxHp_, amount);
	}

	void OnCollisionStay(Entity other) {}
	void OnTriggerEnter(Entity other) {}

	// ==========================================
	// 所持ボックス内の入力処理
	// ==========================================

	// 所持ボックス内の入力処理
	private void UpdateBoxInput()
	{
		// 所持ボックス内のカーソルを上に移動
		if (IsCursorUpTriggered())   { inventory_.MoveCursor(-1); }

		// 所持ボックス内のカーソルを下に移動
		if (IsCursorDownTriggered()) { inventory_.MoveCursor(1); }

		// 所持ボックス内の選択中アイテムを装備スロットに装備
		if (IsSlotXTriggered()) { inventory_.EquipSelectedToSlot(EquipSlot::X); }
		if (IsSlotYTriggered()) { inventory_.EquipSelectedToSlot(EquipSlot::Y); }
		if (IsSlotBTriggered()) { inventory_.EquipSelectedToSlot(EquipSlot::B); }
	}

	// ==========================================
	// 通常時の X / Y / B 装備発動処理
	// ==========================================

	// 装備スロットの使用入力をチェックして、対応する装備を使用する
	private void UpdateEquipActionInput()
	{
		// 回避中は装備を使用しない
		if (controller_.IsAvoiding()) { return; }

		// X / Y / B スロットの装備使用チェック
		if (IsSlotXTriggered()) { UseEquippedSlot(EquipSlot::X); }
		else if (IsSlotYTriggered()) { UseEquippedSlot(EquipSlot::Y); }
		else if (IsSlotBTriggered()) { UseEquippedSlot(EquipSlot::B); }
	}

	// 装備スロットの使用処理
	private void UseEquippedSlot(EquipSlot slot)
	{
		// 装備スロットに装備中のアイテムを取得
		ItemData@ item = inventory_.GetEquippedItem(slot);
		if (item is null) { return; }

		// 消費アイテムの場合
		if (item.category == ItemCategory::Consumable)
		{
			if (ComboTree::IsAttacking()) { return; }

			// 回復アイテムの使用処理（Potion のみ）
			if (item.id == "Potion")
			{
				if (inventory_.ConsumeItem("Potion", 1))
				{
					Heal(30);
					Log("回復薬を使用しました (HP: " + currentHp_ + ")");
				}
			}
			return;
		}

		// 武器の場合（ComboTree を使って攻撃）
		string currentKey = ComboTree::GetActiveKey();

		// 別の武器で攻撃中は切り替えず無視する
		if (ComboTree::IsAttacking() && currentKey != item.id)
		{
			return;
		}

		// まだその武器のコンボツリーになっていなければ切り替える
		if (currentKey != item.id)
		{
			if (!ComboTree::Switch(item.id))
			{
				// 未実装の武器（Bomb / Gun のコンボツリー未登録など）の場合のフォールバックログ
				Log("コンボツリー未登録の武器です: " + item.id);
				return;
			}
		}

		// 対応する武器コンボへ入力を通知
		ComboTree::NotifyInput(item.id);
	}

	// ==========================================
	// 入力ヘルパー
	// ==========================================

	// 所持ボックス開閉トグルの判定（ゲームパッドはStartボタン、キーボードはEキー）
	private bool IsBoxToggleTriggered()
	{
		if (Input::IsGamepadEnable()) { return Input::GetGamepadButtonTrigger(GamepadButton::Start); }
		return Input::GetKeyTrigger(Key::E);
	}

	// カーソル上入力の判定（ゲームパッドはD-Pad上、キーボードは↑キー）
	private bool IsCursorUpTriggered()
	{
		if (Input::IsGamepadEnable()) { return Input::GetGamepadButtonTrigger(GamepadButton::DPadUp); }
		return Input::GetKeyTrigger(Key::Up);
	}

	// 所持ボックス内のカーソルを下に移動
	private bool IsCursorDownTriggered()
	{
		if (Input::IsGamepadEnable()) { return Input::GetGamepadButtonTrigger(GamepadButton::DPadDown); }
		return Input::GetKeyTrigger(Key::Down);
	}

	// Xスロットの入力判定（ゲームパッドはXボタン、キーボードはJキー）
	private bool IsSlotXTriggered()
	{
		if (Input::IsGamepadEnable()) { return Input::GetGamepadButtonTrigger(GamepadButton::X); }
		return Input::GetKeyTrigger(Key::J);
	}

	// Yスロットの入力判定（ゲームパッドはYボタン、キーボードはKキー）
	private bool IsSlotYTriggered()
	{
		if (Input::IsGamepadEnable()) { return Input::GetGamepadButtonTrigger(GamepadButton::Y); }
		return Input::GetKeyTrigger(Key::K);
	}

	// Bスロットの入力判定（ゲームパッドはBボタン、キーボードはLキー）
	private bool IsSlotBTriggered()
	{
		if (Input::IsGamepadEnable()) { return Input::GetGamepadButtonTrigger(GamepadButton::B); }
		return Input::GetKeyTrigger(Key::L);
	}
}
