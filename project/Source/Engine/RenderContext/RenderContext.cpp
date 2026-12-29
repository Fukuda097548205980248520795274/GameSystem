#include "RenderContext.hpp"
#include <cassert>

#include "WinApp/WinApp.hpp"
#include "BarrierBatcher/BarrierBatcher.hpp"

#include "DXDebug/DXDebug.hpp"

/// @brief 初期化
/// @param winApp 
/// @param dxDebug 
/// @param registry 
/// @param logger 
/// @param config 
void Detail::RenderContext::Initialize(WinApp* winApp, DXDebug* dxDebug, RegistryECS* registry, Logger* logger, const EngineConfig& config)
{
	// nullptrチェック
	assert(winApp);
    assert(registry);

	// 引数を受け取る
	winApp_ = winApp;

	// DXCoreを作成
	core_ = std::make_unique<DXCore>();
	if(dxDebug)dxDebug->Stop(core_->GetDevice());

	// DXCommandを作成
	command_ = std::make_unique<DXCommand>();
	command_->Initialize(core_->GetDevice());

	// DXFenceを作成
	fence_ = std::make_unique<DXFence>();
	fence_->Initialize(core_->GetDevice());

	// DXHeapを作成
	heap_ = std::make_unique<DXHeap>();
	heap_->Initialize(core_->GetDevice());

	// DXSwapChainを作成
	swapChain_ = std::make_unique<DXSwapChain>(heap_.get(), winApp, core_.get(), command_.get());

	// シェーダコンパイラを作成
	shaderCompiler_ = std::make_unique<ShaderCompiler>();
	shaderCompiler_->Initialize();

    

    // レンダーリソースストアを生成する
    resourceStore_ = std::make_unique<ResourceStore>(core_->GetDevice());

    // レジストリのコールバックをバインドする
    BindRegistryCallbacks(registry);


    // テクスチャストアを作成
    textureStore_ = std::make_unique<TextureStore>(core_->GetDevice(), heap_.get(), command_->GetCommandList());

    // アニメーションストアを作成
    animationStore_ = std::make_unique<AnimationStore>();

    // モデルストアを作成
    modelStore_ = std::make_unique<ModelStore>();

    // スケルトンストアを作成
    skeletonStore_ = std::make_unique<SkeletonStore>();

    // スキニングインスタンスストアを作成
    skinningInstanceStore_ = std::make_unique<SkinningInstanceStore>();

    // スキンクラスターストアを作成
    skinClusterStore_ = std::make_unique<SkinClusterStore>();

    // カメラシステムを作成
    cameraSystem_ = std::make_unique<CameraSystem>();


    // SceneEditorを作成
    sceneEditor_ = std::make_unique<SceneEditor>();

	// ECSEditorを作成
    ecsEditor_ = std::make_unique<ECSEditor>(config);

	// PSOEditorを作成
    psoEditor_ = std::make_unique<PSOEditor>(core_->GetDevice(), shaderCompiler_.get());
	

	// プロシージャルメッシュストアを作成
	proceduralMeshStore_ = std::make_unique<ProceduralMeshStore>(core_->GetDevice());

	// マルチパスを作成
	multiPass_ = std::make_unique<MultiPass>(core_->GetDevice(), heap_.get(), swapChain_.get(), command_->GetCommandList(), shaderCompiler_.get());

	// ライトシステムを作成
	lightSystem_ = std::make_unique<LightSystem>(core_->GetDevice(), command_->GetCommandList(), shaderCompiler_.get());

	// レンダーシステムを作成
	renderSystem_ = std::make_unique<RenderSystem>(core_->GetDevice(), shaderCompiler_.get());

    // スクリーンレンダーシステムを作成
    screenRenderSystem_ = std::make_unique<ScreenRenderSystem>(core_->GetDevice());

    // プレハブシステムを作成
    prefabRenderSystem_ = std::make_unique<PrefabRenderSystem>(core_->GetDevice(), shaderCompiler_.get());

    // シャドウレンダーシステムを作成
    shadowRenderSystem_ = std::make_unique<ShadowRenderSystem>(core_->GetDevice(), shaderCompiler_.get());

	// Skyboxシステムを作成
	skyboxSystem_ = std::make_unique<SkyboxSystem>(core_->GetDevice(), shaderCompiler_.get());


	// ビューポートの設定
	viewport_.Width = static_cast<float>(winApp->GetClientWidth());
	viewport_.Height = static_cast<float>(winApp->GetClientHeight());
	viewport_.TopLeftX = 0;
	viewport_.TopLeftY = 0;
	viewport_.MinDepth = 0.0f;
	viewport_.MaxDepth = 1.0f;

	// シザー矩形の設定
	scissorRect_.left = 0;
	scissorRect_.right = winApp->GetClientWidth();
	scissorRect_.top = 0;
	scissorRect_.bottom = winApp->GetClientHeight();


#ifdef DEVELOPMENT
	
	// ImGuiRenderを作成
	imguiRender_ = std::make_unique<ImGuiRender>();
	imguiRender_->Initialize(core_->GetDevice(), winApp, heap_.get(), swapChain_.get());


	// ProfilerEditorを作成
	profilerEditor_ = std::make_unique<ProfilerEditor>();

    // LogEditorを作成
    logEditor_ = std::make_unique<LogEditor>(logger);

	// GPUタイムスタンプ用クエリリソースの初期化
	gpuTimeStartQuery_ = std::make_unique<QueryResource<uint64_t>>(core_->GetDevice(), heap_.get(), kBufferCount);
	gpuTimeEndQuery_ = std::make_unique<QueryResource<uint64_t>>(core_->GetDevice(), heap_.get(), kBufferCount);

	// コマンドキューからタイムスタンプ周波数を取得
	command_->GetCommandQueue()->GetTimestampFrequency(&gpuTimestampFrequency_);

#endif


	// 初期化時のコマンドリストを閉じる
	auto commandList = command_->GetCommandList();
	commandList->Close();

	// GPUにコマンドリストの実行を行わせる
	ID3D12CommandList* commandLists[] = { commandList };
	command_->GetCommandQueue()->ExecuteCommandLists(1, commandLists);

	// GPUにシグナルを送る
	fence_->SendSignal(command_->GetCommandQueue(), frameIndex_);

	// GPUの処理が完了するまで待機する
	fence_->WaitGPU(frameIndex_);

	// コマンドアロケータを取得
	auto commandAllocator = command_->GetCommandAllocator();

	// 次のフレーム用のコマンドリストを準備
	HRESULT hr = commandAllocator->Reset();
	assert(SUCCEEDED(hr));
	hr = commandList->Reset(commandAllocator, nullptr);
	assert(SUCCEEDED(hr));
}

