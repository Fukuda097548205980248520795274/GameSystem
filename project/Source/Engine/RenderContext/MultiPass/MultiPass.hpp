#pragma once
#include "RenderTargetPool/RenderTargetPool.hpp"
#include "SwapChainCopyPSO/SwapChainCopyPSO.hpp"
#include "RenderPassSystem/RenderPassSystem.hpp"
#include "PostEffectSystem/PostEffectSystem.hpp"
#include "Resource/DepthResource/DepthResource.hpp"

namespace Detail
{
	/// @brief シェーダコンパイラ
	class ShaderCompiler;

	/// @brief レンダーシステム
	class RenderSystem;

    /// @brief プレハブシステム
    class PrefabRenderSystem;

	/// @brief スカイボックスシステム
	class SkyboxSystem;

	/// @brief ライトシステム
	class LightSystem;

    // @brief スクリーンレンダーシステム
    class ScreenRenderSystem;

	/// @brief マルチパス
	class MultiPass
	{
	public:

		/// @brief コンストラクタ
		/// @param device 
		/// @param heap 
		/// @param swapChain 
		/// @param commandList 
		/// @param shaderCompiler 
		MultiPass(ID3D12Device* device, DXHeap* heap, DXSwapChain* swapChain, ID3D12GraphicsCommandList* commandList, ShaderCompiler* shaderCompiler) 
		{
			Initialize(device, heap, swapChain, commandList, shaderCompiler); 
		}

		/// @brief デストラクタ
		~MultiPass() = default;

		/// @brief レンダーパスを作成する
		/// @param priority 
		/// @param blendMode 
		/// @param drawFunc 
		/// @return 
		Entity CreatePass(int priority, BlendMode blendMode) { return renderPassSystem_->CreatePass(priority, blendMode); }

		/// @brief クリア
		/// @param commandList 
		void Clear(ID3D12GraphicsCommandList* commandList, int frameIndex);

		/// @brief フレーム終了時の処理
		/// @param commandList 
		void EndFrame(ID3D12GraphicsCommandList* commandList, int frameIndex);

		/// @brief スワップチェインのRTVリソースにオフクリーンリソースを書き込む
		/// @param commandList 
		/// @param frameIndex
		void RenderSwapChain(ID3D12GraphicsCommandList* commandList, int frameIndex);

		/// @brief レンダーパスを実行する
		/// @param commandList 
		void Execute(ID3D12GraphicsCommandList* commandList, RenderSystem* renderSystem, PrefabRenderSystem* prefabRenderSystem,
            ScreenRenderSystem* screenRenderSystem, SkyboxSystem* skyboxSystem, LightSystem* lightSystem, int frameIndex);

		/// @brief 現在のレンダーパスのリソースを設定する
		/// @param resource 
		void SetCurrentResource(OffscreenResource* resource) { currentResource_ = resource; }

		/// @brief 現在のレンダーターゲットのリソースを取得する
		/// @return 
		OffscreenResource* GetCurrentResource() const { return currentResource_; }

		/// @brief サイズを作り直す
		/// @param device 
		/// @param commandList 
		/// @param width 
		/// @param height 
		void Resize(ID3D12Device* device, ID3D12GraphicsCommandList* commandList, int width, int height);

        /// @brief ポストエフェクトエンティティを作成する
        /// @param name 
        /// @return 
        Entity CreatePostEffectEntity(const std::string& name) { return postEffectSystem_->CreateEffectEntity(name); }

        /// @brief ポストエフェクトシステムを取得する
        /// @return 
        PostEffectSystem* GetPostEffectSystem() const { return postEffectSystem_.get(); }

        /// @brief レンダーパスの結果を追加する
        /// @param resource 
        void AddPassResult(OffscreenResource* resource);

        /// @brief レンダーパスの結果を取得する
        /// @return 
        const std::vector<OffscreenResource*>& GetPassResults() const { return passResults_; }


	private:

		/// @brief 初期化
		/// @param device 
		/// @param heap 
		/// @param swapChain 
		/// @param commandList 
		/// @param shaderCompiler 
		void Initialize(ID3D12Device* device, DXHeap* heap, DXSwapChain* swapChain, ID3D12GraphicsCommandList* commandList, ShaderCompiler* shaderCompiler);


	private:

		// 読み込みのリソース
		OffscreenResource* sourceResource_ = nullptr;

		// 書き込み対象のレンダーターゲット
		OffscreenResource* destinationResource_ = nullptr;

		// 最新のパスの結果
		OffscreenResource* currentResource_ = nullptr;

        // レンダーパスの結果を保持するベクター
        std::vector<OffscreenResource*> passResults_;


	private:

		/// @brief 深度リソース
		std::unique_ptr<DepthResource> depthResource_;

		/// @brief ダミーリソース
		std::unique_ptr<OffscreenResource> dummyResource_;

		/// @brief レンダーターゲットプール
		std::unique_ptr<RenderTargetPool> renderTargetPool_;

		/// @brief スワップチェーンコピーPSO
		std::unique_ptr<SwapChainCopyPSO> swapChainCopyPSO_;

		/// @brief レンダーパスシステム
		std::unique_ptr<RenderPassSystem> renderPassSystem_;

        /// @brief ポストエフェクトシステム
        std::unique_ptr<PostEffectSystem> postEffectSystem_;


	private:

		/// @brief ヒープ
		DXHeap* heap_;

		/// @brief DXSwapChain
		DXSwapChain* buffering_;
	};
}
