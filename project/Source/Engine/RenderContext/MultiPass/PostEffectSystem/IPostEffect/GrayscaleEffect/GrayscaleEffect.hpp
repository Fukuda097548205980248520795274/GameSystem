#pragma once
#include "../IPostEffect.hpp"
#include <functional>
#include "PSO/PSODescription/PSODescription.hpp"

namespace Detail
{
    /// @brief グレースケールエフェクト
    class GrayscaleEffect : public IPostEffect
    {
    public:

        /// @brief Customバインディング用のコールバック型
        using CustomBindFunc = std::function<void(const PostEffectContext& ctx, UINT rootParamIndex, const CustomRootParameter& param)>;

        /// @brief コンストラクタ
        /// @param effectName 
        /// @param psoName 
        /// @param priority 
        GrayscaleEffect(const std::string& effectName, const std::string& psoName, int priority = 0)
            : psoName_(psoName)
        {
            name_ = effectName;
            priority_ = priority;
        }

        /// @brief エフェクト固有の定数バッファ(b#)や追加テクスチャ(t#)をバインドするコールバックを設定
        /// @param binder 
        void SetCustomBinder(CustomBindFunc binder) { customBinder_ = std::move(binder); }

        /// @brief PSO名を設定する
        /// @param psoName 
        void SetPSOName(const std::string& psoName) { psoName_ = psoName; }

        /// @brief PSO名を取得する
        /// @return 
        const std::string& GetPSOName() const { return psoName_; }

        /// @brief エンティティを作成する
        /// @param registry 
        /// @return 
        Entity CreateEntity() override;

        /// @brief エフェクトを実行する
        /// @param ctx 
        void Execute(const PostEffectContext& ctx) override;


    private:

        // @brief 使用するPSO名
        std::string psoName_;

        // Customバインディング用のコールバック
        CustomBindFunc customBinder_;
    };
}
