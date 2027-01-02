#include "PlayerController.as"
#include "PlayerHealth.as"
#include "PlayerInventory.as"

class Player
{
    // 移動速度
    float moveSpeed_ = 5.0f;

    // 回避時間（秒）
    float avoidTime_ = 0.35f;

    // 回避距離（単位）
    float avoidDistance_ = 4.0f;

    // 旋回速度（ラジアン/秒）
    float turnSpeed_ = 10.0f;

    // ロックオン可能な最大距離
    float lockOnRange_ = 15.0f;

    // ロックオンが自動解除される距離
    float lockOnBreakRange_ = 20.0f;

    // ロックオン中の移動速度倍率（1.0で通常と同じ）
    float lockOnMoveSpeedRate_ = 0.85f;

    // ほぼ同じ距離とみなして視線方向を優先する許容幅（0.0にすると厳密な距離優先）
    float lockOnDistanceTieThreshold_ = 1.0f;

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

    // インタラクト対象があるかどうか
    private bool hasInteractTarget_ = false;
    private Entity interactTarget_;

    Player()
    {
    }

    void Initialize()
    {
        maxHp_ = health_.ClampMaxHP(maxHp_);
        currentHp_ = health_.ClampHP(currentHp_, maxHp_);
        controller_.Initialize();
        inventory_.Initialize();

        hasInteractTarget_ = false;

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
            controller_.ClearLockOn();
            return;
        }

        // 所持ボックスの開閉トグル
        if (IsBoxToggleTriggered())
        {
            if (!inventory_.IsBoxOpen())
            {
                // ボックスを開くときは攻撃・ロックオンを中断
                if (ComboTree::IsAttacking())
                {
                    ComboTree::Reset();
                }

                ComboTree::ClearInput();
                controller_.ClearLockOn();
            }

            inventory_.ToggleBox();
            return;
        }

        // 所持ボックスを開いている間はメニュー操作のみ行う
        if (inventory_.IsBoxOpen())
        {
            UpdateBoxInput();
            return;
        }

        // インタラクト処理（拾う・調べる）
        if (TryInteract())
        {
            return;
        }

        // 通常時：X / Y / B スロットの装備使用チェック
        UpdateEquipActionInput();

