#include "BehaviorTreeEditor.hpp"
#include "Engine.hpp"
#include "BehaviorTreeFactory/BehaviorTreeFactory.hpp"
#include "BehaviorTreeSerializer/BehaviorTreeSerializer.hpp"

/// @brief コンストラクタ
BehaviorTreeEditor::BehaviorTreeEditor()
{
    // 履歴管理クラスとクリップボード管理クラスのインスタンスを作成
    history_ = std::make_unique<BehaviorTreeEditorHistory>();
    clipboard_ = std::make_unique<BehaviorTreeEditorClipboard>();
}

/// @brief デストラクタ
BehaviorTreeEditor::~BehaviorTreeEditor()
{
    if (editorContext_)
    {
        ImNodes::EditorContextFree(editorContext_);
        editorContext_ = nullptr;
    }
}

/// @brief セレクタノードを追加する
void BehaviorTreeEditor::AddPersistentSelectorNode()
{
    // ノード追加前の状態を履歴に保存する
    history_->SaveHistory(nodes_, links_, currentId_);

    EditorNode node;
    node.id = GetNextId();
    node.type = EditorNodeType::PersistentSelector;
    node.name[0] = '\0'; // 名前を空に初期化
    node.inputPinId = GetNextId();
    node.outputPinId = GetNextId();
    nodes_.push_back(node);

    // ノードをウィンドウの中心に配置する
    SetNodeWindowCenter(node);

    // 変更があったのでフラグを立てる
    isDirty_ = true;
}

/// @brief シーケンスノードを追加する
void BehaviorTreeEditor::AddPersistentSequenceNode()
{
    // ノード追加前の状態を履歴に保存する
    history_->SaveHistory(nodes_, links_, currentId_);

    EditorNode node;
    node.id = GetNextId();
    node.type = EditorNodeType::PersistentSequence;
    node.name[0] = '\0'; // 名前を空に初期化
    node.inputPinId = GetNextId();
    node.outputPinId = GetNextId();
    nodes_.push_back(node);

    // ノードをウィンドウの中心に配置する
    SetNodeWindowCenter(node);

    // 変更があったのでフラグを立てる
    isDirty_ = true;
}

/// @brief セレクタノードを追加する
void BehaviorTreeEditor::AddRestartingSelectorNode()
{
    // ノード追加前の状態を履歴に保存する
    history_->SaveHistory(nodes_, links_, currentId_);

    EditorNode node;
    node.id = GetNextId();
    node.type = EditorNodeType::RestartingSelector;
    node.name[0] = '\0'; // 名前を空に初期化
    node.inputPinId = GetNextId();
    node.outputPinId = GetNextId();
    nodes_.push_back(node);

    // ノードをウィンドウの中心に配置する
    SetNodeWindowCenter(node);

    // 変更があったのでフラグを立てる
    isDirty_ = true;
}

/// @brief シーケンスノードを追加する
void BehaviorTreeEditor::AddRestartingSequenceNode()
{
    // ノード追加前の状態を履歴に保存する
    history_->SaveHistory(nodes_, links_, currentId_);

    EditorNode node;
    node.id = GetNextId();
    node.type = EditorNodeType::RestartingSequence;
    node.name[0] = '\0'; // 名前を空に初期化
    node.inputPinId = GetNextId();
    node.outputPinId = GetNextId();
    nodes_.push_back(node);

    // ノードをウィンドウの中心に配置する
    SetNodeWindowCenter(node);

    // 変更があったのでフラグを立てる
    isDirty_ = true;
}

/// @brief ユーティリティセレクタノードを追加する
void BehaviorTreeEditor::AddUtilitySelectorNode()
{
    // ノード追加前の状態を履歴に保存する
    history_->SaveHistory(nodes_, links_, currentId_);

    EditorNode node;
    node.id = GetNextId();
    node.type = EditorNodeType::UtilitySelector;
    node.name[0] = '\0'; // 名前を空に初期化
    node.inputPinId = GetNextId();
    node.outputPinId = GetNextId();
    nodes_.push_back(node);

    // ノードをウィンドウの中心に配置する
    SetNodeWindowCenter(node);

    // 変更があったのでフラグを立てる
    isDirty_ = true;
}

