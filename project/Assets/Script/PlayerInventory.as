// アイテムカテゴリ
enum ItemCategory
{
    // 武器
    Weapon = 0,

    // 消費アイテム
    Consumable = 1
}

// 装備スロット
enum EquipSlot
{
    X = 0,
    Y = 1,
    B = 2,
    Count = 3
}

// アイテムデータクラス
class ItemData
{
    // ComboTreeのキー名と一致させる
    string id = "";

    // 表示名
    string displayName = "";

    // アイテムカテゴリ
    ItemCategory category = ItemCategory::Weapon;

    // アイテムの所持数
    int count = 0;

    // コンストラクタ
    ItemData() {}

    // コンストラクタ
    ItemData(const string &in itemId, const string &in name, ItemCategory cat, int initialCount)
    {
        id = itemId;
        displayName = name;
        category = cat;
        count = initialCount;
    }
}

// プレイヤーのインベントリ管理クラス
class PlayerInventory
{
    // 所持ボックス内のアイテムデータ配列
    private array<ItemData@> boxItems_;

    // 装備スロットに装備中のアイテムID（空文字列 = 装備なし）
    private array<string> equippedIds_;

    // 所持ボックスが開いているかどうか
    private bool isBoxOpen_ = false;

    // カーソル位置（所持ボックス内のインデックス）
    private int cursorIndex_ = 0;

    // コンストラクタ
    PlayerInventory()
    {
    }

    // 初期化
    void Initialize()
    {
        boxItems_.resize(0);
        equippedIds_.resize(int(EquipSlot::Count));
        for (int i = 0; i < int(EquipSlot::Count); i++)
        {
            equippedIds_[i] = "";
        }

        isBoxOpen_ = false;
        cursorIndex_ = 0;

        // 動作確認用の初期アイテム（不要になったら削除・フィールド拾得に切り替え）
        AddItem("Sword",  "剣",     ItemCategory::Weapon,     1, false);
        AddItem("Bomb",   "爆弾",   ItemCategory::Weapon,     1, false);
        AddItem("Gun",    "銃",     ItemCategory::Weapon,     1, false);
        AddItem("Potion", "回復薬", ItemCategory::Consumable, 3, false);
    }

    // ==========================================
    // アイテムの追加・消費
    // ==========================================

    // アイテム・武器を追加する処理（外部スクリプトやインタラクト処理から呼び出す）
    bool AddItem(const string &in id, const string &in displayName, ItemCategory category, int amount = 1, bool autoEquip = true)
    {
        // 追加する個数が0以下の場合は何もしない
        if (amount <= 0) { return false; }

        // すでに同じIDのアイテムが存在するか検索
        ItemData@ existing = FindItemById(id);

        if (existing !is null)
        {
            // 武器は重複所持しない（拾得失敗として false を返す）
            if (category == ItemCategory::Weapon)
            {
                return false;
            }

            // 消費アイテムは個数を加算
            existing.count += amount;
            return true;
        }

        // 武器は常に所持数 1 に正規化
        int initialCount = (category == ItemCategory::Weapon) ? 1 : amount;

        // 新しいアイテムを追加
        ItemData@ newItem = ItemData(id, displayName, category, initialCount);
        boxItems_.insertLast(@newItem);

        // 空きスロットがあれば自動装備
        if (autoEquip)
        {
            TryAutoEquip(id);
        }

        return true;
    }

    // アイテムの消費（戻り値: 成功したかどうか）
    bool ConsumeItem(const string &in id, int amount = 1)
    {
        if (amount <= 0) { return false; }

        for (int i = 0; i < int(boxItems_.length()); i++)
        {
            if (boxItems_[i].id == id)
            {
                // 消費アイテムでない場合は消費できない
                if (boxItems_[i].category != ItemCategory::Consumable) { return false; }

                // 個数が足りない場合は消費できない
                if (boxItems_[i].count < amount) { return false; }

                // 消費アイテムの個数を減らす
                boxItems_[i].count -= amount;

                // 消費後の個数が0以下になった場合は装備スロットとボックスから外す
                if (boxItems_[i].count <= 0)
                {
                    UnequipById(id);
                    boxItems_.removeAt(i);
                    ClampCursor();
                }

                return true;
            }
        }
        return false;
    }

    // 指定IDのアイテムを所持しているか
    bool HasItem(const string &in id)
    {
        return FindItemById(id) !is null;
    }

    // ==========================================
    // 所持ボックスの開閉・選択操作
    // ==========================================

    // 所持ボックスが開いているかどうか
    bool IsBoxOpen() const { return isBoxOpen_; }

    // 選択中のアイテムデータを取得（見つからなければ null）
    void OpenBox()
    {
        isBoxOpen_ = true;
        ClampCursor();
        LogBoxStatus();
    }

    // 所持ボックスを閉じる
    void CloseBox()
    {
        isBoxOpen_ = false;
        Log("所持ボックスを閉じました");
    }

    // カーソル位置をリセット（所持ボックスを閉じるときなどに呼ぶ）
    void ToggleBox()
    {
        if (isBoxOpen_) { CloseBox(); }
        else { OpenBox(); }
    }

    // カーソルを移動（delta: +1で下、-1で上）
    void MoveCursor(int delta)
    {
        int count = int(boxItems_.length());
        if (count <= 0) { return; }

        cursorIndex_ = (cursorIndex_ + delta) % count;
        if (cursorIndex_ < 0) { cursorIndex_ += count; }

        // デバッグ用に所持ボックスの状態をログ出力
        LogBoxStatus();
    }

