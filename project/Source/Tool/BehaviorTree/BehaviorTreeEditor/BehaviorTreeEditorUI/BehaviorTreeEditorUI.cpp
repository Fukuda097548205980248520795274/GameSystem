#include "../BehaviorTreeEditor.hpp"
#include "Engine.hpp"

/// @brief ノードテーブルを描画する
void BehaviorTreeEditor::DrawNodeTable()
{
#ifdef DEVELOPMENT

    ImGui::Begin("ビヘイビアツリーエディタ", nullptr, ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoScrollbar);

    // ファイルが選択されていない場合はノードエディタを描画せずに終了
    if (currentFileName_.empty())
    {
        ImGui::End();
        return;
    }


    // ノード追加のためのボタン
    if (ImGui::Button("＋ ノードを追加..."))
    {
        ImGui::OpenPopup("AddNodePopup");
    }

    // ノード追加のポップアップメニュー
    if (ImGui::BeginPopup("AddNodePopup"))
    {
        ImGui::SeparatorText("子あり");
        if (ImGui::MenuItem("永続 セレクタ")) AddPersistentSelectorNode();
        if (ImGui::MenuItem("永続 シーケンス")) AddPersistentSequenceNode();
        if (ImGui::MenuItem("再起動 セレクタ")) AddRestartingSelectorNode();
        if (ImGui::MenuItem("再起動 シーケンス")) AddRestartingSequenceNode();
        if (ImGui::MenuItem("ユーティリティ セレクタ")) AddUtilitySelectorNode();
        if (ImGui::MenuItem("重み付きランダムセレクタ")) AddWeightedRandomSelectorNode();

        ImGui::SeparatorText("子なし");
        if (ImGui::MenuItem("条件")) AddConditionNode();
        if (ImGui::MenuItem("アクション")) AddActionNode();
        if (ImGui::MenuItem("サブツリー")) AddSubTreeNode();

        ImGui::EndPopup();
    }


    ImGui::Separator();

    // 拡縮用のUIボタンと現在の倍率表示
    ImGui::Text("ズーム: %d%%", static_cast<int>(zoom_ * 100.0f));
    ImGui::SameLine();
    if (ImGui::Button(" ＋ ")) { zoom_ += 0.1f; }
    ImGui::SameLine();
    if (ImGui::Button(" － ")) { zoom_ -= 0.1f; }
    ImGui::SameLine();
    if (ImGui::Button("等倍 (100%)")) { zoom_ = 1.0f; }


    // マウスホイール単体での拡縮操作
    if (ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows))
    {
        float wheel = ImGui::GetIO().MouseWheel;
        if (wheel != 0.0f)
        {
            zoom_ += wheel * 0.05f; // まだ速い場合は 0.02f〜0.03f に下げる
        }
    }

    zoom_ = std::clamp(zoom_, 0.4f, 1.5f);

    // ズーム率が変更された場合、画面中心がズレないようパン位置を補正する
    if (zoom_ != prevZoom_)
    {
        float ratio = zoom_ / prevZoom_;
        ImVec2 panning = ImNodes::EditorContextGetPanning();
        ImVec2 viewCenter(ImGui::GetWindowSize().x * 0.5f, ImGui::GetWindowSize().y * 0.5f);

        ImVec2 newPanning(
            viewCenter.x - (viewCenter.x - panning.x) * ratio,
            viewCenter.y - (viewCenter.y - panning.y) * ratio
        );
        ImNodes::EditorContextResetPanning(newPanning);

        for (auto& node : nodes_)
        {
            node.needSetPos = true;
        }
        prevZoom_ = zoom_;
    }


    // ノードエディタのキャンバスを描画
    DrawNodeEditorCanvas();


    // キャンバスのコンテキストメニュー
    if (ImGui::BeginPopup("CanvasContextMenu"))
    {
        ImGui::SeparatorText("ノード追加");

        // Compositesノード追加のためのサブメニュー
        if (ImGui::BeginMenu("子あり"))
        {
            if (ImGui::MenuItem("永続 セレクタ")) AddPersistentSelectorNode();
            if (ImGui::MenuItem("永続 シーケンス")) AddPersistentSequenceNode();
            if (ImGui::MenuItem("再起動 セレクタ")) AddRestartingSelectorNode();
            if (ImGui::MenuItem("再起動 シーケンス")) AddRestartingSequenceNode();
            if (ImGui::MenuItem("ユーティリティ セレクタ")) AddUtilitySelectorNode();
            if (ImGui::MenuItem("重み付きランダムセレクタ")) AddWeightedRandomSelectorNode();
            ImGui::EndMenu();
        }

        // Tasksノード追加のためのサブメニュー
        if (ImGui::BeginMenu("子なし"))
        {
            if (ImGui::MenuItem("条件")) AddConditionNode();
            if (ImGui::MenuItem("アクション")) AddActionNode();
            if (ImGui::MenuItem("サブツリー")) AddSubTreeNode();
            ImGui::EndMenu();
        }

        ImGui::EndPopup();
    }


    // パラメータ調整中はショートカットキーの処理を無効化する
    if (!ImGui::GetIO().WantTextInput && !ImGui::IsAnyItemActive())
    {
        // コピーとペーストの処理
        clipboard_->HandleCopy(nodes_, links_);
        clipboard_->HandlePaste(*this);

        // DeleteキーまたはBackspaceキーが押された場合、選択されているノードを削除する
        if (ImGui::IsKeyPressed(ImGuiKey_Delete) || ImGui::IsKeyPressed(ImGuiKey_Backspace))
        {
            DeleteSelectedNodes();
        }

        // Ctrl+Sで現在のツリーを保存する
        if (ImGui::GetIO().KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_S))
        {
            SaveCurrentTree();
        }

        // Ctrl+ZでUndoを実行
        if (ImGui::GetIO().KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Z) && history_->CanUndo())
        {
            history_->Undo(*this);
            isDirty_ = true;
        }

        // Ctrl+YでRedoを実行
        if (ImGui::GetIO().KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Y) && history_->CanRedo())
        {
            history_->Redo(*this);
            isDirty_ = true;
        }

        // Ctrl + Shift + N で整頓
        if (ImGui::GetIO().KeyCtrl && ImGui::GetIO().KeyShift && ImGui::IsKeyPressed(ImGuiKey_N))
        {
            AutoArrangeNodes();

            // 変更があったのでフラグを立てる
            isDirty_ = true;
        }

        // Homeキー または Ctrl + F でルートノードにカメラを移動
        if (ImGui::IsKeyPressed(ImGuiKey_Home) || (ImGui::GetIO().KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_F)))
        {
            int rootId = FindRootNodeId();
            if (rootId != -1)
            {
                ImNodes::EditorContextMoveToNode(rootId);
            }
        }
    }


    // ピン変数
    int startPin, endPin;

    // ノード間のリンクが作成された場合
    if (ImNodes::IsLinkCreated(&startPin, &endPin))
    {
        int startNodeId = GetNodeIdFromPinId(startPin);
        int endNodeId = GetNodeIdFromPinId(endPin);

        // 自己ループ・無効ノードを拒否
        bool isValid = (startNodeId != -1 && endNodeId != -1 && startNodeId != endNodeId);

        // 既に同じ子ノードへ親リンクがある場合は拒否（木構造を維持）
        if (isValid)
        {
            for (const auto& link : links_)
            {
                if (link.endPinId == endPin)
                {
                    isValid = false;
                    break;
                }
            }
        }

        // 循環参照チェック（endNodeId から startNodeId へ到達できるならループ）
        if (isValid)
        {
            std::vector<int> stack = { endNodeId };
            std::unordered_set<int> visited;
            while (!stack.empty())
            {
                int curr = stack.back();
                stack.pop_back();
                if (curr == startNodeId) { isValid = false; break; }
                if (!visited.insert(curr).second) continue;

                // curr の子ノードをスタックに追加
                for (const auto& link : links_)
                {
                    if (link.startNodeId == curr) stack.push_back(link.endNodeId);
                }
            }
        }

        // リンクが有効な場合のみ追加する
        if (isValid)
        {
            // ノード追加前の状態を履歴に保存する
            history_->SaveHistory(nodes_, links_, currentId_);

            // 新しいリンクを作成して追加
            EditorLink newLink;
            newLink.id = GetNextId();
            newLink.startPinId = startPin;
            newLink.endPinId = endPin;
            newLink.startNodeId = startNodeId;
            newLink.endNodeId = endNodeId;
            links_.push_back(newLink);

            // 変更があったのでフラグを立てる
            isDirty_ = true;
        }
    }


    // リンクが削除された場合
    int linkId;

    // ImNodes::IsLinkDestroyedは削除されたリンクのIDを返す関数
    if (ImNodes::IsLinkDestroyed(&linkId))
    {
        // ノード追加前の状態を履歴に保存する
        history_->SaveHistory(nodes_, links_, currentId_);

        auto it = std::find_if(links_.begin(), links_.end(),
            [linkId](const EditorLink& link) { return link.id == linkId; });
        if (it != links_.end()) {
            links_.erase(it);
        }

        // 変更があったのでフラグを立てる
        isDirty_ = true;
    }

    ImGui::End();

