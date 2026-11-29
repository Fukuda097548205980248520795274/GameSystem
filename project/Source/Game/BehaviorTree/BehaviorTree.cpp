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
