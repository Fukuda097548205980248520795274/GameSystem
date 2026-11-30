#include "BehaviorTreeFactory.hpp"
#include <algorithm>
#include <stdexcept>

#include "Node/ConditionNode/ConditionNode.hpp"
#include "Node/ActionNode/ActionNode.hpp"
#include "Node/CompositeNode/PersistentSelectorNode/PersistentSelectorNode.hpp"
#include "Node/CompositeNode/PersistentSequenceNode/PersistentSequenceNode.hpp"
#include "Node/CompositeNode/RestartingSelectorNode/RestartingSelectorNode.hpp"
#include "Node/CompositeNode/RestartingSequenceNode/RestartingSequenceNode.hpp"
#include "Node/CompositeNode/UtilitySelectorNode/UtilitySelectorNode.hpp"
#include "Node/CompositeNode/WeightedRandomSelectorNode/WeightedRandomSelectorNode.hpp"

#include "../BehaviorTreeSerializer/BehaviorTreeSerializer.hpp"

/// @brief エディタ上のノードとリンクからビヘイビアツリーを生成する
/// @param editorNodes 
/// @param editorLinks 
/// @return 
std::unique_ptr<BehaviorTree> BehaviorTreeFactory::CreateTree(const std::vector<EditorNode>& editorNodes, const std::vector<EditorLink>& editorLinks,
    Entity npc, const std::string& name)
{
    const EditorNode* rootEditorNode = FindRootNode(editorNodes, editorLinks);
    if (!rootEditorNode) return nullptr;

    // ルートノードの名前を設定
    std::unordered_set<std::string> visitedSubTrees;
    visitedSubTrees.insert(name);

    // ルートノードから再帰的にランタイムノードを構築する
    std::unique_ptr<Node> rootRuntimeNode = BuildNodeRecursive(*rootEditorNode, editorNodes, editorLinks, npc, visitedSubTrees);

    // ヌルチェックを追加
    if (!rootRuntimeNode) return nullptr;

    // ルートノードの名前を設定
    return std::make_unique<BehaviorTree>(std::move(rootRuntimeNode), name);
}

/// @brief エディタ上のノードとリンクからルートノードを見つける
/// @param nodes 
/// @param links 
/// @return 
const EditorNode* BehaviorTreeFactory::FindRootNode(const std::vector<EditorNode>& nodes, const std::vector<EditorLink>& links)
{
    // すべてのノードをチェックして、入力ピンにリンクがつながっていないノードを探す
    for (const auto& node : nodes)
    {
        bool hasInputLink = false;
        for (const auto& link : links)
        {
            // ノードの入力ピンにリンクがつながっているかをチェック
            if (link.endPinId == node.inputPinId)
            {
                hasInputLink = true;
                break;
            }
        }

        // 入力ピンにリンクがつながっていないノードがルートノード
        if (!hasInputLink) return &node;
    }
    return nullptr;
}

