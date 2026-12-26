#include "BehaviorTreeSystem.hpp"
#include "Engine.hpp"
#include "ECS/RegistryECS/RegistryECS.hpp"
#include "ECS/ComponentECS/ComponentECS.hpp"

/// @brief 全エンティティのビヘイビアツリーを更新する
/// @param registry ECSレジストリ
void Detail::BehaviorTreeSystem::Update(RegistryECS* registry)
{
    if (!registry) return;

    // ループ外でエディタを取得しておく
    auto* engine = Engine::GetInstance();
    auto* renderContext = engine ? engine->GetRenderContext() : nullptr;
    auto* ecsEditor = renderContext ? renderContext->GetECSEditor() : nullptr;
    auto* btEditor = ecsEditor ? ecsEditor->GetBehaviorTreeEditor() : nullptr;

    auto activeEntities = registry->GetActiveEntities();
    for (Entity entity : activeEntities)
    {
        // プレハブ（雛形）は実行しない
        if (registry->HasComponent<PrefabRenderComponent>(entity)) continue;

        if (!registry->HasComponent<BehaviorTreeComponent>(entity)) continue;

        auto* btComp = registry->GetComponent<BehaviorTreeComponent>(entity);
        if (!btComp || btComp->entries.empty()) continue;

        // 1. 切り替え予約（pendingKey）があれば反映する
        ProcessPendingSwitch(btComp);

        // 2. activeKey が未設定・無効なら先頭エントリにフォールバック
        if (btComp->activeKey.empty() || !btComp->FindEntry(btComp->activeKey))
        {
            btComp->activeKey = btComp->entries.front().key;
        }

        // 3. アクティブなエントリを取得
        BehaviorTreeEntry* activeEntry = btComp->GetActiveEntry();
        if (!activeEntry) continue;

        // ツリーが未構築かつファイル名が設定されていれば遅延生成する
        if (!activeEntry->behaviorTree && !activeEntry->isLoadFailed && !activeEntry->treeFileName.empty() && btEditor)
        {
            activeEntry->behaviorTree = btEditor->CreateTree(activeEntry->treeFileName, entity);
            if (activeEntry->behaviorTree)
            {
                activeEntry->behaviorTree->SetName(activeEntry->key);
            }
            else
            {
                activeEntry->isLoadFailed = true;
            }
        }

        // 生成に失敗した、または未設定ならスキップ
        if (!activeEntry->behaviorTree) continue;

        // 4. アクティブなツリーを1ステップ実行
        activeEntry->behaviorTree->Exec();
    }
}

/// @brief 予約されているツリーの切り替え（pendingKey）を反映する
/// @param btComp 対象のコンポーネント
void Detail::BehaviorTreeSystem::ProcessPendingSwitch(BehaviorTreeComponent* btComp)
{
    if (btComp->pendingKey.empty()) return;

    // 同じキーへの切り替え予約なら何もしない
    if (btComp->pendingKey == btComp->activeKey)
    {
        btComp->pendingKey.clear();
        return;
    }

    // 切り替え先が存在するか確認
    BehaviorTreeEntry* nextEntry = btComp->FindEntry(btComp->pendingKey);
    if (!nextEntry)
    {
        Engine::GetInstance()->Log(LogLevel::Warning,
            "BehaviorTreeSystem: 切り替え先キーが見つかりません: " + btComp->pendingKey);
        btComp->pendingKey.clear();
        return;
    }

    // 【重要】activeKey を変える「前」に旧ツリーを Abort する
    // （ActionNode::Abort が現在の activeKey の aiScriptObject に対して _Exit を呼ぶため）
    if (BehaviorTreeEntry* currentEntry = btComp->GetActiveEntry())
    {
        if (currentEntry->behaviorTree)
        {
            currentEntry->behaviorTree->Abort();
        }
    }

    // アクティブキーを切り替え、予約をクリア
    btComp->activeKey = btComp->pendingKey;
    btComp->pendingKey.clear();

    // 新ツリーの状態を初期化
    if (nextEntry->behaviorTree)
    {
        nextEntry->behaviorTree->InitState();
    }
}
