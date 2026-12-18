#include "BehaviorTreeViewer.hpp"
#include <imgui.h>
#include <imnodes.h>
#include <vector>
#include <string>

#include "Engine.hpp"
#include "Node/Node.hpp"

/// @brief デストラクタ
BehaviorTreeViewer::~BehaviorTreeViewer()
{
    if (editorContext_)
    {
        ImNodes::EditorContextFree(editorContext_);
        editorContext_ = nullptr;
    }
}

/// @brief UI描画
void BehaviorTreeViewer::DrawUI()
{
#ifdef DEVELOPMENT

    // ECSのレジストリを取得
    auto registry = Engine::GetInstance()->GetRegistryECS();
    if (!registry) return;

    // BehaviorTreeComponentを持つエンティティと表示名を収集
    std::vector<Entity> activeEntities;
    std::vector<std::string> entityNames;

    registry->ForEachEntityWithAny<BehaviorTreeComponent>([&](Entity entity, BehaviorTreeComponent* btComp)
        {
            if (!btComp) return;

            activeEntities.push_back(entity);

            // TagComponentがあれば名前として使用
            std::string name;
            if (auto* tagComp = registry->GetComponent<TagComponent>(entity))
            {
                name = tagComp->tag;
            }
            if (name.empty())
            {
                name = "Entity_" + std::to_string(entity);
            }

            // アクティブなエントリのキー名・ツリー名を取得
            std::string stateInfo = "NoEntry";
            if (auto* activeEntry = btComp->GetActiveEntry())
            {
                std::string treeName = (activeEntry->behaviorTree && !activeEntry->behaviorTree->GetName().empty())
                    ? activeEntry->behaviorTree->GetName()
                    : (activeEntry->treeFileName.empty() ? "NoTree" : activeEntry->treeFileName);

                stateInfo = activeEntry->key + ": " + treeName;
            }
            else if (!btComp->entries.empty())
            {
                stateInfo = "Inactive (" + std::to_string(btComp->entries.size()) + " entries)";
            }

            // ImGuiのID衝突防止のため ##entityID を付与
            entityNames.push_back(name + " [" + stateInfo + "] (ID: " + std::to_string(entity) + ")##" + std::to_string(entity));
        }
    );

    // --- ターゲット選択ウィンドウ ---
    ImGui::Begin("BTターゲット選択");
    if (activeEntities.empty())
    {
        selectedEntity_ = kNullEntity;
        selectedTreeKey_.clear();
        ImGui::Text("BehaviorTreeComponentを持つエンティティが見つかりません。");
    }
    else
    {
        // 選択中のエンティティがまだリストに存在するか確認
        bool isTargetAlive = false;
        for (Entity entity : activeEntities)
        {
            if (entity == selectedEntity_)
            {
                isTargetAlive = true;
                break;
            }
        }

        // 存在しない場合は先頭のエンティティを選択
        if (!isTargetAlive)
        {
            selectedEntity_ = activeEntities[0];
            selectedTreeKey_.clear();
        }

        ImGui::Text("選択中のエンティティ :");

        if (ImGui::BeginListBox("##BTエンティティリスト", ImVec2(-FLT_MIN, 150.0f)))
        {
            for (size_t i = 0; i < entityNames.size(); ++i)
            {
                const bool isSelected = (selectedEntity_ == activeEntities[i]);

                if (ImGui::Selectable(entityNames[i].c_str(), isSelected))
                {
                    if (selectedEntity_ != activeEntities[i])
                    {
                        selectedEntity_ = activeEntities[i];
                        selectedTreeKey_.clear();
                    }
                }

                if (isSelected)
                {
                    ImGui::SetItemDefaultFocus();
                }
            }
            ImGui::EndListBox();
        }

        // 選択中エンティティが持つツリー一覧の表示・切り替え
        if (auto* btComp = registry->GetComponent<BehaviorTreeComponent>(selectedEntity_))
        {
            ImGui::Separator();
            ImGui::Checkbox("アクティブツリーに自動追従", &followActiveTree_);

            if (btComp->entries.empty())
            {
                ImGui::TextDisabled("ツリーエントリが登録されていません。");
            }
            else
            {
                ImGui::Text("登録ツリー一覧 (%zu件):", btComp->entries.size());

                if (ImGui::BeginListBox("##BTエントリリスト", ImVec2(-FLT_MIN, 120.0f)))
                {
                    for (size_t i = 0; i < btComp->entries.size(); ++i)
                    {
                        const auto& entry = btComp->entries[i];
                        bool isActive = (!btComp->activeKey.empty() && btComp->activeKey == entry.key);
                        bool isViewing = followActiveTree_ ? isActive : (selectedTreeKey_ == entry.key);

                        std::string treeLabel = entry.treeFileName.empty() ? "未設定" : entry.treeFileName;
                        std::string itemLabel = entry.key + " (" + treeLabel + ")" + (isActive ? " [Active]" : "")
                            + "##Entry_" + std::to_string(i);

                        if (ImGui::Selectable(itemLabel.c_str(), isViewing))
                        {
                            followActiveTree_ = false;
                            selectedTreeKey_ = entry.key;
                        }
                    }
                    ImGui::EndListBox();
                }
            }
        }
    }
    ImGui::End();

    // --- ランタイムビヘイビアツリービュー ---
    ImGui::Begin("ランタイムビヘイビアツリービュー");

    // 拡縮UI
    ImGui::Text("ズーム: %d%%", static_cast<int>(zoom_ * 100.0f));
    ImGui::SameLine();
    if (ImGui::Button(" ＋ ")) { zoom_ += 0.1f; }
    ImGui::SameLine();
    if (ImGui::Button(" － ")) { zoom_ -= 0.1f; }
    ImGui::SameLine();
    if (ImGui::Button("等倍 (100%)")) { zoom_ = 1.0f; }

    // マウスホイールでの拡縮操作
    if (ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows))
    {
        float wheel = ImGui::GetIO().MouseWheel;
        if (wheel != 0.0f)
        {
            zoom_ += wheel * 0.05f;
        }
    }

    // ズーム率のクランプ
    if (zoom_ < 0.4f) zoom_ = 0.4f;
    if (zoom_ > 1.5f) zoom_ = 1.5f;

    ImGui::Separator();

    // 選択されたエンティティのビヘイビアツリーを描画
    if (selectedEntity_ != kNullEntity)
    {
        auto* btComp = registry->GetComponent<BehaviorTreeComponent>(selectedEntity_);
        BehaviorTreeEntry* targetEntry = nullptr;

        if (btComp)
        {
            if (followActiveTree_)
            {
                targetEntry = btComp->GetActiveEntry();
                if (targetEntry)
                {
                    selectedTreeKey_ = targetEntry->key;
                }
            }
            else
            {
                targetEntry = btComp->FindEntry(selectedTreeKey_);
                if (!targetEntry)
                {
                    // 手動選択中のキーが消えていたらアクティブまたは先頭へフォールバック
                    targetEntry = btComp->GetActiveEntry();
                    if (!targetEntry && !btComp->entries.empty())
                    {
                        targetEntry = &btComp->entries.front();
                    }
                    selectedTreeKey_ = targetEntry ? targetEntry->key : "";
                }
            }
        }

        if (targetEntry)
        {
            bool isActive = (btComp && !btComp->activeKey.empty() && btComp->activeKey == targetEntry->key);
            ImGui::Text("表示中キー: %s", targetEntry->key.c_str());
            ImGui::SameLine();
            if (isActive)
            {
                ImGui::TextColored(ImVec4(0.3f, 1.0f, 0.3f, 1.0f), "[Active]");
            }
            else
            {
                ImGui::TextDisabled("[Inactive]");
            }

            if (btComp && !btComp->pendingKey.empty())
            {
                ImGui::SameLine();
                ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.2f, 1.0f), "-> 切替予約: %s", btComp->pendingKey.c_str());
            }
            ImGui::Separator();
        }

        BehaviorTree* bt = (targetEntry && targetEntry->behaviorTree) ? targetEntry->behaviorTree.get() : nullptr;

        if (bt && bt->GetRoot())
        {
            // ランタイムIDの割り当て
            int idCounter = 1;
            bt->GetRoot()->AssignRuntimeIDs(idCounter);

            // レイアウト計算
            float currentY = 0.0f;
            float offsetX = 300.0f;
            float offsetY = 120.0f;
            bt->GetRoot()->CalculateLayout(0, currentY, offsetX, offsetY);

            // 専用コンテキストが未作成なら作成
            if (!editorContext_)
            {
                editorContext_ = ImNodes::EditorContextCreate();
            }

            // ビューア用コンテキストに切り替え
            ImNodes::EditorContextSet(editorContext_);

            // ImNodesキャンバス描画
            ImNodes::BeginNodeEditor();
            ImGui::SetWindowFontScale(zoom_);

            bt->GetRoot()->DrawDebuggerRecursive(zoom_);

            ImNodes::EndNodeEditor();
            ImGui::SetWindowFontScale(1.0f);
        }
        else
        {
            ImGui::Text("選択中のエントリに有効なビヘイビアツリーが設定されていません。");
        }
    }
    else
    {
        ImGui::Text("ターゲットを選択してください。");
    }

    ImGui::End();

#endif
}
