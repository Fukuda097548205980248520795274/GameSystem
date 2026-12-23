#pragma once
#include "ComboNode/ComboNode.h"

class ComboTree
{
public:

    /// @brief コンストラクタ
    ComboTree() = default;

    /// @brief デストラクタ
    ~ComboTree() = default;

    /// @brief コンボの始点となるルート遷移を追加する（複数条件・優先度対応）
    /// @param rootNode 
    /// @param conditions 
    /// @param matchMode 
    /// @param priority 
    void AddRootTransition(std::unique_ptr<ComboNode> rootNode, std::vector<ComboCondition> conditions, ConditionMatchMode matchMode = ConditionMatchMode::All, int priority = 0);

    /// @brief コンボの始点となるルート遷移を追加する
    /// @param rootNode 
    /// @param conditionName 
    /// @param priority 
    void AddRootTransition(std::unique_ptr<ComboNode> rootNode, const std::string& conditionName = "", int priority = 0);

    /// @brief コンボの開始を試みる（ルート遷移の条件を評価して最初のノードに遷移する）
    /// @return 
    bool TryStart();

    /// @brief 毎フレームの更新処理
    void Update();

    /// @brief コンボを強制中断して初期状態に戻す（被弾時など）
    void Reset();

    /// @brief 現在コンボ実行中かどうか
    /// @return 
    bool IsAttacking() const { return currentNode_ != nullptr; }

    /// @brief 現在実行中のノードを取得する
    /// @return 
    ComboNode* GetCurrentNode() const { return currentNode_; }

    /// @brief ツリー名を設定する
    /// @param name
    void SetName(const std::string& name) { name_ = name; }

    /// @brief ツリー名を取得する
    /// @return
    const std::string& GetName() const { return name_; }


private:

    // 解決された遷移候補
    struct ResolvedTransition
    {
        // コンボノード
        ComboNode* node = nullptr;

        // 優先度
        int priority = std::numeric_limits<int>::min();

        // 条件が1つでも設定されているかどうか
        bool hasCondition = false;
    };

    /// @brief 遷移リストから条件を満たす最も優先度の高いノードを探す（経由ノードは再帰的に解決）
    /// @param transitions 
    /// @return 
    ResolvedTransition FindNextValidTransition(const std::vector<ComboTransition>& transitions);

    /// @brief 指定ノードへ遷移する
    /// @param nextNode 
    void TransitionTo(ComboNode* nextNode);


private:

    // ルート遷移一覧（弱始動・強始動・ダッシュ攻撃始動などを複数登録可能）
    std::vector<ComboTransition> rootTransitions_;

    // 現在実行中のノード
    ComboNode* currentNode_ = nullptr;

    // 先行入力で予約されている次のノード
    ComboNode* bufferedNextNode_ = nullptr;

    // 予約されている遷移の優先度（より高優先度の条件が成立したら上書きするため）
    int bufferedPriority_ = std::numeric_limits<int>::min();

    // 予約されている遷移の条件が1つでも設定されているかどうか
    bool bufferedHasCondition_ = false;

    // 名前
    std::string name_ = "";
};

