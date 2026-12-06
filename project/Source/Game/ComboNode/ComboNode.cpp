#include "ComboNode.h"
#include "Engine.hpp"
#include <algorithm>

/// @brief 遷移条件を評価する
/// @param owner 
/// @return 
bool ComboTransition::Evaluate(Entity owner) const
{
    // 条件が1つも設定されていない場合は無条件で遷移可能
    if (conditions.empty())
    {
        return true;
    }

    auto scriptSystem = Engine::GetInstance()->GetScriptSystem();
    if (!scriptSystem) return false;

    if (matchMode == ConditionMatchMode::All)
    {
        // AND評価：1つでも失敗すれば false
        for (const auto& cond : conditions)
        {
            if (cond.methodName.empty()) continue;

            bool result = scriptSystem->CallComboBoolMethod(owner, cond.methodName, false);
            if (cond.invert) result = !result;

            if (!result) return false;
        }
        return true;
    }
    else
    {
        // OR評価：1つでも成功すれば true
        for (const auto& cond : conditions)
        {
            if (cond.methodName.empty()) return true;

            bool result = scriptSystem->CallComboBoolMethod(owner, cond.methodName, false);
            if (cond.invert) result = !result;

            if (result) return true;
        }
        return false;
    }
}

/// @brief 複数条件を指定して次の派生先（遷移）を追加する
/// @param nextNode 
/// @param conditions 
/// @param matchMode 
/// @param priority 
void ComboNode::AddTransition(std::unique_ptr<ComboNode> nextNode, std::vector<ComboCondition> conditions, ConditionMatchMode matchMode, int priority)
{
    if (!nextNode) return;

    ComboTransition transition;
    transition.conditions = std::move(conditions);
    transition.matchMode = matchMode;
    transition.priority = priority;
    transition.nextNode = std::move(nextNode);

    transitions_.push_back(std::move(transition));

    // 優先度が高い順に並べ替える（同じ優先度は登録順を維持）
    std::stable_sort(transitions_.begin(), transitions_.end(),
        [](const ComboTransition& a, const ComboTransition& b)
        {
            return a.priority > b.priority;
        });
}

/// @brief 単一条件を指定して次の派生先（遷移）を追加する
/// @param nextNode 
/// @param conditionName 
/// @param priority 
void ComboNode::AddTransition(std::unique_ptr<ComboNode> nextNode, const std::string& conditionName, int priority)
{
    std::vector<ComboCondition> conditions;
    if (!conditionName.empty())
    {
        conditions.push_back({ conditionName, false });
    }
    AddTransition(std::move(nextNode), std::move(conditions), ConditionMatchMode::All, priority);
}

/// @brief ノード開始時の処理（<ActionName>_Enter があれば呼ぶ）
void ComboNode::Enter()
{
    isRunning_ = true;

    auto scriptSystem = Engine::GetInstance()->GetScriptSystem();
    if (actionName_.empty() || !scriptSystem) return;

    // オプションで <ActionName>_Enter() を呼び出す
    scriptSystem->CallComboVoidMethod(owner_, actionName_ + "_Enter", true);
}

/// @brief ノードの更新処理（<ActionName>_Combo を呼ぶ）
/// @return 
ComboStatus ComboNode::Update()
{
    if (!isRunning_)
    {
        Enter();
    }

    // アクション名が空（条件分岐専用の経由ノード）の場合は即完了扱いにして子へ渡す
    if (actionName_.empty())
    {
        return ComboStatus::Success;
    }

    auto scriptSystem = Engine::GetInstance()->GetScriptSystem();
    if (!scriptSystem) return ComboStatus::Failure;

    int result = scriptSystem->CallComboIntMethod(owner_, actionName_ + "_Combo", static_cast<int>(ComboStatus::Failure));
    return static_cast<ComboStatus>(result);
}

/// @brief ノード終了時の処理（<ActionName>_Exit があれば呼ぶ）
void ComboNode::Exit()
{
    if (!isRunning_) return;
    isRunning_ = false;

    auto scriptSystem = Engine::GetInstance()->GetScriptSystem();
    if (actionName_.empty() || !scriptSystem) return;

    // オプションで <ActionName>_Exit() を呼び出す
    scriptSystem->CallComboVoidMethod(owner_, actionName_ + "_Exit", true);
}
