#pragma once
#include <d3d12.h>
#include <vector>
#include <memory>
#include <string>
#include <cstdint>
#include <algorithm>
#include <type_traits>

#include "IPostEffect/IPostEffect.hpp"

namespace Detail
{
    // オフスクリーンリソース
    class OffscreenResource;

    // レンダーターゲットプール
    class RenderTargetPool;

    /// @brief ポストエフェクトシステム
    class PostEffectSystem
    {
    public:

        /// @brief コンストラクタ
        /// @param renderTargetPool 
        explicit PostEffectSystem(RenderTargetPool* renderTargetPool);

        /// @brief デストラクタ
        ~PostEffectSystem() = default;

        /// @brief ポストエフェクトを追加する
        /// @tparam T 
        /// @tparam ...Args 
        /// @param ...args 
        /// @return 
        template<typename T, typename... Args>
        T* AddEffect(Args&&... args)
        {
            // T が IPostEffect を継承していることをコンパイル時にチェック
            static_assert(std::is_base_of_v<IPostEffect, T>, "T must derive from IPostEffect");

            // ユニークポインタでエフェクトを作成
            auto effect = std::make_unique<T>(std::forward<Args>(args)...);
            T* rawPtr = effect.get();

            // 作成したエフェクトをリストに追加し、ソートが必要であることをマークする
            effects_.push_back(std::move(effect));
            needsSort_ = true;
            return rawPtr;
        }

        /// @brief 名前を指定してエフェクトを取得する
        /// @param name 
        /// @return 
        IPostEffect* GetEffect(const std::string& name) const;

        /// @brief 名前を指定してエフェクトを削除する
        /// @param name 
        void RemoveEffect(const std::string& name);

        /// @brief 有効な全ポストエフェクトをピンポンレンダリングで実行する
        /// @param commandList 
        /// @param inputResource 
        /// @param frameIndex 
        /// @return 
        OffscreenResource* Execute(ID3D12GraphicsCommandList* commandList, OffscreenResource* inputResource, uint32_t frameIndex);

        /// @brief フレーム終了時に、自身が借りている最終出力リソースをプールへ返却する
        void Return();

        /// @brief 優先度変更時に再ソートを要求する
        void MarkDirty() { needsSort_ = true; }


    private:

        /// @brief 優先度順にソートする
        void SortEffects();


    private:

        /// @brief レンダーターゲットプール（所有権なし）
        RenderTargetPool* renderTargetPool_ = nullptr;

        /// @brief 登録されたポストエフェクト一覧
        std::vector<std::unique_ptr<IPostEffect>> effects_;

        /// @brief このシステム自身がプールから借りて保持している最終出力リソース
        OffscreenResource* ownedOutputResource_ = nullptr;

        /// @brief ソートが必要かどうかのフラグ
        bool needsSort_ = false;
    };
}
