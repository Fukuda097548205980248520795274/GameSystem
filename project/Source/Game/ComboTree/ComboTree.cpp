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

    // ルート遷移リストに追加
    rootTransitions_.push_back(std::move(transition));

    // 優先度順にソート（同優先度の場合は条件付きの方を優先）
    std::stable_sort(rootTransitions_.begin(), rootTransitions_.end(),
        [](const ComboTransition& a, const ComboTransition& b)
        {
            if (a.priority != b.priority)
                return a.priority > b.priority;

            bool aHasCond = a.HasConditions();
            bool bHasCond = b.HasConditions();

            if (aHasCond != bHasCond)return aHasCond;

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

    // 条件名が空でない場合は条件を追加
    if (!conditionName.empty())
    {
        conditions.push_back({ conditionName, false });
    }

    // ルート遷移を追加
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

    // 条件を満たすルート遷移が見つかった場合は遷移する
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

    // 現在のノードを更新して状態を取得
    ComboState status = currentNode_->Update();

    // コンボが失敗した場合はリセット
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

    // コンボがキャンセル可能な状態または成功した場合に次のノードへ遷移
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
    // 現在のノードを終了してリセット
    if (currentNode_)
    {
        currentNode_->Exit();
        currentNode_->Reset();
        currentNode_ = nullptr;
    }

    // 予約情報をクリア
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

        // 遷移条件を評価
        if (transition.Evaluate(owner))
        {
            // 条件を満たす遷移が見つかった場合はそのノードを返す
            if (transition.nextNode->IsActionNode())
            {
                return { transition.nextNode.get(), transition.priority, transition.HasConditions() };
            }

            // アクションノードでない場合は次の遷移を再帰的に探索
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
    // 現在のノードを終了してリセット
    if (currentNode_)
    {
        currentNode_->Exit();
        currentNode_->Reset();
    }

    // 遷移先のノードを現在のノードとして設定し、予約情報をクリア
    currentNode_ = nextNode;
    bufferedNextNode_ = nullptr;
    bufferedPriority_ = std::numeric_limits<int>::min();
    bufferedHasCondition_ = false;

    // 遷移先のノードを開始
    if (currentNode_)
    {
        currentNode_->Enter();
    }
}