#endif
}

/// @brief プロパティウィンドウを描画する
void BehaviorTreeEditor::DrawPropertyWindow()
{
#ifdef DEVELOPMENT

    // プロパティウィンドウの開始
    ImGui::Begin("ノードプロパティ");

    // 選択されているノードの数を取得
    int numSelected = ImNodes::NumSelectedNodes();

    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ImGui::GetStyle().ItemSpacing.x, 8.0f));

    /*--------------
        操作方法
    --------------*/

    // ショートカットキーの説明
    ImGui::Text("ショートカットキー 一覧");

    // 保存の表示
    ImGui::Text("Ctrl + S : 上書き保存");

    // Undo の表示切り替え
    if (history_->CanUndo())
    {
        ImGui::Text("Ctrl + Z : Undo");
    }
    else
    {
        ImGui::TextColored(ImVec4(0.2f, 0.2f, 0.2f, 1.0f), "Ctrl + Z : Undo (無効)");
    }

    // Redo の表示切り替え
    if (history_->CanRedo())
    {
        ImGui::Text("Ctrl + Y : Redo");
    }
    else
    {
        ImGui::TextColored(ImVec4(0.2f, 0.2f, 0.2f, 1.0f), "Ctrl + Y : Redo (無効)");
    }

    // コピーとペーストの表示切り替え
    if (numSelected > 0)
    {
        ImGui::Text("Ctrl + C : コピー");
        ImGui::Text("Ctrl + V : ペースト");
    }
    else
    {
        ImGui::TextColored(ImVec4(0.2f, 0.2f, 0.2f, 1.0f), "Ctrl + C : コピー (ノード選択時のみ有効)");
        ImGui::TextColored(ImVec4(0.2f, 0.2f, 0.2f, 1.0f), "Ctrl + V : ペースト (コピーしたノードがある場合のみ有効)");
    }

    // リンク（接続線）の削除
    if (ImNodes::NumSelectedLinks() > 0)
    {
        ImGui::Text("Ctrl + 左クリック : リンク（接続線）削除");
    }
    else
    {
        ImGui::TextColored(ImVec4(0.2f, 0.2f, 0.2f, 1.0f), "Ctrl + 左クリック : リンク（接続線）削除 (リンク選択時のみ有効)");
    }

    // ノード削除の表示切り替え
    if (numSelected > 0)
    {
        ImGui::Text("Delete / Backspace : ノード削除");
    }
    else
    {
        ImGui::TextColored(ImVec4(0.2f, 0.2f, 0.2f, 1.0f), "Delete / Backspace : ノード削除 (ノード選択時のみ有効)");
    }

    // ノード自動整列の表示
    ImGui::Text("Ctrl + Shift + N : ノード自動整列");

    // ルートノードにカメラを移動
    ImGui::Text("Ctrl + F : ルートノードにカメラを移動");

    ImGui::Separator();



    /*------------------
        パラメータ調整
    ------------------*/

    // 履歴と変更フラグをまとめて処理するラムダ関数
    auto HistorySaveIfChanged = [this]() {if (ImGui::IsItemActivated()) { history_->SaveHistory(nodes_, links_, currentId_); isDirty_ = true; }};

    if (numSelected == 1)
    {
        // 1つだけ選択されている場合、そのノードのIDを取得
        int selectedNodeId;
        ImNodes::GetSelectedNodes(&selectedNodeId);

        // IDからノードを検索
        auto it = std::find_if(nodes_.begin(), nodes_.end(),
            [selectedNodeId](const EditorNode& n) { return n.id == selectedNodeId; });

        if (it != nodes_.end())
        {
            EditorNode& node = *it;

            // ノードの種類などを表示
            ImGui::Text("ノード ID: %d", node.id);
            ImGui::Separator();

            // ノード名の編集UI
            ImGui::InputText("ノード名", node.name, sizeof(node.name));
            HistorySaveIfChanged();

            // ノードの種類に応じて、パラメータ設定UIをここで描画する
            if (node.type == EditorNodeType::Condition)
            {
                DrawConditionNodeSettings(node);
            }
            else if (node.type == EditorNodeType::Action)
            {
                DrawActionNodeSettings(node);
            }
            else if (node.type == EditorNodeType::UtilitySelector)
            {
                DrawUtilitySelectorNodeSettings(node);
            }
            else if (node.type == EditorNodeType::WeightedRandomSelector)
            {
                DrawWeightedRandomSelectorNodeSettings(node);
            }
            else if (node.type == EditorNodeType::SubTree)
            {
                DrawSubTreeNodeSettings(node);
            }
            else
            {
                // それ以外のノードタイプには特に設定項目がないので、その旨を表示
                ImGui::Text("このノードタイプには編集可能なプロパティがありません");
            }
        }
    }
    else if (numSelected > 1)
    {
        // 複数選択時のメッセージ
        ImGui::Text("複数のノードが選択されています");
        ImGui::Text("プロパティを編集するには、1つのノードのみを選択してください");
    }
    else
    {
        // 未選択時のメッセージ
        ImGui::Text("ノードが選択されていません");
    }

    ImGui::PopStyleVar();

    ImGui::End();

