#pragma once
#include "Matrix/Matrix4x4/Matrix4x4.hpp"
#include "ECS/EntityECS/EntityECS.hpp"
#include "Store/TextureStore/TextureData.hpp"

namespace Detail
{
    /// @brief ECSレジストリ
    class RegistryECS;

    /// @brief PSOエディタ
    class PSOEditor;

    /// @brief スクリーン用描画システム
    class ScreenRenderSystem
    {
    public:

        /// @brief コンストラクタ
        /// @param device 
        /// @param shaderCompiler 
        ScreenRenderSystem(ID3D12Device* device) { Initialize(device); }

        /// @brief 更新処理
        /// @param commandList 
        /// @param frameIndex 
        void Update(ID3D12GraphicsCommandList* commandList, int32_t frameIndex);

        /// @brief スプライトエンティティを作成する
        /// @param textureHandle 
        /// @return 
        Entity CreateSpriteEntity(TextureHandle textureHandle);

        /// @brief すべての2D描画を実行する
        /// @param commandList 
        /// @param priority 
        void ExecuteAll(ID3D12GraphicsCommandList* commandList, int priority);

        /// @brief エンティティにテクスチャをアタッチする
        /// @param rootEntity 
        /// @param textureHandle 
        /// @return 
        bool AttachTextureToEntity(Entity rootEntity, TextureHandle textureHandle);

        /// @brief テクスチャをエンティティからデタッチする
        /// @param rootEntity 
        void DetachTexturesFromEntity(Entity rootEntity);

    private:

        /// @brief 初期化
        /// @param device 
        void Initialize(ID3D12Device* device);

        /// @brief スプライト共通の単位矩形メッシュを作成する
        /// @param device 
        void CreateQuadMesh(ID3D12Device* device);

        /// @brief トランスフォームの更新
        /// @param frameIndex 
        void UpdateTransform(int32_t frameIndex);

        /// @brief グローバルなワールド行列を計算する（sizeは含めない）
        /// @param entity 
        /// @return 
        Matrix4x4 CalculateGlobalWorldMatrix(Entity entity);

    private:

        /// @brief PSOエディタ
        PSOEditor* psoEditor_ = nullptr;

        /// @brief 単位矩形の頂点バッファ
        Microsoft::WRL::ComPtr<ID3D12Resource> quadVertexBuffer_;

        /// @brief 頂点バッファビュー
        D3D12_VERTEX_BUFFER_VIEW quadVBView_{};

        /// @brief 単位矩形のインデックスバッファ
        Microsoft::WRL::ComPtr<ID3D12Resource> quadIndexBuffer_;

        /// @brief インデックスバッファビュー
        D3D12_INDEX_BUFFER_VIEW quadIBView_{};
    };
}
