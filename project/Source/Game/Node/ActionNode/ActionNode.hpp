#pragma once
#include "../Node.hpp"

class ActionNode : public Node
{
public:

    /// @brief ブレークポイント
    struct Breakpoints
    {
        bool onExec = false;
        bool onUpdate = false;
        bool onExit = false;
    };

public:

    /// @brief コンストラクタ
    /// @param owner 
    /// @param actionName 
    ActionNode(Entity owner, const std::string& actionName)
        : Node(), owner_(owner), actionName_(actionName) {
    }

    /// @brief 実行
    /// @return ノードの状態
    State Exec() override;

    /// @brief 中断処理
    void Abort() override;

    /// @brief 所有者を設定する
    /// @param owner 
    void SetOwner(Entity owner) override { owner_ = owner; }

    /// @brief アクション名を設定する
    /// @param actionName 
    void SetActionName(const std::string& actionName) { actionName_ = actionName; }

    /// @brief アクション名を取得する
    /// @return 
    const std::string& GetActionName() const { return actionName_; }

protected:

#ifdef DEVELOPMENT

    /// @brief カスタムノードUIを描画する
    /// @param zoom 
    void DrawCustomNodeUI(float zoom) override;

#endif

private:

    /// @brief 所有者
    Entity owner_ = kNullEntity;

    /// @brief スクリプト側のアクション名
    std::string actionName_ = "";

    /// @brief 実行中かどうか
    bool isRunning_ = false;

    /// @brief ブレークポイント
    Breakpoints breakpoints_;
};