    // 選択中のアイテムを指定スロット（X / Y / B）に装備する
    void EquipSelectedToSlot(EquipSlot slot)
    {
        int count = int(boxItems_.length());
        if (count <= 0 || cursorIndex_ < 0 || cursorIndex_ >= count) { return; }

        int slotIdx = int(slot);
        string targetId = boxItems_[cursorIndex_].id;

        // すでに同じスロットに入っている場合は装備解除
        if (equippedIds_[slotIdx] == targetId)
        {
            equippedIds_[slotIdx] = "";
            Log(GetSlotName(slot) + " スロットの装備を解除しました");
            LogBoxStatus();
            return;
        }

        // 別スロットにすでに装備されていた場合は入れ替え（スワップ）
        for (int i = 0; i < int(EquipSlot::Count); i++)
        {
            if (i != slotIdx && equippedIds_[i] == targetId)
            {
                equippedIds_[i] = equippedIds_[slotIdx];
                break;
            }
        }

        // 指定スロットに装備
        equippedIds_[slotIdx] = targetId;


        // デバッグ用に装備状態をログ出力
        Log(GetSlotName(slot) + " スロットに [" + boxItems_[cursorIndex_].displayName + "] を装備しました");
        LogBoxStatus();
    }



    // ==========================================
    // 取得・UI連携用ゲッター
    // ==========================================

    // 所持ボックス内のアイテム数を取得
    int GetBoxItemCount() const { return int(boxItems_.length()); }

    // 選択中のカーソル位置を取得（所持ボックス内のインデックス）
    int GetCursorIndex() const { return cursorIndex_; }

    // 選択中のアイテムデータを取得（見つからなければ null）
    ItemData@ GetBoxItem(int index)
    {
        if (index < 0 || index >= int(boxItems_.length())) { return null; }
        return boxItems_[index];
    }

    // 装備スロットに装備中のアイテムIDを取得（空文字列 = 装備なし）
    string GetEquippedId(EquipSlot slot) const
    {
        int idx = int(slot);
        if (idx < 0 || idx >= int(EquipSlot::Count)) { return ""; }
        return equippedIds_[idx];
    }

    // アイテムIDから装備スロットに装備中のアイテムデータを取得（見つからなければ null）
    ItemData@ GetEquippedItem(EquipSlot slot)
    {
        string id = GetEquippedId(slot);
        if (id == "") { return null; }
        return FindItemById(id);
    }

    // アイテムIDから所持ボックス内のアイテムデータを検索して返す（見つからなければ null）
    ItemData@ FindItemById(const string &in id)
    {
        for (int i = 0; i < int(boxItems_.length()); i++)
        {
            if (boxItems_[i].id == id) { return boxItems_[i]; }
        }
        return null;
    }



    // ==========================================
    // 内部ヘルパー
    // ==========================================

    // 空いている装備スロット（X -> Y -> B の順）があれば自動装備する
    private bool TryAutoEquip(const string &in id)
    {
        // すでにどこかに装備済みなら何もしない
        for (int i = 0; i < int(EquipSlot::Count); i++)
        {
            if (equippedIds_[i] == id) { return false; }
        }

        // 空きスロットを探して装備
        for (int i = 0; i < int(EquipSlot::Count); i++)
        {
            if (equippedIds_[i] == "")
            {
                equippedIds_[i] = id;
                ItemData@ item = FindItemById(id);
                if (item !is null)
                {
                    Log(GetSlotName(EquipSlot(i)) + " スロットに [" + item.displayName + "] を自動装備しました");
                }
                return true;
            }
        }

        return false;
    }

    // 装備スロットから指定IDのアイテムを外す（装備解除）
    private void UnequipById(const string &in id)
    {
        for (int i = 0; i < int(EquipSlot::Count); i++)
        {
            if (equippedIds_[i] == id)
            {
                equippedIds_[i] = "";
            }
        }
    }

    // カーソル位置を所持ボックス内の有効範囲に収める
    private void ClampCursor()
    {
        int count = int(boxItems_.length());
        if (count <= 0)
        {
            cursorIndex_ = 0;
        }
        else if (cursorIndex_ >= count)
        {
            cursorIndex_ = count - 1;
        }
    }

    // スロット名を取得（デバッグ用）
    private string GetSlotName(EquipSlot slot) const
    {
        if (slot == EquipSlot::X) { return "X"; }
        if (slot == EquipSlot::Y) { return "Y"; }
        if (slot == EquipSlot::B) { return "B"; }
        return "?";
    }

    // ボックスの状態をログ出力する（デバッグ用）
    private void LogBoxStatus()
    {
        Log("=== 所持ボックス ===");
        if (boxItems_.length() == 0)
        {
            Log("  (所持品なし)");
        }
        else
        {
            for (int i = 0; i < int(boxItems_.length()); i++)
            {
                string prefix = (i == cursorIndex_) ? "> " : "  ";
                string suffix = (boxItems_[i].category == ItemCategory::Consumable)
                    ? (" x" + boxItems_[i].count) : "";
                Log(prefix + boxItems_[i].displayName + suffix);
            }
        }

        string xName = (GetEquippedItem(EquipSlot::X) !is null) ? GetEquippedItem(EquipSlot::X).displayName : "なし";
        string yName = (GetEquippedItem(EquipSlot::Y) !is null) ? GetEquippedItem(EquipSlot::Y).displayName : "なし";
        string bName = (GetEquippedItem(EquipSlot::B) !is null) ? GetEquippedItem(EquipSlot::B).displayName : "なし";
        Log("装備中 [X: " + xName + "] [Y: " + yName + "] [B: " + bName + "]");
    }
}