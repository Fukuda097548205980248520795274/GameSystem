#pragma once
#include "../CompositeNode.hpp"

class PersistentSelectorNode : public CompositeNode
{
public:

    /// @brief コンストラクタ
    PersistentSelectorNode() : CompositeNode() {}

    /// @brief 実行
    /// @return 
    State Exec() override;

    /// @brief 中断処理
    void Abort() override;


private:

    /// @brief 今のインデックス
    int32_t currentIndex_ = 0;
};