/// @brief 重み付きランダムセレクタノードを追加する
void BehaviorTreeEditor::AddWeightedRandomSelectorNode()
{
    // ノード追加前の状態を履歴に保存する
    history_->SaveHistory(nodes_, links_, currentId_);

    EditorNode node;
    node.id = GetNextId();
    node.type = EditorNodeType::WeightedRandomSelector;
    node.name[0] = '\0'; // 名前を空に初期化
    node.inputPinId = GetNextId();
    node.outputPinId = GetNextId();
    nodes_.push_back(node);

    // ノードをウィンドウの中心に配置する
    SetNodeWindowCenter(node);

    // 変更があったのでフラグを立てる
    isDirty_ = true;
}

/// @brief 条件ノードを追加する
void BehaviorTreeEditor::AddConditionNode()
{
    // ノード追加前の状態を履歴に保存する
    history_->SaveHistory(nodes_, links_, currentId_);

    EditorNode node;
    node.id = GetNextId();
    node.type = EditorNodeType::Condition;
    node.name[0] = '\0'; // 名前を空に初期化
    node.inputPinId = GetNextId();
    node.outputPinId = -1;
    nodes_.push_back(node);

    // ノードをウィンドウの中心に配置する
    SetNodeWindowCenter(node);

    // 変更があったのでフラグを立てる
    isDirty_ = true;
}

/// @brief コンボ攻撃ノードを追加する
void BehaviorTreeEditor::AddActionNode()
{
    // ノード追加前の状態を履歴に保存する
    history_->SaveHistory(nodes_, links_, currentId_);

    EditorNode node;
    node.id = GetNextId();
    node.type = EditorNodeType::Action;
    node.name[0] = '\0'; // 名前を空に初期化
    node.inputPinId = GetNextId();
    node.outputPinId = -1;
    nodes_.push_back(node);

    // ノードをウィンドウの中心に配置する
    SetNodeWindowCenter(node);

    // 変更があったのでフラグを立てる
    isDirty_ = true;
}

/// @brief サブツリーノードを追加する
void BehaviorTreeEditor::AddSubTreeNode()
{
    history_->SaveHistory(nodes_, links_, currentId_);

    EditorNode node;
    node.id = GetNextId();
    node.type = EditorNodeType::SubTree;
    node.name[0] = '\0';
    node.inputPinId = GetNextId();
    node.outputPinId = -1; // 子を持たない（または入力ピンのみ）タスク扱いにする場合
    nodes_.push_back(node);

    SetNodeWindowCenter(node);

    isDirty_ = true;
}

/// @brief エディタを初期状態にリセットする
void BehaviorTreeEditor::ClearEditor()
{
    // ImNodes のコンテキストを設定
    BindEditorContext();

    nodes_.clear();
    links_.clear();
    currentId_ = 1;

    // 履歴もクリアする
    history_->Clear();
}

/// @brief 現在のツリー構造をファイルに保存する
void BehaviorTreeEditor::SaveCurrentTree()
{
    if (currentFileName_.empty()) return;

    // 変更を保存する
    ToJson(nodes_, links_, currentFileName_);

    // 変更が保存されたのでフラグを下ろす
    isDirty_ = false;
}

