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
            return a.priority > b.priority;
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

/// @brief 毎フレームの更新処理
void ComboTree::Update()
{
    // 待機状態（コンボ未実行）の場合：ルート遷移群から条件を満たすものを探す
    if (!currentNode_)
    {
        auto resolved = FindNextValidTransition(rootTransitions_);
        if (resolved.node)
        {
            TransitionTo(resolved.node);
        }
        return;
    }

    // コンボ実行中の場合：現在のノードを更新
    ComboStatus status = currentNode_->Update();

    // 失敗・中断が返されたら即座にリセット
    if (status == ComboStatus::Failure)
    {
        Reset();
        return;
    }

    // 実行中の先行入力チェック
    // 未予約、または現在の予約より優先度の高い遷移条件を満たした場合に予約を更新
    auto candidate = FindNextValidTransition(currentNode_->GetTransitions());
    if (candidate.node)
    {
        if (!bufferedNextNode_ || candidate.priority > bufferedPriority_)
        {
            bufferedNextNode_ = candidate.node;
            bufferedPriority_ = candidate.priority;
        }
    }

    // 遷移判定
    if (status == ComboStatus::Cancelable)
    {
        // キャンセル可能状態で、すでに次の派生先が予約済みなら即座に遷移
        if (bufferedNextNode_)
        {
            ComboNode* next = bufferedNextNode_;
            TransitionTo(next);
        }
    }
    else if (status == ComboStatus::Success)
    {
        // 現在の攻撃が完了した時点で、派生先が予約済みなら遷移、なければコンボ終了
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

        // 条件リストを評価
        if (transition.Evaluate(owner))
        {
            // アクションを持つノードならそれを返す
            if (transition.nextNode->IsActionNode())
            {
                return { transition.nextNode.get(), transition.priority };
            }

            // 条件分岐専用の経由ノードの場合は、さらにその先の遷移を再帰的に解決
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

    if (currentNode_)
    {
        currentNode_->Enter();
    }
}
