#include "ECSEditor.hpp"
#include "Engine.hpp"

/// @brief 初期化
void Detail::ECSEditor::Initialize(const EngineConfig& config)
{
	// エンジンのインスタンスを取得
	auto engine = Engine::GetInstance();
	assert(engine != nullptr);

	// ECSレジストリを取得
	registry_ = engine->GetRegistryECS();
	assert(registry_ != nullptr);

	// 選択中のエンティティを初期化
	selectedEntity_ = kNullEntity;

	// アセットウィンドウの生成
	assetsWindow_ = std::make_unique<AssetsWindow>();


    // ビヘイビアツリーエディタとビューアを生成
    if (config.enableBehaviorTree)
    {
        behaviorTreeEditor_ = std::make_unique<BehaviorTreeEditor>();
        behaviorTreeViewer_ = std::make_unique<BehaviorTreeViewer>();
        assetsWindow_->SetBehaviorTreeEditor(behaviorTreeEditor_.get());
    }

    // コンボツリーエディタを生成
    if (config.enableComboTree)
    {
        comboTreeEditor_ = std::make_unique<ComboTreeEditor>();
        assetsWindow_->SetComboTreeEditor(comboTreeEditor_.get());
    }
}

/// @brief 更新
void Detail::ECSEditor::Update(SceneManager* sceneManager)
{
    // シーンマネージャーがnullptrの場合は何もせずに終了
    if (sceneManager == nullptr) return;


	// エンジンのインスタンスを取得
    registry_ = Engine::GetInstance()->GetRegistryECS();

#ifdef DEVELOPMENT

	// 変更されたスクリプトをリロードする
    Engine::GetInstance()->GetScriptSystem()->GetScriptManager()->ReloadModifiedScripts();

	// UIウィンドウの描画
    DrawPlayControls(sceneManager);
	DrawHierarchy();
	DrawInspector();
	DrawAssetsWindow();

    // エディタの描画
    if (behaviorTreeEditor_) behaviorTreeEditor_->DrawUI();
    if (behaviorTreeViewer_) behaviorTreeViewer_->DrawUI();
    if (comboTreeEditor_)    comboTreeEditor_->DrawUI();

#endif
}

/// @brief アセットウィンドウの描画
void Detail::ECSEditor::DrawAssetsWindow()
{
    auto engine = Engine::GetInstance();
    auto renderContext = engine->GetRenderContext();
    auto textureStore = renderContext->GetTextureStore();
    auto modelStore = renderContext->GetModelStore();
    auto  audioStore = engine->GetAudioSystem()->GetAudioStore();
	auto scriptManager = engine->GetScriptSystem()->GetScriptManager();

    // 統合されたAssetsWindowを描画
    assetsWindow_->DrawUI(renderContext, textureStore, modelStore, audioStore, scriptManager);
}

