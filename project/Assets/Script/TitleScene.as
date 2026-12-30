enum TitlePhase
{
    Title = 0,
    Select,
    SaveSelect
}

enum SelectMenu
{
    NewGame = 0,
    Continue,
    Exit,
    Count
}

class TitleScene
{
    // =========================================================
    // インスペクタ設定用 Entity（未設定でも動作します）
    // =========================================================

    // タイトルフェーズ用UI
    Entity titleLogo_;
    Entity pressStartUI_;

    // セレクトフェーズ用UI（ニューゲーム / 続きから / ゲームを閉じる）
    Entity menuNewGame_;
    Entity menuContinue_;
    Entity menuExit_;
    Entity menuCursor_;

    // セーブデータ選択フェーズ用UI（3スロット想定）
    Entity savePanel_;
    Entity saveSlot0_;
    Entity saveSlot1_;
    Entity saveSlot2_;
    Entity saveCursor_;

    // =========================================================
    // 調整パラメータ
    // =========================================================

    // 遷移先のシーン名
    string gameSceneName_ = "GameScene";

    // セーブデータの保存先プレフィックス（slot_0, slot_1, slot_2）
    string savePathPrefix_ = "SaveData/slot_";

    // 選択中 / 非選択中 / 空スロットのアルファ値
    float selectedAlpha_ = 1.0f;
    float unselectedAlpha_ = 0.45f;
    float emptySlotAlpha_ = 0.2f;

    // 「Press Space」の点滅速度
    float blinkSpeed_ = 1.5f;

    // スティック入力のしきい値
    float stickThreshold_ = 0.5f;

    // スプライト未実装時用のログ表示フラグ
    bool enableDebugLog_ = true;

    // =========================================================
    // 内部状態
    // =========================================================
    private TitlePhase phase_ = TitlePhase::Title;
    private int selectIndex_ = SelectMenu::NewGame;
    private int saveSlotIndex_ = 0;
    private int kSaveSlotCount = 3;

    private array<bool> hasSaveData_;
    private float blinkTimer_ = 0.0f;
    private bool prevStickUp_ = false;
    private bool prevStickDown_ = false;

    // コンストラクタ
    TitleScene()
    {
        hasSaveData_.resize(kSaveSlotCount);
    }

    // 初期化
    void Initialize()
    {
        phase_ = TitlePhase::Title;
        selectIndex_ = SelectMenu::NewGame;
        saveSlotIndex_ = 0;
        blinkTimer_ = 0.0f;

        RefreshSaveSlots();
        UpdateUI();
    }

    // 更新処理
    void Update()
    {
        // シーン遷移中は入力を受け付けない
        if (Scene::IsTransitioning())
        {
            return;
        }

        // スティックのトリガー判定用に前フレーム状態を更新
        bool stickUpNow = false;
        bool stickDownNow = false;
        if (Input::IsGamepadEnable(0))
        {
            Vector2 stick = Input::GetGamepadLeftStick(0);
            stickUpNow = (stick.y > stickThreshold_);
            stickDownNow = (stick.y < -stickThreshold_);
        }

        bool upTriggered = IsUpTriggered(stickUpNow);
        bool downTriggered = IsDownTriggered(stickDownNow);

        prevStickUp_ = stickUpNow;
        prevStickDown_ = stickDownNow;

        // フェーズごとの更新
        switch (phase_)
        {
            case TitlePhase::Title:
                UpdateTitlePhase();
                break;

            case TitlePhase::Select:
                UpdateSelectPhase(upTriggered, downTriggered);
                break;

            case TitlePhase::SaveSelect:
                UpdateSaveSelectPhase(upTriggered, downTriggered);
                break;
        }
    }

    // =========================================================
    // 各フェーズの更新
    // =========================================================

    // タイトルフェーズ：Spaceキー or Aボタンでセレクトフェーズへ
    private void UpdateTitlePhase()
    {
        // Press Start の点滅演出（三角波で0.25〜1.0を往復）
        blinkTimer_ += GetUnscaledDeltaTime() * blinkSpeed_;
        if (blinkTimer_ >= 2.0f) { blinkTimer_ -= 2.0f; }
        float wave = (blinkTimer_ <= 1.0f) ? blinkTimer_ : (2.0f - blinkTimer_);
        SetAlphaSafe(pressStartUI_, 0.25f + wave * 0.75f);

        if (IsTitleAdvanceTriggered())
        {
            ChangePhase(TitlePhase::Select);
        }
    }

