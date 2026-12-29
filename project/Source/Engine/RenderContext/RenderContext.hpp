#pragma once
#include "DXCore/DXCore.hpp"
#include "DXCommand/DXCommand.hpp"
#include "DXFence/DXFence.hpp"
#include "DXHeap/DXHeap.hpp"
#include "DXSwapChain/DXSwapChain.hpp"
#include "ShaderCompiler/ShaderCompiler.hpp"
#include "Store/ResourceStore/ResourceStore.hpp"
#include "Store/ResourceStore/PlacedResourceAllocator/PlacedResourceAllocator.hpp"
#include "MultiPass/MultiPass.hpp"
#include "Store/TextureStore/TextureStore.hpp"
#include "Store/ModelStore/ModelStore.hpp"
#include "Store/ProceduralMeshStore/ProceduralMeshStore.hpp"
#include "Store/AnimationStore/AnimationStore.hpp"
#include "Store/SkeletonStore/SkeletonStore.hpp"
#include "Store/SkinningInstanceStore/SkinningInstanceStore.hpp"
#include "Store/SkinClusterStore/SkinClusterStore.hpp"
#include "ImGuiRender/ImGuiRender.hpp"

#include "Render/CameraSystem/CameraSystem.hpp"
#include "Render/RenderSystem/RenderSystem.hpp"
#include "Render/ScreenRenderSystem/ScreenRenderSystem.hpp"
#include "Render/PrefabRenderSystem/PrefabRenderSystem.hpp"
#include "Render/ShadowRenderSystem/ShadowRenderSystem.hpp"
#include "Render/LightSystem/LightSystem.hpp"
#include "Render/SkyboxSystem/SkyboxSystem.hpp"

#include "Scene/SceneEditor/SceneEditor.hpp"
#include "ProfilerEditor/ProfilerEditor.hpp"
#include "Log/LogEditor/LogEditor.hpp"
#include "ECS/ECSEditor/ECSEditor.hpp"
#include "PSO/PSOEditor/PSOEditor.hpp"

#include "Resource/QueryResource/QueryResource.hpp"

#include <memory>

// エンジンの設定
struct EngineConfig;

namespace Detail
{
	/// @brief ウィンドウアプリケーション
	class WinApp;

	/// @brief DXデバッグ
	class DXDebug;

    /// @brief レジストリECS
    class RegistryECS;

    class Logger;

	/// @brief レンダーコンテキスト
	class RenderContext
	{
	public:

		/// @brief コンストラクタ
		RenderContext() = default;

		/// @brief デストラクタ
		~RenderContext();

		/// @brief 初期化
		/// @param winApp 
		void Initialize(WinApp* winApp, DXDebug* dxDebug, RegistryECS* registry, Logger* logger, const EngineConfig& config);

		/// @brief 最大バッファ数を取得する
		/// @return 
		uint32_t GetMaxBufferCount() const { return kBufferCount; }

		/// @brief フレームインデックスを取得する
		/// @return 
		uint32_t GetFrameIndex() const { return frameIndex_; }

		/// @brief シーン前処理
		void NewFrame();

		/// @brief 描画後処理
		void PostDraw();

		/// @brief GPUの処理が完了するまで待機する
		void WaitForGPU() { fence_->WaitGPU(frameIndex_); }

		/// @brief レンダーパスを作成する
		/// @param priority 
		/// @param blendMode 
		/// @param drawFunc 
		/// @return 
		Entity CreatePass(int priority, BlendMode blendMode) { return multiPass_->CreatePass(priority, blendMode); }

		/// @brief モデルエンティティを作成する
		/// @param modelHandle 
		/// @return 
		Entity CreateModelEntity(ModelHandle modelHandle) { return renderSystem_->CreateModelEntity(modelHandle); }

        /// @brief スプライトエンティティを作成する
        /// @param textureHandle 
        /// @return 
        Entity CreateSpriteEntity(TextureHandle textureHandle) { return screenRenderSystem_->CreateSpriteEntity(textureHandle); }

        /// @brief モデルプレハブエンティティを作成する
        /// @param modelHandle 
        /// @param instanceCount 
        /// @return 
        Entity CreateModelPrefabEntity(ModelHandle modelHandle, uint32_t instanceCount) { return prefabRenderSystem_->CreateModelEntity(modelHandle, instanceCount); }