/// @brief プレイコントロールの描画
void Detail::ECSEditor::DrawPlayControls(SceneManager* sceneManager)
{
    auto engine = Engine::GetInstance();
    PlayState currentState = engine->GetPlayState();

    // ツールバー風にするため、タイトルバーやスクロールバーなどの装飾を消す
    ImGuiWindowFlags windowFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoScrollbar;

    // 再生中はツールバー全体の背景色を少し暗くする
    if (currentState == PlayState::Playing)
    {
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.15f, 0.15f, 0.15f, 1.0f));
    }

    ImGui::Begin("Play Controls", nullptr, windowFlags);

    // ボタンの固定サイズ（ここで指定したサイズ以上に大きくならないようにする）
    float buttonWidth = 60.0f;
    float buttonHeight = 24.0f;

    // 現在のカーソル位置（左端）を取得
    float cursorPosX = ImGui::GetCursorPosX();

    // 描画可能な領域の幅を取得
    float availWidth = ImGui::GetContentRegionAvail().x;

    // 中央揃えのためのX座標を計算してカーソルを移動
    ImGui::SetCursorPosX(cursorPosX + (availWidth - buttonWidth) * 0.5f);

    if (currentState == PlayState::Editor)
    {
        // エラー等で再生が中断され、エディタモードに戻されたがバックアップが残っている場合の復旧処理
        if (backupRegistry_)
        {
            engine->QueueRestoreRegistry(std::move(backupRegistry_));
            backupRegistry_ = nullptr;
            selectedEntity_ = kNullEntity;

            // カメラを復元
            if (auto cameraSystem = engine->GetCameraSystem())
            {
                cameraSystem->SetCurrentCamera(backupCameraEntity_);
            }
        }

        // 編集モード：Playボタン（例えば少し緑がかった色にする）
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.2f, 0.6f, 0.2f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.3f, 0.7f, 0.3f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.15f, 0.5f, 0.15f, 1.0f));

        if (ImGui::Button("実行", ImVec2(buttonWidth, buttonHeight)))
        {
            // 現在の編集状態をバックアップ
            backupRegistry_ = registry_->Clone();

            // 現在のカメラをバックアップ
            if (auto cameraSystem = engine->GetCameraSystem())
            {
                backupCameraEntity_ = cameraSystem->GetCurrentCamera();
            }

            // 再生モードへ移行
            engine->SetPlayState(PlayState::Playing);
        }

        ImGui::PopStyleColor(3);
    }
    else if (currentState == PlayState::Playing)
    {
        // 再生モード：停止ボタン（赤や目立つ色にして停止を促す）
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.8f, 0.2f, 0.2f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.9f, 0.3f, 0.3f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.7f, 0.1f, 0.1f, 1.0f));

        if (ImGui::Button("停止", ImVec2(buttonWidth, buttonHeight)))
        {
            // エディタモードへ戻す
            engine->SetPlayState(PlayState::Editor);

            if (backupRegistry_)
            {
                // 安全な差し替えを予約する
                engine->QueueRestoreRegistry(std::move(backupRegistry_));
                backupRegistry_ = nullptr;

                // 選択状態をリセット
                selectedEntity_ = kNullEntity;

                // カメラを復元
                if (auto cameraSystem = engine->GetCameraSystem())
                {
                    cameraSystem->SetCurrentCamera(backupCameraEntity_);
                }
            }
        }

        ImGui::PopStyleColor(3);
    }



    ImGui::SameLine();

    if (!engine->IsPlaying())
    {
        // 保存ボタン
        if (ImGui::Button("保存", ImVec2(80.0f, buttonHeight)))
        {
            if (sceneManager && !sceneManager->GetCurrentSceneName().empty())
            {
                if (sceneManager->SaveCurrentScene())
                {
                    engine->Log(LogLevel::Info, "シーンを保存しました : " + sceneManager->GetCurrentSceneName());
                }
                else
                {
                    engine->Log(LogLevel::Error, "シーンの保存に失敗しました : " + sceneManager->GetCurrentSceneName());
                }
            }
            else
            {
                engine->Log(LogLevel::Warning, "保存するシーンが選択されていません。");
            }
        }
    }


    // カメラ選択コンボボックス
    if (auto cameraSystem = engine->GetCameraSystem())
    {
        ImGui::SameLine();
        ImGui::Spacing();
        ImGui::SameLine();

        Entity currentCam = cameraSystem->GetCurrentCamera();
        std::string previewLabel = (currentCam != kNullEntity && registry_->HasComponent<CameraComponent>(currentCam)) ? GetEntityDisplayName(currentCam) : "なし (None)";

        ImGui::Text("カメラ:");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(220.0f);

        if (ImGui::BeginCombo("##ActiveCamera", previewLabel.c_str()))
        {
            // 「なし」の選択肢
            bool isNoneSelected = (currentCam == kNullEntity);
            if (ImGui::Selectable("なし (None)", isNoneSelected))
            {
                cameraSystem->SetCurrentCamera(kNullEntity);
            }
            if (isNoneSelected) ImGui::SetItemDefaultFocus();

            // CameraComponent を持つ全エンティティを列挙
            const auto& cameraEntities = registry_->GetComponentArray<CameraComponent>()->GetEntities();
            for (Entity camEntity : cameraEntities)
            {
                bool isSelected = (currentCam == camEntity);
                std::string label = GetEntityDisplayName(camEntity) + "##cam_" + std::to_string(camEntity);

                if (ImGui::Selectable(label.c_str(), isSelected))
                {
                    cameraSystem->SetCurrentCamera(camEntity);
                }

                if (isSelected) ImGui::SetItemDefaultFocus();
            }

            ImGui::EndCombo();
        }
    }



    ImGui::End();

    // Pushした背景色のPop
    if (currentState == PlayState::Playing)
    {
        ImGui::PopStyleColor();
    }
}

