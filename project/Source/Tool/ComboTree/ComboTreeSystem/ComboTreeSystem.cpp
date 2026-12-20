#include "ComboTreeSystem.hpp"
#include "Engine.hpp"
#include "ECS/RegistryECS/RegistryECS.hpp"
#include "ECS/ComponentECS/ComponentECS.hpp"

/// @brief 全エンティティのビヘイビアツリーを更新する
/// @param registry ECSレジストリ
void Detail::ComboTreeSystem::Update(RegistryECS* registry)
{
    if (!registry) return;

    auto* engine = Engine::GetInstance();
    auto* scriptSystem = engine ? engine->GetScriptSystem() : nullptr;
    if (!scriptSystem) return;

    // ループ外でエディタを取得しておく
    auto* renderContext = engine->GetRenderContext();
    auto* ecsEditor = renderContext ? renderContext->GetECSEditor() : nullptr;
    auto* ctEditor = ecsEditor ? ecsEditor->GetComboTreeEditor() : nullptr;

    auto activeEntities = registry->GetActiveEntities();
    for (Entity entity : activeEntities)
    {
        if (registry->HasComponent<PrefabRenderComponent>(entity)) continue;
        if (!registry->HasComponent<ComboTreeComponent>(entity)) continue;

        auto* ctComp = registry->GetComponent<ComboTreeComponent>(entity);
        if (!ctComp || ctComp->entries.empty()) continue;

        // 1. 切り替え予約（pendingKey）があれば反映する
        ProcessPendingSwitch(ctComp);

        // 2. activeKey が未設定・無効なら先頭エントリにフォールバック
        if (ctComp->activeKey.empty() || !ctComp->FindEntry(ctComp->activeKey))
        {
            ctComp->activeKey = ctComp->entries.front().key;
        }

        // 3. アクティブなエントリを取得
        ComboTreeEntry* activeEntry = ctComp->GetActiveEntry();
        if (!activeEntry) continue;

        // ツリーが未構築かつファイル名が設定されていれば遅延生成する
        if (!activeEntry->comboTree && !activeEntry->isLoadFailed && !activeEntry->treeFileName.empty() && ctEditor)
        {
            activeEntry->comboTree = ctEditor->CreateTree(activeEntry->treeFileName, entity);
            if (!activeEntry->comboTree)
            {
                activeEntry->isLoadFailed = true;
            }
        }

        // 生成に失敗した、または未設定ならスキップ
        if (!activeEntry->comboTree) continue;

        // スクリプトオブジェクトが未生成ならスキップ
        if (!scriptSystem->GetComboTreeScriptObject(entity)) continue;

        // 4. 待機中なら開始判定、実行中なら更新
        if (!activeEntry->comboTree->IsAttacking())
        {
            // CanStartCombo() が未定義なら true 扱い（常に開始可能）
            if (scriptSystem->CallComboBoolMethod(entity, "CanStartCombo", true, true))
            {
                activeEntry->comboTree->TryStart();
            }
        }
        else
        {
            activeEntry->comboTree->Update();
        }
    }
}

/// @brief 予約されているツリーの切り替え（pendingKey）を反映する
/// @param ctComp 対象のコンポーネント
void Detail::ComboTreeSystem::ProcessPendingSwitch(ComboTreeComponent* ctComp)
{
    if (ctComp->pendingKey.empty()) return;

    if (ctComp->pendingKey == ctComp->activeKey)
    {
        ctComp->pendingKey.clear();
        return;
    }

    ComboTreeEntry* nextEntry = ctComp->FindEntry(ctComp->pendingKey);
    if (!nextEntry)
    {
        Engine::GetInstance()->Log(LogLevel::Warning,
            "ComboTreeSystem: 切り替え先キーが見つかりません: " + ctComp->pendingKey);
        ctComp->pendingKey.clear();
        return;
    }

    // 現在のツリーをリセットしてから切り替える
    if (ComboTreeEntry* currentEntry = ctComp->GetActiveEntry())
    {
        if (currentEntry->comboTree)
        {
            currentEntry->comboTree->Reset();
        }
    }

    ctComp->activeKey = ctComp->pendingKey;
    ctComp->pendingKey.clear();

    // 新ツリーを初期状態にする
    if (nextEntry->comboTree)
    {
        nextEntry->comboTree->Reset();
    }
}