        // 移動・回避・ロックオンの更新
        controller_.Update(
            moveSpeed_,
            turnSpeed_,
            avoidTime_,
            avoidDistance_,
            playerCamera_,
            lockOnRange_,
            lockOnBreakRange_,
            lockOnMoveSpeedRate_,
            lockOnDistanceTieThreshold_);
    }

    // ダメージ処理
    void TakeDamage(int amount)
    {
        currentHp_ = health_.TakeDamage(currentHp_, maxHp_, amount);

        if (ComboTree::IsAttacking())
        {
            ComboTree::Reset();
        }

        ComboTree::ClearInput();
    }

    // 回復処理
    void Heal(int amount)
    {
        currentHp_ = health_.Heal(currentHp_, maxHp_, amount);
    }

    // アイテム・武器を拾う処理（外部スクリプトやインタラクト処理から呼び出す）
    bool PickupItem(const string &in id, const string &in displayName, ItemCategory category, int amount = 1)
    {
        bool added = inventory_.AddItem(id, displayName, category, amount, true);
        if (added)
        {
            Log("[" + displayName + "] を拾いました");
        }
        else
        {
            Log("[" + displayName + "] はすでに所持しています");
        }
        return added;
    }

    // アイテムを消費する処理（外部スクリプトや装備使用処理から呼び出す）
    void SetInteractTarget(Entity target)
    {
        interactTarget_ = target;
        hasInteractTarget_ = true;
    }

	// インタラクト対象の解除（トリガー判定側から呼ぶ想定）
    void ClearInteractTarget()
    {
        hasInteractTarget_ = false;
    }

    void OnCollisionStay(Entity other) {}

    void OnTriggerEnter(Entity other)
    {
    }



    // ==========================================
    // インタラクト（拾う・調べる）処理
    // ==========================================

	// インタラクト対象がある場合に、インタラクト入力があれば拾う処理を行う
    private bool TryInteract()
    {
        // インタラクト対象がない、または落下中・攻撃・回避中は拾わない
        if (!hasInteractTarget_) { return false; }
        if (!Gravity::IsGrounded()) { return false; }
        if (controller_.IsAvoiding() || ComboTree::IsAttacking()) { return false; }

        // インタラクト入力がなければ拾わないs
        if (!IsInteractTriggered()) { return false; }

		// インタラクト対象のアイテム情報を取得して拾う処理を行う

        return true;
    }



    // ==========================================
    // 所持ボックス内の入力処理
    // ==========================================

	// 所持ボックス内のカーソル移動や装備スロットへの装備操作を処理する
    private void UpdateBoxInput()
    {
		// カーソル移動の入力判定
        if (IsCursorUpTriggered())   { inventory_.MoveCursor(-1); }
        if (IsCursorDownTriggered()) { inventory_.MoveCursor(1); }

		// 装備スロットへの装備操作
        if (IsSlotXTriggered()) { inventory_.EquipSelectedToSlot(EquipSlot::X); }
        if (IsSlotYTriggered()) { inventory_.EquipSelectedToSlot(EquipSlot::Y); }
        if (IsSlotBTriggered()) { inventory_.EquipSelectedToSlot(EquipSlot::B); }
    }



    // ==========================================
    // 通常時の X / Y / B 装備発動処理
    // ==========================================

	// X / Y / B スロットの装備使用入力をチェックして、装備しているアイテムを使用する
    private void UpdateEquipActionInput()
    {
        // 回避中は装備使用を無視する
        if (controller_.IsAvoiding()) { return; }

        if (IsSlotXTriggered())      { UseEquippedSlot(EquipSlot::X); }
        else if (IsSlotYTriggered()) { UseEquippedSlot(EquipSlot::Y); }
        else if (IsSlotBTriggered()) { UseEquippedSlot(EquipSlot::B); }
    }

	// スロットに装備しているアイテムを使用する
    private void UseEquippedSlot(EquipSlot slot)
    {
        ItemData@ item = inventory_.GetEquippedItem(slot);
        if (item is null) { return; }

        // 消費アイテムの場合
        if (item.category == ItemCategory::Consumable)
        {
            if (ComboTree::IsAttacking()) { return; }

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
                Log("コンボツリー未登録の武器です: " + item.id);
                return;
            }
        }

		// 攻撃入力を通知する（ComboTree 側で攻撃開始・コンボ進行が行われる）
        ComboTree::NotifyInput(item.id);
    }



    // ==========================================
    // 入力ヘルパー
    // ==========================================

    // インタラクト（拾う・調べる）：ゲームパッドは A、キーボードは E
    private bool IsInteractTriggered()
    {
        if (Input::IsGamepadEnable()) { return Input::GetGamepadButtonTrigger(GamepadButton::A); }
        return Input::GetKeyTrigger(Key::E);
    }

    // 所持ボックスの開閉：ゲームパッドは LeftShoulder、キーボードは E
    private bool IsBoxToggleTriggered()
    {
        if (Input::IsGamepadEnable()) { return Input::GetGamepadButtonTrigger(GamepadButton::LeftShoulder); }
        return Input::GetKeyTrigger(Key::E);
    }

	// カーソル上移動：ゲームパッドは D-Pad 上、キーボードは ↑
    private bool IsCursorUpTriggered()
    {
        if (Input::IsGamepadEnable()) { return Input::GetGamepadButtonTrigger(GamepadButton::DPadUp); }
        return Input::GetKeyTrigger(Key::Up);
    }

	// カーソル下移動の入力判定
    private bool IsCursorDownTriggered()
    {
        if (Input::IsGamepadEnable()) { return Input::GetGamepadButtonTrigger(GamepadButton::DPadDown); }
        return Input::GetKeyTrigger(Key::Down);
    }

	// X スロットはゲームパッドは X、キーボードは J
    private bool IsSlotXTriggered()
    {
        if (Input::IsGamepadEnable()) { return Input::GetGamepadButtonTrigger(GamepadButton::X); }
        return Input::GetKeyTrigger(Key::J);
    }

	// Y スロットはゲームパッドは Y、キーボードは K
    private bool IsSlotYTriggered()
    {
        if (Input::IsGamepadEnable()) { return Input::GetGamepadButtonTrigger(GamepadButton::Y); }
        return Input::GetKeyTrigger(Key::K);
    }

	// B スロットはゲームパッドは B、キーボードは L
    private bool IsSlotBTriggered()
    {
        if (Input::IsGamepadEnable()) { return Input::GetGamepadButtonTrigger(GamepadButton::B); }
        return Input::GetKeyTrigger(Key::L);
    }
}