/// @brief デストラクタ
Detail::RenderContext::~RenderContext()
{
	// GPUの処理が完了するまで待機する
	if (command_ && fence_)
	{
		fence_->SendSignal(command_->GetCommandQueue(), frameIndex_);
		fence_->WaitGPU(frameIndex_);
	}
}

/// @brief シーン前処理
void Detail::RenderContext::NewFrame()
{
#ifdef DEVELOPMENT

	// CPU時間計測開始
	cpuStartTime_ = std::chrono::high_resolution_clock::now();

#endif

	// GPUの処理が完了するまで待機する
	fence_->WaitGPU(frameIndex_);

#ifdef DEVELOPMENT

	// 前回のフレームのGPU計測結果を取得して計算
	if (!isFirstFrame_ && gpuTimestampFrequency_ > 0)
	{
		uint64_t startTime = gpuTimeStartQuery_->GetResult(frameIndex_);
		uint64_t endTime = gpuTimeEndQuery_->GetResult(frameIndex_);
		if (endTime >= startTime)
		{
			uint64_t delta = endTime - startTime;
			gpuTimeMs_ = static_cast<float>(delta) / static_cast<float>(gpuTimestampFrequency_) * 1000.0f;
		}
	}

#endif

	// 初回フレームでなければコマンドリストをリセットする
	if (!isFirstFrame_)
	{
		auto commandAllocator = command_->GetCommandAllocator();
		HRESULT hr = commandAllocator->Reset();
		assert(SUCCEEDED(hr));

		auto commandList = command_->GetCommandList();
		hr = commandList->Reset(commandAllocator, nullptr);
		assert(SUCCEEDED(hr));

		// 中間リソースを解放する
		textureStore_->ReleaseIntermediateResources();
	}


    // SceneEditorを更新する
    sceneEditor_->Update();

    // リソースストアを更新する
    resourceStore_->Update(kBufferCount, frameIndex_);

	// テクスチャストアを更新する
	textureStore_->Update(kBufferCount, frameIndex_);

	// アニメーションストアを更新する
	animationStore_->Update(kBufferCount, frameIndex_);

	// スケルトンストアを更新する
	skeletonStore_->Update(kBufferCount, frameIndex_);

	// スキニングインスタンスストアを更新する
	skinningInstanceStore_->Update(kBufferCount, frameIndex_);

	// スキンクラスターストアを更新する
	skinClusterStore_->Update(kBufferCount, frameIndex_);

	// モデルストアを更新する
	modelStore_->Update(kBufferCount, frameIndex_);


#ifdef DEVELOPMENT

	// GPU描画開始のタイムスタンプ記録
	gpuTimeStartQuery_->Record(command_->GetCommandList());


	// フレームの開始をImGuiに伝える
	imguiRender_->FrameStart();

	// Dockスペースを作成する
	imguiRender_->CreateDockSpace();

    // SceneEditorのUIを描画する
    sceneEditor_->DrawUI();

	// ECSEditorを更新する
	ecsEditor_->Update(sceneEditor_->GetSceneManager());

	// ProfilerEditorを更新する
	profilerEditor_->DrawUI();

    // LogEditorを更新する
    logEditor_->DrawUI();

	// psoEditorを更新する
	psoEditor_->Update();

	// PSOエディタのUIを描画する
	psoEditor_->DrawUI(core_->GetDevice(), shaderCompiler_.get());

#endif
}

