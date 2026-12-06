#include "ComboTree.hpp"
#include <algorithm>

/// @brief コンボの始点となるルート遷移を追加する
/// @param rootNode 
/// @param conditions 
/// @param matchMode 
/// @param priority 
void ComboTree::AddRootTransition(std::unique_ptr<ComboNode> rootNode, std::vector<ComboCondition> conditions, ConditionMatchMode matchMode, int priority)
{
    if (!rootNode) return;

    ComboTransition transition;
    transition.conditions = std::move(conditions);
    transition.matchMode = matchMode;
    transition.priority = priority;
    transition.nextNode = std::move(rootNode);

    rootTransitions_.push_back(std::move(transition));

    std::stable_sort(rootTransitions_.begin(), rootTransitions_.end(),
        [](const ComboTransition& a, const ComboTransition& b)
        {
            if (a.priority != b.priority)
            {
                return a.priority > b.priority;
            }
            bool aHasCond = a.HasConditions();
            bool bHasCond = b.HasConditions();
            if (aHasCond != bHasCond)
            {
                return aHasCond;
            }
            return false;
        });
}

/// @brief コンボの始点となるルート遷移を追加する
/// @param rootNode 
/// @param conditionName 
/// @param priority 
void ComboTree::AddRootTransition(std::unique_ptr<ComboNode> rootNode, const std::string& conditionName, int priority)
{
    std::vector<ComboCondition> conditions;
    if (!conditionName.empty())
    {
        conditions.push_back({ conditionName, false });
    }
    AddRootTransition(std::move(rootNode), std::move(conditions), ConditionMatchMode::All, priority);
}

/// @brief コンボの開始を試みる（ルート遷移の条件を評価して最初のノードに遷移する）
/// @return 
bool ComboTree::TryStart()
{
    // すでにコンボ実行中なら開始しない
    if (currentNode_)
    {
        return false;
    }

    auto resolved = FindNextValidTransition(rootTransitions_);
    if (resolved.node)
    {
        TransitionTo(resolved.node);
        return true;
    }

    return false;
}

/// @brief 毎フレームの更新処理
void ComboTree::Update()
{
    // コンボが開始されていない場合は何もしない
    if (!currentNode_)
    {
        return;
    }

    ComboState status = currentNode_->Update();

    if (status == ComboState::Failure)
    {
        Reset();
        return;
    }

    // 実行中の先行入力チェック
    // 未予約 / より高優先度 / 同優先度で無条件予約から条件付き遷移へ切り替わった場合に更新
    auto candidate = FindNextValidTransition(currentNode_->GetTransitions());
    if (candidate.node)
    {
        bool shouldReplace = false;
        if (!bufferedNextNode_)
        {
            shouldReplace = true;
        }
        else if (candidate.priority > bufferedPriority_)
        {
            shouldReplace = true;
        }
        else if (candidate.priority == bufferedPriority_ && candidate.hasCondition && !bufferedHasCondition_)
        {
            shouldReplace = true;
        }

        if (shouldReplace)
        {
            bufferedNextNode_ = candidate.node;
            bufferedPriority_ = candidate.priority;
            bufferedHasCondition_ = candidate.hasCondition;
        }
    }

    if (status == ComboState::Cancelable)
    {
        if (bufferedNextNode_)
        {
            ComboNode* next = bufferedNextNode_;
            TransitionTo(next);
        }
    }
    else if (status == ComboState::Success)
    {
        if (bufferedNextNode_)
        {
            ComboNode* next = bufferedNextNode_;
            TransitionTo(next);
        }
        else
        {
            Reset();
        }
    }
}

/// @brief コンボを強制中断して初期状態に戻す（被弾時など）
void ComboTree::Reset()
{
    if (currentNode_)
    {
        currentNode_->Exit();
        currentNode_->Reset();
        currentNode_ = nullptr;
    }

    bufferedNextNode_ = nullptr;
    bufferedPriority_ = std::numeric_limits<int>::min();
    bufferedHasCondition_ = false;
}

/// @brief 遷移リストから条件を満たす最も優先度の高いノードを探す
/// @param transitions 
/// @return 
ComboTree::ResolvedTransition ComboTree::FindNextValidTransition(const std::vector<ComboTransition>& transitions)
{
    for (const auto& transition : transitions)
    {
        if (!transition.nextNode) continue;

        Entity owner = transition.nextNode->GetOwner();

        if (transition.Evaluate(owner))
        {
            if (transition.nextNode->IsActionNode())
            {
                return { transition.nextNode.get(), transition.priority, transition.HasConditions() };
            }

            auto resolved = FindNextValidTransition(transition.nextNode->GetTransitions());
            if (resolved.node)
            {
                return resolved;
            }
        }
    }

    return {};
}

/// @brief 指定ノードへ遷移する
/// @param nextNode 
void ComboTree::TransitionTo(ComboNode* nextNode)
{
    if (currentNode_)
    {
        currentNode_->Exit();
        currentNode_->Reset();
    }

    currentNode_ = nextNode;
    bufferedNextNode_ = nullptr;
    bufferedPriority_ = std::numeric_limits<int>::min();
    bufferedHasCondition_ = false;

    if (currentNode_)
    {
        currentNode_->Enter();
    }
}
