#pragma once
#include <d3d12.h>
#include <vector>
#include <memory>
#include <string>
#include <cstdint>
#include <algorithm>
#include <type_traits>
#include <unordered_map>
#include <typeindex>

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

        /// @brief 特定の型のエフェクトを登録する
        /// @tparam ParamType 
        /// @tparam EffectType 
        /// @tparam ...Args 
        /// @param ...args 
        /// @return 
        template<typename ParamType, typename EffectType, typename... Args>
        EffectType* RegisterEffect(Args&&... args)
        {
            static_assert(std::is_base_of_v<IPostEffect, EffectType>, "EffectType must derive from IPostEffect");

            auto effect = std::make_unique<EffectType>(std::forward<Args>(args)...);
            EffectType* rawPtr = effect.get();

            effects_[std::type_index(typeid(ParamType))] = std::move(effect);
            return rawPtr;
        }

        /// @brief 名前を指定してエフェクトを取得する
        /// @param name 
        /// @return 
        IPostEffect* GetEffect(const std::string& name) const;

        /// @brief 名前を指定してエフェクトを削除する
        /// @param name 
        void RemoveEffect(const std::string& name);

        /// @brief 名前を指定してエフェクトのエンティティを作成する
        /// @param name 
        /// @return 
        Entity CreateEffectEntity(const std::string& name);

        /// @brief 有効な全ポストエフェクトをピンポンレンダリングで実行する
        /// @param commandList 
        /// @param inputResource 
        /// @param frameIndex 
        /// @return 
        OffscreenResource* Execute(ID3D12GraphicsCommandList* commandList, OffscreenResource* inputResource, uint32_t frameIndex, int passPriority);

        /// @brief フレーム終了時に、自身が借りている最終出力リソースをプールへ返却する
        void Return();


    private:

        /// @brief レンダーターゲットプール（所有権なし）
        RenderTargetPool* renderTargetPool_ = nullptr;

        /// @brief 登録されたポストエフェクト一覧
        std::unordered_map<std::type_index, std::unique_ptr<IPostEffect>> effects_;

        /// @brief このシステム自身がプールから借りて保持している最終出力リソース
        std::vector<OffscreenResource*> ownedOutputResources_;
    };
}
