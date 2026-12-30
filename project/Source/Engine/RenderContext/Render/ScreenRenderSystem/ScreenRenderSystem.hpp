#pragma once
#include <unordered_set>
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
        /// @param passPriority 
        void ExecuteAll(ID3D12GraphicsCommandList* commandList, int passPriority);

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

        /// @brief グローバルなワールド行列を計算する（3D用）
        /// @param entity 
        /// @return 
        Matrix4x4 CalculateGlobalWorldMatrix3D(Entity entity);

        /// @brief 現在のアクティブカメラのビュー射影行列を取得する
        /// @param outViewProjection 
        /// @return 
        bool TryGetCameraViewProjection(Matrix4x4& outViewProjection) const;

        /// @brief 3Dワールド座標を2Dスクリーン座標（左上原点）へ投影する
        /// @param worldPos 
        /// @param viewProjection 
        /// @param screenWidth 
        /// @param screenHeight 
        /// @param outScreenPos 
        /// @return 
        bool ProjectWorldToScreen(const Vector3& worldPos, const Matrix4x4& viewProjection, float screenWidth, float screenHeight, Vector2& outScreenPos) const;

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

        // 3Dスプライトの描画順序を制御するために、描画済みの3Dスプライトを保持するセット
        std::unordered_set<Entity> culled3DSprites_;
    };
}
