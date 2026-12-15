#include "../ComboTreeEditor.hpp"
#include "Engine.hpp"

namespace
{
    /// @brief ImGui::InputText 用の std::string ヘルパー
    /// @param label 
    /// @param str 
    /// @param maxLen 
    /// @return 
    bool InputTextString(const char* label, std::string& str, size_t maxLen = 128)
    {
        std::vector<char> buf(maxLen, '\0');

        // std::string の内容を char 配列にコピー
        size_t copyLen = std::min(str.size(), maxLen - 1);
        std::memcpy(buf.data(), str.data(), copyLen);
        buf[copyLen] = '\0';

        // ImGui::InputText を呼び出して、ユーザーが入力した場合は std::string に反映
        if (ImGui::InputText(label, buf.data(), maxLen))
        {
            str = buf.data();
            return true;
        }

        // 変更がなかった場合は false を返す
        return false;
    }

    /// @brief 分岐ピンの表示名を生成するヘルパー
    /// @param branch 
    /// @param index 
    /// @return 
    std::string GetBranchDisplayLabel(const ComboEditorBranch& branch, size_t index)
    {
        std::string text;

        // 分岐ピンのラベルが設定されていればそれを優先して表示
        if (!branch.label.empty())
        {
            text = branch.label;
        }
        else if (!branch.conditions.empty() && !branch.conditions[0].methodName.empty())
        {
            // 条件が設定されている場合は条件のメソッド名を表示
            text = (branch.conditions[0].invert ? "!" : "") + branch.conditions[0].methodName;
        }
        else
        {
            // 分岐ピンのラベルも条件も設定されていない場合は、デフォルトの表示名を生成
            text = "Always (無条件)";
        }

        // 優先度が0以外の場合は優先度を表示
        if (branch.priority != 0)
        {
            text += " [P:" + std::to_string(branch.priority) + "]";
        }

        return text;
    }

    /// @brief スクリプトメソッド選択用コンボボックスを描画するヘルパー
    /// @param label 
    /// @param currentValue 
    /// @param candidates 
    /// @param emptyLabel 
    /// @return 
    bool DrawMethodCombo(const char* label, std::string& currentValue, const std::vector<std::string>& candidates, const char* emptyLabel)
    {
        bool changed = false;
        const char* preview = currentValue.empty() ? emptyLabel : currentValue.c_str();

        if (ImGui::BeginCombo(label, preview))
        {
            // 未設定（空）オプション
            bool isEmptySelected = currentValue.empty();
            if (ImGui::Selectable(emptyLabel, isEmptySelected))
            {
                if (!isEmptySelected)
                {
                    currentValue.clear();
                    changed = true;
                }
            }

            if (isEmptySelected) ImGui::SetItemDefaultFocus();

            // スクリプトから取得した候補一覧
            for (const auto& candidate : candidates)
            {
                bool isSelected = (currentValue == candidate);
                if (ImGui::Selectable(candidate.c_str(), isSelected))
                {
                    if (!isSelected)
                    {
                        currentValue = candidate;
                        changed = true;
                    }
                }

                if (isSelected) ImGui::SetItemDefaultFocus();
            }

            // 候補が空の場合は「該当する関数が見つかりません」と表示
            if (candidates.empty())
            {
                ImGui::Separator();
                ImGui::TextDisabled("該当する関数が見つかりません");
            }

            ImGui::EndCombo();
        }

        return changed;
    }

    /// @brief 候補一覧に指定値が含まれているか確認するヘルパー
    /// @param list 
    /// @param target 
    /// @return 
    bool ContainsString(const std::vector<std::string>& list, const std::string& target)
    {
        return std::find(list.begin(), list.end(), target) != list.end();
    }
}


