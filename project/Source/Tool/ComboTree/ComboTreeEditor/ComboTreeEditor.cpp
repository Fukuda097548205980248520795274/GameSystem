#include "ComboTreeEditor.hpp"
#include "Engine.hpp"
#include "ComboTreeSerializer/ComboTreeSerializer.hpp"
#include "ComboTreeFactory/ComboTreeFactory.hpp"

#include <unordered_set>

using json = nlohmann::json;

/// @brief コンストラクタ
ComboTreeEditor::ComboTreeEditor()
{
    // プロジェクトマネージャー、クリップボード、履歴管理クラスのインスタンスを作成
    projectManager_ = std::make_unique<ComboTreeProjectManager>();
    clipboard_ = std::make_unique<ComboTreeEditorClipboard>();
    history_ = std::make_unique<ComboTreeEditorHistory>();
}

/// @brief ノードを追加する
/// @param type 
void ComboTreeEditor::AddNode()
{
    // 変更があったことを通知
    HandleChange();

    // 新しいノードを作成
    ComboEditorNode node;
    node.id = GetNextId();
    node.inputPinId = GetNextId();

    // デフォルトで1つ分岐ピンを用意しておく
    ComboEditorBranch defaultBranch;
    defaultBranch.pinId = GetNextId();
    node.branches.push_back(std::move(defaultBranch));

    // 現在のウィンドウ（ノードエディタ）の位置とサイズを取得して中央の座標を計算
    ImVec2 windowPos = ImGui::GetWindowPos();
    ImVec2 windowSize = ImGui::GetWindowSize();
    ImVec2 centerPos = ImVec2(windowPos.x + windowSize.x * 0.5f, windowPos.y + windowSize.y * 0.5f);

    // ImNodesのAPIを使って、いま見えている画面の中央座標にノードを配置する
    ImNodes::SetNodeScreenSpacePos(node.id, centerPos);

    // 無効な座標を設定しておく
    node.pos = ImVec2(-99999.0f, -99999.0f);

    // ノードを配列に追加
    nodes_.push_back(node);
}

/// @brief エディタ上のノードとリンクからビヘイビアツリーを生成する
/// @param fileName 
/// @return 
std::unique_ptr<ComboTree> ComboTreeEditor::CreateTree(const std::string& fileName, Entity entity)
{
    std::vector<ComboEditorNode> nodes;
    std::vector<ComboEditorLink> links;

    bool isLoaded = LoadJson(nodes, links, fileName);

    // バイナリファイルが存在しない場合はJSONファイルから読み込む
    if (!isLoaded)
    {
        isLoaded = LoadJson(nodes, links, fileName);

        // jsonファイルも存在しない場合はnullptrを返す
        if (!isLoaded)return nullptr;
    }

    return ComboTreeFactory::CreateTree(nodes, links, entity);
}

/// @brief エディタを初期状態にリセットする
void ComboTreeEditor::ClearEditor()
{
    nodes_.clear();
    links_.clear();
    currentId_ = 1;

    // 選択状態のクリア（ファイル切り替え時のゴミ残り防止）
    ImNodes::ClearNodeSelection();
    ImNodes::ClearLinkSelection();

    // 履歴もクリア
    history_->Clear();
}

/// @brief ファイルにコンボツリーを保存する
/// @param filePath 
void ComboTreeEditor::SaveToFile()
{
    // 現在のファイル名が空の場合は保存しない
    if (currentFileName_.empty()) return;

    // JSONファイルとして保存
    ToJson(nodes_, links_, currentFileName_);
}

/// @brief ファイルからコンボツリーを読み込む
/// @param filePath 
void ComboTreeEditor::LoadFromFile(const std::string& fileName)
{
    // エディタを初期状態にリセット
    ClearEditor();

    // JSONファイルから読み込む
    bool isLoaded = LoadJson(nodes_, links_, fileName);

    // JSONファイルが存在しない場合はバイナリファイルから読み込む
    if (!isLoaded)
    {
        isLoaded = LoadBin(nodes_, links_, fileName);
    }

    if (!isLoaded) return;

    // 読み込みに成功した場合は、現在のIDカウンタを更新し、座標をImNodesに反映する
    int maxId = 0;

    // ノードのIDとピンのIDを確認
    for (const auto& node : nodes_)
    {
        // 保存されていた座標をImNodesに復元（内部プールにも登録される）
        ImNodes::SetNodeGridSpacePos(node.id, node.pos);

        maxId = std::max(maxId, node.id);
        maxId = std::max(maxId, node.inputPinId);
        for (const auto& branch : node.branches)
        {
            maxId = std::max(maxId, branch.pinId);
        }
    }

    // リンクのIDも確認
    for (const auto& link : links_)
    {
        maxId = std::max(maxId, link.id);
    }

    // 次に発行するIDは、最大IDの次の値に設定
    currentId_ = maxId + 1;
}

/// @brief UI描画処理
void ComboTreeEditor::DrawUI()
{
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

    DrawProjectPanel();
    DrawNodeEditor();
    DrawPropertyPanel();
}

