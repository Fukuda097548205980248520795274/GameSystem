#include "MultiPass.hpp"
#include "Engine.hpp"

/// @brief 初期化
/// @param device 
/// @param heap 
/// @param swapChain 
/// @param commandList 
void Detail::MultiPass::Initialize(ID3D12Device* device, DXHeap* heap, DXSwapChain* swapChain, ID3D12GraphicsCommandList* commandList, ShaderCompiler* shaderCompiler)
{
	// nullptrチェック
	assert(device);
	assert(heap);
	assert(swapChain);
	assert(commandList);
	assert(shaderCompiler);

	// 引数を受け取る
	heap_ = heap;
	buffering_ = swapChain;

	// スワップチェーンのサイズを取得
	int width = static_cast<int32_t>(swapChain->GetSwapChainDesc().Width);
	int height = static_cast<int32_t>(swapChain->GetSwapChainDesc().Height);

    // 配置リソースアロケータを取得
	auto placedResourceAllocator = Engine::GetInstance()->GetRenderContext()->GetPlacedResourceAllocator();
	assert(placedResourceAllocator);


	// デプスリソースを作成
	depthResource_ = std::make_unique<DepthResource>(device, width, height, heap, placedResourceAllocator);

	// ダミーリソースを作成
	dummyResource_ = std::make_unique<OffscreenResource>(device, heap, placedResourceAllocator, 1, 1);
	dummyResource_->AllBarrier(commandList, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);

	// スワップチェーンコピーPSOを作成
	swapChainCopyPSO_ = std::make_unique<SwapChainCopyPSO>(device, shaderCompiler);

	// レンダーターゲットプールを作成
	renderTargetPool_ = std::make_unique<RenderTargetPool>(device, heap, swapChain, commandList);

	// レンダーパスシステムを作成
	renderPassSystem_ = std::make_unique<RenderPassSystem>(renderTargetPool_.get());

    // ポストエフェクトシステムを作成（同じプールを共有）
    postEffectSystem_ = std::make_unique<PostEffectSystem>(renderTargetPool_.get());
}

/// @brief レンダーパスの結果を追加する
/// @param resource 
void Detail::MultiPass::AddPassResult(OffscreenResource* resource)
{
    if (!resource) return;
    passResults_.push_back(resource);
    currentResource_ = resource;
}

/// @brief クリア
/// @param commandList 
/// @param frameIndex
void Detail::MultiPass::Clear(ID3D12GraphicsCommandList* commandList, int frameIndex)
{
	assert(commandList);

	// 初期に戻ったので、現在のリソースをクリア
	currentResource_ = nullptr;
    passResults_.clear();

	// デプスステンシルのクリア
	depthResource_->ClearDepthStencil(commandList, frameIndex);
}

/// @brief フレーム終了時の処理
/// @param commandList 
/// @param frameIndex
void Detail::MultiPass::EndFrame(ID3D12GraphicsCommandList* commandList, int frameIndex)
{
    // システム内のリソースをプールへ返却
    postEffectSystem_->Return();
	renderPassSystem_->Return();

    // レンダーターゲットプールのメモリリークチェック
    renderTargetPool_->CheckMemoryLeaks();

    // 現在のリソースをクリア
	sourceResource_ = nullptr;
    currentResource_ = nullptr;
    passResults_.clear();
}

/// @brief スワップチェインのRTVリソースにオフクリーンリソースを書き込む
/// @param commandList 
/// @param frameIndex
void Detail::MultiPass::RenderSwapChain(ID3D12GraphicsCommandList* commandList, int frameIndex)
{
    // nullptrチェック
    assert(commandList);

    // パス結果が空の場合は、ダミーリソースを描画して終了
    if (passResults_.empty())
    {
        if (!currentResource_) return;

        swapChainCopyPSO_->Register(commandList);
        currentResource_->RegisterGraphics(commandList, 0, frameIndex);
        commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        commandList->DrawInstanced(3, 1, 0, 0);
        return;
    }

    // PSOの設定
    swapChainCopyPSO_->Register(commandList);

    // 形状は三角形
    commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    // priority が小さい順（登録順）にスワップチェインへ書き込む
    for (OffscreenResource* resource : passResults_)
    {
        if (!resource) continue;

        // テクスチャをバインドしてフルスクリーン三角形を描画
        resource->RegisterGraphics(commandList, 0, frameIndex);
        commandList->DrawInstanced(3, 1, 0, 0);
    }
}

/// @brief レンダーパスを実行する
/// @param commandList 
void Detail::MultiPass::Execute(ID3D12GraphicsCommandList* commandList, RenderSystem* renderSystem, PrefabRenderSystem* prefabRenderSystem,
    ScreenRenderSystem* screenRenderSystem, SkyboxSystem* skyboxSystem, LightSystem* lightSystem, int frameIndex)
{
	// nullptrチェック
	assert(commandList);
	assert(renderSystem);
	assert(prefabRenderSystem);
	assert(screenRenderSystem);
	assert(skyboxSystem);
	assert(lightSystem);
	assert(frameIndex >= 0);

	// ライトカリングを実行する
	lightSystem->LightCulling(commandList, frameIndex, renderSystem, prefabRenderSystem);

	// レンダーパスを実行する
    renderPassSystem_->ExecuteAll(commandList, depthResource_->GetDsvHandle(frameIndex), this, renderSystem, prefabRenderSystem, screenRenderSystem, skyboxSystem,
        postEffectSystem_.get());

	// レンダーパスの結果が存在しない場合は、ダミーリソースを設定する
	if (!currentResource_)
	{
		currentResource_ = dummyResource_.get();
	}
}

/// @brief サイズを作り直す
/// @param device 
/// @param commandList 
/// @param width 
/// @param height 
void Detail::MultiPass::Resize(ID3D12Device* device, ID3D12GraphicsCommandList* commandList, int width, int height)
{
	// レンダーターゲットプールのリサイズ
	renderTargetPool_->Resize(width, height, commandList);

	// 深度リソースのリサイズ
	depthResource_->Resize(device, width, height);
}