    // セレクトフェーズ：ニューゲーム / 続きから / ゲームを閉じる
    private void UpdateSelectPhase(bool upTriggered, bool downTriggered)
    {
        if (upTriggered)
        {
            selectIndex_ = (selectIndex_ - 1 + SelectMenu::Count) % SelectMenu::Count;
            UpdateUI();
        }
        else if (downTriggered)
        {
            selectIndex_ = (selectIndex_ + 1) % SelectMenu::Count;
            UpdateUI();
        }

        if (IsConfirmTriggered())
        {
            ExecuteSelectMenu();
            return;
        }

        // タイトルフェーズへ戻る
        if (IsCancelTriggered())
        {
            ChangePhase(TitlePhase::Title);
        }
    }

    // セーブデータ選択フェーズ：スロットを選んでゲームシーンへ
    private void UpdateSaveSelectPhase(bool upTriggered, bool downTriggered)
    {
        if (upTriggered)
        {
            saveSlotIndex_ = (saveSlotIndex_ - 1 + kSaveSlotCount) % kSaveSlotCount;
            UpdateUI();
        }
        else if (downTriggered)
        {
            saveSlotIndex_ = (saveSlotIndex_ + 1) % kSaveSlotCount;
            UpdateUI();
        }

        if (IsConfirmTriggered())
        {
            LoadSlotAndStartGame(saveSlotIndex_);
            return;
        }

        // セレクトフェーズへ戻る
        if (IsCancelTriggered())
        {
            ChangePhase(TitlePhase::Select);
        }
    }

    // =========================================================
    // 選択実行処理
    // =========================================================

    // セレクトメニューの選択肢に応じた処理を実行
    private void ExecuteSelectMenu()
    {
        if (selectIndex_ == SelectMenu::NewGame)
        {
            // ニューゲーム：セーブデータを初期化してそのままGameSceneへ
            SaveData::Clear();
            SaveData::SetBool("/meta/isNewGame", true);
            SaveData::SetInt("/meta/slotIndex", -1);

            Log("TitleScene: ニューゲームを開始します");
            Scene::Load(gameSceneName_);
        }
        else if (selectIndex_ == SelectMenu::Continue)
        {
            // 続きから：セーブデータ一覧を更新して選択画面へ
            RefreshSaveSlots();
            saveSlotIndex_ = FindFirstValidSlot();
            ChangePhase(TitlePhase::SaveSelect);
        }
        else if (selectIndex_ == SelectMenu::Exit)
        {
            // ゲームを閉じる
            Log("TitleScene: ゲームを終了します");
            QuitGame();
        }
    }

    // スロットを指定してセーブデータを読み込み、ゲームシーンへ遷移
    private void LoadSlotAndStartGame(int slotIndex)
    {
        if (slotIndex < 0 || slotIndex >= kSaveSlotCount) { return; }

        if (!hasSaveData_[slotIndex])
        {
            Log("TitleScene: スロット " + slotIndex + " にはセーブデータがありません");
            return;
        }

        string path = GetSaveSlotPath(slotIndex);
        if (SaveData::Load(path))
        {
            SaveData::SetBool("/meta/isNewGame", false);
            SaveData::SetInt("/meta/slotIndex", slotIndex);

            Log("TitleScene: セーブデータ読込成功 -> " + path);
            Scene::Load(gameSceneName_);
        }
        else
        {
            Log("TitleScene: セーブデータの読み込みに失敗しました -> " + path);
        }
    }

    // =========================================================
    // フェーズ・UI制御
    // =========================================================

    // フェーズを変更してUIを更新
    private void ChangePhase(TitlePhase nextPhase)
    {
        phase_ = nextPhase;
        UpdateUI();
    }

