#include "RenderPassSystem.hpp"
#include <cassert>
#include <algorithm>

#include "Engine.hpp"
#include "RenderContext/Render/RenderSystem/RenderSystem.hpp"
#include "RenderContext/MultiPass/PostEffectSystem/PostEffectSystem.hpp"
#include "RenderContext/Render/ScreenRenderSystem/ScreenRenderSystem.hpp"

/// @brief 初期化
/// @param renderTargetPool 
void Detail::RenderPassSystem::Initialize(RenderTargetPool* renderTargetPool)
{
	// Engineのインスタンスを取得
	auto engine = Engine::GetInstance();

	// nullptrチェック
	assert(renderTargetPool);

	// メンバ変数に代入する
	renderTargetPool_ = renderTargetPool;
}

/// @brief レンダーパスを作成する
/// @param priority 
/// @param blendMode 
/// @return 
Entity Detail::RenderPassSystem::CreatePass(int priority, BlendMode blendMode)
{
	// ECSレジストリを取得する
	auto registry = Engine::GetInstance()->GetRegistryECS();
	if (!registry) return kNullEntity;


	// エンティティを作成する
	Entity entity = registry->CreateEntity();

	// RenderPassComponentを追加する
	RenderPassComponent passComp;
	passComp.priority = priority;
	registry->AddComponent(entity, passComp);

	// BlendComponentを追加する
	BlendComponent blendComp;
	blendComp.blendMode = blendMode;
	registry->AddComponent(entity, blendComp);

	return entity;
}

/// @brief すべてのレンダーパスを実行する
/// @param commandList 
/// @param multiPass 
/// @param dsvHandle 
/// @param renderSystem 
/// @param prefabRenderSystem 
/// @param screenRenderSystem 
/// @param skyboxSystem 
void Detail::RenderPassSystem::ExecuteAll(ID3D12GraphicsCommandList* commandList, D3D12_CPU_DESCRIPTOR_HANDLE dsvHandle, MultiPass* multiPass,
    RenderSystem* renderSystem, PrefabRenderSystem* prefabRenderSystem, ScreenRenderSystem* screenRenderSystem, SkyboxSystem* skyboxSystem, PostEffectSystem* postEffectSystem)
{
	// ECSレジストリを取得する
	auto registry = Engine::GetInstance()->GetRegistryECS();
	if (!registry) return;


    auto* passArray = registry->GetComponentArray<RenderPassComponent>();
    const auto& entities = passArray->GetEntities();
	int32_t frameIndex = Engine::GetInstance()->GetFrameIndex();

	// priority に基づいてソートするためのペアのベクターを作成
    std::vector<std::pair<Entity, int>> sortedPasses;
    for (Entity entity : entities)
    {
		// RenderPassComponent を取得して、isEnabled が true の場合のみ追加
        auto passComp = registry->GetComponent<RenderPassComponent>(entity);
        if (passComp && passComp->isEnabled)
        {
            sortedPasses.push_back({ entity, passComp->priority });
        }
    }


    // priority に基づいて昇順で安定ソート（数値が小さいほど先に描画）
    std::stable_sort(sortedPasses.begin(), sortedPasses.end(),[](const auto& a, const auto& b) { return a.second < b.second; });

    bool isDrawSkybox = false;

    // 順次実行
    for (const auto& pair : sortedPasses)
    {
        Entity entity = pair.first;
        auto blendComp = registry->GetComponent<BlendComponent>(entity);
		if (!blendComp) continue;

        // オフスクリーンリソースの貸出
        OffscreenResource* destinationResource = renderTargetPool_->Rent(commandList);
        if (!destinationResource) continue;

        // 返却処理のためにアクティブリソースリストに追加しておく
        activeResources_.push_back(destinationResource);

        // リソースバリアの設定（シェーダーリソース状態からレンダーターゲット状態へ遷移）
        destinationResource->Barrier(commandList, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET, frameIndex);

        // レンダーターゲットのクリアと設定
        destinationResource->ClearRenderTarget(commandList, dsvHandle, frameIndex);

		// スカイボックスの描画は最初のレンダーパスでのみ行う
		if (!isDrawSkybox)
		{
			// Skyboxの描画
			skyboxSystem->Execute(commandList);

            isDrawSkybox = true;
		}

		// 描画処理の実行
		renderSystem->ExecuteAll(commandList, pair.second);
        prefabRenderSystem->ExecuteAll(commandList, pair.second);

        // リソースバリアの設定（レンダーターゲット状態からシェーダーリソース状態へ遷移）
        destinationResource->Barrier(commandList, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, frameIndex);

        // ポストエフェクトの実行
        OffscreenResource* resultResource = destinationResource;
        if (postEffectSystem)
        {
            resultResource = postEffectSystem->Execute(commandList, destinationResource, static_cast<uint32_t>(frameIndex), pair.second);
        }

        // ポストエフェクト後の結果に2Dスプライトを重ね描きする
        if (resultResource)
        {
            resultResource->Barrier(commandList, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET, frameIndex);
            resultResource->SetRenderTarget(commandList, frameIndex);

            screenRenderSystem->ExecuteAll(commandList, pair.second);

            resultResource->Barrier(commandList, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, frameIndex);
        }

        // MultiPass クラスへ今回の描画結果リソースを渡す
        multiPass->AddPassResult(resultResource);
    }
}

/// @brief レンダーパスを返却する
void Detail::RenderPassSystem::Return()
{
    for (auto& renderPass : activeResources_)
    {
        renderTargetPool_->Return(renderPass);
    }

    activeResources_.clear();
}