/// @brief 指定ノードに分岐（出力ピン）を追加する
/// @param node 
void ComboTreeEditor::AddBranch(ComboEditorNode& node)
{
    // 変更があったことを通知
    HandleChange();

    // 新しい分岐を作成してノードに追加
    ComboEditorBranch branch;
    branch.pinId = GetNextId();
    node.branches.push_back(std::move(branch));
}

/// @brief 指定ノードの分岐（出力ピン）と接続リンクを削除する
/// @param node 
/// @param branchIndex 
void ComboTreeEditor::RemoveBranch(ComboEditorNode& node, size_t branchIndex)
{
    if (branchIndex >= node.branches.size()) return;

    // 変更があったことを通知
    HandleChange();

    // 削除対象の分岐ピンIDを取得
    int targetPinId = node.branches[branchIndex].pinId;

    // この分岐ピンに繋がっているリンクを削除
    for (auto it = links_.begin(); it != links_.end(); )
    {
        if (it->startPinId == targetPinId)
        {
            it = links_.erase(it);
        }
        else
        {
            ++it;
        }
    }

    // 分岐ピンをノードから削除
    node.branches.erase(node.branches.begin() + branchIndex);
}

/// @brief リンクを削除する
void ComboTreeEditor::DeleteLink()
{
    int hoveredLinkId;

    // マウスカーソルがリンクの上に乗っているかを取得
    if (ImNodes::IsLinkHovered(&hoveredLinkId))
    {
        ImGuiIO& io = ImGui::GetIO();

        // Ctrlキーが押されている ＆ 左クリックが押された瞬間
        if (io.KeyCtrl && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
        {
            // 変更があったことを通知
            HandleChange();

            // 対象のリンクIDを探して配列から削除
            for (auto it = links_.begin(); it != links_.end(); )
            {
                if (it->id == hoveredLinkId)
                {
                    it = links_.erase(it); // 削除
                    break; // 同じIDのリンクは他にないのでループを抜ける
                }
                else
                {
                    ++it;
                }
            }
        }
    }
}

/// @brief 選択されているノードを削除する
void ComboTreeEditor::DeleteSelectedNodes()
{
    // 選択されているノードの数を取得
    int numSelectedNodes = ImNodes::NumSelectedNodes();
    if (numSelectedNodes == 0) return;

    // 消す前の状態を履歴に保存
    HandleChange();

    // 選択されているすべてのノードIDを取得
    std::vector<int> selectedNodeIds(numSelectedNodes);
    ImNodes::GetSelectedNodes(selectedNodeIds.data());

    for (int nodeId : selectedNodeIds)
    {
        // 削除対象のノードに繋がっているリンクを先に削除
        ComboEditorNode* node = GetNodeById(nodeId);
        if (node)
        {
            // 削除対象ノードの全ピンIDを収集
            std::unordered_set<int> targetPins;
            targetPins.insert(node->inputPinId);
            for (const auto& branch : node->branches)
            {
                targetPins.insert(branch.pinId);
            }

            // 繋がっているリンクをすべて削除
            for (auto it = links_.begin(); it != links_.end(); )
            {
                if (targetPins.count(it->startPinId) || targetPins.count(it->endPinId))
                {
                    it = links_.erase(it);
                }
                else
                {
                    ++it;
                }
            }
        }

        // ノード自体の削除
        for (auto it = nodes_.begin(); it != nodes_.end(); )
        {
            if (it->id == nodeId)
            {
                it = nodes_.erase(it); // ノード配列から削除
            }
            else
            {
                ++it;
            }
        }

        // ImNodes側の選択キャッシュをクリア (ゴミ残りの防止)
        ImNodes::ClearNodeSelection(nodeId);
    }
}

/// @brief 変更があったことを通知する関数
void ComboTreeEditor::HandleChange()
{
    history_->SaveHistory(nodes_, links_, currentId_);
}

/// @brief 指定されたIDのノードを取得する関数
/// @param id 
/// @return 
ComboEditorNode* ComboTreeEditor::GetNodeById(int id)
{
    for (auto& node : nodes_)
    {
        if (node.id == id) return &node;
    }
    return nullptr;
}

/// @brief ルートノードのIDを取得する関数
/// @return 
int ComboTreeEditor::FindRootNodeId() const
{
    if (nodes_.empty()) return -1;

    // すべてのリンクの終了ピン（入力ピン）をハッシュセットにまとめる
    std::unordered_set<int> connectedInputPins;
    for (const auto& link : links_)
    {
        connectedInputPins.insert(link.endPinId);
    }

    // リンクがどこからも繋がっていない入力ピンを持つノードを探す
    for (const auto& node : nodes_)
    {
        if (connectedInputPins.find(node.inputPinId) == connectedInputPins.end())
        {
            return node.id; // これがルートノード
        }
    }

    // 複雑な循環参照などで見つからなかった場合は、先頭のノードを暫定ルートとする
    return nodes_.front().id;
}