    // UIの有効化/無効化とアルファ値を更新
    private void UpdateUI()
    {
        bool isTitle = (phase_ == TitlePhase::Title);
        bool isSelect = (phase_ == TitlePhase::Select);
        bool isSaveSelect = (phase_ == TitlePhase::SaveSelect);

        // タイトルフェーズUI
        SetEnabledSafe(titleLogo_, isTitle || isSelect);
        SetEnabledSafe(pressStartUI_, isTitle);

        // セレクトフェーズUI
        SetEnabledSafe(menuNewGame_, isSelect);
        SetEnabledSafe(menuContinue_, isSelect);
        SetEnabledSafe(menuExit_, isSelect);
        SetEnabledSafe(menuCursor_, isSelect);

        if (isSelect)
        {
            SetAlphaSafe(menuNewGame_, (selectIndex_ == SelectMenu::NewGame) ? selectedAlpha_ : unselectedAlpha_);
            SetAlphaSafe(menuContinue_, (selectIndex_ == SelectMenu::Continue) ? selectedAlpha_ : unselectedAlpha_);
            SetAlphaSafe(menuExit_, (selectIndex_ == SelectMenu::Exit) ? selectedAlpha_ : unselectedAlpha_);

            Entity targetMenu = GetSelectMenuEntity(selectIndex_);
            MoveCursorToTarget(menuCursor_, targetMenu);
        }

        // セーブデータ選択フェーズUI
        SetEnabledSafe(savePanel_, isSaveSelect);
        SetEnabledSafe(saveSlot0_, isSaveSelect);
        SetEnabledSafe(saveSlot1_, isSaveSelect);
        SetEnabledSafe(saveSlot2_, isSaveSelect);
        SetEnabledSafe(saveCursor_, isSaveSelect);

        if (isSaveSelect)
        {
            for (int i = 0; i < kSaveSlotCount; i++)
            {
                Entity slotEntity = GetSaveSlotEntity(i);
                float alpha = emptySlotAlpha_;
                if (i == saveSlotIndex_)
                {
                    alpha = hasSaveData_[i] ? selectedAlpha_ : unselectedAlpha_;
                }
                else if (hasSaveData_[i])
                {
                    alpha = unselectedAlpha_;
                }
                SetAlphaSafe(slotEntity, alpha);
            }

            Entity targetSlot = GetSaveSlotEntity(saveSlotIndex_);
            MoveCursorToTarget(saveCursor_, targetSlot);
        }

        // スプライト未実装時のログ表示
        if (enableDebugLog_)
        {
            LogCurrentState();
        }
    }

    // 現在のフェーズ・選択状態をログに出力
    private void LogCurrentState()
    {
        Log("========================================");

        if (phase_ == TitlePhase::Title)
        {
            Log("[ TITLE ]");
            Log("  Press SPACE / Gamepad A to Start");
        }
        else if (phase_ == TitlePhase::Select)
        {
            Log("[ SELECT MENU ]");
            Log(((selectIndex_ == SelectMenu::NewGame)  ? "  > " : "    ") + "New Game");
            Log(((selectIndex_ == SelectMenu::Continue) ? "  > " : "    ") + "Continue");
            Log(((selectIndex_ == SelectMenu::Exit)     ? "  > " : "    ") + "Exit");
            Log("  (W/S・上下: 選択 | Space/Enter/A: 決定 | Esc/B: 戻る)");
        }
        else if (phase_ == TitlePhase::SaveSelect)
        {
            Log("[ SAVE DATA SELECT ]");
            for (int i = 0; i < kSaveSlotCount; i++)
            {
                string cursor = (i == saveSlotIndex_) ? "  > " : "    ";
                string status = hasSaveData_[i] ? "[データあり]" : "[空き]";
                Log(cursor + "Slot " + i + " : " + status);
            }
            Log("  (W/S・上下: 選択 | Space/Enter/A: 読込 | Esc/B: 戻る)");
        }

        Log("========================================");
    }

    // =========================================================
    // セーブデータ補助
    // =========================================================

    // セーブスロットのパスを取得
    private string GetSaveSlotPath(int slotIndex)
    {
        return savePathPrefix_ + slotIndex;
    }

    // セーブデータの有無を確認して hasSaveData_ を更新
    private void RefreshSaveSlots()
    {
        for (int i = 0; i < kSaveSlotCount; i++)
        {
            hasSaveData_[i] = SaveData::Load(GetSaveSlotPath(i));
        }
        // 確認用に読み込んだ一時データをクリアしておく
        SaveData::Clear();
    }