/// @brief プロジェクトパネルを描画する
void ComboTreeEditor::DrawProjectPanel()
{
    ImGui::Begin("コンボツリープロジェクトアセット");


    // 新規作成ボタン
    if (ImGui::Button("新規作成", ImVec2(0, 30)))
    {
        // ポップアップを開くフラグを立てる
        ImGui::OpenPopup("Create New File Popup");
    }

    if (ImGui::BeginPopupModal("Create New File Popup", NULL, ImGuiWindowFlags_AlwaysAutoResize))
    {
        static char sNewFileName[128] = "";

        ImGui::Text("Enter new combo tree name:");
        ImGui::InputText("##NewFileName", sNewFileName, sizeof(sNewFileName));

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        // 作成ボタン
        if (ImGui::Button("Create", ImVec2(120, 0)))
        {
            if (strlen(sNewFileName) > 0)
            {
                currentFileName_ = sNewFileName;
                nodes_.clear();
                links_.clear();
                SaveToFile();

                // バッファをクリアしてポップアップを閉じる
                sNewFileName[0] = '\0';
                ImGui::CloseCurrentPopup();
            }
        }

        ImGui::SameLine();

        // キャンセルボタン
        if (ImGui::Button("Cancel", ImVec2(120, 0)))
        {
            sNewFileName[0] = '\0'; // キャンセル時もクリアしておく
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }


    ImGui::Separator();
    ImGui::Text("File List:");

    // プロジェクトマネージャーからファイル一覧を取得
    std::vector<std::string> fileList = projectManager_->GetFileList();

    // タイルのサイズ設定
    const float kThumbnailSize = 64.0f;
    const float kPadding = 12.0f;
    const float kCellSize = kThumbnailSize + kPadding;

    // パネルの幅に応じて列数を計算
    float panelWidth = ImGui::GetContentRegionAvail().x;
    int columnCount = static_cast<int>(panelWidth / kCellSize);
    if (columnCount < 1) columnCount = 1; // 最低でも1列は確保

    if (ImGui::BeginTable("AssetGrid", columnCount, ImGuiTableFlags_None))
    {
        for (const auto& fileName : fileList)
        {
            ImGui::TableNextColumn();
            ImGui::PushID(fileName.c_str());

            bool isSelected = (currentFileName_ == fileName);

            // 選択されている場合のみ、ボタンの色をハイライトする
            if (isSelected)
            {
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.17f, 0.35f, 0.52f, 1.0f));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.2f, 0.4f, 0.6f, 1.0f));
                ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.17f, 0.35f, 0.52f, 1.0f));
            }

            // 正方形のボタン領域（ホバー・クリックに反応するのはこの四角形のみ）
            if (ImGui::Button(fileName.c_str(), ImVec2(kThumbnailSize, kThumbnailSize)))
            {
                currentFileName_ = fileName;
                LoadFromFile(currentFileName_);
            }

            if (isSelected)
            {
                ImGui::PopStyleColor(3);
            }

            // ボタンの下に表示する名前
            ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 2.0f);
            ImGui::PushTextWrapPos(ImGui::GetCursorPos().x + kThumbnailSize);
            ImGui::TextUnformatted(fileName.c_str());
            ImGui::PopTextWrapPos();

            ImGui::PopID();
        }
        ImGui::EndTable();
    }

    ImGui::End();
}

