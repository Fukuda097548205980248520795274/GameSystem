#include "ComboTreeEditorClipboard.hpp"
#include "../ComboTreeEditor.hpp"
#include <unordered_set>

#include "Engine.hpp"

/// @brief コピーしたノードとリンクの情報をクリップボードに保存する
/// @param sourceNodes 
/// @param sourceLinks 
void ComboTreeEditorClipboard::HandleCopy(const std::vector<ComboEditorNode>& sourceNodes, const std::vector<ComboEditorLink>& sourceLinks)
{
    clipboardNodes_.clear();
    clipboardLinks_.clear();

    // 選択されているノードの数を取得
    int numSelectedNodes = ImNodes::NumSelectedNodes();
    if (numSelectedNodes == 0) return;

    std::vector<int> selectedNodeIds(numSelectedNodes);
    ImNodes::GetSelectedNodes(selectedNodeIds.data());

    // 検索を高速化するためのSet
    std::unordered_set<int> selectedSet(selectedNodeIds.begin(), selectedNodeIds.end());
    std::unordered_set<int> copiedPinIds; // コピーしたピンのID一覧（リンクの判定用）

    // ノードのコピー
    for (const auto& node : sourceNodes)
    {
        if (selectedSet.count(node.id))
        {
            ComboEditorNode copyNode = node;
            ImVec2 gridPos = ImNodes::GetNodeGridSpacePos(node.id);
            copyNode.pos = Vector2(gridPos.x, gridPos.y);
            clipboardNodes_.push_back(std::move(copyNode));

            // 入力ピンと全分岐の出力ピンIDを記録
            copiedPinIds.insert(node.inputPinId);
            for (const auto& branch : node.branches)
            {
                copiedPinIds.insert(branch.pinId);
            }
        }
    }

    // 両端がコピー対象ノードに含まれているリンクのみコピー
    for (const auto& link : sourceLinks)
    {
        if (copiedPinIds.count(link.startPinId) && copiedPinIds.count(link.endPinId))
        {
            clipboardLinks_.push_back(link);
        }
    }
}

/// @brief コピーしたノードとリンクの情報をエディタにペーストする
/// @param editor 
void ComboTreeEditorClipboard::HandlePaste(ComboTreeEditor& editor)
{
    if (clipboardNodes_.empty()) return;

    /// @brief 変更があったことを通知する関数
    editor.HandleChange();

    // 現在のウィンドウ（ノードエディタ）の位置とサイズを取得して中央の座標を計算
    ImVec2 windowPos = ImGui::GetWindowPos();
    ImVec2 windowSize = ImGui::GetWindowSize();
    ImVec2 centerPos = ImVec2(windowPos.x + windowSize.x * 0.5f, windowPos.y + windowSize.y * 0.5f);

    // 旧ピンIDから新ピンIDへのマッピング
    std::unordered_map<int, int> pinIdMap;

    ImNodes::ClearNodeSelection(); // 既存の選択を解除

    bool isFirst = true;
    ImVec2 gridOffset(0.0f, 0.0f);

    // ノードのペースト
    for (auto node : clipboardNodes_)
    {
        int newId = editor.GetNextId();
        int newInputPinId = editor.GetNextId();

        pinIdMap[node.inputPinId] = newInputPinId;

        node.id = newId;
        node.inputPinId = newInputPinId;

        // 全分岐の出力ピンIDを新しく振り直す
        for (auto& branch : node.branches)
        {
            int newBranchPinId = editor.GetNextId();
            pinIdMap[branch.pinId] = newBranchPinId;
            branch.pinId = newBranchPinId;
        }

        // ノードの位置を更新
        if (isFirst)
        {
            ImNodes::SetNodeScreenSpacePos(node.id, centerPos);
            ImVec2 newGridPos = ImNodes::GetNodeGridSpacePos(node.id);
            gridOffset = ImVec2(newGridPos.x - node.pos.x, newGridPos.y - node.pos.y);
            node.pos = Vector2(newGridPos.x, newGridPos.y);
            isFirst = false;
        }
        else
        {
            node.pos.x += gridOffset.x;
            node.pos.y += gridOffset.y;
            ImNodes::SetNodeGridSpacePos(node.id, ImVec2(node.pos.x, node.pos.y));
        }

        editor.GetNodes().push_back(node);

        ImNodes::SetNodeGridSpacePos(node.id, ImVec2(node.pos.x, node.pos.y));
        ImNodes::SelectNode(node.id);
    }

    // リンクのペースト
    for (auto link : clipboardLinks_)
    {
        if (pinIdMap.count(link.startPinId) && pinIdMap.count(link.endPinId))
        {
            link.id = editor.GetNextId();
            link.startPinId = pinIdMap[link.startPinId];
            link.endPinId = pinIdMap[link.endPinId];
            editor.GetLinks().push_back(link);
        }
    }
}
