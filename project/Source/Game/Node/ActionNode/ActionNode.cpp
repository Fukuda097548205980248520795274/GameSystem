#include "ActionNode.hpp"
#include "Engine.hpp"

/// @brief 実行
/// @return 
Node::State ActionNode::Exec()
{
    if (!owner_ || actionName_.empty() || !engine_) return State::Failure;

    auto* scriptSystem = engine_->GetScriptSystem();
    if (!scriptSystem) return State::Failure;

    // 初回実行時は開始処理（<ActionName>_Exec）を呼ぶ
    if (!isRunning_)
    {
        // ブレークポイントが設定されている場合は、デバッガを呼び出す
#ifdef DEVELOPMENT
        if (breakpoints_.onExec)
        {
            __debugbreak();
            breakpoints_.onExec = false;
        }
#endif

        // 開始処理（<ActionName>_Exec）を呼ぶ
        scriptSystem->CallVoidMethod(owner_, actionName_ + "_Exec", true);
        isRunning_ = true;
    }

    // ブレークポイントが設定されている場合は、デバッガを呼び出す
#ifdef DEVELOPMENT
    if (breakpoints_.onUpdate)
    {
        __debugbreak();
        breakpoints_.onUpdate = false;
    }
#endif

    // 更新処理（<ActionName>_Update）を呼ぶ
    int stateVal = scriptSystem->CallIntMethod(owner_, actionName_ + "_Update", static_cast<int>(State::Failure));
    State result = static_cast<State>(stateVal);

    // 実行中の場合はそのまま Running を返す
    if (result == State::Running)
    {
        return State::Running;
    }


    // ブレークポイントが設定されている場合は、デバッガを呼び出す
#ifdef DEVELOPMENT
    if (breakpoints_.onExit)
    {
        __debugbreak();
        breakpoints_.onExit = false;
    }
#endif

    // 成功または失敗で終了した場合は終了処理（<ActionName>_Exit）を呼んでリセット
    scriptSystem->CallVoidMethod(owner_, actionName_ + "_Exit", true);
    isRunning_ = false;

    return result;
}

/// @brief 中断処理
void ActionNode::Abort()
{
    if (!isRunning_) return;

    if (owner_ && !actionName_.empty() && engine_)
    {
        if (auto* scriptSystem = engine_->GetScriptSystem())
        {
#ifdef DEVELOPMENT
            if (breakpoints_.onExit)
            {
                __debugbreak();
                breakpoints_.onExit = false;
            }
#endif
            scriptSystem->CallVoidMethod(owner_, actionName_ + "_Exit", true);
        }
    }

    isRunning_ = false;
}

#ifdef DEVELOPMENT

/// @brief カスタムノードUIを描画する
/// @param zoom 
void ActionNode::DrawCustomNodeUI(float zoom)
{
    ImGui::PushID(editorNodeId_ + 10000);

    ImGui::Text("Action: %s", actionName_.c_str());
    ImGui::Text("Breakpoints:");

    ImGui::Checkbox("Exec", &breakpoints_.onExec);
    ImGui::SameLine();
    ImGui::Checkbox("Update", &breakpoints_.onUpdate);
    ImGui::SameLine();
    ImGui::Checkbox("Exit", &breakpoints_.onExit);

    ImGui::PopID();
}

#endif
