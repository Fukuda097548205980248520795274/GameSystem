#pragma once
#include "BehaviorTree/BehaviorTree.hpp"

#include "Script/ScriptManager/ScriptManager.hpp"
#include "Vector/Vector2/Vector2.hpp"
#include "Vector/Vector3/Vector3.hpp"

/// @brief 1つのビヘイビアツリー＋専用AIスクリプトの設定単位
struct BehaviorTreeEntry
{
    // @brief デフォルトコンストラクタ
    BehaviorTreeEntry() = default;

    /// @brief コピーコンストラクタ
    /// @param other 
    BehaviorTreeEntry(const BehaviorTreeEntry& other);

    // @brief デストラクタ
    ~BehaviorTreeEntry();

    /// @brief コピー代入演算子
    /// @param other 
    /// @return 
    BehaviorTreeEntry& operator=(const BehaviorTreeEntry& other);

    /// @brief ムーブコンストラクタ
    /// @param other 
    BehaviorTreeEntry(BehaviorTreeEntry&& other) noexcept;

    /// @brief ムーブ代入演算子
    /// @param other 
    /// @return 
    BehaviorTreeEntry& operator=(BehaviorTreeEntry&& other) noexcept;

    /// @brief スクリプトランタイムを解放する
    void ReleaseScriptRuntime();



    /// @brief 切り替え用の識別キー
    std::string key = "Default";


    // @brief ビヘイビアツリー本体
    std::shared_ptr<BehaviorTree> behaviorTree = nullptr;

    // @brief AI専用スクリプトのハンドル
    Detail::ScriptHandle aiScriptHandle = Detail::ScriptHandle::Invalid();

    // @brief AI専用スクリプトのインスタンス
    asIScriptObject* aiScriptObject = nullptr;


    // @brief ビヘイビアツリーのファイル名
    std::string treeFileName = "";

    // @brief スクリプトのファイルパス
    std::string filePath = "";

    // @brief スクリプトのモジュール名
    std::string moduleName = "";

    // @brief スクリプトのクラス名
    std::string className = "";

    // @brief ビヘイビアツリーのロードに失敗したかどうかのフラグ
    bool isLoadFailed = false;


    // @brief インスペクターから編集したpublic変数の保存領域（Entity型）
    std::unordered_map<std::string, Entity> savedEntityProperties;

    // @brief インスペクターから編集したpublic変数の保存領域（int型）
    std::unordered_map<std::string, int> savedIntProperties;

    // @brief インスペクターから編集したpublic変数の保存領域（float型）
    std::unordered_map<std::string, float> savedFloatProperties;

    // @brief インスペクターから編集したpublic変数の保存領域（bool型）
    std::unordered_map<std::string, bool> savedBoolProperties;

    // @brief インスペクターから編集したpublic変数の保存領域（Vector2型）
    std::unordered_map<std::string, Vector2> savedVector2Properties;

    // @brief インスペクターから編集したpublic変数の保存領域（Vector3型）
    std::unordered_map<std::string, Vector3> savedVector3Properties;

    // @brief インスペクターから編集したpublic変数の保存領域（文字列型）
    std::unordered_map<std::string, std::string> savedStringProperties;
};

/// @brief ビヘイビアツリーコンポーネント
struct BehaviorTreeComponent
{
    /// @brief キーでエントリを検索
    /// @param key 
    /// @return 
    BehaviorTreeEntry* FindEntry(const std::string& key);

    /// @brief キーでエントリを検索（const版）
    /// @param key 
    /// @return 
    const BehaviorTreeEntry* FindEntry(const std::string& key) const;

    /// @brief 現在アクティブなエントリを取得
    BehaviorTreeEntry* GetActiveEntry() { return FindEntry(activeKey); }

    /// @brief 現在アクティブなエントリを取得（const版）
    const BehaviorTreeEntry* GetActiveEntry() const { return FindEntry(activeKey); }

    /// @brief 指定キーが既に存在するか確認（ignoreIndex で自分自身を除外可能）
    /// @param key 
    /// @param ignoreIndex 
    /// @return 
    bool HasKey(const std::string& key, int ignoreIndex = -1) const;

    /// @brief 重複しないツリー名（キー）を生成する
    /// @param baseName 
    /// @param ignoreIndex 
    /// @return 
    std::string GenerateUniqueKey(const std::string& baseName, int ignoreIndex = -1) const;

    /// @brief エントリの名前（切替キー）を安全に変更する
    /// @param index 
    /// @param rawNewKey 
    /// @param outError 
    /// @return 
    bool RenameEntry(size_t index, const std::string& rawNewKey, std::string* outError = nullptr);

    /// @brief ツリーを切り替える（エディタ停止中は immediate = true で即時反映、プレイ中は pendingKey に予約）
    /// @param key 
    /// @param immediate 
    /// @return 
    bool RequestSwitch(const std::string& key, bool immediate = false);

    /// @brief エントリを安全に削除する
    /// @param index 
    void RemoveEntry(size_t index);


    // ビヘイビアツリーのエントリリスト（複数のツリーを切り替え可能）
    std::vector<BehaviorTreeEntry> entries;

    /// @brief 現在アクティブなエントリのキー（初期状態も兼ねる）
    std::string activeKey = "";

    /// @brief 次フレーム冒頭で切り替える予約キー
    std::string pendingKey = "";
};

/// @brief BehaviorTreeComponent用の特殊化
template<>
inline void ComponentArray<BehaviorTreeComponent>::PostCopyProcess()
{
    for (auto& btComp : dense_)
    {
        for (auto& entry : btComp.entries)
        {
            // スクリプトランタイムを解放しておく
            entry.ReleaseScriptRuntime();

            // 複製時にビヘイビアツリーをリセットしておく
            entry.behaviorTree.reset();
            entry.isLoadFailed = false;
        }
    }
}


