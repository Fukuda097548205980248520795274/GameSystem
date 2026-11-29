#pragma once
#include "ECS/EntityECS/EntityECS.hpp"

struct ImNodesEditorContext;

class BehaviorTreeViewer
{
public:

    /// @brief コンストラクタ
    BehaviorTreeViewer() = default;

    /// @brief デストラクタ
    ~BehaviorTreeViewer();

    /// @brief UIを描画する
    void DrawUI();


private:


    // 選択されたエンティティのインデックス
    Entity selectedEntity_ = kNullEntity;

    // ズーム倍率 (1.0f = 等倍)
    float zoom_ = 1.0f;

    // ビューアのノードエディタコンテキスト
    ImNodesEditorContext* editorContext_ = nullptr;
};