/// @brief エディタ上のノードとリンクから再帰的にランタイムノードを構築する
/// @param editorNode 
/// @param nodes 
/// @param links 
/// @return 
std::unique_ptr<Node> BehaviorTreeFactory::BuildNodeRecursive(const EditorNode& editorNode, const std::vector<EditorNode>& nodes, const std::vector<EditorLink>& links,
    Entity npc, std::unordered_set<std::string>& visitedSubTrees)
{
    // サブツリーノードの場合は、サブツリーのファイルを読み込んで再帰的にツリーを生成する
    if (editorNode.type == EditorNodeType::SubTree)
    {
        std::string subName = editorNode.subTreeFileName;
        if (subName.empty() || visitedSubTrees.count(subName) > 0)
        {
            return nullptr; // 未設定または循環参照を防止
        }

        visitedSubTrees.insert(subName);

        // サブツリーのファイルからノードとリンクを読み込む
        std::vector<EditorNode> subNodes;
        std::vector<EditorLink> subLinks;


        // バイナリファイルから読み込む
        bool isLoaded = LoadBin(subNodes, subLinks, subName);

        if (!isLoaded)
        {
            // バイナリファイルが存在しない場合はJSONファイルから読み込む
            isLoaded = LoadJson(subNodes, subLinks, subName);

            // JSONファイルも存在しない場合はnullptrを返す
            if (!isLoaded) return nullptr;
        }

        // サブツリーのルートノードを見つけて再帰的に構築する
        const EditorNode* subRoot = FindRootNode(subNodes, subLinks);
        std::unique_ptr<Node> result = subRoot ? BuildNodeRecursive(*subRoot, subNodes, subLinks, npc, visitedSubTrees) : nullptr;

        // 別ブランチからの再利用を許可するため戻す
        visitedSubTrees.erase(subName);
        return result;
    }


    // editorNode の種類に応じて対応するランタイムノードを生成する
    std::unique_ptr<Node> runtimeNode = nullptr;

    // ノードの種類に応じて対応するランタイムノードを生成
    if (editorNode.type == EditorNodeType::RestartingSelector)
    {
        runtimeNode = std::make_unique<RestartingSelectorNode>();
    }
    else if (editorNode.type == EditorNodeType::PersistentSelector)
    {
        runtimeNode = std::make_unique<PersistentSelectorNode>();
    }
    else if (editorNode.type == EditorNodeType::RestartingSequence)
    {
        runtimeNode = std::make_unique<RestartingSequenceNode>();
    }
    else if (editorNode.type == EditorNodeType::PersistentSequence)
    {
        runtimeNode = std::make_unique<PersistentSequenceNode>();
    }
    else if (editorNode.type == EditorNodeType::UtilitySelector)
    {
        // UtilitySelectorNode本体の生成
        auto utilitySelector = std::make_unique<UtilitySelectorNode>(npc);

        // 子ノードのIDを取得
        std::vector<int> childIds = GetChildNodeIds(nodes, links, editorNode.id);

        // 子ノードごとに再帰的な生成と評価関数の紐づけを行う
        for (int childId : childIds)
        {
            const EditorNode& childEditorNode = GetEditorNode(nodes, childId);
            std::unique_ptr<Node> childRuntimeNode = BuildNodeRecursive(childEditorNode, nodes, links, npc, visitedSubTrees);

            // 子ノードが生成できた場合のみ、UtilitySelectorNodeに追加する
            if (childRuntimeNode)
            {
                std::string methodName = "";
                auto it = editorNode.childUtilityMethodMap.find(childId);
                if (it != editorNode.childUtilityMethodMap.end())
                {
                    methodName = it->second;
                }
                utilitySelector->AddChildWithScriptUtility(std::move(childRuntimeNode), methodName);
            }
        }

        runtimeNode = std::move(utilitySelector);
    }
    else if (editorNode.type == EditorNodeType::WeightedRandomSelector)
    {
        // WeightedRandomSelectorNode本体の生成
        auto weightedRandomSelector = std::make_unique<WeightedRandomSelectorNode>();

        // 子ノードのIDを取得
        std::vector<int> childIds = GetChildNodeIds(nodes, links, editorNode.id);

        for (int childId : childIds)
        {
            // 子ノードのエディタノードを取得
            const EditorNode& childEditorNode = GetEditorNode(nodes, childId);

            // 子ノードを再帰的に生成
            std::unique_ptr<Node> childRuntimeNode = BuildNodeRecursive(childEditorNode, nodes, links, npc, visitedSubTrees);

            // 子ノードが生成できた場合のみ、WeightedRandomSelectorNodeに追加する
            if (childRuntimeNode) 
            {
                float weight = 1.0f;
                auto it = editorNode.childWeightMap.find(childId);
                if (it != editorNode.childWeightMap.end())
                {
                    weight = it->second;
                }
                weightedRandomSelector->AddChildWithWeight(std::move(childRuntimeNode), weight);
            }
        }

        runtimeNode = std::move(weightedRandomSelector);
    }
    else if (editorNode.type == EditorNodeType::Condition)
    {
        // 条件ノードを生成
        runtimeNode = std::make_unique<ConditionNode>(npc, editorNode.scriptMethodName);
    }
    else if (editorNode.type == EditorNodeType::Action)
    {
        runtimeNode = std::make_unique<ActionNode>(npc, editorNode.scriptMethodName);
    }

    // ランタイムノードが生成できなかった場合は nullptr を返す
    if (auto compositeNode = dynamic_cast<CompositeNode*>(runtimeNode.get()))
    {
        if (editorNode.type != EditorNodeType::UtilitySelector &&
            editorNode.type != EditorNodeType::WeightedRandomSelector)
        {
            std::vector<const EditorNode*> childEditorNodes;

            // editorNode の出力ピンに接続されているリンクを探す
            for (const auto& link : links)
            {
                if (link.startPinId == editorNode.outputPinId)
                {
                    // リンクの終了ピンに対応するノードを探す
                    for (const auto& n : nodes)
                    {
                        if (n.inputPinId == link.endPinId)
                        {
                            childEditorNodes.push_back(&n);
                            break;
                        }
                    }
                }
            }

            // 子ノードをY座標でソートして、エディタ上の見た目の順番で実行されるようにする
            std::sort(childEditorNodes.begin(), childEditorNodes.end(),
                [](const EditorNode* a, const EditorNode* b)
                {
                    // ImNodesの関数を使わず、ロード済みの EditorNode のデータ(pos)を直接比較する
                    return a->pos.y < b->pos.y;
                }
            );

            // 子ノードを再帰的に構築してコンポジットノードに追加する
            for (const auto* childNode : childEditorNodes)
            {
                auto childRuntime = BuildNodeRecursive(*childNode, nodes, links, npc, visitedSubTrees);
                if (childRuntime)
                    compositeNode->AddChild(std::move(childRuntime));
            }
        }
    }


#ifdef DEVELOPMENT

    // ラインタイムでノードを確認するためのデバッグ情報を設定
    if (runtimeNode)
    {
        std::string nodeName = "";

        // エディタ側でユーザーが名前を入力しているかチェック
        if (editorNode.name[0] != '\0')
        {
            nodeName = editorNode.name;
        }
        else
        {
            // 空欄だった場合は、これまで通りノードのタイプに応じたデフォルト名を設定
            switch (editorNode.type)
            {
            case EditorNodeType::PersistentSelector: nodeName = "永続 セレクタ"; break;
            case EditorNodeType::PersistentSequence: nodeName = "永続 シーケンス"; break;
            case EditorNodeType::RestartingSelector: nodeName = "再起動 セレクタ"; break;
            case EditorNodeType::RestartingSequence: nodeName = "再起動 シーケンス"; break;
            case EditorNodeType::UtilitySelector:    nodeName = "ユーティリティ セレクタ"; break;
            case EditorNodeType::WeightedRandomSelector: nodeName = "重み付きランダム セレクタ"; break;
            case EditorNodeType::Condition:          nodeName = "条件"; break;
            case EditorNodeType::Action:             nodeName = "アクション"; break;
            default:                                 nodeName = "未知のノード"; break;
            }
        }

        // 決定した名前をランタイムノードのデバッグ情報としてセット
        runtimeNode->SetDebugInfo(editorNode.id, editorNode.inputPinId, editorNode.outputPinId, editorNode.pos, nodeName, editorNode.type);
    }

#endif


    return runtimeNode;
}