        /// @brief プレハブのインスタンスを作成する
        /// @param prefabEntity 
        /// @return 
        Entity InstantiatePrefab(Entity prefabEntity) { return prefabRenderSystem_->Instantiate(prefabEntity); }

        /// @brief プレハブのインスタンスを作成する（位置と回転を指定）
        /// @param prefabEntity 
        /// @param position 
        /// @param rotation 
        /// @return 
        Entity InstantiatePrefab(Entity prefabEntity, const Vector3& position, const Vector3& rotation = { 0.0f, 0.0f, 0.0f }) { return prefabRenderSystem_->Instantiate(prefabEntity, position, rotation); }

		/// @brief カメラエンティティを作成する
		/// @return 
		Entity CreateCameraEntity() { return cameraSystem_->CreateCameraEntity(); }

		/// @brief Skyboxエンティティを作成する
		/// @return 
		Entity CreateSkyboxEntity() { return skyboxSystem_->CreateSkyboxEntity(); }

        /// @brief ポストエフェクトエンティティを作成する
        /// @param name 
        /// @return 
        Entity CreatePostEffectEntity(const std::string& name) { return multiPass_->CreatePostEffectEntity(name); }

		/// @brief 平行光源エンティティを作成する
		/// @param direction 
		/// @param color 
		/// @param intensity 
		/// @param isCastShadow 
		/// @return 
		Entity CreateDirectionalLightEntity(const Vector3& position , const Vector3& direction, const Vector4& color, float intensity, bool isCastShadow) { return lightSystem_->CreateDirectionalLightEntity(position, direction, color, intensity, isCastShadow); }

		/// @brief ポイントライトエンティティを作成する
		/// @param position 
		/// @param color 
		/// @param intensity 
		/// @param radius 
		/// @param decay 
		/// @return 
		Entity CreatePointLightEntity(const Vector3& position, const Vector4& color, float intensity, float radius, float decay) { return lightSystem_->CreatePointLightEntity(position, color, intensity, radius, decay); }

		/// @brief スポットライトエンティティを作成する
		/// @param position 
		/// @param direction 
		/// @param color 
		/// @param intensity 
		/// @param radius 
		/// @param decay 
		/// @param cosAngle 
		/// @param cosFalloffStart 
		/// @return 
		Entity CreateSpotLightEntity(const Vector3& position, const Vector3& direction, const Vector4& color, float intensity, float radius, float decay, float cosAngle, float cosFalloffStart) { return lightSystem_->CreateSpotLightEntity(position, direction, color, intensity, radius, decay, cosAngle, cosFalloffStart); }

		/// @brief テクスチャを読み込む
		/// @param filePath 
		/// @return 
		TextureHandle LoadTexture(const std::string& filePath) { return textureStore_->Load(filePath, heap_.get(), core_->GetDevice(), command_->GetCommandList()); }

        /// @brief 指定ハンドルのテクスチャが未ロードであればロードする（遅延ロード）
        /// @param handle 
        /// @return 
        bool EnsureTextureLoaded(TextureHandle handle) { return textureStore_->EnsureLoaded(handle, heap_.get(), core_->GetDevice(), command_->GetCommandList()); }

		/// @brief モデルを読み込む
		/// @param dir 
		/// @param fileName 
		/// @return 
		ModelHandle LoadModel(const std::string& filePath) { return modelStore_->Load(filePath, textureStore_.get(), heap_.get(), core_->GetDevice(), command_->GetCommandList()); }

        /// @brief 指定ハンドルのモデルが未ロードであればロードする（遅延ロード）
        /// @param modelHandle 
        /// @return 
        bool EnsureModelLoaded(ModelHandle modelHandle) { return modelStore_->EnsureLoaded(modelHandle, textureStore_.get(), heap_.get(), core_->GetDevice(), command_->GetCommandList()); }

		/// @brief スケルトンを読み込む
		/// @param filePath 
		/// @return 
		SkeletonHandle LoadSkeleton(const std::string& filePath) { return skeletonStore_->Load(filePath); }

		/// @brief PSOエディタを取得する
		/// @return 
		PSOEditor* GetPSOEditor() { return psoEditor_.get(); }

		/// @brief デバイスを取得する
		/// @return 
		DXCore* GetCore() const { return core_.get(); }