/// @brief ノードエディタを描画する
void ComboTreeEditor::DrawNodeEditor()
{
    ImGui::Begin("コンボツリーエディタ");

    // ファイルが選択されていない場合はノードエディタを描画せずに終了
    if (currentFileName_.empty())
    {
        ImGui::End();
        return;
    }

    // ノード追加ボタン
    if (ImGui::Button("Add Node")) { AddNode(); }

    ImNodes::BeginNodeEditor();


    // ドラッグによる座標変更の検知と履歴保存
    for (auto& node : nodes_)
    {
        ImVec2 gridPos = ImNodes::GetNodeGridSpacePos(node.id);

        // 無効な座標の場合は、以前の座標を復元する
        if (node.pos.x == -99999.0f && node.pos.y == -99999.0f)
        {
            node.pos = Vector2(gridPos.x, gridPos.y);
            continue;
        }

        // ノードがドラッグされている場合は、座標を更新して履歴に保存
        if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
        {
            if (gridPos.x != node.pos.x || gridPos.y != node.pos.y)
            {
                if (!isDraggingNode_)
                {
                    HandleChange();
                    isDraggingNode_ = true;
                }

                // 座標を更新
                node.pos = Vector2(gridPos.x, gridPos.y);
            }
        }
    }

    // マウスの左クリックが離されたら、ドラッグ終了フラグをリセット
    if (ImGui::IsMouseReleased(ImGuiMouseButton_Left))
    {
        isDraggingNode_ = false;
    }

    for (const auto& node : nodes_)
    {
        // アクション名が空（経由/ルートノード）の場合はタイトルバー色を変えて区別
        bool isRelayNode = node.actionName.empty();
        if (isRelayNode)
        {
            ImNodes::PushColorStyle(ImNodesCol_TitleBar, IM_COL32(90, 90, 120, 255));
            ImNodes::PushColorStyle(ImNodesCol_TitleBarHovered, IM_COL32(110, 110, 145, 255));
            ImNodes::PushColorStyle(ImNodesCol_TitleBarSelected, IM_COL32(130, 130, 170, 255));
        }

        ImNodes::BeginNode(node.id);

        // タイトルバー
        ImNodes::BeginNodeTitleBar();
        if (!node.nodeName.empty())
        {
            ImGui::Text("%s", node.nodeName.c_str());
        }
        else if (!node.actionName.empty())
        {
            ImGui::Text("%s", node.actionName.c_str());
        }
        else
        {
            ImGui::Text("Entry / Branch");
        }
        ImNodes::EndNodeTitleBar();

        // アクション名のサブ表示（nodeName と別名の場合）
        if (!node.nodeName.empty() && !node.actionName.empty())
        {
            ImGui::TextDisabled("Action: %s", node.actionName.c_str());
        }

        // 左側：入力ピン
        ImNodes::BeginInputAttribute(node.inputPinId);
        ImGui::Text("In");
        ImNodes::EndInputAttribute();

        ImGui::Spacing();

        // 右側：分岐ごとの出力ピン
        for (size_t i = 0; i < node.branches.size(); ++i)
        {
            const auto& branch = node.branches[i];
            std::string pinLabel = GetBranchDisplayLabel(branch, i);

            // 条件ありは青系、無条件は緑系でピン色を分ける
            ImU32 pinColor = branch.conditions.empty()
                ? IM_COL32(100, 230, 140, 255)
                : IM_COL32(100, 190, 250, 255);

            ImNodes::PushColorStyle(ImNodesCol_Pin, pinColor);
            ImNodes::BeginOutputAttribute(branch.pinId);
            ImGui::Indent(24.0f);
            ImGui::Text("%s", pinLabel.c_str());
            ImNodes::EndOutputAttribute();
            ImNodes::PopColorStyle();
        }

        ImNodes::EndNode();

        if (isRelayNode)
        {
            ImNodes::PopColorStyle();
            ImNodes::PopColorStyle();
            ImNodes::PopColorStyle();
        }
    }

    // リンクの描画
    for (const auto& link : links_)
    {
        ImNodes::Link(link.id, link.startPinId, link.endPinId);
    }

    ImNodes::EndNodeEditor();

    // ドラッグによる座標変更の検知と履歴保存（BeginNodeで登録された後に実行）
    for (auto& node : nodes_)
    {
        ImVec2 gridPos = ImNodes::GetNodeGridSpacePos(node.id);

        // 無効な座標の場合は、ImNodes側の座標を反映する
        if (node.pos.x == -99999.0f && node.pos.y == -99999.0f)
        {
            node.pos = Vector2(gridPos.x, gridPos.y);
            continue;
        }

        // ノードがドラッグされている場合は、座標を更新して履歴に保存
        if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
        {
            if (gridPos.x != node.pos.x || gridPos.y != node.pos.y)
            {
                if (!isDraggingNode_)
                {
                    HandleChange();
                    isDraggingNode_ = true;
                }

                // 座標を更新
                node.pos = Vector2(gridPos.x, gridPos.y);
            }
        }
    }

    // マウスの左クリックが離されたら、ドラッグ終了フラグをリセット
    if (ImGui::IsMouseReleased(ImGuiMouseButton_Left))
    {
        isDraggingNode_ = false;
    }



    // リンク作成時の処理
    int startPinId, endPinId;
    if (ImNodes::IsLinkCreated(&startPinId, &endPinId))
    {
        ComboEditorNode* startNode = nullptr;
        ComboEditorNode* endNode = nullptr;

        for (auto& node : nodes_)
        {
            for (const auto& branch : node.branches)
            {
                if (branch.pinId == startPinId) startNode = &node;
            }
            if (node.inputPinId == endPinId) endNode = &node;
        }

        // 自己ループを防ぎ、有効な出力ピン→入力ピンの接続のみ許可
        if (startNode && endNode && startNode != endNode)
        {
            HandleChange();

            // 1つの分岐ピンからは1つの遷移先のみ接続（既存リンクがあれば上書き）
            for (auto it = links_.begin(); it != links_.end(); )
            {
                if (it->startPinId == startPinId)
                {
                    it = links_.erase(it);
                }
                else
                {
                    ++it;
                }
            }

            ComboEditorLink link;
            link.id = GetNextId();
            link.startPinId = startPinId;
            link.endPinId = endPinId;
            links_.push_back(link);
        }
    }

    ImGui::End();
}

