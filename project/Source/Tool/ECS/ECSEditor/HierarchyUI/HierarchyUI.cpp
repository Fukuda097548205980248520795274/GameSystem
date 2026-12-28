#include "../ECSEditor.hpp"
#include "Engine.hpp"

//// @brief ヒエラルキーUIを描画する
void Detail::ECSEditor::DrawHierarchy()
{
#ifdef DEVELOPMENT
    auto engine = Engine::GetInstance();
    ImGui::Begin("ヒエラルキー");

    if (ImGui::Button("+ 作成"))
    {
        ImGui::OpenPopup("CreateEntityMenu");
    }

    auto DrawCreateMenuItems = [&]()
        {
            if (ImGui::MenuItem("空のEntity"))
            {
                selectedEntity_ = registry_->CreateEntity();
            }

            if (ImGui::MenuItem("空のプレハブ"))
            {
                Entity prefab = registry_->CreateEntity();
                registry_->AddComponent<
                >(prefab, Transform3DComponent{});
                registry_->AddComponent<PrefabRenderComponent>(prefab, PrefabRenderComponent{});
                registry_->AddComponent<TagComponent>(prefab, TagComponent{ "NewPrefab" });
                selectedEntity_ = prefab;
            }

            ImGui::Separator();

            if (ImGui::MenuItem("レンダーパス"))
            {
                selectedEntity_ = engine->CreatePass(0, BlendMode::None);
            }
            if (ImGui::MenuItem("カメラ"))
            {
                selectedEntity_ = engine->CreateCameraEntity();
            }
            if (ImGui::MenuItem("スカイボックス"))
            {
                selectedEntity_ = engine->CreateSkyboxEntity();
            }

            if (ImGui::BeginMenu("ライト"))
            {
                if (ImGui::MenuItem("平行光源 (Directional)"))
                {
                    selectedEntity_ = engine->CreateDirectionalLightEntity(
                        { 0.0f, 10.0f, 0.0f }, { 0.0f, -1.0f, 0.0f }, { 1.0f, 1.0f, 1.0f, 1.0f }, 1.0f, true);
                }
                if (ImGui::MenuItem("ポイントライト (Point)"))
                {
                    selectedEntity_ = engine->CreatePointLightEntity(
                        { 0.0f, 2.0f, 0.0f }, { 1.0f, 1.0f, 1.0f, 1.0f }, 1.0f, 10.0f, 1.0f);
                }
                if (ImGui::MenuItem("スポットライト (Spot)"))
                {
                    selectedEntity_ = engine->CreateSpotLightEntity(
                        { 0.0f, 5.0f, 0.0f }, { 0.0f, -1.0f, 0.0f }, { 1.0f, 1.0f, 1.0f, 1.0f }, 1.0f, 10.0f, 1.0f, 0.7f, 0.9f);
                }
                ImGui::EndMenu();
            }

            // モデル配置メニュー（既存処理）
            auto DrawModelAssetMenu = [&](bool asPrefab)
                {
                    auto renderContext = engine->GetRenderContext();
                    auto modelStore = renderContext->GetModelStore();
                    size_t modelCount = modelStore->GetModelCount();
                    bool hasAnyModel = false;

                    for (uint32_t i = 0; i < modelCount; ++i)
                    {
                        ModelHandle handle = modelStore->GetHandleByIndex(i);
                        if (!handle.IsValid()) continue;

                        std::string filePath = modelStore->GetFilePath(handle);
                        if (filePath.empty()) continue;

                        hasAnyModel = true;
                        std::filesystem::path fsPath(filePath);
                        std::string folderName = fsPath.parent_path().filename().string();
                        std::string fileName = fsPath.filename().string();
                        std::string displayLabel = folderName.empty() ? fileName : (folderName + "/" + fileName);
                        if (!modelStore->IsLoaded(handle)) displayLabel += " [未ロード]";

                        std::string idSuffix = (asPrefab ? "##PrefabModel_" : "##Model_") + std::to_string(i);
                        if (ImGui::MenuItem((displayLabel + idSuffix).c_str()))
                        {
                            if (renderContext->EnsureModelLoaded(handle))
                            {
                                // モデルを配置する際に、プレハブとして作成するかどうかを判定
                                if (asPrefab)
                                {
                                    selectedEntity_ = engine->CreateModelPrefabEntity(handle, 128);
                                }
                                else
                                {
                                    selectedEntity_ = engine->CreateModelEntity(handle);
                                }
                            }
                        }
                    }

                    if (!hasAnyModel)
                    {
                        ImGui::TextDisabled("モデルアセットがありません");
                    }
                };

            if (ImGui::BeginMenu("モデル (アセットから配置)"))
            {
                DrawModelAssetMenu(false);
                ImGui::EndMenu();
            }

            if (ImGui::BeginMenu("プレハブ (モデルから作成)"))
            {
                DrawModelAssetMenu(true);
                ImGui::EndMenu();
            }

            if (ImGui::BeginMenu("スプライト (アセットから配置)"))
            {
                auto renderContext = engine->GetRenderContext();
                auto textureStore = renderContext ? renderContext->GetTextureStore() : nullptr;

                // 白テクスチャですぐテスト配置できるショートカット
                if (textureStore && ImGui::MenuItem("デフォルト (白矩形)"))
                {
                    selectedEntity_ = renderContext->CreateSpriteEntity(textureStore->GetDefaultTextureHandle());
                }
                ImGui::Separator();

                if (textureStore)
                {
                    size_t texCount = textureStore->GetTextureCount();
                    bool hasAnyTexture = false;

                    for (uint32_t i = 0; i < texCount; ++i)
                    {
                        TextureHandle handle = textureStore->GetHandleByIndex(i);
                        if (!handle.IsValid()) continue;
                        if (textureStore->GetType(handle) != TextureType::Texture2D) continue;

                        std::string filePath = textureStore->GetFilePath(handle);
                        if (filePath.empty()) continue;

                        hasAnyTexture = true;
                        std::string fileName = std::filesystem::path(filePath).filename().string();
                        std::string label = fileName + "##Sprite_" + std::to_string(i);

                        if (ImGui::MenuItem(label.c_str()))
                        {
                            selectedEntity_ = renderContext->CreateSpriteEntity(handle);
                        }
                    }

                    if (!hasAnyTexture)
                    {
                        ImGui::TextDisabled("2Dテクスチャがありません");
                    }
                }

                ImGui::EndMenu();
            }
        };

    if (ImGui::BeginPopup("CreateEntityMenu"))
    {
        DrawCreateMenuItems();
        ImGui::EndPopup();
    }

    ImGui::Separator();
    ImGui::BeginChild("HierarchyDropArea", ImVec2(0, 0), false);

    // ループ中の生成・破棄によるイテレータ無効化を防ぐため値コピーで分類
    auto entities = registry_->GetActiveEntities();
    std::vector<Entity> prefabEntities;
    std::vector<Entity> sceneEntities;

    for (Entity entity : entities)
    {
        bool isChild = false;
        if (auto hierarchyComp = registry_->GetComponent<HierarchyComponent>(entity))
        {
            isChild |= (hierarchyComp->parent != kNullEntity);
        }
        if (auto jointHierarchyComp = registry_->GetComponent<JointHierarchyComponent>(entity))
        {
            isChild |= (jointHierarchyComp->parent != kNullEntity);
        }
        if (isChild) continue;

        if (registry_->HasComponent<PrefabRenderComponent>(entity))
            prefabEntities.push_back(entity);
        else
            sceneEntities.push_back(entity);
    }

    // ループ完了後に安全に実行するための遅延操作
    Entity pendingInstantiate = kNullEntity;
    Entity pendingDestroy = kNullEntity;

    auto DrawEntityRow = [&](Entity entity, bool isPrefab)
        {
            std::string label = GetEntityDisplayName(entity);
            bool isSelected = (selectedEntity_ == entity);
            bool isInstance = registry_->HasComponent<PrefabRenderInstanceComponent>(entity);

            // プレハブは水色、インスタンスは薄緑で視覚的に区別
            int pushedColors = 0;
            if (isPrefab)
            {
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.45f, 0.85f, 1.0f, 1.0f));
                pushedColors = 1;
            }
            else if (isInstance)
            {
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.65f, 0.95f, 0.70f, 1.0f));
                pushedColors = 1;
            }

            if (ImGui::Selectable((label + "##ent_" + std::to_string(entity)).c_str(), isSelected))
            {
                selectedEntity_ = entity;
            }

            if (pushedColors > 0) ImGui::PopStyleColor(pushedColors);

            // ドラッグソース（スクリプトの Entity プロパティ等へプレハブIDを渡せる）
            if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_None))
            {
                ImGui::SetDragDropPayload("ENTITY_ID", &entity, sizeof(Entity));
                ImGui::Text("%s をドラッグ中", label.c_str());
                ImGui::EndDragDropSource();
            }

            // スクリプトのドロップ受け入れ
            if (ImGui::BeginDragDropTarget())
            {
                if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("SCRIPT_HANDLE"))
                {
                    IM_ASSERT(payload->DataSize == sizeof(Detail::ScriptHandle));
                    Detail::ScriptHandle droppedHandle = *(const Detail::ScriptHandle*)payload->Data;
                    AssignScriptToEntity(entity, droppedHandle);
                    selectedEntity_ = entity;
                }
                ImGui::EndDragDropTarget();
            }

            // 右クリックメニュー
            if (ImGui::BeginPopupContextItem())
            {
                if (isPrefab || registry_->HasComponent<InstanceCountComponent>(entity))
                {
                    if (ImGui::MenuItem("プレハブをインスタンス化"))
                    {
                        pendingInstantiate = entity;
                    }
                    ImGui::Separator();
                }
                else if (!isInstance)
                {
                    // 通常エンティティをその場でプレハブ（雛形）に変換
                    if (ImGui::MenuItem("プレハブに変換"))
                    {
                        registry_->AddComponent<PrefabRenderComponent>(entity, PrefabRenderComponent{});
                    }
                    ImGui::Separator();
                }

                if (ImGui::MenuItem("Entityを破棄"))
                {
                    pendingDestroy = entity;
                }
                ImGui::EndPopup();
            }
        };

    // --- プレハブ一覧 ---
    if (ImGui::CollapsingHeader("プレハブ (Prefabs)", ImGuiTreeNodeFlags_DefaultOpen))
    {
        if (prefabEntities.empty())
        {
            ImGui::TextDisabled("  プレハブはありません");
        }
        for (Entity entity : prefabEntities)
        {
            DrawEntityRow(entity, true);
        }
    }

    ImGui::Separator();

    // --- シーン内エンティティ一覧 ---
    if (ImGui::CollapsingHeader("シーン (Scene)", ImGuiTreeNodeFlags_DefaultOpen))
    {
        for (Entity entity : sceneEntities)
        {
            DrawEntityRow(entity, false);
        }
    }

    // 遅延操作の実行
    if (pendingInstantiate != kNullEntity)
    {
        selectedEntity_ = engine->InstantiatePrefab(pendingInstantiate);
    }
    if (pendingDestroy != kNullEntity)
    {
        registry_->DestroyEntity(pendingDestroy);
        if (selectedEntity_ == pendingDestroy)
        {
            selectedEntity_ = kNullEntity;
        }
    }

    if (ImGui::BeginPopupContextWindow("HierarchyWindowContext", ImGuiPopupFlags_MouseButtonRight | ImGuiPopupFlags_NoOpenOverItems))
    {
        DrawCreateMenuItems();
        ImGui::EndPopup();
    }

    ImGui::EndChild();

    // 既存の空きスペースへのドラッグ＆ドロップ処理（そのまま維持）
    if (ImGui::BeginDragDropTarget())
    {
        // モデルのドロップ処理
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("MODEL_HANDLE"))
        {
            IM_ASSERT(payload->DataSize == sizeof(Detail::ModelHandle));
            Detail::ModelHandle droppedModel = *(const Detail::ModelHandle*)payload->Data;
            if (engine->GetRenderContext()->EnsureModelLoaded(droppedModel))
            {
                selectedEntity_ = engine->CreateModelEntity(droppedModel);
            }
        }

        // スクリプトのドロップ処理
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("SCRIPT_HANDLE"))
        {
            IM_ASSERT(payload->DataSize == sizeof(Detail::ScriptHandle));
            Detail::ScriptHandle droppedScript = *(const Detail::ScriptHandle*)payload->Data;
            Entity newEntity = registry_->CreateEntity();
            registry_->AddComponent<Transform3DComponent>(newEntity, Transform3DComponent{});
            AssignScriptToEntity(newEntity, droppedScript);
            selectedEntity_ = newEntity;
        }

        // 2Dテクスチャのドロップ処理（スプライトとして配置）
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("TEXTURE_HANDLE"))
        {
            IM_ASSERT(payload->DataSize == sizeof(Detail::TextureHandle));
            Detail::TextureHandle droppedTex = *(const Detail::TextureHandle*)payload->Data;
            auto renderContext = engine->GetRenderContext();
            auto textureStore = renderContext ? renderContext->GetTextureStore() : nullptr;

            if (renderContext && textureStore && textureStore->GetType(droppedTex) == TextureType::Texture2D)
            {
                selectedEntity_ = renderContext->CreateSpriteEntity(droppedTex);
            }
        }

        ImGui::EndDragDropTarget();
    }

    ImGui::End();
#endif
}
