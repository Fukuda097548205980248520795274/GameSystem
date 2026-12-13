#include "PostEffectSystem.hpp"
#include "../RenderTargetPool/RenderTargetPool.hpp"
#include "Resource/OffscreenResource/OffscreenResource.hpp"
#include "Engine.hpp"
#include <cassert>

#include "IPostEffect/GrayscaleEffect/GrayscaleEffect.hpp"

/// @brief コンストラクタ
/// @param renderTargetPool 
Detail::PostEffectSystem::PostEffectSystem(RenderTargetPool* renderTargetPool)
    : renderTargetPool_(renderTargetPool)
{
    assert(renderTargetPool_);

    // デフォルトでグレースケールエフェクトを追加
    RegisterEffect<GrayscaleData, GrayscaleEffect>("Grayscale", "GrayscalePSO", 0);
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

    // 1. 指定された passPriority に一致し、かつ有効なエフェクトを収集
    struct ActiveEffect
    {
        Entity entity;
        int priority;
        IPostEffect* effect;
    };
    std::vector<ActiveEffect> activeEffects;

    registry->ForEachEntityWithAny<PostEffectComponent>(
        [&](Entity entity, PostEffectComponent* pe)
        {
            if (!pe || !pe->isEnabled) return;
            if (pe->passPriority != passPriority) return; // パスでフィルタリング

            std::type_index paramType = std::visit(
                [](const auto& val) { return std::type_index(typeid(val)); },
                pe->params
            );

            auto it = effects_.find(paramType);
            if (it != effects_.end())
            {
                activeEffects.push_back({ entity, pe->priority, it->second.get() });
            }
        }
    );

    if (activeEffects.empty()) return inputResource;

    // 2. 同一パス内の priority 順にソート
    std::stable_sort(activeEffects.begin(), activeEffects.end(),
        [](const ActiveEffect& a, const ActiveEffect& b)
        {
            return a.priority < b.priority;
        }
    );

    // 3. ピンポンレンダリングで順次実行
    OffscreenResource* currentSrc = inputResource;
    bool isSrcOwnedBySelf = false;

    for (const auto& item : activeEffects)
    {
        OffscreenResource* dest = renderTargetPool_->Rent(commandList);
        assert(dest);

        dest->Barrier(commandList, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET, frameIndex);

        // レンダーターゲットのクリアと設定
        dest->ClearRenderTarget(commandList, frameIndex);

        PostEffectContext context{};
        context.commandList = commandList;
        context.source = currentSrc;
        context.destination = dest;
        context.originalScene = inputResource;
        context.renderTargetPool = renderTargetPool_;
        context.frameIndex = frameIndex;
        context.psoEditor = Engine::GetInstance()->GetRenderContext()->GetPSOEditor();
        context.entity = item.entity;

        item.effect->Execute(context);

        dest->Barrier(commandList, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, frameIndex);

        if (isSrcOwnedBySelf)
        {
            renderTargetPool_->Return(currentSrc);
        }

        currentSrc = dest;
        isSrcOwnedBySelf = true;
    }

    // 4. 最終的な出力リソースを保持しておく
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