/// @brief プロパティパネルを描画する
void ComboTreeEditor::DrawPropertyPanel()
{
    // プロパティウィンドウの描画
    ImGui::Begin("コンボツリープロパティ");

    auto* scriptSystem = Engine::GetInstance()->GetScriptSystem();

    // --- スクリプトクラスの絞り込み設定 ---
    std::vector<std::string> scriptClasses;
    std::vector<std::string> comboActions;
    std::vector<std::string> conditionMethods;

    if (scriptSystem)
    {
        scriptClasses = scriptSystem->GetLoadedScriptClassNames();

        const char* classPreview = selectedScriptClass_.empty()
            ? "(All Loaded Scripts)"
            : selectedScriptClass_.c_str();

        if (ImGui::BeginCombo("対象スクリプト", classPreview))
        {
            bool isAll = selectedScriptClass_.empty();
            if (ImGui::Selectable("(All Loaded Scripts)", isAll))
            {
                selectedScriptClass_.clear();
            }
            if (isAll) ImGui::SetItemDefaultFocus();

            for (const auto& className : scriptClasses)
            {
                bool isSelected = (selectedScriptClass_ == className);
                if (ImGui::Selectable(className.c_str(), isSelected))
                {
                    selectedScriptClass_ = className;
                }
                if (isSelected) ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }

        // 選択中スクリプトクラスからコンボ用関数・条件関数を取得
        comboActions = scriptSystem->GetComboTreeMethods(
            Detail::ScriptSystem::ComboMethodType::Combo, selectedScriptClass_);
        conditionMethods = scriptSystem->GetComboTreeMethods(
            Detail::ScriptSystem::ComboMethodType::NextInput, selectedScriptClass_);
    }
    else
    {
        ImGui::TextDisabled("ScriptSystem が利用できません");
    }

    ImGui::Separator();

    // --- 選択ノードのプロパティ編集 ---
    int numSelected = ImNodes::NumSelectedNodes();
    if (numSelected == 1)
    {
        int selectedNodeId;
        ImNodes::GetSelectedNodes(&selectedNodeId);

        ComboEditorNode* node = GetNodeById(selectedNodeId);
        if (node)
        {
            ImGui::Text("Node ID: %d", node->id);
            ImGui::Separator();

            // ノード表示名
            InputTextString("表示名 (Node Name)", node->nodeName);

            // アクション名（スクリプトの int <Name>_Combo() から選択）
            std::string nextAction = node->actionName;
            if (DrawMethodCombo("アクション名 (Action)", nextAction, comboActions, "(None / Relay)"))
            {
                HandleChange();
                node->actionName = nextAction;
            }

            if (!node->actionName.empty() && !ContainsString(comboActions, node->actionName))
            {
                ImGui::TextColored(ImVec4(1.0f, 0.7f, 0.2f, 1.0f),
                    "警告: %s_Combo() が対象スクリプト内に見つかりません", node->actionName.c_str());
            }

            ImGui::TextDisabled("※空にするとEntry/条件分岐用の経由ノードになります");
            if (!node->actionName.empty())
            {
                ImGui::TextDisabled("呼出: %s_Enter / %s_Combo / %s_Exit",
                    node->actionName.c_str(), node->actionName.c_str(), node->actionName.c_str());
            }

            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Text("遷移条件ピン (Output Pins)");

            // 条件を1つ追加すると、対応する出力ピンが1本増える
            if (ImGui::Button("+ 条件を追加 (ピン追加)"))
            {
                AddBranch(*node);
            }

            if (node->branches.empty())
            {
                ImGui::TextDisabled("※条件ピンがありません（コンボ終端ノード）");
            }

            ImGui::Spacing();

            // 各条件ピンの編集UI（1ピン = 1条件関数）
            int branchToDelete = -1;
            for (size_t i = 0; i < node->branches.size(); ++i)
            {
                auto& branch = node->branches[i];
                ImGui::PushID(branch.pinId);

                std::string headerTitle = "ピン #" + std::to_string(i + 1) + " : " + GetBranchDisplayLabel(branch, i);
                if (ImGui::CollapsingHeader(headerTitle.c_str(), ImGuiTreeNodeFlags_DefaultOpen))
                {
                    // 現在の条件を取得（空なら無条件）
                    std::string currentMethod = branch.conditions.empty() ? "" : branch.conditions[0].methodName;
                    bool currentInvert = branch.conditions.empty() ? false : branch.conditions[0].invert;

                    // 条件関数（bool Method()）の選択
                    bool nextInvert = currentInvert;
                    if (!currentMethod.empty())
                    {
                        if (ImGui::Checkbox("!", &nextInvert))
                        {
                            HandleChange();
                            branch.conditions[0].invert = nextInvert;
                        }
                        if (ImGui::IsItemHovered()) ImGui::SetTooltip("結果を反転 (!Method)");
                        ImGui::SameLine();
                    }

                    std::string nextMethod = currentMethod;
                    if (DrawMethodCombo("条件関数", nextMethod, conditionMethods, "(Always / 無条件)"))
                    {
                        HandleChange();
                        if (nextMethod.empty())
                        {
                            branch.conditions.clear();
                        }
                        else
                        {
                            branch.conditions.assign(1, ComboCondition{ nextMethod, nextInvert });
                            branch.matchMode = ConditionMatchMode::All;
                        }
                    }

                    if (!nextMethod.empty() && !ContainsString(conditionMethods, nextMethod))
                    {
                        ImGui::TextColored(ImVec4(1.0f, 0.7f, 0.2f, 1.0f),
                            "警告: bool %s() が見つかりません", nextMethod.c_str());
                    }

                    InputTextString("表示ラベル (任意)", branch.label);
                    ImGui::InputInt("優先度 (高いほど先)", &branch.priority);

                    ImGui::Spacing();
                    if (ImGui::Button("この条件ピンを削除"))
                    {
                        branchToDelete = static_cast<int>(i);
                    }
                }

                ImGui::PopID();
            }

            if (branchToDelete >= 0)
            {
                RemoveBranch(*node, static_cast<size_t>(branchToDelete));
            }
        }
    }
    else if (numSelected > 1)
    {
        ImGui::Text("%d 個のノードが選択されています", numSelected);
    }
    else
    {
        ImGui::Text("ノードが選択されていません");
    }

    ImGui::End();
}
