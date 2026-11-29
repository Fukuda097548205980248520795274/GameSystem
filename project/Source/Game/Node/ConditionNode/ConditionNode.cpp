#include "ConditionNode.hpp"
#include "Engine.hpp"

/// @brief 実行
/// @return ノードの状態
Node::State ConditionNode::Exec()
{
    if (!owner_) return State::Failure;

    // スクリプトの条件メソッド名が設定されている場合、スクリプトを呼び出す
    if (!scriptMethodName_.empty())
    {
        if (!engine_) return State::Failure;

        auto* scriptSystem = engine_->GetScriptSystem();
        if (!scriptSystem) return State::Failure;

        bool result = scriptSystem->CallBoolMethod(owner_, scriptMethodName_, false);
        return result ? State::Success : State::Failure;
    }

    // スクリプトの条件メソッド名が設定されていない場合は失敗とする
    return State::Failure;
}