#endif
}

/// @brief　プロジェクトウィンドウを描画する
void BehaviorTreeEditor::DrawProjectWindow()
{
#ifdef DEVELOPMENT

    ImGui::Begin("ツリープロジェクトアセット");

    // 次に読み込むファイル名を保留するための変数
    bool requestSavePopup = false;

    // 新規ツリーボタン
    if (ImGui::Button("新規ツリー"))
    {
        ImGui::OpenPopup("New Tree Popup");
    }

    // 新規ツリーポップアップ
    if (ImGui::BeginPopup("New Tree Popup"))
    {
        // 新しいツリーのファイル名入力
        static char sNewFileName[64] = "";
        ImGui::InputText("ファイル名", sNewFileName, 64);

        // 新しいツリーを作成する前に、未保存の変更があるかどうかを確認する
        if (ImGui::Button("作成"))
        {
            if (isDirty_)
            {
                // 未保存の変更があれば保留
                pendingFileName_ = sNewFileName;
                isPendingNewTree_ = true;
                ImGui::OpenPopup("SaveConfirmationPopup");
                requestSavePopup = true;
            }
            else
            {
                // 変更がなければそのまま作成
                currentFileName_ = sNewFileName;
                ClearEditor();
                SaveCurrentTree();
                isDirty_ = false;
            }
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    ImGui::Separator();

    // 保存されているツリーの一覧を表示
    ImGui::Text("保存ツリー :");
    auto files = projectManager_.GetFileList();
    ImGui::Spacing();

    // グリッドレイアウトの計算
    float thumbnailSize = 64.0f;
    float padding = 16.0f;
    float cellSize = thumbnailSize + padding;
    float panelWidth = ImGui::GetContentRegionAvail().x;

    // ウィンドウ幅に収まる列数を計算（最低1列）
    int columnCount = std::max(1, static_cast<int>(panelWidth / cellSize));

    // ポップアップを開くための状態管理変数
    static std::string sFileToCopy = "";
    static std::string sFileToDelete = "";
    static std::string sFileToRename = "";

    // ImGuiのテーブルを使用してグリッドレイアウトを作成
    if (ImGui::BeginTable("AssetGrid", columnCount))
    {
        for (const auto& file : files)
        {
            // 次の列に移動
            ImGui::TableNextColumn();
            ImGui::PushID(file.c_str());

            // アイコンが選択されているかどうかのハイライト（背景色）
            bool isSelected = (currentFileName_ == file);
            if (isSelected)
            {
                ImGui::TableSetBgColor(ImGuiTableBgTarget_CellBg, ImGui::GetColorU32(ImVec4(0.3f, 0.5f, 0.8f, 0.5f)));
            }

            // アイコンまたはボタンがクリックされたときの処理
            if (ImGui::Button(file.c_str()))
            {
                if (isDirty_ && currentFileName_ != file)
                {
                    // 未保存の変更があれば保留してポップアップを開く
                    pendingFileName_ = file;
                    isPendingNewTree_ = false;
                    requestSavePopup = true;
                }
                else
                {
                    LoadTree(file);
                }
            }

            // アイコンまたはボタンを右クリックしたときのコンテキストメニュー
            if (ImGui::BeginPopupContextItem("FileContextMenu"))
            {
                // 現在のファイルが選択されているかどうかを判定する変数
                bool isCurrentFile = (currentFileName_ == file);

                // Saveは現在のファイルが選択されているときのみ表示
                if (ImGui::MenuItem("保存", "Ctrl+S", false, isCurrentFile))
                {
                    SaveCurrentTree();
                }

                // Loadは常に表示
                if (ImGui::MenuItem("読み込み"))
                {
                    LoadTree(file);
                }

                ImGui::Separator();

                // Renameは常に表示
                if (ImGui::MenuItem("名前を変更"))
                {
                    sFileToRename = file;
                }

                // Copyは常に表示
                if (ImGui::MenuItem("コピー"))
                {
                    sFileToCopy = file;
                }

                // Deleteは危険な操作なので、赤いテキストで表示して強調する
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.3f, 0.3f, 1.0f));
                if (ImGui::MenuItem("削除"))
                {
                    sFileToDelete = file;
                }

                ImGui::PopStyleColor();

                ImGui::EndPopup();
            }

            // ファイル名をアイコンの下に表示
            ImGui::TextWrapped("%s", file.c_str());

            ImGui::PopID();
        }

        ImGui::EndTable();
    }


    // 名前の変更用のポップアップ
    if (!sFileToRename.empty())
    {
        ImGui::OpenPopup("RenamePopup");
    }

    if (ImGui::BeginPopup("RenamePopup"))
    {
        static char sNewFileName[64] = "";
        ImGui::Text("'%s' の新しい名前:", sFileToRename.c_str());
        ImGui::InputText("新規ファイル名", sNewFileName, 64);

        if (ImGui::Button("変更実行"))
        {
            if (strlen(sNewFileName) > 0)
            {
                // BehaviorTreeProjectManager に RenameProjectFile メソッドがある場合の想定
                projectManager_.RenameProjectFile(sFileToRename, sNewFileName);

                // 名前を変更したファイルが現在開いているファイルだった場合、内部のファイル名も更新する
                if (currentFileName_ == sFileToRename)
                {
                    currentFileName_ = sNewFileName;
                }

                sFileToRename = "";
                memset(sNewFileName, 0, sizeof(sNewFileName)); // 入力バッファのクリア
                ImGui::CloseCurrentPopup();
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("キャンセル"))
        {
            sFileToRename = "";
            memset(sNewFileName, 0, sizeof(sNewFileName)); // 入力バッファのクリア
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }


    // 未保存の変更がある場合、保存確認のポップアップを開く
    if (requestSavePopup)
    {
        ImGui::OpenPopup("SaveConfirmationPopup");
    }

    // 保存確認のポップアップ
    if (ImGui::BeginPopupModal("SaveConfirmationPopup", NULL, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::Text("未保存の変更があります。\n現在のツリーを保存しますか？");
        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        // [セーブボタン] 現在の状態を保存してから、保留していた操作を実行する
        if (ImGui::Button("保存", ImVec2(120, 0)))
        {
            // 保存
            SaveCurrentTree();

            if (isPendingNewTree_)
            {
                // 保留していたのが「新規作成」だった場合
                currentFileName_ = pendingFileName_;
                ClearEditor();
                SaveCurrentTree();
            }
            else
            {
                // 保留していたのが「別のファイルの読み込み」だった場合
                LoadTree(pendingFileName_);
            }
            ImGui::CloseCurrentPopup();
        }

        ImGui::SameLine();

        // [キャンセルボタン] 保存せずに保留していた操作を実行する
        if (ImGui::Button("キャンセル", ImVec2(100, 0)))
        {
            if (isPendingNewTree_)
            {
                // 保存せずに新規作成へ進む
                currentFileName_ = pendingFileName_;
                ClearEditor();
                SaveCurrentTree();
            }
            else
            {
                // 保存せずにクリックしたファイルを読み込む
                LoadTree(pendingFileName_);
            }

            // フラグ類をリセットしてポップアップを閉じる
            pendingFileName_ = "";
            isPendingNewTree_ = false;
            isDirty_ = false;
            ImGui::CloseCurrentPopup();
        }

        ImGui::SameLine();

        // [戻るボタン] 何もせずに保留していた操作をキャンセルしてポップアップを閉じる
        if (ImGui::Button("Back", ImVec2(100, 0)))
        {
            // 何もせず、保留データだけクリアしてポップアップを閉じる
            pendingFileName_ = "";
            isPendingNewTree_ = false;
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }


    // コピー用のポップアップ
    if (!sFileToCopy.empty())
    {
        ImGui::OpenPopup("CopyPopup");
    }

    // コピー用のポップアップの内容
    if (ImGui::BeginPopup("CopyPopup"))
    {
        // コピー先のファイル名を入力するためのテキストボックス
        static char sNewFileName[64] = "";
        ImGui::Text("コピー '%s' から:", sFileToCopy.c_str());
        ImGui::InputText("新規ファイル名", sNewFileName, 64);

        // コピー実行ボタンとキャンセルボタン
        if (ImGui::Button("コピー実行"))
        {
            if (strlen(sNewFileName) > 0)
            {
                projectManager_.CopyProjectFile(sFileToCopy, sNewFileName);
                sFileToCopy = "";
                memset(sNewFileName, 0, sizeof(sNewFileName));
                ImGui::CloseCurrentPopup();
            }
        }
        ImGui::SameLine();

        // コピー操作は危険な操作ではないので、通常のボタンでキャンセルを表示
        if (ImGui::Button("キャンセル"))
        {
            sFileToCopy = "";
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    // 削除用のポップアップ
    if (!sFileToDelete.empty())
    {
        ImGui::OpenPopup("DeletePopup");
    }

    // 削除用のポップアップの内容
    if (ImGui::BeginPopupModal("DeletePopup", NULL, ImGuiWindowFlags_AlwaysAutoResize))
    {
        // 重要な操作なので、赤いテキストで警告を表示して強調する
        ImGui::Text("'%s' を削除してもよろしいですか？", sFileToDelete.c_str());
        ImGui::Separator();

        // 削除実行ボタンは赤いテキストで表示して強調する
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.3f, 0.3f, 1.0f));
        if (ImGui::Button("削除", ImVec2(120, 0)))
        {
            projectManager_.DeleteProjectFile(sFileToDelete);
            if (currentFileName_ == sFileToDelete)
            {
                ClearEditor();
                currentFileName_ = "";
            }
            sFileToDelete = "";
            ImGui::CloseCurrentPopup();
        }
        ImGui::PopStyleColor();

        ImGui::SetItemDefaultFocus();
        ImGui::SameLine();

        // 削除操作は危険な操作なので、赤いテキストで表示して強調する
        if (ImGui::Button("キャンセル", ImVec2(120, 0)))
        {
            sFileToDelete = "";
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    ImGui::End();

#endif
}

/// @brief ノードエディタのキャンバスを描画する
void BehaviorTreeEditor::DrawNodeEditorCanvas()
{
    // ノードIDをキー、子ノードIDのリストを値とする隣接リストを作成
    std::unordered_map<int, std::vector<int>> adjList;

    // すべてのリンクを処理して隣接リストを構築
    for (const auto& link : links_)
    {
        // リンクの開始ピンと終了ピンが出力ピンか入力ピンかを判定
        int startNode = link.startNodeId;
        int endNode = link.endNodeId;

        // どちらも有効なノードIDが取得できた場合のみ隣接リストに追加
        if (startNode != -1 && endNode != -1)
        {
            adjList[startNode].push_back(endNode);
        }
    }

    // ノードの展開状態を管理するためのセット
    std::unordered_set<int> hiddenNodes;

    // ノードを非表示にするためのDFS関数
    std::function<void(int)> dfsHide = [&](int nodeID)
        {
            // 子ノードがいない場合は終了
            if (adjList.find(nodeID) == adjList.end()) return;

            // 子ノードをすべて非表示にする
            for (int childID : adjList[nodeID])
            {
                if (hiddenNodes.find(childID) == hiddenNodes.end())
                {
                    hiddenNodes.insert(childID);
                    dfsHide(childID);
                }
            }
        };

    // 折りたたまれているノードの子ノードをすべて非表示にする
    for (const auto& node : nodes_)
    {
        if (node.isCollapsed)
            dfsHide(node.id);
    }

    // ノードの位置を更新する必要があるかどうかを示すフラグをリセットする
    for (auto& node : nodes_)
    {
        if (hiddenNodes.count(node.id) > 0)
            node.needSetPos = true;
    }

    // ImGuiのスタイルを取得して、ズーム率に応じてフレームパディングとアイテム間隔を調整する
    ImGuiStyle& style = ImGui::GetStyle();
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(style.FramePadding.x * zoom_, style.FramePadding.y * zoom_));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(style.ItemSpacing.x * zoom_, style.ItemSpacing.y * zoom_));

    // 専用コンテキストが未作成なら作成
    if (!editorContext_)
    {
        editorContext_ = ImNodes::EditorContextCreate();
    }

    // ビューア用コンテキストに切り替え
    ImNodes::EditorContextSet(editorContext_);

    // ノードエディタの開始
    ImNodes::BeginNodeEditor();

    // ズーム率をImGuiに設定する
    ImGui::SetWindowFontScale(zoom_);

    // 特定のノードをエディタウィンドウの中心に配置する処理を行う
    if (pendingCenterNodeId_ != -1)
    {
        // エディタウィンドウの現在の中心（ウィンドウ相対）を計算
        ImVec2 viewCenter = ImVec2(ImGui::GetWindowSize().x * 0.5f, ImGui::GetWindowSize().y * 0.5f);

        // ImNodes の現在のスクロール（パン）量を取得
        ImVec2 panning = ImNodes::EditorContextGetPanning();

        // スクロール状態を考慮した「グリッド空間上の中心座標」を算出
        ImVec2 gridCenter = ImVec2(viewCenter.x - panning.x, viewCenter.y - panning.y);

        // 保留されているノードIDに対応するノードの位置を、グリッド空間上の中心座標に設定する
        for (auto& node : nodes_)
        {
            if (node.id == pendingCenterNodeId_)
            {
                node.pos.x = gridCenter.x / zoom_;
                node.pos.y = gridCenter.y / zoom_;
                node.needSetPos = true;
                break;
            }
        }

        // 保留状態を解除
        pendingCenterNodeId_ = -1;
    }

    // 折りたたみボタンが押されたノードのIDを保持する
    int toggleCollapsedNodeId = -1;

    // ノードの描画
    for (auto& node : nodes_)
    {
        // ノードが非表示のセットに含まれている場合は描画をスキップする
        if (hiddenNodes.count(node.id) > 0) continue;

        // ノードの位置をImNodesに設定する必要がある場合は、ズーム率を考慮して位置を設定する
        if (node.needSetPos)
        {
            ImNodes::SetNodeGridSpacePos(node.id, ImVec2(node.pos.x * zoom_, node.pos.y * zoom_));
            node.needSetPos = false;
        }

        // ノードの開始
        ImNodes::BeginNode(node.id);


        // ノードタイトルの描画
        ImNodes::BeginNodeTitleBar();

        // セレクタノードとシーケンスノードの場合は、折りたたみ/展開のトグルボタンを描画する
        if (node.type == EditorNodeType::PersistentSelector || node.type == EditorNodeType::RestartingSelector ||
            node.type == EditorNodeType::PersistentSequence || node.type == EditorNodeType::RestartingSequence ||
            node.type == EditorNodeType::UtilitySelector || node.type == EditorNodeType::WeightedRandomSelector)
        {
            if (ImGui::ArrowButton(node.isCollapsed ? "+" : "-", node.isCollapsed ? ImGuiDir_Right : ImGuiDir_Down))
            {
                // タイトルバーの折りたたみ/展開ボタンがクリックされたので、そのノードのIDを保持する
                toggleCollapsedNodeId = node.id;
            }
        }

        // ノード名の描画 名前が空文字の場合は、ノードの種類に応じたデフォルト名を表示する
        if (node.name[0] == '\0')
        {
            if (node.type == EditorNodeType::PersistentSelector) ImGui::TextUnformatted("永続セレクタ");
            if (node.type == EditorNodeType::PersistentSequence) ImGui::TextUnformatted("永続シーケンス");
            if (node.type == EditorNodeType::RestartingSelector) ImGui::TextUnformatted("再起動セレクタ");
            if (node.type == EditorNodeType::RestartingSequence) ImGui::TextUnformatted("再起動シーケンス");
            if (node.type == EditorNodeType::UtilitySelector) ImGui::TextUnformatted("ユーティリティセレクタ");
            if (node.type == EditorNodeType::WeightedRandomSelector) ImGui::TextUnformatted("重み付きランダムセレクタ");
            if (node.type == EditorNodeType::Condition) ImGui::TextUnformatted("条件");
            if (node.type == EditorNodeType::Action)ImGui::TextUnformatted("アクション");
            if (node.type == EditorNodeType::SubTree) ImGui::TextUnformatted("サブツリー");
        }
        else
        {
            ImGui::TextUnformatted(node.name);
        }
        ImNodes::EndNodeTitleBar();


        // 入力ピンの描画
        ImNodes::BeginInputAttribute(node.inputPinId);
        ImGui::Text("In");
        ImNodes::EndInputAttribute();

        // ノードの内容の描画
        DrawNodeContent(node);

        // ノードの終了
        ImNodes::EndNode();

        // ノードの位置をImNodesから取得してノードデータに保存する
        ImVec2 currentPos = ImNodes::GetNodeGridSpacePos(node.id);
        if (currentPos.x > -99999.0f && currentPos.y > -99999.0f)
        {
            float realX = currentPos.x / zoom_;
            float realY = currentPos.y / zoom_;

            constexpr float kPosEpsilon = 0.01f;
            if (std::fabs(node.pos.x - realX) > kPosEpsilon || std::fabs(node.pos.y - realY) > kPosEpsilon)
            {
                isDirty_ = true;
                node.pos.x = realX;
                node.pos.y = realY;
            }
        }
    }

    // リンクの描画
    for (auto& link : links_)
    {
        int startNode = link.startNodeId;
        int endNode = link.endNodeId;

        // どちらも有効なノードIDが取得できない場合は描画をスキップする
        if (hiddenNodes.count(startNode) > 0 || hiddenNodes.count(endNode) > 0)continue;

        // リンクを描画する
        ImNodes::Link(link.id, link.startPinId, link.endPinId);
    }

    // キャンバスの空いている部分を右クリックしたときのコンテキストメニューを開くためのフラグ
    bool shouldOpenPopup = false;
    if (ImNodes::IsEditorHovered() && ImGui::IsMouseReleased(ImGuiMouseButton_Right))
    {
        shouldOpenPopup = true;
    }


    // ノードエディタの終了
    ImNodes::EndNodeEditor();

    // ImGuiのスタイルを元に戻す
    ImGui::PopStyleVar(2);

    // ImGuiのフォントスケールを元に戻す
    ImGui::SetWindowFontScale(1.0f);

    // 折りたたみ/展開のトグルボタンがクリックされたノードがある場合は、そのノードの折りたたみ状態を変更する
    if (toggleCollapsedNodeId != -1)
    {
        // ノードの折りたたみ状態を変更する前の状態を履歴に保存する
        history_->SaveHistory(nodes_, links_, currentId_);
        isDirty_ = true;

        // 対象のノードを見つけて折りたたみ状態をトグルする
        auto it = std::find_if(nodes_.begin(), nodes_.end(), [toggleCollapsedNodeId](const EditorNode& n) { return n.id == toggleCollapsedNodeId; });
        if (it != nodes_.end())it->isCollapsed = !it->isCollapsed;
    }


    // リンクがホバーされているかどうかを取得するための変数
    int hoveredLinkId;

    // リンクがホバーされている場合は、Ctrlキーが押されていて、かつ左クリックされた瞬間かどうかを判定する
    if (ImNodes::IsLinkHovered(&hoveredLinkId))
    {
        // Ctrlキーが押されていて、かつ左クリックされた瞬間か判定
        if (ImGui::GetIO().KeyCtrl && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
        {
            // 削除前の状態を履歴に保存 (Undo対応)
            history_->SaveHistory(nodes_, links_, currentId_);

            // 対象のリンクIDを持つ要素を links_ から削除
            links_.erase(std::remove_if(links_.begin(), links_.end(),
                [hoveredLinkId](const EditorLink& link)
                {
                    return link.id == hoveredLinkId;
                }), links_.end());

            // 変更があったのでフラグを立てる
            isDirty_ = true;
        }
    }


    // キャンバスの空いている部分を右クリックしたときのコンテキストメニューを開く
    if (shouldOpenPopup)
    {
        ImGui::OpenPopup("CanvasContextMenu");
    }

    // 現在のフレームで展開されているノードのIDを更新する
    prevHiddenNodes_ = hiddenNodes;
}

/// @brief ノードの内容を描画する
/// @param node 
void BehaviorTreeEditor::DrawNodeContent(EditorNode& node)
{
    // 出力ピンの描画 閉じられていないセレクタノードとシーケンスノードのみ出力ピンを描画する
    if (!node.isCollapsed &&
        (node.type == EditorNodeType::PersistentSelector || node.type == EditorNodeType::RestartingSelector ||
            node.type == EditorNodeType::PersistentSequence || node.type == EditorNodeType::RestartingSequence ||
            node.type == EditorNodeType::UtilitySelector || node.type == EditorNodeType::WeightedRandomSelector))
    {
        ImNodes::BeginOutputAttribute(node.outputPinId);

        // 出力ピンを右側に配置するためにインデントを追加
        ImGui::Indent(60.0f * zoom_);
        ImGui::Text("Out");
        ImNodes::EndOutputAttribute();
    }

    // サブツリーノードの場合はサブツリーのファイル名を表示
    if (node.type == EditorNodeType::SubTree)
    {
        if (node.subTreeFileName[0] != '\0')
        {
            ImGui::Text("サブツリー: %s", node.subTreeFileName);
        }
        else
        {
            ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "未設定のサブツリー");
        }
    }
}

/// @brief Utilityセレクタノードの設定UIを描画する
/// @param node 
void BehaviorTreeEditor::DrawUtilitySelectorNodeSettings(EditorNode& node)
{
    ImGui::SeparatorText("ユーティリティスクリプト設定");
    DrawScriptClassFilterCombo();

    auto* scriptSystem = Engine::GetInstance()->GetScriptSystem();
    if (!scriptSystem) return;

    auto methods = scriptSystem->GetBehaviorTreeMethods(
        Detail::ScriptSystem::BTMethodType::Utility, filterScriptClassName_);

    ImGui::Separator();
    ImGui::Text("子ノードごとの評価関数設定 :");

    bool hasChildren = false;
    for (const auto& link : links_)
    {
        if (link.startNodeId == node.id)
        {
            hasChildren = true;
            int childId = link.endNodeId;

            // 子ノードの表示名を取得
            std::string childName = "Node ID: " + std::to_string(childId);
            auto childIt = std::find_if(nodes_.begin(), nodes_.end(),
                [childId](const EditorNode& n) { return n.id == childId; });
            if (childIt != nodes_.end() && childIt->name[0] != '\0')
            {
                childName = childIt->name;
            }

            ImGui::Text("▶ %s", childName.c_str());

            // 子ノードIDごとにマップへアクセスしてコンボボックスを描画
            std::string comboLabel = "評価関数##UtilityCombo_" + std::to_string(childId);
            DrawScriptMethodCombo(comboLabel.c_str(), node.childUtilityMethodMap[childId], methods);

            ImGui::Spacing();
        }
    }

    if (!hasChildren)
    {
        ImGui::TextDisabled("※接続されている子ノードがありません");
    }
}

/// @brief 重み付きランダムセレクタノードの設定UIを描画する
/// @param node 
void BehaviorTreeEditor::DrawWeightedRandomSelectorNodeSettings(EditorNode& node)
{
    ImGui::Text("子ノードの重み設定 :");
    ImGui::Separator();

    // 履歴と変更フラグをまとめて処理するラムダ関数
    auto HistorySaveIfChanged = [this]() {if (ImGui::IsItemActivated()) { history_->SaveHistory(nodes_, links_, currentId_);isDirty_ = true; }};

    bool hasChildren = false;

    // エディタ上のすべての接続線（リンク）から、このノードが出発点（親）になっているものを探す
    for (const auto& link : links_)
    {
        if (link.startNodeId == node.id)
        {
            hasChildren = true;
            int childId = link.endNodeId; // 繋がっている子ノードのID

            if (node.childWeightMap.find(childId) == node.childWeightMap.end())
            {
                node.childWeightMap[childId] = 1.0f; // デフォルトの重みを1.0に設定
            }

            // UIをわかりやすくするため、子ノードの名前を取得する（Action名など）
            std::string childName = "Node ID: " + std::to_string(childId);
            auto childIt = std::find_if(nodes_.begin(), nodes_.end(), [childId](const EditorNode& n) { return n.id == childId; });
            if (childIt != nodes_.end())
            {
                childName = childIt->name;
            }

            // 子ノードの名前を表示
            ImGui::Text("▶ %s", childName.c_str());

            // スライダーの描画
            ImGui::SliderFloat(("##WeightSlider_" + std::to_string(childId)).c_str(), &node.childWeightMap[childId], 0.0f, 1.0f, "%.2f");
            HistorySaveIfChanged();

            // 少し隙間を空ける
            ImGui::Spacing();
        }
    }

    if (!hasChildren)
    {
        ImGui::TextDisabled("※接続されている子ノードがありません");
    }
}

/// @brief 条件ノードの設定UIを描画する
/// @param node 
void BehaviorTreeEditor::DrawConditionNodeSettings(EditorNode& node)
{
    ImGui::SeparatorText("条件スクリプト設定");
    DrawScriptClassFilterCombo();

    auto* scriptSystem = Engine::GetInstance()->GetScriptSystem();
    if (!scriptSystem) return;

    auto methods = scriptSystem->GetBehaviorTreeMethods(
        Detail::ScriptSystem::BTMethodType::Condition, filterScriptClassName_);

    if (DrawScriptMethodCombo("条件関数##ConditionCombo", node.scriptMethodName, methods))
    {
        // ノード名が未設定なら選択した関数名を自動入力
        if (node.name[0] == '\0' && !node.scriptMethodName.empty())
        {
            strncpy_s(node.name, node.scriptMethodName.c_str(), sizeof(node.name) - 1);
        }
    }
}

/// @brief アクションノードの設定UIを描画する
/// @param node 
void BehaviorTreeEditor::DrawActionNodeSettings(EditorNode& node)
{
    ImGui::SeparatorText("アクションスクリプト設定");
    DrawScriptClassFilterCombo();

    auto* scriptSystem = Engine::GetInstance()->GetScriptSystem();
    if (!scriptSystem) return;

    auto methods = scriptSystem->GetBehaviorTreeMethods(
        Detail::ScriptSystem::BTMethodType::Action, filterScriptClassName_);

    if (DrawScriptMethodCombo("アクション##ActionCombo", node.scriptMethodName, methods))
    {
        if (node.name[0] == '\0' && !node.scriptMethodName.empty())
        {
            strncpy_s(node.name, node.scriptMethodName.c_str(), sizeof(node.name) - 1);
        }
    }
}

/// @brief サブツリーノードの設定UIを描画する
/// @param node 
void BehaviorTreeEditor::DrawSubTreeNodeSettings(EditorNode& node)
{
    ImGui::Text("参照サブツリー :");

    // すべてのサブツリーファイル名を取得する
    std::vector<std::string> files = GetBehaviorTreeFileList();

    // 現在編集中のファイル名はリストから除外する
    files.erase(std::remove(files.begin(), files.end(), currentFileName_), files.end());

    if (files.empty())
    {
        ImGui::TextDisabled("※選択できるサブツリーがありません");
        return;
    }

    // 現在選択されているサブツリーファイル名のインデックスを取得する
    int currentItem = -1;
    for (int i = 0; i < static_cast<int>(files.size()); ++i)
    {
        if (files[i] == node.subTreeFileName)
        {
            currentItem = i;
            break;
        }
    }

    // コンボボックスの描画
    const char* previewValue = (currentItem >= 0) ? files[currentItem].c_str() : "サブツリーを選択...";

    // ImGuiでは同じラベルのUIが複数あるとバグるため、ラベル名にIDを混ぜて一意にする
    if (ImGui::BeginCombo("##SubTreeCombo", previewValue))
    {
        for (int i = 0; i < static_cast<int>(files.size()); ++i)
        {
            const bool isSelected = (currentItem == i);

            // 選択肢をクリックした時の処理
            if (ImGui::Selectable(files[i].c_str(), isSelected))
            {
                // アンドゥ用履歴保存
                history_->SaveHistory(nodes_, links_, currentId_);

                // 選択されたファイル名をノードに保存
                strncpy_s(node.subTreeFileName, files[i].c_str(), sizeof(node.subTreeFileName) - 1);

                // サブツリーノードの名前が空の場合は、ファイル名をノード名として設定する
                if (node.name[0] == '\0')
                    strncpy_s(node.name, files[i].c_str(), sizeof(node.name) - 1);

                // 変更フラグを立てる
                isDirty_ = true;
            }

            // コンボボックスを開いた時に、現在選択中のアイテムにフォーカスを当てる
            if (isSelected)
                ImGui::SetItemDefaultFocus();
        }

        ImGui::EndCombo();
    }
}

/// @brief スクリプトメソッド選択用のコンボボックスを描画する
/// @param label 
/// @param targetMethodName 
/// @param methods 
/// @return 
bool BehaviorTreeEditor::DrawScriptMethodCombo(const char* label, std::string& targetMethodName, const std::vector<std::string>& methods)
{
    bool changed = false;

    // 現在の設定値がリスト内に存在するかチェック（リネーム・削除時の警告表示用）
    bool existsInList = targetMethodName.empty() ||
        (std::find(methods.begin(), methods.end(), targetMethodName) != methods.end());

    const char* preview = targetMethodName.empty() ? "メソッドを選択..." : targetMethodName.c_str();

    if (!existsInList)
    {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.4f, 0.4f, 1.0f));
    }

    if (ImGui::BeginCombo(label, preview))
    {
        if (!existsInList) ImGui::PopStyleColor(); // ドロップダウン内は通常色に戻す

        // 未設定に戻す選択肢
        if (ImGui::Selectable("(なし)", targetMethodName.empty()))
        {
            if (!targetMethodName.empty())
            {
                history_->SaveHistory(nodes_, links_, currentId_);
                targetMethodName.clear();
                isDirty_ = true;
                changed = true;
            }
        }

        for (const auto& method : methods)
        {
            bool isSelected = (targetMethodName == method);
            if (ImGui::Selectable(method.c_str(), isSelected))
            {
                if (!isSelected)
                {
                    history_->SaveHistory(nodes_, links_, currentId_);
                    targetMethodName = method;
                    isDirty_ = true;
                    changed = true;
                }
            }
            if (isSelected) ImGui::SetItemDefaultFocus();
        }

        ImGui::EndCombo();
    }
    else if (!existsInList)
    {
        ImGui::PopStyleColor();
    }

    if (!existsInList)
    {
        ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "※スクリプト内に該当メソッドが見つかりません");
    }

    if (methods.empty())
    {
        ImGui::TextDisabled("※利用可能なメソッドがロードされていません");
    }

    return changed;
}

/// @brief 対象スクリプトクラスの絞り込みコンボボックスを描画する
void BehaviorTreeEditor::DrawScriptClassFilterCombo()
{
    auto* engine = Engine::GetInstance();
    if (!engine || !engine->GetScriptSystem()) return;

    auto classNames = engine->GetScriptSystem()->GetLoadedScriptClassNames();
    const char* preview = filterScriptClassName_.empty() ? "すべて表示" : filterScriptClassName_.c_str();

    if (ImGui::BeginCombo("参照クラス", preview))
    {
        bool isAllSelected = filterScriptClassName_.empty();
        if (ImGui::Selectable("すべて表示", isAllSelected))
        {
            filterScriptClassName_.clear();
        }
        if (isAllSelected) ImGui::SetItemDefaultFocus();

        for (const auto& className : classNames)
        {
            bool isSelected = (filterScriptClassName_ == className);
            if (ImGui::Selectable(className.c_str(), isSelected))
            {
                filterScriptClassName_ = className;
            }
            if (isSelected) ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
    }
}