/// @brief ファイルからツリー構造を読み込む
/// @param fileName 
void BehaviorTreeEditor::LoadTree(const std::string& fileName)
{
    // ImNodes のコンテキストを設定
    BindEditorContext();


    // ファイルから読み込む前にエディタを初期状態にリセットする
    ClearEditor();
    currentFileName_ = fileName;

    // バイナリファイルから読み込む
    bool isLoaded = LoadBin(nodes_, links_, fileName);

    // バイナリファイルが存在しない場合はJSONファイルから読み込む
    if (!isLoaded)
    {
        isLoaded = LoadJson(nodes_, links_, fileName);

        if (!isLoaded)
        {
            // JSONファイルも存在しない場合は、エディタを初期状態に戻す
            ClearEditor();
            currentFileName_.clear();
            return;
        }
    }

    // ノードの展開状態を管理するマップと前のフレームで展開されていたノードのセットをクリアする
    prevHiddenNodes_.clear();

    // IDの最大値を見つけて、次に振るIDが被らないようにする
    for (const auto& n : nodes_)
    {
        if (n.id >= currentId_) currentId_ = n.id + 1;
        if (n.inputPinId >= currentId_) currentId_ = n.inputPinId + 1;
        if (n.outputPinId >= currentId_) currentId_ = n.outputPinId + 1;
    }

    // リンクのIDの最大値も確認する
    for (const auto& l : links_)
    {
        if (l.id >= currentId_) currentId_ = l.id + 1;
    }

    // ノードの座標をImNodesに適用（次の描画フレームで反映される）
    for (const auto& node : nodes_)
    {
        ImNodes::SetNodeGridSpacePos(node.id, ImVec2(node.pos.x, node.pos.y));
    }

    // 読み込んだ瞬間は変更がない状態なのでフラグを下ろす
    isDirty_ = false;
}

/// @brief ノードをウィンドウの中心に配置する
/// @param node 
void BehaviorTreeEditor::SetNodeWindowCenter(const EditorNode& node)
{
    // ノードのIDを保留中の中心配置ノードIDとして保存する
    pendingCenterNodeId_ = node.id;
}

/// @brief ルートノードのIDを取得する関数
/// @return 
int BehaviorTreeEditor::FindRootNodeId() const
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

/// @brief エディタ上のノードとリンクからビヘイビアツリーを生成する
/// @param fileName 
/// @return 
std::unique_ptr<BehaviorTree> BehaviorTreeEditor::CreateTree(const std::string& fileName, Entity npc)
{
    // エンティティが無効な場合はnullptrを返す
    if (npc == kNullEntity) return nullptr;

    std::vector<EditorNode> nodes;
    std::vector<EditorLink> links;

    // バイナリファイルから読み込む
    bool isLoaded = LoadBin(nodes, links, fileName);

    // バイナリファイルが存在しない場合はJSONファイルから読み込む
    if(!isLoaded)
    {
        isLoaded = LoadJson(nodes, links, fileName);

        // JSONファイルも存在しない場合はnullptrを返す
        if (!isLoaded)return nullptr;
    }

    // ビヘイビアツリーを生成する
    return BehaviorTreeFactory::CreateTree(nodes, links, npc, fileName);
}

/// @brief UIを描画する
void BehaviorTreeEditor::DrawUI()
{
#ifdef DEVELOPMENT

    // ノードテーブルを描画する
    DrawNodeTable();

    // ノードのプロパティウィンドウを描画する
    DrawPropertyWindow();

#endif
}

/// @brief 指定されたピンIDに対応するノードIDを取得する
/// @param pinId 
/// @return 
int BehaviorTreeEditor::GetNodeIdFromPinId(int pinId) const
{
    for (const auto& node : nodes_)
    {
        if (node.inputPinId == pinId || node.outputPinId == pinId)
        {
            return node.id;
        }
    }

    return -1;
}

/// @brief 指定されたノードIDに対応するEditorNodeを取得する
/// @param nodes 
/// @param nodeId 
/// @return 
EditorNode BehaviorTreeEditor::GetEditorNode(const std::vector<EditorNode>& nodes, int nodeId) const
{
    for (const auto& node : nodes)
    {
        if (node.id == nodeId)
        {
            return node;
        }
    }

    // ノードが見つからない場合はデフォルトのEditorNodeを返す
    return EditorNode();
}

