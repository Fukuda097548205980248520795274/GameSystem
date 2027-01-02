#pragma once
#include "ECS/EntityECS/EntityECS.hpp"
#include "ECS/RegistryECS/RegistryECS.hpp"
#include "../CollisionShape/CollisionShape.hpp"

#include <set>

namespace Detail
{
    /// @brief 衝突イベントの種類
    enum class CollisionEventType
    {
        // 衝突開始
        Enter,

        // 衝突継続
        Stay,

        // 衝突終了
        Exit
    };

    /// @brief 衝突イベント情報
    struct CollisionEvent
    {
        // 衝突したエンティティの一方
        Entity entityA = kNullEntity;

        // 衝突相手のエンティティ
        Entity entityB = kNullEntity;

        // 衝突イベントの種類
        CollisionEventType type = CollisionEventType::Enter;

        // どちらか一方がトリガーなら true
        bool isTrigger = false;
    };

    /// @brief コリジョンシステム
    class CollisionSystem
    {
    public:

        /// @brief 衝突イベントのコールバック型
        using CollisionCallback = std::function<void(const CollisionEvent&)>;

        /// @brief コンストラクタ
        CollisionSystem() = default;

        /// @brief デストラクタ
        ~CollisionSystem() = default;

        /// @brief 毎フレームの衝突更新処理
        /// @param registry 
        void Update(RegistryECS* registry, float deltaTime = 0.0f);

        /// @brief 衝突イベントのコールバックを登録する
        /// @param callback 
        void SetOnCollisionCallback(CollisionCallback callback) { onCollisionCallback_ = std::move(callback); }

        /// @brief 今フレームで発生した衝突イベント一覧を取得する
        /// @return 
        const std::vector<CollisionEvent>& GetEvents() const { return events_; }

        /// @brief 衝突履歴をリセットする（シーン切り替え時など）
        void Clear();

        /// @brief 指定したワールド形状と重なっているエンティティ一覧を取得する
        /// @param registry 
        /// @param worldShape 
        /// @param layerMask 
        /// @param ignoreEntity 
        /// @return 
        std::vector<Entity> OverlapShape(RegistryECS* registry, const ColliderShape& worldShape, uint32_t layerMask = 0xFFFFFFFFu, Entity ignoreEntity = kNullEntity) const;

    private:

        /// @brief エンティティのペアを表す型
        using EntityPair = std::pair<Entity, Entity>;

        // 衝突ペアの比較用構造体（正規化されたペアを比較する）
        struct CollisionKey
        {
            // 衝突したエンティティの一方
            Entity entityA = kNullEntity;

            // 衝突相手のエンティティ
            Entity entityB = kNullEntity;

            // どちらか一方がトリガーなら true
            bool isTrigger = false;

            // @brief 比較演算子（正規化されたペアを比較する）
            bool operator<(const CollisionKey& other) const
            {
                if (entityA != other.entityA) return entityA < other.entityA;
                if (entityB != other.entityB) return entityB < other.entityB;
                return isTrigger < other.isTrigger;
            }
        };


        /// @brief 全コライダーの worldShape を Transform3DComponent から更新する
        /// @param registry 
        void UpdateWorldShapes(RegistryECS* registry);

        /// @brief 衝突判定を行い、イベントを発行する
        /// @param a 
        /// @param b 
        /// @param isTrigger 
        /// @return 
        static CollisionKey MakeKey(Entity a, Entity b, bool isTrigger);

        /// @brief 正規化されたエンティティペアを生成する (first < second)
        /// @param a 
        /// @param b 
        /// @return 
        static EntityPair MakePair(Entity a, Entity b);

        /// @brief イベントを記録し、コールバックがあれば通知する
        /// @param a 
        /// @param b 
        /// @param type 
        /// @param isTrigger 
        void EmitEvent(Entity a, Entity b, CollisionEventType type, bool isTrigger);

        /// @brief 重力を適用する（接地判定も行う）
        /// @param registry 
        /// @param deltaTime 
        /// @param outStickOffsets 
        void ApplyGravity(RegistryECS* registry, float deltaTime, std::unordered_map<Entity, float>& outStickOffsets);

        /// @brief 指定したエンティティのワールド形状を Transform3DComponent から更新する
        /// @param registry 
        /// @param entity 
        void UpdateSingleWorldShape(RegistryECS* registry, Entity entity);

    private:

        // 前フレームで衝突していたペアの集合
        std::set<CollisionKey> prevCollisions_;

        // 今フレームで衝突しているペアの集合
        std::set<CollisionKey> currCollisions_;

        // 今フレームで発生したイベント一覧
        std::vector<CollisionEvent> events_;

        // イベント通知用コールバック
        CollisionCallback onCollisionCallback_ = nullptr;
    };
}
