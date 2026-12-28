#include "BehaviorTreeComponent.hpp"

/// @brief コピーコンストラクタ
/// @param other 
BehaviorTreeEntry::BehaviorTreeEntry(const BehaviorTreeEntry& other):
    key(other.key),
    behaviorTree(other.behaviorTree),
    aiScriptHandle(other.aiScriptHandle),
    aiScriptObject(other.aiScriptObject),
    treeFileName(other.treeFileName),
    filePath(other.filePath),
    moduleName(other.moduleName),
    className(other.className),
    isLoadFailed(other.isLoadFailed),
    savedEntityProperties(other.savedEntityProperties),
    savedIntProperties(other.savedIntProperties),
    savedFloatProperties(other.savedFloatProperties),
    savedBoolProperties(other.savedBoolProperties),
    savedVector2Properties(other.savedVector2Properties),
    savedVector3Properties(other.savedVector3Properties),
    savedStringProperties(other.savedStringProperties)
{
    if (aiScriptObject) aiScriptObject->AddRef();
}

// @brief デストラクタ
BehaviorTreeEntry::~BehaviorTreeEntry()
{
    // 既存のスクリプトオブジェクトを解放
    ReleaseScriptRuntime();
}

/// @brief コピー代入演算子
/// @param other 
/// @return 
BehaviorTreeEntry& BehaviorTreeEntry::operator=(const BehaviorTreeEntry& other)
{
    if (this == &other) return *this;

    // 既存のスクリプトオブジェクトを解放
    ReleaseScriptRuntime();

    key = other.key;
    behaviorTree = other.behaviorTree;
    aiScriptHandle = other.aiScriptHandle;
    aiScriptObject = other.aiScriptObject;
    treeFileName = other.treeFileName;
    filePath = other.filePath;
    moduleName = other.moduleName;
    className = other.className;
    isLoadFailed = other.isLoadFailed;
    savedEntityProperties = other.savedEntityProperties;
    savedIntProperties = other.savedIntProperties;
    savedFloatProperties = other.savedFloatProperties;
    savedBoolProperties = other.savedBoolProperties;
    savedVector2Properties = other.savedVector2Properties;
    savedVector3Properties = other.savedVector3Properties;
    savedStringProperties = other.savedStringProperties;

    // コピー後に参照カウントを増やす
    if (aiScriptObject) aiScriptObject->AddRef();
    return *this;
}

/// @brief ムーブコンストラクタ
/// @param other 
BehaviorTreeEntry::BehaviorTreeEntry(BehaviorTreeEntry&& other) noexcept :
    key(std::move(other.key)),
    behaviorTree(std::move(other.behaviorTree)),
    aiScriptHandle(std::move(other.aiScriptHandle)),
    aiScriptObject(other.aiScriptObject),
    treeFileName(std::move(other.treeFileName)),
    filePath(std::move(other.filePath)),
    moduleName(std::move(other.moduleName)),
    className(std::move(other.className)),
    isLoadFailed(other.isLoadFailed),
    savedEntityProperties(std::move(other.savedEntityProperties)),
    savedIntProperties(std::move(other.savedIntProperties)),
    savedFloatProperties(std::move(other.savedFloatProperties)),
    savedBoolProperties(std::move(other.savedBoolProperties)),
    savedVector2Properties(std::move(other.savedVector2Properties)),
    savedVector3Properties(std::move(other.savedVector3Properties)),
    savedStringProperties(std::move(other.savedStringProperties))
{
    other.aiScriptObject = nullptr;
}

/// @brief ムーブ代入演算子
/// @param other 
/// @return 
BehaviorTreeEntry& BehaviorTreeEntry::operator=(BehaviorTreeEntry&& other) noexcept
{
    if (this == &other) return *this;

    // 既存のスクリプトオブジェクトを解放
    ReleaseScriptRuntime();

    key = std::move(other.key);
    behaviorTree = std::move(other.behaviorTree);
    aiScriptHandle = std::move(other.aiScriptHandle);
    aiScriptObject = other.aiScriptObject;
    treeFileName = std::move(other.treeFileName);
    filePath = std::move(other.filePath);
    moduleName = std::move(other.moduleName);
    className = std::move(other.className);
    isLoadFailed = other.isLoadFailed;
    savedEntityProperties = std::move(other.savedEntityProperties);
    savedIntProperties = std::move(other.savedIntProperties);
    savedFloatProperties = std::move(other.savedFloatProperties);
    savedBoolProperties = std::move(other.savedBoolProperties);
    savedVector2Properties = std::move(other.savedVector2Properties);
    savedVector3Properties = std::move(other.savedVector3Properties);
    savedStringProperties = std::move(other.savedStringProperties);

    // ムーブ後に元のオブジェクトのスクリプトオブジェクトを無効化
    other.aiScriptObject = nullptr;
    return *this;
}


/// @brief スクリプトランタイムを解放する
void BehaviorTreeEntry::ReleaseScriptRuntime()
{
    if (aiScriptObject)
    {
        aiScriptObject->Release();
        aiScriptObject = nullptr;
    }
}