/// @brief エンティティにモデルをアタッチする
/// @param entity 
void Detail::ECSEditor::DetachModelFromEntity(Entity entity)
{
    auto engine = Engine::GetInstance();
    if (!engine || entity == kNullEntity) return;

    if (auto renderSystem = engine->GetRenderSystem())
    {
        renderSystem->DetachModelFromEntity(entity);
    }
}

/// @brief エンティティにスクリプトを割り当てる
/// @param entity 
/// @param scriptHandle 
void Detail::ECSEditor::AssignScriptToEntity(Entity entity, ScriptHandle scriptHandle)
{
    auto engine = Engine::GetInstance();
    if (!engine || !scriptHandle.IsValid()) return;

    auto scriptManager = engine->GetScriptSystem()->GetScriptManager();
    if (!scriptManager) return;

    // ScriptComponent が無ければ追加
    if (!registry_->HasComponent<ScriptComponent>(entity))
    {
        registry_->AddComponent<ScriptComponent>(entity, ScriptComponent{});
    }

    // ScriptComponent を取得して更新
    if (auto script = registry_->GetComponent<ScriptComponent>(entity))
    {
        script->handle = scriptHandle;
        script->filePath = scriptManager->GetFilePath(scriptHandle);
        script->moduleName = scriptManager->GetModuleName(scriptHandle);
        script->className = scriptManager->GetScriptClass(scriptHandle);
    }
}

/// @brief エンティティにモデルを割り当てる
/// @param entity 
/// @param modelHandle 
void Detail::ECSEditor::AssignModelToEntity(Entity entity, ModelHandle modelHandle)
{
    auto engine = Engine::GetInstance();
    if (!engine || entity == kNullEntity || !modelHandle.IsValid()) return;

    auto renderContext = engine->GetRenderContext();
    if (!renderContext || !renderContext->EnsureModelLoaded(modelHandle)) return;

    if (auto renderSystem = engine->GetRenderSystem())
    {
        renderSystem->AttachModelToEntity(entity, modelHandle);
    }
}

/// @brief エンティティからスプライト関連コンポーネントを一括削除する
/// @param entity 
void Detail::ECSEditor::DetachSpriteFromEntity(Entity entity)
{
    auto engine = Engine::GetInstance();
    if (!engine || entity == kNullEntity) return;

    // SpriteComponent, SpriteRendererComponent, SpriteAnimationComponent を削除
    if (auto renderContext = engine->GetRenderContext())
    {
        if (auto screenRenderSystem = renderContext->GetScreenRenderSystem())
        {
            screenRenderSystem->DetachTexturesFromEntity(entity);
        }
    }
}

/// @brief エンティティにスプライト（テクスチャ）を割り当てる
/// @param entity 
/// @param textureHandle 
void Detail::ECSEditor::AssignSpriteToEntity(Entity entity, TextureHandle textureHandle)
{
    auto engine = Engine::GetInstance();
    if (!engine || entity == kNullEntity || !textureHandle.IsValid()) return;

    auto renderContext = engine->GetRenderContext();
    if (!renderContext) return;

    // Texture2D のみスプライトとして割り当てる（Cubemap を弾く）
    if (auto textureStore = renderContext->GetTextureStore())
    {
        if (textureStore->GetType(textureHandle) != TextureType::Texture2D) return;
    }

    // SpriteComponent, SpriteRendererComponent を追加または更新
    if (auto screenRenderSystem = renderContext->GetScreenRenderSystem())
    {
        screenRenderSystem->AttachTextureToEntity(entity, textureHandle);
    }
}

