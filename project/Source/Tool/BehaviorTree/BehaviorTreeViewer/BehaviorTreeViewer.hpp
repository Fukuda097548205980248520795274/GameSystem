#pragma once
#include "ECS/EntityECS/EntityECS.hpp"

class BehaviorTreeViewer
{
public:

    /// @brief コンストラクタ
    BehaviorTreeViewer() = default;

    /// @brief デストラクタ
    ~BehaviorTreeViewer() = default;

    /// @brief UIを描画する
    void DrawUI();


private:


    // 選択されたエンティティのインデックス
    Entity selectedEntity_ = kNullEntity;

    // ズーム倍率 (1.0f = 等倍)
    float zoom_ = 1.0f;
};