/// @brief 指定された親ノードIDに対応する子ノードのIDを取得する
/// @param links 
/// @param parentId 
/// @return 
std::vector<int> BehaviorTreeFactory::GetChildNodeIds(const std::vector<EditorNode>& nodes, const std::vector<EditorLink>& links, int parentId)
{
    std::vector<int> childIds;

    // 全リンクの中から、出発点が parentId と一致するものを探す
    for (const auto& link : links)
    {
        if (link.startNodeId == parentId)
        {
            childIds.push_back(link.endNodeId);
        }
    }

    // 子ノードのIDをY座標でソートして、エディタ上の見た目の順番で実行されるようにする
    std::sort(childIds.begin(), childIds.end(), [&nodes](int a, int b)
        {
            const EditorNode& nodeA = GetEditorNode(nodes, a);
            const EditorNode& nodeB = GetEditorNode(nodes, b);
            return nodeA.pos.y < nodeB.pos.y;
        }
    );

    return childIds;
}

/// @brief 指定されたノードIDに対応するEditorNodeを取得する
/// @param nodes 
/// @param nodeId 
/// @return 
const EditorNode& BehaviorTreeFactory::GetEditorNode(const std::vector<EditorNode>& nodes, int nodeId)
{
    // ノードIDに一致するEditorNodeを検索
    for (const auto& node : nodes)
    {
        if (node.id == nodeId)
        {
            return node;
        }
    }

    // 一致するノードが見つからなかった場合は例外を投げる
    throw std::runtime_error("EditorNode not found. ID: " + std::to_string(nodeId));
}