    // 最初に見つかった有効なセーブスロットのインデックスを返す（無効な場合は0を返す）
    private int FindFirstValidSlot()
    {
        for (int i = 0; i < kSaveSlotCount; i++)
        {
            if (hasSaveData_[i]) { return i; }
        }
        return 0;
    }

    // =========================================================
    // 入力判定
    // =========================================================

    // タイトルフェーズ進行のトリガー判定（キーボード or ゲームパッドAボタン）
    private bool IsTitleAdvanceTriggered()
    {
        if (Input::GetKeyTrigger(uint8(Key::Space))) { return true; }
        if (Input::IsGamepadEnable(0) && Input::GetGamepadButtonTrigger(uint(GamepadButton::A), 0)) { return true; }
        return false;
    }

    // 決定入力のトリガー判定（キーボード or ゲームパッドAボタン）
    private bool IsConfirmTriggered()
    {
        if (Input::GetKeyTrigger(uint8(Key::Space))) { return true; }
        if (Input::GetKeyTrigger(uint8(Key::Enter))) { return true; }
        if (Input::IsGamepadEnable(0) && Input::GetGamepadButtonTrigger(uint(GamepadButton::A), 0)) { return true; }
        return false;
    }

    // キャンセル入力のトリガー判定（キーボード or ゲームパッドBボタン）
    private bool IsCancelTriggered()
    {
        if (Input::GetKeyTrigger(uint8(Key::Escape))) { return true; }
        if (Input::IsGamepadEnable(0) && Input::GetGamepadButtonTrigger(uint(GamepadButton::B), 0)) { return true; }
        return false;
    }

    // 上方向入力のトリガー判定（キーボード or ゲームパッドスティック）
    private bool IsUpTriggered(bool stickUpNow)
    {
        if (Input::GetKeyTrigger(uint8(Key::Up))) { return true; }
        if (Input::GetKeyTrigger(uint8(Key::W))) { return true; }
        if (Input::IsGamepadEnable(0) && Input::GetGamepadButtonTrigger(uint(GamepadButton::DPadUp), 0)) { return true; }
        if (stickUpNow && !prevStickUp_) { return true; }
        return false;
    }

    // 下方向入力のトリガー判定（キーボード or ゲームパッドスティック）
    private bool IsDownTriggered(bool stickDownNow)
    {
        if (Input::GetKeyTrigger(uint8(Key::Down))) { return true; }
        if (Input::GetKeyTrigger(uint8(Key::S))) { return true; }
        if (Input::IsGamepadEnable(0) && Input::GetGamepadButtonTrigger(uint(GamepadButton::DPadDown), 0)) { return true; }
        if (stickDownNow && !prevStickDown_) { return true; }
        return false;
    }

    // =========================================================
    // UIヘルパー
    // =========================================================

    // セレクトメニューのEntityを取得（ニューゲーム / 続きから / ゲームを閉じる）
    private Entity GetSelectMenuEntity(int index)
    {
        if (index == SelectMenu::NewGame) { return menuNewGame_; }
        if (index == SelectMenu::Continue) { return menuContinue_; }
        if (index == SelectMenu::Exit) { return menuExit_; }
        return Entity();
    }

    // セーブスロットのEntityを取得（0〜2）
    private Entity GetSaveSlotEntity(int index)
    {
        if (index == 0) { return saveSlot0_; }
        if (index == 1) { return saveSlot1_; }
        if (index == 2) { return saveSlot2_; }
        return Entity();
    }

    // 有効なEntityに対してのみ有効化/無効化を行う（Entityが無効な場合は無視）
    private void SetEnabledSafe(Entity target, bool enabled)
    {
        if (target == Entity()) { return; }
        Sprite::SetEnabled(target, enabled);
    }

    // アルファ値を安全に設定（Entityが無効な場合は無視）
    private void SetAlphaSafe(Entity target, float alpha)
    {
        if (target == Entity()) { return; }
        Sprite::SetAlpha(target, alpha);
    }

    // カーソルをターゲットUIのY座標に移動
    private void MoveCursorToTarget(Entity cursor, Entity target)
    {
        if (cursor == Entity() || target == Entity()) { return; }
        Transform2DComponent cursorTf = GetTransform2DComponent(cursor);
        Transform2DComponent targetTf = GetTransform2DComponent(target);
        cursorTf.position.y = targetTf.position.y;
        SetTransform2DComponent(cursor, cursorTf);
    }
}