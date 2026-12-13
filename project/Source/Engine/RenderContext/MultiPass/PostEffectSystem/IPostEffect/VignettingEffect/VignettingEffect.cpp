#include "VignettingEffect.hpp"
#include "Engine.hpp"

/// @brief エンティティを作成する
/// @param registry 
/// @return 
Entity Detail::VignettingEffect::CreateEntity()
{
    // Engineのインスタンスを取得
    auto engine = Engine::GetInstance();
    if (!engine) return kNullEntity;

    // ECSレジストリを取得
    auto registry = engine->GetRegistryECS();
    if (!registry) return kNullEntity;

    // RenderContextからResourceStoreを取得
    auto resourceStore = engine->GetRenderContext()->GetResourceStore();
    if (!resourceStore) return kNullEntity;

    // UploadBufferAllocatorを取得
    auto uploadBufferAllocator = resourceStore->GetUploadBufferAllocator();
    if (!uploadBufferAllocator) return kNullEntity;


    // Entityを作成
    Entity entity = registry->CreateEntity();
    if (entity == kNullEntity) return kNullEntity;

    // 最大バッファ数を取得
    int32_t maxBufferCount = engine->GetMaxBufferCount();

    // PostEffectComponentを追加
    PostEffectComponent postEffectComp;
    postEffectComp.isEnabled = true;
    postEffectComp.priority = 0;
    postEffectComp.params = VignettingData{};
    registry->AddComponent(entity, postEffectComp);

    // PostEffectConstantBufferComponentを追加
    registry->AddComponent(entity, PostEffectConstantBufferComponent(resourceStore->Create<ConstantBufferResource<VignettingData>>(uploadBufferAllocator, maxBufferCount)));

    return entity;
}

/// @brief エフェクトを実行する
/// @param ctx 
void Detail::VignettingEffect::Execute(const PostEffectContext& ctx)
{
    if (!ctx.psoEditor || ctx.entity == kNullEntity) return;

    // PSOエディタからPSOを取得
    auto* engine = Engine::GetInstance();
    auto* registry = engine->GetRegistryECS();
    auto* resourceStore = engine->GetRenderContext()->GetResourceStore();

    // PostEffectComponentとPostEffectConstantBufferComponentを取得
    auto* peComp = registry->GetComponent<PostEffectComponent>(ctx.entity);
    auto* cbComp = registry->GetComponent<PostEffectConstantBufferComponent>(ctx.entity);
    if (!peComp || !cbComp) return;

    // 定数バッファを更新
    auto* cbResource = resourceStore->Get<ConstantBufferResource<VignettingData>>(cbComp->handle);
    if (cbResource)
    {
        if (auto* data = std::get_if<VignettingData>(&peComp->params))
        {
            cbResource->SetData(ctx.frameIndex, *data);
        }
    }



    // コマンドリストを取得
    auto* cmd = ctx.commandList;

    // PSOを取得
    PSOItem* item = ctx.psoEditor->GetPSOItem(psoName_);
    if (!item || !item->pso || !item->rootSig) return;

    // PSOとルートシグネチャを設定
    cmd->SetGraphicsRootSignature(item->rootSig.Get());
    cmd->SetPipelineState(item->pso.Get());

    // ルートパラメータのバインド
    const auto& rootParams = item->desc.rootParameters;
    for (UINT i = 0; i < static_cast<UINT>(rootParams.size()); ++i)
    {
        const auto& param = rootParams[i];
        switch (param.binding)
        {
            // ポストエフェクトのソースデータをバインドする
        case RenderBinding::PostEffectSource:
            if (ctx.source)
            {
                ctx.source->RegisterGraphics(cmd, i, ctx.frameIndex);
            }
            break;

            // 元のシーンのレンダリング結果をバインドする
        case RenderBinding::OriginalScene:
            if (ctx.originalScene)
            {
                ctx.originalScene->RegisterGraphics(cmd, i, ctx.frameIndex);
            }
            break;

            // カスタムバインディング
        case RenderBinding::Custom:
        default:
            // カスタムバインディング用のコールバックが設定されている場合はそれを呼び出す
            if (customBinder_)
            {
                customBinder_(ctx, i, param);
            }
            else if (cbResource)
            {
                // ルートパラメータが定数バッファの場合は、デフォルトで定数バッファをバインドする
                cbResource->RegisterGraphics(cmd, i, ctx.frameIndex);
            }
            break;
        }
    }

    // プリミティブトポロジを設定
    cmd->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    // 描画コマンドを発行
    cmd->DrawInstanced(3, 1, 0, 0);
}
