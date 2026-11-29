#pragma once
#include "../Node.hpp"

class ConditionNode : public Node
{
public:

    /// @brief コンストラクタ
    /// @param owner 
    /// @param scriptMethodName 
    ConditionNode(Entity owner, const std::string& scriptMethodName) : Node(), scriptMethodName_(scriptMethodName), owner_(owner) {}

    /// @brief 実行
    /// @return ノードの状態
    State Exec() override;

    /// @brief 所有者を設定する
    /// @param owner 
    void SetOwner(Entity owner) override { owner_ = owner; }

    /// @brief スクリプトの条件メソッド名を設定する
    /// @param methodName 
    void SetScriptMethodName(const std::string& methodName) { scriptMethodName_ = methodName; }

    /// @brief スクリプトの条件メソッド名を取得する
    /// @return 
    const std::string& GetScriptMethodName() const { return scriptMethodName_; }


private:

    /// @brief スクリプトのメソッド名 
    std::string scriptMethodName_ = "";

    /// @brief 所有者
    Entity owner_ = kNullEntity;
};
