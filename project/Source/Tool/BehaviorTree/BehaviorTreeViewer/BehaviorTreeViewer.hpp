#pragma once
#include "ECS/EntityECS/EntityECS.hpp"
#include <string>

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


    // 選択されたエンティティのID
    Entity selectedEntity_ = kNullEntity;

    // 選択中のツリーキー（手動選択モード時に使用）
    std::string selectedTreeKey_ = "";

    // trueならエンティティのactiveKeyに自動追従して表示する
    bool followActiveTree_ = true;

    // ズーム倍率 (1.0f = 等倍)
    float zoom_ = 1.0f;

    // ビューアのノードエディタコンテキスト
    ImNodesEditorContext* editorContext_ = nullptr;
};

