#pragma once
#include "ECS/EntityECS/EntityECS.hpp"
#include "BehaviorTree/BehaviorTree.hpp"

#include <unordered_set>

class BehaviorTreeFactory
{
public:

    /// @brief エディタ上のノードとリンクからビヘイビアツリーを構築する
    /// @param editorNodes 
    /// @param editorLinks 
    /// @param npc 
    /// @return 
    static std::unique_ptr<BehaviorTree> CreateTree(const std::vector<EditorNode>& editorNodes, const std::vector<EditorLink>& editorLinks, Entity npc, const std::string& name);

private:

    /// @brief エディタ上のノードとリンクからルートノードを見つける
    /// @param nodes 
    /// @param links 
    /// @return 
    static const EditorNode* FindRootNode(const std::vector<EditorNode>& nodes, const std::vector<EditorLink>& links);

    /// @brief エディタ上のノードとリンクからノードを再帰的に構築する
    /// @param editorNode 
    /// @param nodes 
    /// @param links 
    /// @param npc 
    /// @return 
    static std::unique_ptr<Node> BuildNodeRecursive(const EditorNode& editorNode, const std::vector<EditorNode>& nodes, const std::vector<EditorLink>& links,
        Entity npc, std::unordered_set<std::string>& visitedSubTrees);

    /// @brief 指定されたピンIDに対応するノードIDを取得する
    /// @param nodes 
    /// @param pinId 
    /// @return 
    static int GetNodeIdFromPinId(const std::vector<EditorNode>& nodes, int pinId);

    /// @brief 指定された親ノードIDに対応する子ノードのIDを取得する
    /// @param nodes 
    /// @param links 
    /// @param parentId 
    /// @return 
    static std::vector<int> GetChildNodeIds(const std::vector<EditorNode>& nodes, const std::vector<EditorLink>& links, int parentId);

    /// @brief 指定されたノードIDに対応するEditorNodeを取得する
    /// @param nodes 
    /// @param nodeId 
    /// @return 
    static const EditorNode& GetEditorNode(const std::vector<EditorNode>& nodes, int nodeId);
};

