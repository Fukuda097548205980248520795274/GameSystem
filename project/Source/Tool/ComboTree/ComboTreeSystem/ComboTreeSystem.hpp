#pragma once
#include "ECS/ComponentECS/ComponentECS.hpp"

namespace Detail
{
    // ECSレジストリ
    class RegistryECS;

    // コンボツリーシステム
    class ComboTreeSystem
    {
    public:

        /// @brief 全エンティティのビヘイビアツリーを更新する
        /// @param registry ECSレジストリ
        void Update(RegistryECS* registry);


    private:

        /// @brief 予約されているツリーの切り替え（pendingKey）を反映する
        /// @param ctComp 対象のコンポーネント
        void ProcessPendingSwitch(struct ComboTreeComponent* ctComp);
    };
}