/// @brief 描画後処理
void Detail::RenderContext::PostDraw()
{
	// コマンドリストを取得
	auto commandList = command_->GetCommandList();

	// カメラシステムを更新する
	cameraSystem_->Update();

	// リサイズ処理
	if (winApp_->IsResized())
		Resize(winApp_->GetClientWidth(), winApp_->GetClientHeight());

	// ビューポート、シザー矩形の設定
	commandList->RSSetViewports(1, &viewport_);
	commandList->RSSetScissorRects(1, &scissorRect_);

	// 描画用のディスクリプタヒープを設定
	ID3D12DescriptorHeap* descriptorHeaps[] = { heap_->GetSrvDescriptorHeap() };
	commandList->SetDescriptorHeaps(1, descriptorHeaps);

	// デプスステンシルのクリア
	multiPass_->Clear(commandList, frameIndex_);

	// スキニング処理を実行する
	renderSystem_->Update(commandList, frameIndex_);
    
    // プレハブの更新処理を実行する
    prefabRenderSystem_->Update(commandList, frameIndex_);

    // スクリーンレンダーの更新処理を実行する
    screenRenderSystem_->Update(commandList, frameIndex_);

    // シャドウマップの描画を実行する
    shadowRenderSystem_->Update(commandList, frameIndex_);

	// ライトカリングを実行する
	multiPass_->Execute(commandList, renderSystem_.get(), prefabRenderSystem_.get(), screenRenderSystem_.get(), skyboxSystem_.get(), lightSystem_.get(), frameIndex_);

	// バックバッファのインデックスを取得
	UINT backBufferIndex = swapChain_->GetCurrentBackBufferIndex();
	ID3D12Resource* backBufferResource = swapChain_->GetSwapChainResource(backBufferIndex);
	D3D12_CPU_DESCRIPTOR_HANDLE backBufferCPUHandle = swapChain_->GetSwapChainRtvHandle(backBufferIndex);

	// バックバッファリソース Present -> RenderTarget
	TransitionBarrier(backBufferResource, D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET, commandList);

	// 描画先のRTVを設定する
	commandList->OMSetRenderTargets(1, &backBufferCPUHandle, false, nullptr);

	// 指定した色で画面全体をクリアする
	float clearColor[] = { 0.1f , 0.1f , 0.1f , 1.0f };
	commandList->ClearRenderTargetView(backBufferCPUHandle, clearColor, 0, nullptr);

	// スワップチェインにオフスクリーンリソースを書き込む
	multiPass_->RenderSwapChain(commandList, frameIndex_);

#ifdef DEVELOPMENT

	// ImGuiDockingに最終的なオフスクリーンを描画する
	imguiRender_->DrawImGuiScreen(multiPass_->GetCurrentResource(), commandList, frameIndex_);

	// GPU描画終了のタイムスタンプ記録
	gpuTimeEndQuery_->Record(commandList);
	gpuTimeStartQuery_->Resolve(commandList, frameIndex_);
	gpuTimeEndQuery_->Resolve(commandList, frameIndex_);

#endif


	// バックバッファリソース RenderTarget -> Present
	TransitionBarrier(backBufferResource, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT, commandList);

	// フレーム終了時の処理
	multiPass_->EndFrame(commandList, frameIndex_);

	// コマンドの内容を確定させる（閉じる）
	HRESULT hr = commandList->Close();
	assert(SUCCEEDED(hr));

#ifdef DEVELOPMENT

	// CPU時間計測終了
	auto cpuEndTime = std::chrono::high_resolution_clock::now();
	cpuTimeMs_ = std::chrono::duration<float, std::milli>(cpuEndTime - cpuStartTime_).count();

#endif

	// GPUにコマンドリストの実行を行わせる
	ID3D12CommandList* commandLists[] = { commandList };
	command_->GetCommandQueue()->ExecuteCommandLists(1, commandLists);

	// GPUにシグナルを送る
	fence_->SendSignal(command_->GetCommandQueue(), frameIndex_);

	// GPUとOSに画面の交換を行うよう通知する
	swapChain_->Present(0, 0);

	// 次のフレーム用のコマンドリストを準備する
	frameIndex_ = swapChain_->GetCurrentBackBufferIndex();


	// 初回フレームのフラグを下ろす
	isFirstFrame_ = false;
}