		/// @brief コマンドを取得する
		/// @return 
		DXCommand* GetCommand() const { return command_.get(); }

		/// @brief コマンドを取得する
		/// @return 
		DXHeap* GetHeap() const { return heap_.get(); }

        /// @brief リソースストアを取得する
        /// @return 
        ResourceStore* GetResourceStore() const { return resourceStore_.get(); }
        
        /// @brief プレハブレンダーシステムを取得する
        /// @return 
        PrefabRenderSystem* GetPrefabRenderSystem() const { return prefabRenderSystem_.get(); }

        /// @brief UPLOADヒープ用バッファアロケータを取得する
        /// @return 
        BufferAllocator* GetUploadBufferAllocator() const { return resourceStore_->GetUploadBufferAllocator(); }

        /// @brief 配置リソースアロケータを取得する
        /// @return 
        PlacedResourceAllocator* GetPlacedResourceAllocator() const { return resourceStore_->GetPlacedResourceAllocator(); }

		/// @brief テクスチャストアを取得する
		/// @return 
		TextureStore* GetTextureStore() const { return textureStore_.get(); }

		/// @brief モデルストアを取得する
		/// @return 
		ModelStore* GetModelStore() const { return modelStore_.get(); }

		/// @brief スケルトンストアを取得する
		/// @return 
		SkeletonStore* GetSkeletonStore() const { return skeletonStore_.get(); }

		/// @brief アニメーションストアを取得する
		/// @return 
		AnimationStore* GetAnimationStore()const { return animationStore_.get(); }

		/// @brief スキンクラスターストアを取得する
		/// @return 
		SkinClusterStore* GetSkinClusterStore() const { return skinClusterStore_.get(); }

		/// @brief スキニングインスタンスストアを取得する
		/// @return 
		SkinningInstanceStore* GetSkinningInstanceStore() const { return skinningInstanceStore_.get(); }

		/// @brief プロシージャルメッシュストアを取得する
		/// @return 
		ProceduralMeshStore* GetProceduralMeshStore() const { return proceduralMeshStore_.get(); }

		/// @brief カメラシステムを取得する
		/// @return 
		CameraSystem* GetCameraSystem() const { return cameraSystem_.get(); }

        /// @brief レンダーシステムを取得する
        /// @return 
        RenderSystem* GetRenderSystem() const { return renderSystem_.get(); }

		/// @brief ライトシステムを取得する
		/// @return 
		LightSystem* GetLightSystem() const { return lightSystem_.get(); }

		/// @brief スワップチェーンを取得する
		/// @return 
		DXSwapChain* GetSwapChain() const { return swapChain_.get(); }

        /// @brief ECSエディタを取得する
        /// @return 
        ECSEditor* GetECSEditor() const { return ecsEditor_.get(); }

        /// @brief シーンエディタを取得する
        /// @return 
        SceneEditor* GetSceneEditor() const { return sceneEditor_.get(); }

        /// @brief シーンマネージャを取得する
        /// @return 
        SceneManager* GetSceneManager() const { return sceneEditor_ ? sceneEditor_->GetSceneManager() : nullptr; }

        /// @brief スクリーンレンダーシステムを取得する
        /// @return 
        ScreenRenderSystem* GetScreenRenderSystem() const { return screenRenderSystem_.get(); }

		/// @brief テクスチャファイルがドロップされたときの処理
		/// @param filePath 
		void OnTextureDropped(const std::string& filePath);

        /// @brief レジストリのコールバックをバインドする
        /// @param registry 
        void BindRegistryCallbacks(RegistryECS* registry);


#ifdef DEVELOPMENT

		/// @brief CPU時間（ミリ秒）を取得
		float GetCpuTimeMs() const { return cpuTimeMs_; }

		/// @brief GPU時間（ミリ秒）を取得
		float GetGpuTimeMs() const { return gpuTimeMs_; }

#endif


	private:

		/// @brief サイズを作り直す
		/// @param width 
		/// @param height 
		void Resize(int32_t width, int32_t height);


	private:

		/// @brief DXCore
		std::unique_ptr<DXCore> core_ = nullptr;

		/// @brief DXCommand
		std::unique_ptr<DXCommand> command_ = nullptr;

