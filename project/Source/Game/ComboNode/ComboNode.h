#pragma once
#include <string>
#include <vector>
#include <memory>
#include "ECS/EntityECS/EntityECS.hpp"

// @brief コンボの状態を表す列挙型
enum class ComboState : int
{
    // @brief 実行中の状態
    Running = 0,

    // @brief 成功した状態
    Success = 1,

    // @brief 失敗した状態
    Failure = 2,

    // @brief 実行中のアクションをキャンセル可能な状態
    Cancelable = 3
};

// @brief 条件の評価モードを表す列挙型
enum class ConditionMatchMode
{
    // @brief すべての条件を満たす必要がある
    All,

    // @brief いずれかの条件を満たせばOK
    Any
};

class ComboNode;

// @brief 単一の遷移条件
struct ComboCondition
{
    // スクリプト側の bool Method() 名
    std::string methodName = "";

    // true の場合、戻り値を反転する（!Method()）
    bool invert = false;
};

// @brief 次のコンボノードへの遷移定義（エッジ）
struct ComboTransition
{
    // この遷移を成立させるための条件リスト（空の場合は無条件で成立）
    std::vector<ComboCondition> conditions;

    // 複数条件の評価方式（AND / OR）
    ConditionMatchMode matchMode = ConditionMatchMode::All;

    // 評価優先度（値が大きいほど先に評価される）
    int priority = 0;

    // 条件を満たしたときに遷移する次のノード
    std::unique_ptr<ComboNode> nextNode;

    /// @brief すべての条件を評価する
    /// @param owner 
    /// @return 
    bool Evaluate(Entity owner) const;

    /// @brief 条件が1つでも設定されているかどうかを判定する
    /// @return 
    bool HasConditions() const;
};

class ComboNode
{
public:

    /// @brief コンストラクタ
    /// @param owner 
    /// @param actionName 
    /// @param nodeName 
    ComboNode(Entity owner, const std::string& actionName, const std::string& nodeName = "")
        : owner_(owner), actionName_(actionName), nodeName_(nodeName) {
    }

    /// @brief 複数条件を指定して次の派生先（遷移）を追加する
    /// @param nextNode 
    /// @param conditions 
    /// @param matchMode 
    /// @param priority 
    void AddTransition(std::unique_ptr<ComboNode> nextNode, std::vector<ComboCondition> conditions, ConditionMatchMode matchMode = ConditionMatchMode::All, int priority = 0);

    /// @brief 単一条件を指定して次の派生先（遷移）を追加する
    /// @param nextNode 
    /// @param conditionName 
    /// @param priority 
    void AddTransition(std::unique_ptr<ComboNode> nextNode, const std::string& conditionName = "", int priority = 0);

    /// @brief 遷移リストを取得する（優先度降順）
    /// @return 
    const std::vector<ComboTransition>& GetTransitions() const { return transitions_; }

    /// @brief ノード開始時の処理（<ActionName>_Enter があれば呼ぶ）
    void Enter();

    /// @brief ノードの更新処理（<ActionName>_Combo を呼ぶ）
    /// @return 
    ComboState Update();

    /// @brief ノード終了時の処理（<ActionName>_Exit があれば呼ぶ）
    void Exit();

    /// @brief 状態をリセットする
    void Reset() { isRunning_ = false; }

    /// @brief 所有エンティティを取得する
    /// @return 
    Entity GetOwner() const { return owner_; }

    /// @brief ノード名を取得する
    /// @return 
    const std::string& GetNodeName() const { return nodeName_; }

    /// @brief アクション名を取得する
    /// @return 
    const std::string& GetActionName() const { return actionName_; }

    /// @brief このノードがアクションノードかどうかを判定する（アクション名が空の場合は経由ノード扱い）
    /// @return 
    bool IsActionNode() const { return !actionName_.empty(); }

    /// @brief ノード名を設定する
    /// @param nodeName 
    void SetNodeName(const std::string& nodeName) { nodeName_ = nodeName; }

private:

    // 所有者のエンティティ
    Entity owner_;

    // スクリプト側のアクション名
    std::string actionName_ = "";

    // エディタ・デバッグ用のノード名
    std::string nodeName_ = "";

    // 実行中かどうか
    bool isRunning_ = false;

    // 次の攻撃への遷移リスト（優先度降順に保持）
    std::vector<ComboTransition> transitions_;
};

