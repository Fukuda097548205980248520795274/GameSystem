#include "ComboTreeFactory.hpp"
#include <unordered_set>
#include "Engine.hpp"
#include "ComboNode/ComboNode.h"

/// @brief コンボツリーを生成する（エディタ上のノードとリンクから）
/// @param editorNodes 
/// @param editorLinks 
/// @param character 
/// @return 
std::unique_ptr<ComboTree> ComboTreeFactory::CreateTree(const std::vector<ComboEditorNode>& editorNodes, const std::vector<ComboEditorLink>& editorLinks, Entity entity)
{
    if (editorNodes.empty())
        return nullptr;

    auto tree = std::make_unique<ComboTree>();

    // ノードID -> エディタノード定義
    std::unordered_map<int, const ComboEditorNode*> nodeDefMap;
    // 入力ピンID -> ノードID
    std::unordered_map<int, int> inputPinToNodeId;

    for (const auto& node : editorNodes)
    {
        nodeDefMap[node.id] = &node;
        inputPinToNodeId[node.inputPinId] = node.id;
    }

    // 出力ピンID -> 接続先ノードID
    std::unordered_map<int, int> outPinToTargetNodeId;
    // 入力リンクを受けているノードID（ルート特定用）
    std::unordered_set<int> hasInputNodes;

    for (const auto& link : editorLinks)
    {
        auto it = inputPinToNodeId.find(link.endPinId);
        if (it != inputPinToNodeId.end())
        {
            int targetNodeId = it->second;
            outPinToTargetNodeId[link.startPinId] = targetNodeId;
            hasInputNodes.insert(targetNodeId);
        }
    }

    // 再帰的に ComboNode ツリーを構築するラムダ（循環参照防止付き）
    std::unordered_set<int> visiting;
    std::function<std::unique_ptr<ComboNode>(int)> buildNode = [&](int nodeId) -> std::unique_ptr<ComboNode>
        {
            auto defIt = nodeDefMap.find(nodeId);
            if (defIt == nodeDefMap.end()) return nullptr;

            // 循環参照を検知したら打ち切る
            if (visiting.count(nodeId)) return nullptr;
            visiting.insert(nodeId);

            const ComboEditorNode* def = defIt->second;
            std::string displayName = def->nodeName.empty() ? def->actionName : def->nodeName;
            auto node = std::make_unique<ComboNode>(entity, def->actionName, displayName);

            // 各分岐ピンから先のノードを構築して遷移として登録
            for (const auto& branch : def->branches)
            {
                auto targetIt = outPinToTargetNodeId.find(branch.pinId);
                if (targetIt == outPinToTargetNodeId.end()) continue;

                auto childNode = buildNode(targetIt->second);
                if (childNode)
                {
                    node->AddTransition(
                        std::move(childNode),
                        branch.conditions,
                        branch.matchMode,
                        branch.priority
                    );
                }
            }

            visiting.erase(nodeId);
            return node;
        };

    // 入力リンクを持たないノードをルートとして ComboTree に登録
    for (const auto& node : editorNodes)
    {
        if (hasInputNodes.count(node.id)) continue;

        if (node.actionName.empty())
        {
            // Entryノード（アクション名が空）の場合：その分岐をそのままルート遷移として登録
            for (const auto& branch : node.branches)
            {
                auto targetIt = outPinToTargetNodeId.find(branch.pinId);
                if (targetIt == outPinToTargetNodeId.end()) continue;

                auto rootActionNode = buildNode(targetIt->second);
                if (rootActionNode)
                {
                    tree->AddRootTransition(
                        std::move(rootActionNode),
                        branch.conditions,
                        branch.matchMode,
                        branch.priority
                    );
                }
            }
        }
        else
        {
            // いきなりアクションノードが先頭にある場合：無条件のルート遷移として登録
            auto rootActionNode = buildNode(node.id);
            if (rootActionNode)
            {
                tree->AddRootTransition(std::move(rootActionNode), "", 0);
            }
        }
    }

    return tree;
}