		/// @brief DXFence
		std::unique_ptr<DXFence> fence_ = nullptr;

		/// @brief DXHeap
		std::unique_ptr<DXHeap> heap_ = nullptr;

		/// @brief DXSwapChain
		std::unique_ptr<DXSwapChain> swapChain_ = nullptr;

        /// @brief レンダーリソースストア
        std::unique_ptr<ResourceStore> resourceStore_ = nullptr;

		/// @brief シェーダコンパイラ
		std::unique_ptr<ShaderCompiler> shaderCompiler_ = nullptr;

		/// @brief マルチパス
		std::unique_ptr<MultiPass> multiPass_ = nullptr;

		/// @brief テクスチャストア
		std::unique_ptr<TextureStore> textureStore_ = nullptr;

		/// @brief モデルストア
		std::unique_ptr<ModelStore> modelStore_ = nullptr;

		/// @brief アニメーションストア
		std::unique_ptr<AnimationStore> animationStore_ = nullptr;

		/// @brief スケルトンストア
		std::unique_ptr<SkeletonStore> skeletonStore_ = nullptr;

		/// @brief スキニングインスタンスストア
		std::unique_ptr<SkinningInstanceStore> skinningInstanceStore_ = nullptr;

		/// @brief スキンクラスターストア
		std::unique_ptr<SkinClusterStore> skinClusterStore_ = nullptr;

		/// @brief プロシージャルメッシュストア
		std::unique_ptr<ProceduralMeshStore> proceduralMeshStore_ = nullptr;

#ifdef DEVELOPMENT
		/// @brief ImGui描画
		std::unique_ptr<ImGuiRender> imguiRender_ = nullptr;
#endif


	private:

		/// @brief ビューポート
		D3D12_VIEWPORT viewport_{};

		/// @brief シザー矩形
		D3D12_RECT scissorRect_{};


	private:

		/// @brief カメラシステム
		std::unique_ptr<CameraSystem> cameraSystem_ = nullptr;

		/// @brief レンダーシステム
		std::unique_ptr<RenderSystem> renderSystem_ = nullptr;

        // @brief スクリーンレンダーシステム
        std::unique_ptr<ScreenRenderSystem> screenRenderSystem_ = nullptr;

        /// @brief プレハブシステム
        std::unique_ptr<PrefabRenderSystem> prefabRenderSystem_ = nullptr;

        // @brief シャドウレンダーシステム
        std::unique_ptr<ShadowRenderSystem> shadowRenderSystem_ = nullptr;

		/// @brief ライトシステム
		std::unique_ptr<LightSystem> lightSystem_ = nullptr;

		/// @brief Skyboxシステム
		std::unique_ptr<SkyboxSystem> skyboxSystem_ = nullptr;


	private:

		/// @brief バッファ数
		static constexpr uint32_t kBufferCount = 2;

		/// @brief 現在のフレームインデックス
		uint32_t frameIndex_ = 0;

		/// @brief 初回フレームかどうか
		bool isFirstFrame_ = true;


	private:

		/// @brief ウィンドウアプリケーション
		WinApp* winApp_ = nullptr;



	private:

        /// @brief シーンエディタ
        std::unique_ptr<Detail::SceneEditor> sceneEditor_ = nullptr;

		/// @brief プロファイラエディタ
		std::unique_ptr<ProfilerEditor> profilerEditor_ = nullptr;

        // @brief ログエディタ
        std::unique_ptr<LogEditor> logEditor_ = nullptr;

		/// @brief ECSエディタ
		std::unique_ptr<ECSEditor> ecsEditor_ = nullptr;

		/// @brief PSOエディタ
		std::unique_ptr<PSOEditor> psoEditor_;


#ifdef DEVELOPMENT

		// GPUタイムスタンプ計測用のクエリリソース
		std::unique_ptr<QueryResource<uint64_t>> gpuTimeStartQuery_;
		std::unique_ptr<QueryResource<uint64_t>> gpuTimeEndQuery_;
		UINT64 gpuTimestampFrequency_ = 0;

		// 計測結果
		float cpuTimeMs_ = 0.0f;
		float gpuTimeMs_ = 0.0f;

		// CPU時間計測用タイムスタンプ
		std::chrono::high_resolution_clock::time_point cpuStartTime_;

#endif
	};
}
