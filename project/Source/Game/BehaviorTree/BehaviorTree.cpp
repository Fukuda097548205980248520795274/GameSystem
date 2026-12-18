#include "BehaviorTree.hpp"

/// @brief 実行
BehaviorTree::State BehaviorTree::Exec()
{
    if (!root_)
    {
        currentState_ = State::None;
        return currentState_;
    }

#ifdef DEVELOPMENT
    root_->ResetStatusRecursive();
#endif

    Node::State nodeState = root_->UpdateNode();

    switch (nodeState)
    {
    case Node::State::Success:
        currentState_ = State::Success;
        break;
    case Node::State::Failure:
        currentState_ = State::Failure;
        break;
    case Node::State::Running:
        currentState_ = State::Running;
        break;
    default:
        currentState_ = State::None;
        break;
    }

    return currentState_;
}

/// @brief 中断処理
void BehaviorTree::Abort()
{
    if (root_)
    {
        // 中断時はルートノードのAbortを呼び出す
        root_->Abort();

#ifdef DEVELOPMENT
        root_->ResetStatusRecursive();
#endif
    }

    // 中断後は状態をNoneに戻す
    currentState_ = State::None;
}
