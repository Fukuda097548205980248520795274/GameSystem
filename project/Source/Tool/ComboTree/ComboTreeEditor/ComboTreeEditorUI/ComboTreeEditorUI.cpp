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


/// @brief アセットタブを描画する
void ComboTreeEditor::DrawAssetTab()
{
    // 新規作成ボタン
    if (ImGui::Button("新規コンボツリー作成"))
    {
        ImGui::OpenPopup("CT_CreateNewFilePopup");
    }

    if (ImGui::BeginPopupModal("CT_CreateNewFilePopup", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        static char sNewFileName[128] = "";

        ImGui::Text("新しいコンボツリー名を入力してください:");
        ImGui::InputText("##NewFileName", sNewFileName, sizeof(sNewFileName));

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        if (ImGui::Button("作成", ImVec2(120, 0)))
        {
            if (strlen(sNewFileName) > 0)
            {
                currentFileName_ = sNewFileName;
                nodes_.clear();
                links_.clear();
                SaveToFile();

                sNewFileName[0] = '\0';
                ImGui::CloseCurrentPopup();
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("キャンセル", ImVec2(120, 0)))
        {
            sNewFileName[0] = '\0';
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }

    ImGui::Separator();

    // リスト表示
    ImGui::BeginChild("ComboTreeList", ImVec2(0, 0), true);

    std::vector<std::string> fileList = projectManager_->GetFileList();
    for (size_t i = 0; i < fileList.size(); ++i)
    {
        const std::string& fileName = fileList[i];
        ImGui::PushID(static_cast<int>(i));

        bool isSelected = (currentFileName_ == fileName);
        if (ImGui::Selectable(fileName.c_str(), isSelected))
        {
            currentFileName_ = fileName;
            LoadFromFile(currentFileName_);
        }

        // ドラッグ＆ドロップ（既存 AssetsWindow の機能を維持）
        if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_None))
        {
            ImGui::SetDragDropPayload("COMBO_TREE_FILE", fileName.c_str(), fileName.size() + 1);
            ImGui::Text("コンボツリー: %s", fileName.c_str());
            ImGui::EndDragDropSource();
        }

        ImGui::PopID();
    }

    ImGui::EndChild();
}


/// @brief ノードエディタを描画する
void ComboTreeEditor::DrawNodeEditor()
{
    // ImNodes のコンテキストを設定
    BindEditorContext();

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


    if (!ImGui::GetIO().WantTextInput && !ImGui::IsAnyItemActive())
    {
        ImGuiIO& io = ImGui::GetIO();

        // Ctrl + Sで保存
        if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_S))
        {
            if (!currentFileName_.empty())
            {
                SaveToFile();
            }
        }

        // Ctrl + Cでコピー
        if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_C))
        {
            clipboard_->HandleCopy(nodes_, links_);
        }

        // Ctrl + Vで貼り付け
        if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_V))
        {
            clipboard_->HandlePaste(*this);
        }

        // Ctrl + Zで元に戻す
        if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Z))
        {
            history_->Undo(*this);
        }

        // Ctrl + Yでやり直す
        if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Y))
        {
            history_->Redo(*this);
        }

        // Deleteキー Backspaceキー で選択されたノードを削除
        if (ImNodes::NumSelectedNodes() > 0 && (ImGui::IsKeyPressed(ImGuiKey_Delete) || ImGui::IsKeyPressed(ImGuiKey_Backspace)))
        {
            DeleteSelectedNodes();

        }

        // Ctrl + 右クリック でリンクを削除
        DeleteLink();

        // Homeキー または Ctrl + F でルートノードにカメラを移動
        if (ImGui::IsKeyPressed(ImGuiKey_Home) || (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_F)))
        {
            int rootId = FindRootNodeId();
            if (rootId != -1)
            {
                ImNodes::EditorContextMoveToNode(rootId);
            }
        }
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
    // ImNodes のコンテキストを設定
    BindEditorContext();

    // プロパティウィンドウの描画
    ImGui::Begin("コンボツリープロパティ");

    auto* scriptSystem = Engine::GetInstance()->GetScriptSystem();

    // --- 使用するコンボスクリプトファイルの選択 ---
    std::vector<std::string> comboActions;
    std::vector<std::string> conditionMethods;

    if (scriptSystem)
    {
        std::vector<std::string> scriptPaths = scriptSystem->GetRegisteredScriptPaths();

        std::string previewLabel = "(スクリプト未選択)";
        if (!selectedScriptPath_.empty())
        {
            previewLabel = std::filesystem::path(selectedScriptPath_).filename().string();
        }

        if (ImGui::BeginCombo("コンボスクリプト", previewLabel.c_str()))
        {
            bool isNone = selectedScriptPath_.empty();
            if (ImGui::Selectable("(スクリプト未選択)", isNone))
            {
                selectedScriptPath_.clear();
                isScriptLoadFailed_ = false;
            }
            if (isNone) ImGui::SetItemDefaultFocus();

            for (const auto& path : scriptPaths)
            {
                std::string fileName = std::filesystem::path(path).filename().string();
                std::string displayLabel = fileName + "  (" + path + ")";

                bool isSelected = (selectedScriptPath_ == path);
                if (ImGui::Selectable(displayLabel.c_str(), isSelected))
                {
                    if (!isSelected)
                    {
                        selectedScriptPath_ = path;
                        // 選択した瞬間に1回だけ遅延ロードを実行
                        isScriptLoadFailed_ = !scriptSystem->EnsureScriptLoaded(selectedScriptPath_);
                    }
                }
                if (isSelected) ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }

        // 選択中のファイルパスを表示（確認用）
        if (!selectedScriptPath_.empty())
        {
            ImGui::TextDisabled("Path: %s", selectedScriptPath_.c_str());

            if (isScriptLoadFailed_)
            {
                ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.35f, 1.0f),
                    "エラー: スクリプトの読み込み/ビルドに失敗しました");
                if (ImGui::Button("再読み込み"))
                {
                    isScriptLoadFailed_ = !scriptSystem->EnsureScriptLoaded(selectedScriptPath_);
                }
            }
            else
            {
                // 選択中のスクリプトファイル内の関数だけを取得
                comboActions = scriptSystem->GetComboTreeMethodsByFile(
                    Detail::ScriptSystem::ComboMethodType::Combo, selectedScriptPath_);
                conditionMethods = scriptSystem->GetComboTreeMethodsByFile(
                    Detail::ScriptSystem::ComboMethodType::NextInput, selectedScriptPath_);
            }
        }
        else
        {
            ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.2f, 1.0f),
                "使用するコンボスクリプトファイルを選択してください");
        }
    }
    else
    {
        ImGui::TextDisabled("ScriptSystem が利用できません");
    }

    ImGui::Separator();

    // スクリプト未選択またはロード失敗時はメソッド編集を無効化
    bool hasValidScript = !selectedScriptPath_.empty() && !isScriptLoadFailed_;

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

            // アクション名（スクリプト未選択時は操作無効）
            ImGui::BeginDisabled(!hasValidScript);
            std::string nextAction = node->actionName;
            if (DrawMethodCombo("アクション名 (Action)", nextAction, comboActions, "(None / Relay)"))
            {
                HandleChange();
                node->actionName = nextAction;
            }
            ImGui::EndDisabled();

            if (hasValidScript && !node->actionName.empty() && !ContainsString(comboActions, node->actionName))
            {
                ImGui::TextColored(ImVec4(1.0f, 0.7f, 0.2f, 1.0f),
                    "警告: %s_Combo() が選択中のスクリプト内に見つかりません", node->actionName.c_str());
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
