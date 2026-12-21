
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

        // 動作確認用の初期アイテム（不要になったら削除・外部取得に差し替え）
        AddItem("Sword",  "剣",     ItemCategory::Weapon,     1);
        AddItem("Bomb",   "爆弾",   ItemCategory::Weapon,     1);
        AddItem("Gun",    "銃",     ItemCategory::Weapon,     1);
        AddItem("Potion", "回復薬", ItemCategory::Consumable, 3);
    }

    // ==========================================
    // アイテムの追加・消費
    // ==========================================

    // アイテムの追加（重複する場合は個数を加算、武器は重複加算せず1つ所持のまま）
    void AddItem(const string &in id, const string &in displayName, ItemCategory category, int amount = 1)
    {
        // 追加する個数が0以下の場合は何もしない
        if (amount <= 0) { return; }

        // すでに同じIDのアイテムが存在するか検索
        ItemData@ existing = FindItemById(id);

        // すでに同じIDのアイテムが存在する場合は個数を加算（武器は重複加算せず1つ所持のまま）
        if (existing !is null)
        {
            // 武器は重複加算せず1つ所持のまま、消費アイテムは個数を増やす
            if (category == ItemCategory::Consumable)
            {
                existing.count += amount;
            }

            return;
        }

        // 新しいアイテムを追加
        ItemData@ newItem = ItemData(id, displayName, category, amount);
        boxItems_.insertLast(@newItem);
    }

    // アイテムの消費（戻り値: 成功したかどうか）
    bool ConsumeItem(const string &in id, int amount = 1)
    {
        for (int i = 0; i < int(boxItems_.length()); i++)
        {
            if (boxItems_[i].id == id)
            {
                // 消費アイテムでない場合は消費できない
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



    // ==========================================
    // 所持ボックスの開閉・選択操作
    // ==========================================

    // 所持ボックスが開いているかどうか
    bool IsBoxOpen() const { return isBoxOpen_; }

    // 所持ボックスを開く・閉じる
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

    // 所持ボックスを開閉する
    void ToggleBox()
    {
        if (isBoxOpen_) { CloseBox(); }
        else { OpenBox(); }
    }

    // カーソルを移動（delta: +1で下、-1で上）
    void MoveCursor(int delta)
    {
        // 所持ボックス内のアイテム数を取得
        int count = int(boxItems_.length());
        if (count <= 0) { return; }

        // カーソル位置を循環させる
        cursorIndex_ = (cursorIndex_ + delta) % count;
        if (cursorIndex_ < 0) { cursorIndex_ += count; }

        // 選択中のアイテムをログ出力
        LogBoxStatus();
    }

    // 選択中のアイテムを指定スロット（X / Y / B）に装備する
    void EquipSelectedToSlot(EquipSlot slot)
    {
        // 選択中のアイテムが存在するかチェック
        int count = int(boxItems_.length());
        if (count <= 0 || cursorIndex_ < 0 || cursorIndex_ >= count) { return; }

        // 選択中のアイテムを指定スロットに装備する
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

        // 指定スロットに装備する
        equippedIds_[slotIdx] = targetId;

        // 装備したアイテムをログ出力
        Log(GetSlotName(slot) + " スロットに [" + boxItems_[cursorIndex_].displayName + "] を装備しました");
        LogBoxStatus();
    }



    // ==========================================
    // 取得・UI連携用ゲッター
    // ==========================================

    // 所持ボックス内のアイテム数を取得
    int GetBoxItemCount() const { return int(boxItems_.length()); }

    // 装備スロットの数を取得
    int GetCursorIndex() const { return cursorIndex_; }

    // 選択中のアイテムデータを取得（存在しなければ null）
    ItemData@ GetBoxItem(int index)
    {
        if (index < 0 || index >= int(boxItems_.length())) { return null; }
        return boxItems_[index];
    }

    // 装備スロットから装備中のアイテムIDを取得（存在しなければ空文字列）
    string GetEquippedId(EquipSlot slot) const
    {
        int idx = int(slot);
        if (idx < 0 || idx >= int(EquipSlot::Count)) { return ""; }
        return equippedIds_[idx];
    }

    // 装備スロットから装備中のアイテムデータを取得（存在しなければ null）
    ItemData@ GetEquippedItem(EquipSlot slot)
    {
        string id = GetEquippedId(slot);
        if (id == "") { return null; }
        return FindItemById(id);
    }

    // アイテムIDから所持ボックス内のアイテムデータを取得（存在しなければ null）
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

    // 装備スロットから指定IDを外す（装備解除）
    private void UnequipById(const string &in id)
    {
        for (int i = 0; i < int(EquipSlot::Count); i++)
        {
            // 指定IDと一致する装備スロットを解除
            if (equippedIds_[i] == id) 
            { 
                equippedIds_[i] = ""; 
            }
        }
    }

    // カーソル位置をボックス内に収める
    private void ClampCursor()
    {
        int count = int(boxItems_.length());

        // カーソル位置を循環させる
        if (count <= 0) 
        {
            cursorIndex_ = 0;
        }
        else if (cursorIndex_ >= count)
        { 
            cursorIndex_ = count - 1; 
        }
    }

    // 装備スロットの名前を取得
    private string GetSlotName(EquipSlot slot) const
    {
        if (slot == EquipSlot::X) { return "X"; }
        if (slot == EquipSlot::Y) { return "Y"; }
        if (slot == EquipSlot::B) { return "B"; }
        return "?";
    }

    // UI実装前の確認用ログ出力
    private void LogBoxStatus()
    {
        Log("=== 所持ボックス ===");
        for (int i = 0; i < int(boxItems_.length()); i++)
        {
            string prefix = (i == cursorIndex_) ? "> " : "  ";
            string suffix = (boxItems_[i].category == ItemCategory::Consumable)
                ? (" x" + boxItems_[i].count) : "";
            Log(prefix + boxItems_[i].displayName + suffix);
        }

        string xName = (GetEquippedItem(EquipSlot::X) !is null) ? GetEquippedItem(EquipSlot::X).displayName : "なし";
        string yName = (GetEquippedItem(EquipSlot::Y) !is null) ? GetEquippedItem(EquipSlot::Y).displayName : "なし";
        string bName = (GetEquippedItem(EquipSlot::B) !is null) ? GetEquippedItem(EquipSlot::B).displayName : "なし";
        Log("装備中 [X: " + xName + "] [Y: " + yName + "] [B: " + bName + "]");
    }
}
