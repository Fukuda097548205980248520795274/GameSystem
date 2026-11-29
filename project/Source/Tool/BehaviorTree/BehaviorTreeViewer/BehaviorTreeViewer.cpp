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
    if (!registry)return;


    // BehaviorTreeComponentを持つエンティティと表示名を収集
    std::vector<Entity> activeEntities;
    std::vector<std::string> entityNames;

    // BehaviorTreeComponentを持つエンティティを列挙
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

            // ツリー名があれば併記
            std::string treeName = (btComp->behaviorTree && !btComp->behaviorTree->GetName().empty())
                ? btComp->behaviorTree->GetName()
                : "NoTree";

            // ImGuiのID衝突防止のため ##entityID を付与
            entityNames.push_back(name + " [" + treeName + "] (ID: " + std::to_string(entity) + ")##" + std::to_string(entity));
        }
    );

    // --- ターゲット選択ウィンドウ ---
    ImGui::Begin("BTターゲット選択");
    if (activeEntities.empty())
    {
        selectedEntity_ = kNullEntity;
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
        }

        ImGui::Text("選択中のエンティティ :");

        if (ImGui::BeginListBox("##BTエンティティリスト", ImVec2(-FLT_MIN, 150.0f)))
        {
            for (size_t i = 0; i < entityNames.size(); ++i)
            {
                const bool isSelected = (selectedEntity_ == activeEntities[i]);

                if (ImGui::Selectable(entityNames[i].c_str(), isSelected))
                {
                    selectedEntity_ = activeEntities[i];
                }

                if (isSelected)
                {
                    ImGui::SetItemDefaultFocus();
                }
            }
            ImGui::EndListBox();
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
        BehaviorTree* bt = (btComp && btComp->behaviorTree) ? btComp->behaviorTree.get() : nullptr;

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
            ImGui::Text("このエンティティは有効なビヘイビアツリーを持っていません。");
        }
    }
    else
    {
        ImGui::Text("ターゲットを選択してください。");
    }

    ImGui::End();

#endif
}
