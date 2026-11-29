#pragma once
#include "../CompositeNode.hpp"

class RestartingSelectorNode : public CompositeNode
{
public:

    /// @brief コンストラクタ
    RestartingSelectorNode() : CompositeNode() {}

    /// @brief 実行
    /// @return 
    State Exec() override;
};