/// @brief キーでエントリを検索
/// @param key 
/// @return 
BehaviorTreeEntry* BehaviorTreeComponent::FindEntry(const std::string& key)
{
    for (auto& entry : entries)
    {
        if (entry.key == key) return &entry;
    }

    return nullptr;
}

/// @brief キーでエントリを検索（const版）
/// @param key 
/// @return 
const BehaviorTreeEntry* BehaviorTreeComponent::FindEntry(const std::string& key) const
{
    for (const auto& entry : entries)
    {
        if (entry.key == key) return &entry;
    }

    return nullptr;
}

/// @brief 指定キーが既に存在するか確認（ignoreIndex で自分自身を除外可能）
/// @param key 
/// @param ignoreIndex 
/// @return 
bool BehaviorTreeComponent::HasKey(const std::string& key, int ignoreIndex) const
{
    for (size_t i = 0; i < entries.size(); ++i)
    {
        if (static_cast<int>(i) == ignoreIndex) continue;
        if (entries[i].key == key) return true;
    }

    return false;
}

/// @brief 重複しないツリー名（キー）を生成する
/// @param baseName 
/// @param ignoreIndex 
/// @return 
std::string BehaviorTreeComponent::GenerateUniqueKey(const std::string& baseName, int ignoreIndex) const
{
    std::string base = baseName.empty() ? "State" : baseName;

    // 末尾がアンダースコアの場合はそのまま連番を付ける
    if (base.back() == '_')
    {
        for (int n = 0;; ++n)
        {
            std::string candidate = base + std::to_string(n);
            if (!HasKey(candidate, ignoreIndex)) return candidate;
        }
    }

    // 末尾に連番が付いていない場合はそのまま使えるか確認
    if (!HasKey(base, ignoreIndex)) return base;

    // 末尾に連番を付けて重複しない名前を生成
    for (int n = 1;; ++n)
    {
        std::string candidate = base + "_" + std::to_string(n);
        if (!HasKey(candidate, ignoreIndex)) return candidate;
    }
}

/// @brief エントリの名前（切替キー）を安全に変更する
/// @param index 
/// @param rawNewKey 
/// @param outError 
/// @return 
bool BehaviorTreeComponent::RenameEntry(size_t index, const std::string& rawNewKey, std::string* outError)
{
    // インデックスが範囲外の場合はエラー
    if (index >= entries.size())
    {
        if (outError) *outError = "対象のエントリが見つかりません。";
        return false;
    }

    // 前後の空白を除去（UTF-8日本語でも安全）
    const size_t first = rawNewKey.find_first_not_of(" \t\r\n");
    if (first == std::string::npos)
    {
        if (outError) *outError = "ツリー名は空にできません。";
        return false;
    }

    const size_t last = rawNewKey.find_last_not_of(" \t\r\n");
    const std::string newKey = rawNewKey.substr(first, last - first + 1);

    auto& entry = entries[index];
    const std::string oldKey = entry.key;

    // 変更前と変更後のキーが同じ場合はツリー名のみ同期
    if (oldKey == newKey)
    {
        if (entry.behaviorTree) entry.behaviorTree->SetName(newKey);
        return true;
    }

    // 既に同じ名前が存在する場合はエラー
    if (HasKey(newKey, static_cast<int>(index)))
    {
        if (outError) *outError = "同じツリー名が既に存在します: " + newKey;
        return false;
    }

    // キーを変更
    if (activeKey == oldKey) activeKey = newKey;
    if (pendingKey == oldKey) pendingKey = newKey;
    entry.key = newKey;

    // ビヘイビアツリーの名前も変更
    if (entry.behaviorTree)
    {
        entry.behaviorTree->SetName(newKey);
    }

    return true;
}

/// @brief ツリーを切り替える（エディタ停止中は immediate = true で即時反映、プレイ中は pendingKey に予約）
/// @param key 
/// @param immediate 
/// @return 
bool BehaviorTreeComponent::RequestSwitch(const std::string& key, bool immediate)
{
    // 指定されたキーが存在しない場合は切り替え不可
    if (!FindEntry(key)) return false;

    if (immediate)
    {
        activeKey = key;
        pendingKey.clear();
    }
    else
    {
        if (activeKey == key) pendingKey.clear();
        else pendingKey = key;
    }

    return true;
}

/// @brief エントリを安全に削除する
/// @param index 
void BehaviorTreeComponent::RemoveEntry(size_t index)
{
    // インデックスが範囲外の場合は何もしない
    if (index >= entries.size()) return;

    const std::string removedKey = entries[index].key;
    const bool wasActive = (activeKey == removedKey);

    // 削除するエントリのビヘイビアツリーを中断・リセット
    if (entries[index].behaviorTree)
    {
        entries[index].behaviorTree->Abort();
    }

    // 削除するエントリが切替予約中だった場合は pendingKey をクリア
    if (pendingKey == removedKey)
    {
        pendingKey.clear();
    }

    entries.erase(entries.begin() + index);

    // 削除したエントリがアクティブだった場合は先頭へ切り替え
    if (wasActive)
    {
        activeKey = entries.empty() ? "" : entries.front().key;
        if (pendingKey == activeKey) pendingKey.clear();
    }
}