/// @brief 指定されたノードIDがユーティリティセレクタの子ノードかどうかを判定する
/// @param nodeId 
/// @return 
bool BehaviorTreeEditor::IsChildOfUtilitySelector(int nodeId) const
{
    // 指定されたノードIDがユーティリティセレクタの子ノードかどうかを判定するために、リンクを辿って親ノードを確認する
    for (const auto& link : links_)
    {
        // リンクの終了ピンが指定されたノードの入力ピンである場合
        if (link.endPinId == GetEditorNode(nodes_, nodeId).inputPinId)
        {
            // 親ノードのIDを取得
            int parentNodeId = GetNodeIdFromPinId(link.startPinId);
            const EditorNode& parentNode = GetEditorNode(nodes_, parentNodeId);

            // 親ノードがユーティリティセレクタであるかを確認
            if (parentNode.type == EditorNodeType::UtilitySelector)
            {
                return true;
            }
        }
    }

    return false;
}

/// @brief このエディタ専用の ImNodes コンテキストを生成・設定する
void BehaviorTreeEditor::BindEditorContext()
{
    // すでにコンテキストが存在する場合は何もしない
    if (!editorContext_)
    {
        editorContext_ = ImNodes::EditorContextCreate();
    }

    // ImNodesのコンテキストを設定
    ImNodes::EditorContextSet(editorContext_);
}

/// @brief 選択されているノードを削除する
void BehaviorTreeEditor::DeleteSelectedNodes()
{
    // ImNodes のコンテキストを設定
    BindEditorContext();

    int numSelectedNodes = ImNodes::NumSelectedNodes();
    int numSelectedLinks = ImNodes::NumSelectedLinks();

    if (numSelectedNodes == 0 && numSelectedLinks == 0) return;

    // 履歴保存は1回だけ
    history_->SaveHistory(nodes_, links_, currentId_);

    // 選択されたリンクを削除する
    if (numSelectedLinks > 0)
    {
        std::vector<int> selectedLinkIds(numSelectedLinks);
        ImNodes::GetSelectedLinks(selectedLinkIds.data());

        // 選択されたリンクを削除する
        links_.erase(std::remove_if(links_.begin(), links_.end(),
            [&selectedLinkIds](const EditorLink& link) {
                return std::find(selectedLinkIds.begin(), selectedLinkIds.end(), link.id) != selectedLinkIds.end();
            }), links_.end());

        ImNodes::ClearLinkSelection();
    }

    // 選択されたノードを削除する
    if (numSelectedNodes > 0)
    {
        std::vector<int> selectedNodeIds(numSelectedNodes);
        ImNodes::GetSelectedNodes(selectedNodeIds.data());

        std::vector<int> searchQueue = selectedNodeIds;
        std::unordered_set<int> nodesToDelete;

        // 選択されたノードとその子孫ノードを再帰的に削除対象として収集する
        while (!searchQueue.empty())
        {
            int currentId = searchQueue.back();
            searchQueue.pop_back();
            if (nodesToDelete.count(currentId) > 0) continue;
            nodesToDelete.insert(currentId);

            // 現在のノードの出力ピンに接続されているリンクを探し、そのリンクの終了ピンに接続されている子ノードを検索キューに追加する
            auto it = std::find_if(nodes_.begin(), nodes_.end(), [currentId](const EditorNode& n) { return n.id == currentId; });
            if (it != nodes_.end())
            {
                int outPinId = it->outputPinId;
                for (const auto& link : links_)
                {
                    if (link.startPinId == outPinId)
                    {
                        auto childIt = std::find_if(nodes_.begin(), nodes_.end(), [&link](const EditorNode& n) { return n.inputPinId == link.endPinId; });
                        if (childIt != nodes_.end())
                        {
                            searchQueue.push_back(childIt->id);
                        }
                    }
                }
            }
        }

        // 削除対象のノードの入力ピンと出力ピンを収集する
        std::unordered_set<int> pinsToDelete;
        for (int nodeId : nodesToDelete)
        {
            auto it = std::find_if(nodes_.begin(), nodes_.end(), [nodeId](const EditorNode& n) { return n.id == nodeId; });
            if (it != nodes_.end())
            {
                pinsToDelete.insert(it->inputPinId);
                if (it->outputPinId != -1) pinsToDelete.insert(it->outputPinId);
            }
        }

        // ノードとリンクを削除する
        links_.erase(std::remove_if(links_.begin(), links_.end(),
            [&pinsToDelete](const EditorLink& link) {
                return pinsToDelete.count(link.startPinId) > 0 || pinsToDelete.count(link.endPinId) > 0;
            }), links_.end());

        // ノードを削除する
        nodes_.erase(std::remove_if(nodes_.begin(), nodes_.end(),
            [&nodesToDelete](const EditorNode& n) {
                return nodesToDelete.count(n.id) > 0;
            }), nodes_.end());

        ImNodes::ClearNodeSelection();
    }

    isDirty_ = true;
}

