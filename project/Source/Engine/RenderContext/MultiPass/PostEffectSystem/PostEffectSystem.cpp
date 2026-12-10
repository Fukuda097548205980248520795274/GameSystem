#include "PostEffectSystem.hpp"
#include "../RenderTargetPool/RenderTargetPool.hpp"
#include "Resource/OffscreenResource/OffscreenResource.hpp"
#include <cassert>

/// @brief コンストラクタ
/// @param renderTargetPool 
Detail::PostEffectSystem::PostEffectSystem(RenderTargetPool* renderTargetPool)
    : renderTargetPool_(renderTargetPool)
{
    assert(renderTargetPool_);
}

/// @brief 名前を指定してエフェクトを取得する
/// @param name 
/// @return 
Detail::IPostEffect* Detail::PostEffectSystem::GetEffect(const std::string& name) const
{
    for (const auto& effect : effects_)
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
    effects_.erase(
        std::remove_if(effects_.begin(), effects_.end(),
            [&name](const std::unique_ptr<IPostEffect>& e) { return e->GetName() == name; }),
        effects_.end());
}

/// @brief 有効な全ポストエフェクトをピンポンレンダリングで実行する
/// @param commandList 
/// @param inputResource 
/// @param frameIndex 
/// @return 
Detail::OffscreenResource* Detail::PostEffectSystem::Execute(ID3D12GraphicsCommandList* commandList,OffscreenResource* inputResource,uint32_t frameIndex)
{
    assert(commandList);
    assert(renderTargetPool_);

    // 入力がない、またはエフェクトが登録されていない場合は何もしない
    if (!inputResource || effects_.empty())
    {
        return inputResource;
    }

    // 前フレームの返却漏れがあれば返却しておく（安全策）
    if (ownedOutputResource_)
    {
        Return();
    }

    // 必要であれば優先度順にソート
    if (needsSort_)
    {
        SortEffects();
    }

    OffscreenResource* currentSrc = inputResource;
    bool isSrcOwnedBySelf = false; // currentSrcをこのシステムがRentしたかどうか

    for (const auto& effect : effects_)
    {
        if (!effect->IsEnabled())continue;

        // プールから書き込み先RTを借りる（初期状態: PIXEL_SHADER_RESOURCE）
        OffscreenResource* dest = renderTargetPool_->Rent(commandList);
        assert(dest);

        // 書き込み先を RENDER_TARGET に遷移
        dest->Barrier(commandList, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET, frameIndex);

        // RTVのみをセット（ポストエフェクトではDSV不要）
        D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle = dest->GetRtvHandle(frameIndex);
        commandList->OMSetRenderTargets(1, &rtvHandle, FALSE, nullptr);

        // ポストエフェクトを実行
        PostEffectContext context{};
        context.commandList = commandList;
        context.source = currentSrc;
        context.destination = dest;
        context.originalScene = inputResource;
        context.renderTargetPool = renderTargetPool_;
        context.frameIndex = frameIndex;
        effect->Execute(context);

        // 書き込み先を PIXEL_SHADER_RESOURCE に戻す（次のパスの入力 / SwapChainコピー用）
        dest->Barrier(commandList, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, frameIndex);

        // 使い終わった入力元が「自分で借りた中間RT」なら即座にプールへ返却
        if (isSrcOwnedBySelf)
        {
            renderTargetPool_->Return(currentSrc);
        }

        // ピンポン切り替え：今回の出力を次の入力へ
        currentSrc = dest;
        isSrcOwnedBySelf = true;
    }

    // 最終結果が自分が借りたRTなら、EndFrameまで保持してSwapChain描画後に返却する
    if (isSrcOwnedBySelf)
    {
        ownedOutputResource_ = currentSrc;
    }

    return currentSrc;
}

/// @brief フレーム終了時に、自身が借りている最終出力リソースをプールへ返却する
void Detail::PostEffectSystem::Return()
{
    // 自分が借りた最終出力リソースをプールへ返却
    if (ownedOutputResource_)
    {
        renderTargetPool_->Return(ownedOutputResource_);
        ownedOutputResource_ = nullptr;
    }
}

/// @brief 優先度順にソートする
void Detail::PostEffectSystem::SortEffects()
{
    // 優先度順にソート（数値が小さいほど先に描画）
    std::stable_sort(effects_.begin(), effects_.end(),
        [](const std::unique_ptr<IPostEffect>& a, const std::unique_ptr<IPostEffect>& b)
        {
            return a->GetPriority() < b->GetPriority();
        });

    // ソートが完了したので、フラグをリセット
    needsSort_ = false;
}
