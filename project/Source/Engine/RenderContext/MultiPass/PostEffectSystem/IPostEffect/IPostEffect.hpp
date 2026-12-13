#pragma once
#include <d3d12.h>
#include <cstdint>
#include <string>

#include "ECS/EntityECS/EntityECS.hpp"

namespace Detail
{
    // オフスクリーンリソース
    class OffscreenResource;

    // レンダーターゲットプール
    class RenderTargetPool;

    // PSOエディタ
    class PSOEditor;

    // ECSレジストリ
    class RegistryECS;

    /// @brief ポストエフェクト実行時のコンテキスト
    struct PostEffectContext
    {
        // コマンドリスト
        ID3D12GraphicsCommandList* commandList = nullptr;

        // 入力テクスチャ（PIXEL_SHADER_RESOURCE状態）
        OffscreenResource* source = nullptr;

        // 出力先RT（RENDER_TARGET状態、RTVセット済み）
        OffscreenResource* destination = nullptr;

        // ポストエフェクト適用前の元シーン画像
        OffscreenResource* originalScene = nullptr;

        // 追加の一時RTが必要な場合に使用
        RenderTargetPool* renderTargetPool = nullptr;

        // PSOエディタ
        PSOEditor* psoEditor = nullptr;

        // 現在のフレームインデックス
        uint32_t frameIndex = 0;

        // エンティティ
        Entity entity = kNullEntity;
    };

    /// @brief ポストエフェクト基底インターフェース
    class IPostEffect
    {
    public:

        /// @brief 仮想デストラクタ
        virtual ~IPostEffect() = default;

        /// @brief エンティティを作成する
        /// @return 
        virtual Entity CreateEntity() = 0;

        /// @brief  エフェクトの描画処理
        /// @param context 
        virtual void Execute(const PostEffectContext& context) = 0;

        /// @brief 
        /// @param enabled 
        void SetEnabled(bool enabled) { isEnabled_ = enabled; }

        /// @brief 
        /// @return 
        bool IsEnabled() const { return isEnabled_; }

        /// @brief 
        /// @param priority 
        void SetPriority(int priority) { priority_ = priority; }

        /// @brief 
        /// @return 
        int GetPriority() const { return priority_; }

        /// @brief 
        /// @return 
        const std::string& GetName() const { return name_; }

    protected:

        // エフェクト名（デバッグ・検索用）
        std::string name_ = "PostEffect";

        // 有効/無効フラグ
        bool isEnabled_ = true;

        // 優先度
        int priority_ = 0;
    };
}
