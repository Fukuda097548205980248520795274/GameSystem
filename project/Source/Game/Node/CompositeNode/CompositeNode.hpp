#pragma once
#include "../Node.hpp"

class CompositeNode : public Node
{
public:

    /// @brief コンストラクタ
    CompositeNode() : Node() {}

    /// @brief 実行
    /// @return ノードの状態
    virtual State Exec() override = 0;

    /// @brief 子ノードを追加する
    /// @param child 
    void AddChild(std::unique_ptr<Node> child) { children_.push_back(std::move(child)); }

    /// @brief 中断処理
    virtual void Abort() override;

    /// @brief 所有者を設定する
    /// @param owner 
    virtual void SetOwner(Entity owner) override { for (auto& child : children_) { child->SetOwner(owner); } }


#ifdef DEVELOPMENT

    /// @brief デバッグ状態のリセット（毎フレームのツリー更新の先頭で呼ぶ）
    void ResetStatusRecursive() override;

    /// @brief デバッグ用の再帰描画処理
    void DrawDebuggerRecursive(float zoom = 1.0f) override;

    /// @brief デバッグ情報を設定する
    /// @param idCounter 
    void AssignRuntimeIDs(int& idCounter) override;

    /// @brief レイアウト計算
    /// @param depth 
    /// @param currentX 
    /// @param offsetX 
    /// @param offsetY 
    /// @return 
    float CalculateLayout(int depth, float& currentY, float offsetX, float offsetY) override;

#endif


protected:

    /// @brief 子ノードたち
    std::vector<std::unique_ptr<Node>> children_;
};