/// @brief ノードを自動配置する
void BehaviorTreeEditor::AutoArrangeNodes()
{
    if (nodes_.empty()) return;

    // 整頓前の状態を履歴に保存 (Undo対応)
    history_->SaveHistory(nodes_, links_, currentId_);

    // ノードマップの作成
    std::unordered_map<int, EditorNode*> nodeMap;
    for (auto& node : nodes_)
        nodeMap[node.id] = &node;

    // 親子関係の構築
    std::unordered_map<int, std::vector<int>> childrenMap;
    std::unordered_map<int, int> parentMap;

    // リンクを辿って親子関係を構築
    for (const auto& link : links_)
    {
        int parentId = -1;
        int childId = -1;

        // リンクの開始ピンと終了ピンから親ノードと子ノードのIDを取得
        for (const auto& node : nodes_)
        {
            if (node.outputPinId == link.startPinId) parentId = node.id;
            if (node.inputPinId == link.endPinId) childId = node.id;
        }

        // 親子関係が正しく見つかった場合のみマップに追加
        if (parentId != -1 && childId != -1)
        {
            childrenMap[parentId].push_back(childId);
            parentMap[childId] = parentId;
        }
    }

    // 兄弟ノードの実行順序を現在のY座標（上から下）でソート
    for (auto& pair : childrenMap)
    {
        std::sort(pair.second.begin(), pair.second.end(), [&](int a, int b) {return nodeMap[a]->pos.y < nodeMap[b]->pos.y;});
    }

    // ルートノードの検索とソート
    std::vector<int> rootNodes;
    for (const auto& node : nodes_)
    {
        if (parentMap.find(node.id) == parentMap.end())
        {
            rootNodes.push_back(node.id);
        }
    }

    // ルートノードもY座標でソート（上から下）
    std::sort(rootNodes.begin(), rootNodes.end(), [&](int a, int b) {return nodeMap[a]->pos.y < nodeMap[b]->pos.y;});

    // 段組みレイアウトの計算
    const float kSpacingX = 150.0f;
    const float kSpacingY = 120.0f;
    float currentY = 0.0f;

    // 再帰的にノードを配置するためのセット
    std::unordered_set<int> visited;

    // 再帰的にノードを配置するラムダ関数
    std::function<void(int, int)> arrangeNode = [&](int nodeId, int depthX)
        {
            if (visited.count(nodeId) > 0) return;

            // ノードを訪問済みとしてマーク
            visited.insert(nodeId);

            // ノードの位置を設定
            EditorNode* node = nodeMap[nodeId];
            node->pos.x = depthX * kSpacingX;
            node->pos.y = currentY;
            node->needSetPos = true;

            // 子ノードが存在する場合は再帰的に配置
            if (!childrenMap[nodeId].empty())
            {
                arrangeNode(childrenMap[nodeId][0], depthX + 1);
                for (size_t i = 1; i < childrenMap[nodeId].size(); ++i)
                {
                    if (visited.count(childrenMap[nodeId][i]) == 0)
                    {
                        currentY += kSpacingY;
                        arrangeNode(childrenMap[nodeId][i], depthX + 1);
                    }
                }
            }
        };

    // 各ツリーごとに配置を実行
    for (size_t i = 0; i < rootNodes.size(); ++i)
    {
        // ルートノード間のY座標の間隔を確保
        if (i > 0)
            currentY += kSpacingY;

        // 深さ0からスタート
        arrangeNode(rootNodes[i], 0);
    }

    // 変更があったのでフラグを立てる
    isDirty_ = true;
}