/// @brief ヒエラルキー用の表示ラベルを生成する
/// @param entity 
/// @return 
std::string Detail::ECSEditor::GetEntityDisplayName(Entity entity) const
{
    std::string label = "Entity " + std::to_string(entity);

    if (auto tagComp = registry_->GetComponent<TagComponent>(entity))
    {
        if (!tagComp->tag.empty())
        {
            label = tagComp->tag + " (Entity " + std::to_string(entity) + ")";
        }
    }

    // プレハブ／インスタンスの識別を先頭に付与
    if (registry_->HasComponent<PrefabRenderComponent>(entity))
        label += " [Prefab]";
    else if (registry_->HasComponent<PrefabRenderInstanceComponent>(entity))
        label += " [Instance]";

    if (registry_->HasComponent<CameraComponent>(entity))
        label += " [Camera]";
    else if (registry_->HasComponent<SkyboxComponent>(entity))
        label += " [Skybox]";
    else if (registry_->HasComponent<DirectionalLightComponent>(entity))
        label += " [DirLight]";
    else if (registry_->HasComponent<PointLightComponent>(entity))
        label += " [PointLight]";
    else if (registry_->HasComponent<SpotLightComponent>(entity))
        label += " [SpotLight]";
    else if (registry_->HasComponent<ModelComponent>(entity))
        label += " [Model]";
    else if (registry_->HasComponent<SpriteComponent>(entity))
        label += " [Sprite]";

    if (auto script = registry_->GetComponent<ScriptComponent>(entity))
    {
        if (!script->className.empty())
        {
            label += " (" + script->className + ")";
        }
    }

    return label;
}



/// @brief カテゴリごとのアクセントカラーを取得
/// @param category 
/// @return 
ImVec4 Detail::ECSEditor::GetCategoryAccentColor(ComponentCategory category)
{
    switch (category)
    {
    case ComponentCategory::Core:      return ImVec4(0.55f, 0.58f, 0.65f, 1.0f);
    case ComponentCategory::Transform: return ImVec4(0.28f, 0.68f, 0.90f, 1.0f); // 水色
    case ComponentCategory::Physics:   return ImVec4(0.35f, 0.80f, 0.45f, 1.0f); // 緑
    case ComponentCategory::Rendering: return ImVec4(0.88f, 0.62f, 0.25f, 1.0f); // オレンジ
    case ComponentCategory::Logic:     return ImVec4(0.72f, 0.45f, 0.90f, 1.0f); // 紫
    case ComponentCategory::Effect:    return ImVec4(0.90f, 0.42f, 0.55f, 1.0f); // ピンク
    case ComponentCategory::Hierarchy: return ImVec4(0.50f, 0.55f, 0.55f, 1.0f); // グレー
    case ComponentCategory::Audio:     return ImVec4(0.90f, 0.75f, 0.30f, 1.0f); // 黄色
    case ComponentCategory::Input:     return ImVec4(0.40f, 0.75f, 0.90f, 1.0f); // 水
    default:                           return ImVec4(0.50f, 0.50f, 0.50f, 1.0f);
    }
}

/// @brief 検索フィルタに一致するか判定（大文字小文字を無視）
/// @param label 
/// @return 
bool Detail::ECSEditor::MatchesInspectorFilter(const char* label) const
{
    if (inspectorFilter_[0] == '\0') return true;

    std::string target(label);
    std::string filter(inspectorFilter_);
    auto toLower = [](unsigned char c) { return static_cast<char>(std::tolower(c)); };
    std::transform(target.begin(), target.end(), target.begin(), toLower);
    std::transform(filter.begin(), filter.end(), filter.begin(), toLower);
    return target.find(filter) != std::string::npos;
}
