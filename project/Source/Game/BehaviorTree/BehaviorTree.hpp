#pragma once
#include "Node/Node.hpp"

class BehaviorTree
{
public:

    /// @brief 状態
    enum class State
    {
        None,
        Success,
        Failure,
        Running,
    };


public:

    /// @brief コンストラクタ
    /// @param root ルートノード
    BehaviorTree(std::unique_ptr<Node> root, const std::string& name) : root_(std::move(root)), name_(name) {}

    /// @brief 仮想デストラクタ
    virtual ~BehaviorTree() = default;

    /// @brief 実行
    State Exec();

    /// @brief ルートノードを取得する
    /// @return 
    Node* GetRoot() const { return root_.get(); }

    /// @brief 中断処理
    void Abort();

    /// @brief 現在の状態を取得する
    /// @return 
    State GetCurrentState() const { return currentState_; }

    /// @brief 状態を初期化する
    void InitState() { currentState_ = State::None; }

    /// @brief ツリーの名前を取得する
    /// @return 
    const std::string& GetName() const { return name_; }

    /// @brief 所有者を設定する
    /// @param owner 
    void SetOwner(Entity owner) { if (root_) root_->SetOwner(owner); }

    /// @brief ツリーの名前を設定する
    /// @param name 
    void SetName(const std::string& name) { name_ = name; }


protected:

    /// @brief ルートノード
    std::unique_ptr<Node> root_ = nullptr;

    /// @brief 現在の状態
    State currentState_ = State::None;

    /// @brief ツリーの名前
    std::string name_{};
};

