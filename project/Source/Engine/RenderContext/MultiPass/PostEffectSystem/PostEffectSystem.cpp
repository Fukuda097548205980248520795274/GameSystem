#include "PostEffectSystem.hpp"
#include "../RenderTargetPool/RenderTargetPool.hpp"
#include "Resource/OffscreenResource/OffscreenResource.hpp"
#include "Engine.hpp"
#include <cassert>

#include "IPostEffect/GrayscaleEffect/GrayscaleEffect.hpp"
#include "IPostEffect/VignettingEffect/VignettingEffect.hpp"

/// @brief コンストラクタ
/// @param renderTargetPool 
Detail::PostEffectSystem::PostEffectSystem(RenderTargetPool* renderTargetPool)
    : renderTargetPool_(renderTargetPool)
{
    assert(renderTargetPool_);

    // デフォルトでグレースケールエフェクトを追加
    RegisterEffect<GrayscaleData, GrayscaleEffect>("Grayscale", "GrayscalePSO", 0);
    RegisterEffect<VignettingData, VignettingEffect>("Vignetting", "VignettingPSO", 0);
}

/// @brief 名前を指定してエフェクトを取得する
/// @param name 
/// @return 
Detail::IPostEffect* Detail::PostEffectSystem::GetEffect(const std::string& name) const
{
    for (const auto& [type, effect] : effects_)
    {
        if (effect->GetName() == name)
        {
            return effect.get();
        }
    }

    return nullptr;
}

/// @brief 名前を指定してエフェクトを削除する
/// @param name 
void Detail::PostEffectSystem::RemoveEffect(const std::string& name)
{
    for (auto it = effects_.begin(); it != effects_.end(); )
    {
        if (it->second->GetName() == name)
        {
            it = effects_.erase(it);
        }
        else
        {
            ++it;
        }
    }
}

/// @brief 名前を指定してエフェクトのエンティティを作成する
/// @param name 
/// @return 
Entity Detail::PostEffectSystem::CreateEffectEntity(const std::string& name)
{
    if (auto* effect = GetEffect(name))
    {
        return effect->CreateEntity();
    }

    return kNullEntity;
}

/// @brief 有効な全ポストエフェクトをピンポンレンダリングで実行する
/// @param commandList 
/// @param inputResource 
/// @param frameIndex 
/// @param passPriority 
/// @return 
Detail::OffscreenResource* Detail::PostEffectSystem::Execute(ID3D12GraphicsCommandList* commandList, OffscreenResource* inputResource, uint32_t frameIndex, int passPriority)
{
    auto* registry = Engine::GetInstance()->GetRegistryECS();
    if (!registry || !inputResource) return inputResource;

    // アクティブなエフェクトを格納する構造体
    struct ActiveEffect
    {
        Entity entity;
        int priority;
        IPostEffect* effect;
    };

    // 収集したエフェクトを格納するベクター
    std::vector<ActiveEffect> activeEffects;

    // ECSの全エンティティを走査して、PostEffectComponentを持つものを収集
    registry->ForEachEntityWithAny<PostEffectComponent>(
        [&](Entity entity, PostEffectComponent* pe)
        {
            if (!pe || !pe->isEnabled) return;

            // パスでフィルタリング
            if (pe->passPriority != passPriority) return;

            // エフェクトの型情報を取得して、登録済みのエフェクトと照合
            std::type_index paramType = std::visit([](const auto& val) { return std::type_index(typeid(val)); }, pe->params);

            // 登録済みのエフェクトが存在する場合、activeEffectsに追加
            auto it = effects_.find(paramType);
            if (it != effects_.end())
            {
                activeEffects.push_back({ entity, pe->priority, it->second.get() });
            }
        }
    );

    // 有効なエフェクトがない場合は、入力リソースをそのまま返す
    if (activeEffects.empty()) return inputResource;

    // 同一パス内の priority 順にソート
    std::stable_sort(activeEffects.begin(), activeEffects.end(), [](const ActiveEffect& a, const ActiveEffect& b) {return a.priority < b.priority;});

    // ピンポンレンダリングのためのリソース管理
    OffscreenResource* currentSrc = inputResource;
    bool isSrcOwnedBySelf = false;

    // 各エフェクトを順次実行
    for (const auto& item : activeEffects)
    {
        // デスティネーションリソースを借りる
        OffscreenResource* dest = renderTargetPool_->Rent(commandList);
        assert(dest);

        // リソースバリアの設定（シェーダーリソース状態からレンダーターゲット状態へ遷移）
        dest->Barrier(commandList, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET, frameIndex);

        // レンダーターゲットのクリアと設定
        dest->ClearRenderTarget(commandList, frameIndex);

        // ポストエフェクトのコンテキストを作成
        PostEffectContext context{};
        context.commandList = commandList;
        context.source = currentSrc;
        context.destination = dest;
        context.originalScene = inputResource;
        context.renderTargetPool = renderTargetPool_;
        context.frameIndex = frameIndex;
        context.psoEditor = Engine::GetInstance()->GetRenderContext()->GetPSOEditor();
        context.entity = item.entity;

        // エフェクトの実行
        item.effect->Execute(context);

        // リソースバリアの設定（レンダーターゲット状態からシェーダーリソース状態へ遷移）
        dest->Barrier(commandList, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, frameIndex);

        // 前のソースリソースが自分で借りたものであれば返却
        if (isSrcOwnedBySelf)
        {
            renderTargetPool_->Return(currentSrc);
        }

        // 次のエフェクトのソースとして、現在のデスティネーションを設定
        currentSrc = dest;
        isSrcOwnedBySelf = true;
    }

    // 最終的な出力リソースを保持しておく
    if (isSrcOwnedBySelf)
    {
        ownedOutputResources_.push_back(currentSrc);
    }

    return currentSrc;
}

/// @brief フレーム終了時に、自身が借りている最終出力リソースをプールへ返却する
void Detail::PostEffectSystem::Return()
{
    // 借りている最終出力リソースをすべてプールへ返却
    for (auto* res : ownedOutputResources_)
    {
        renderTargetPool_->Return(res);
    }

    // 返却後はクリア
    ownedOutputResources_.clear();
}