/// @brief サイズを作り直す
/// @param width 
/// @param height 
void Detail::RenderContext::Resize(int32_t width, int32_t height)
{
	if (width == 0 || height == 0) return;

	// GPUの処理が完了するまで待機する
	fence_->SendSignal(command_->GetCommandQueue(), frameIndex_);
	fence_->WaitGPU(frameIndex_);

	// コマンドリストを取得
	auto commandList = command_->GetCommandList();

	// スワップチェーンのリサイズ
	swapChain_->Resize(core_->GetDevice(), width, height);

	// オフスクリーン再生成
	multiPass_->Resize(core_->GetDevice(), commandList, width, height);

	// ライトシステムのリサイズ
	lightSystem_->Resize(core_->GetDevice(), commandList, width, height);

#ifdef DEVELOPMENT
	// IMGUIのリサイズ
	imguiRender_->Resize(width, height);
#endif

	// ビューポートの設定
	viewport_.Width = static_cast<float>(width);
	viewport_.Height = static_cast<float>(height);
	viewport_.TopLeftX = 0;
	viewport_.TopLeftY = 0;
	viewport_.MinDepth = 0.0f;
	viewport_.MaxDepth = 1.0f;

	// シザー矩形の設定
	scissorRect_.left = 0;
	scissorRect_.right = width;
	scissorRect_.top = 0;
	scissorRect_.bottom = height;
}

/// @brief レジストリのコールバックをバインドする
/// @param registry 
void Detail::RenderContext::BindRegistryCallbacks(RegistryECS* registry)
{
    if (!registry) return;

    registry->SetOnRemoveComponentCallback<TransformConstantBufferComponent>(
        [this](Entity, const TransformConstantBufferComponent& comp)
        {
            if (resourceStore_) resourceStore_->Release(comp.handle);
        });
    registry->SetOnRemoveComponentCallback<SpriteTransformConstantBufferComponent>(
        [this](Entity, const SpriteTransformConstantBufferComponent& comp)
        {
            if (resourceStore_) resourceStore_->Release(comp.handle);
        });
    registry->SetOnRemoveComponentCallback<MaterialConstantBufferComponent>(
        [this](Entity, const MaterialConstantBufferComponent& comp)
        {
            if (resourceStore_) resourceStore_->Release(comp.handle);
        });
    registry->SetOnRemoveComponentCallback<PostEffectConstantBufferComponent>(
        [this](Entity, const PostEffectConstantBufferComponent& comp)
        {
            if (resourceStore_) resourceStore_->Release(comp.handle);
        });
    registry->SetOnRemoveComponentCallback<ShadowCasterComponent>(
        [this](Entity, const ShadowCasterComponent& comp)
        {
            if (resourceStore_) resourceStore_->Release(comp.shadowMapTextureHandle);
        });
    registry->SetOnRemoveComponentCallback<InstanceDataStructuredBufferComponent>(
        [this](Entity, const InstanceDataStructuredBufferComponent& comp)
        {
            if (resourceStore_) resourceStore_->Release(comp.handle);
        });

    registry->SetOnRemoveComponentCallback<PrefabRenderInstanceComponent>(
        [registry](Entity, const PrefabRenderInstanceComponent& comp)
        {
            if (registry->HasComponent<InstanceCountComponent>(comp.sourcePrefab))
            {
                if (auto* countComp = registry->GetComponent<InstanceCountComponent>(comp.sourcePrefab))
                {
                    if (countComp->count > 0)
                    {
                        countComp->count--;
                    }
                }
            }
        });
}

/// @brief テクスチャファイルがドロップされたときの処理
/// @param filePath 
void Detail::RenderContext::OnTextureDropped(const std::string& filePath)
{
#ifdef DEVELOPMENT
	
	if(ecsEditor_)
	{
		ecsEditor_->OnTextureDropped(filePath);
	}
	
#endif
}
