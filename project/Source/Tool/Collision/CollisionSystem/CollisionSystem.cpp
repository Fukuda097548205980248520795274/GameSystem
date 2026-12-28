#include "CollisionSystem.hpp"
#include <cmath>
#include <algorithm>
#include <variant>
#include "ECS/ComponentECS/ComponentECS.hpp"
#include "Collision/CollisionFunc/CollisionFunc.hpp"

namespace
{
    /// @brief オイラー角 (Pitch:X, Yaw:Y, Roll:Z) から回転後の3軸 (Right, Up, Forward) を計算する
    /// @param rot 
    /// @param outAxes 
    void ComputeRotationAxes(const Vector3& rot, Vector3 outAxes[3])
    {
        // オイラー角をラジアンに変換
        float cx = std::cos(rot.x), sx = std::sin(rot.x);
        float cy = std::cos(rot.y), sy = std::sin(rot.y);
        float cz = std::cos(rot.z), sz = std::sin(rot.z);

        // 回転行列の列ベクトルが回転後の3軸になる
        outAxes[0] = { cy * cz + sy * sx * sz,  cx * sz, -sy * cz + cy * sx * sz }; // X軸 (Right)
        outAxes[1] = { -cy * sz + sy * sx * cz, cx * cz,  sy * sz + cy * sx * cz }; // Y軸 (Up)
        outAxes[2] = { sy * cx, -sx, cy * cx }; // Z軸 (Forward)
    }

    /// @brief ベクトルを回転軸で回転させる
    /// @param v 
    /// @param axes 
    /// @return 
    Vector3 RotateVector(const Vector3& v, const Vector3 axes[3])
    {
        return {
            axes[0].x * v.x + axes[1].x * v.y + axes[2].x * v.z,
            axes[0].y * v.x + axes[1].y * v.y + axes[2].y * v.z,
            axes[0].z * v.x + axes[1].z * v.y + axes[2].z * v.z
        };
    }

    /// @brief ローカル形状をワールド空間へ変換する
    /// @param localShape 
    /// @param tf 
    /// @param offset 
    /// @return 
    ColliderShape TransformToWorld(const ColliderShape& localShape, const Transform3DComponent& tf, const Vector3& offset)
    {
        // 回転行列の3軸を計算
        Vector3 axes[3];
        ComputeRotationAxes(tf.rotation, axes);

        // スケール適用後に回転させ、ワールド位置を加算するヘルパー
        auto toWorldPoint = [&](const Vector3& localPt) -> Vector3
            {
                Vector3 scaled = {
                    (localPt.x + offset.x) * tf.scale.x,
                    (localPt.y + offset.y) * tf.scale.y,
                    (localPt.z + offset.z) * tf.scale.z
                };
                return tf.position + RotateVector(scaled, axes);
            };

        // 方向ベクトル（平行移動なし）をワールド空間へ変換するヘルパー
        auto toWorldVector = [&](const Vector3& localVec) -> Vector3
            {
                Vector3 scaled = {
                    localVec.x * tf.scale.x,
                    localVec.y * tf.scale.y,
                    localVec.z * tf.scale.z
                };
                return RotateVector(scaled, axes);
            };

        // 最大スケールを取得（球やカプセルの半径に使用）
        float maxScale = (std::max)({ std::fabs(tf.scale.x), std::fabs(tf.scale.y), std::fabs(tf.scale.z) });

        // std::visit で ColliderShape の型ごとに処理を分岐
        return std::visit([&](const auto& shape) -> ColliderShape
            {
                // 型を取得
                using T = std::decay_t<decltype(shape)>;

                // 型ごとにワールド変換を行う
                if constexpr (std::is_same_v<T, SphereShape>)
                {
                    // 球のワールド変換
                    SphereShape world;
                    world.center = toWorldPoint(shape.center);
                    world.radius = shape.radius * maxScale;
                    return world;
                }
                else if constexpr (std::is_same_v<T, AABBShape>)
                {
                    // AABBのワールド変換
                    AABBShape world;
                    world.center = toWorldPoint(shape.center);
                    world.radius = {
                        shape.radius.x * std::fabs(tf.scale.x),
                        shape.radius.y * std::fabs(tf.scale.y),
                        shape.radius.z * std::fabs(tf.scale.z)
                    };
                    return world;
                }
                else if constexpr (std::is_same_v<T, OBBShape>)
                {
                    // OBBのワールド変換
                    OBBShape world;
                    world.center = toWorldPoint(shape.center);
                    world.radius = {
                        shape.radius.x * std::fabs(tf.scale.x),
                        shape.radius.y * std::fabs(tf.scale.y),
                        shape.radius.z * std::fabs(tf.scale.z)
                    };
                    for (int i = 0; i < 3; ++i)
                    {
                        world.oriented[i] = RotateVector(shape.oriented[i], axes).Normalize();
                    }
                    return world;
                }
                else if constexpr (std::is_same_v<T, PlaneShape>)
                {
                    // 平面のワールド変換
                    PlaneShape world;
                    world.normal = RotateVector(shape.normal, axes).Normalize();
                    Vector3 pointOnPlane = toWorldPoint(shape.normal * shape.distance);
                    world.distance = Dot(world.normal, pointOnPlane);
                    return world;
                }
                else if constexpr (std::is_same_v<T, LineShape>)
                {
                    // 直線のワールド変換
                    return LineShape{ toWorldPoint(shape.start), toWorldVector(shape.diff) };
                }
                else if constexpr (std::is_same_v<T, RayShape>)
                {
                    // 半直線のワールド変換
                    return RayShape{ toWorldPoint(shape.start), toWorldVector(shape.diff) };
                }
                else if constexpr (std::is_same_v<T, SegmentShape>)
                {
                    // 線分のワールド変換
                    return SegmentShape{ toWorldPoint(shape.start), toWorldVector(shape.diff) };
                }
                else if constexpr (std::is_same_v<T, CapsuleShape>)
                {
                    // カプセルのワールド変換
                    CapsuleShape world;
                    world.start = toWorldPoint(shape.start);
                    world.diff = toWorldVector(shape.diff);
                    world.radius = shape.radius * maxScale;
                    return world;
                }
            }, localShape);
    }



    /// @brief 自身からルートまでの Transform3DComponent チェーンを収集する
    /// @param registry 
    /// @param entity 
    /// @return 
    std::vector<const Transform3DComponent*> CollectTransformChain(Detail::RegistryECS* registry, Entity entity)
    {
        std::vector<const Transform3DComponent*> chain;
        Entity current = entity;

        // 循環参照ガード
        constexpr int kMaxDepth = 32;

        // 自身から親をたどって Transform3DComponent を収集
        for (int depth = 0; depth < kMaxDepth && current != kNullEntity; ++depth)
        {
            // Transform3DComponent が存在すればチェーンに追加
            if (auto* tf = registry->GetComponent<Transform3DComponent>(current))
            {
                chain.push_back(tf);
            }

            // 親をたどる
            if (auto* hierarchy = registry->GetComponent<HierarchyComponent>(current))
            {
                current = hierarchy->parent;
            }
            else
            {
                // 親がいない場合は終了
                break;
            }
        }

        return chain;
    }

    /// @brief 階層を考慮してローカル形状をワールド空間へ変換する
    /// @param localShape 
    /// @param chain 
    /// @param offset 
    /// @return 
    ColliderShape TransformToWorldHierarchy(const ColliderShape& localShape,const std::vector<const Transform3DComponent*>& chain,const Vector3& offset)
    {
        // 各階層の回転軸を事前計算
        std::vector<std::array<Vector3, 3>> axesList(chain.size());
        Vector3 totalAbsScale = { 1.0f, 1.0f, 1.0f };

        // 各階層の回転軸を計算し、スケールを累積
        for (size_t i = 0; i < chain.size(); ++i)
        {
            ComputeRotationAxes(chain[i]->rotation, axesList[i].data());
            totalAbsScale.x *= std::fabs(chain[i]->scale.x);
            totalAbsScale.y *= std::fabs(chain[i]->scale.y);
            totalAbsScale.z *= std::fabs(chain[i]->scale.z);
        }

        // ローカル座標をワールド座標に変換するヘルパー
        auto toWorldPoint = [&](const Vector3& localPt) -> Vector3
            {
                Vector3 pt = localPt + offset;
                for (size_t i = 0; i < chain.size(); ++i)
                {
                    const auto* tf = chain[i];
                    Vector3 scaled = { pt.x * tf->scale.x, pt.y * tf->scale.y, pt.z * tf->scale.z };
                    pt = tf->position + RotateVector(scaled, axesList[i].data());
                }
                return pt;
            };

        // ローカルベクトルをワールドベクトルに変換するヘルパー
        auto toWorldVector = [&](const Vector3& localVec) -> Vector3
            {
                Vector3 v = localVec;
                for (size_t i = 0; i < chain.size(); ++i)
                {
                    const auto* tf = chain[i];
                    Vector3 scaled = { v.x * tf->scale.x, v.y * tf->scale.y, v.z * tf->scale.z };
                    v = RotateVector(scaled, axesList[i].data());
                }
                return v;
            };

        // ローカル方向ベクトルをワールド方向ベクトルに変換するヘルパー
        auto toWorldDirection = [&](const Vector3& localDir) -> Vector3
            {
                Vector3 d = localDir;
                for (size_t i = 0; i < chain.size(); ++i)
                {
                    d = RotateVector(d, axesList[i].data());
                }
                return d.Normalize();
            };

        // 最大スケールを取得（球やカプセルの半径に使用）
        float maxScale = (std::max)({ totalAbsScale.x, totalAbsScale.y, totalAbsScale.z });

        // std::visit で ColliderShape の型ごとに処理を分岐
        return std::visit([&](const auto& shape) -> ColliderShape
            {
                using T = std::decay_t<decltype(shape)>;

                // 型ごとにワールド変換を行う
                if constexpr (std::is_same_v<T, SphereShape>)
                {
                    SphereShape world;
                    world.center = toWorldPoint(shape.center);
                    world.radius = shape.radius * maxScale;
                    return world;
                }
                else if constexpr (std::is_same_v<T, AABBShape>)
                {
                    AABBShape world;
                    world.center = toWorldPoint(shape.center);
                    world.radius = {
                        shape.radius.x * totalAbsScale.x,
                        shape.radius.y * totalAbsScale.y,
                        shape.radius.z * totalAbsScale.z
                    };
                    return world;
                }
                else if constexpr (std::is_same_v<T, OBBShape>)
                {
                    OBBShape world;
                    world.center = toWorldPoint(shape.center);
                    world.radius = {
                        shape.radius.x * totalAbsScale.x,
                        shape.radius.y * totalAbsScale.y,
                        shape.radius.z * totalAbsScale.z
                    };
                    for (int i = 0; i < 3; ++i)
                    {
                        world.oriented[i] = toWorldDirection(shape.oriented[i]);
                    }
                    return world;
                }
                else if constexpr (std::is_same_v<T, PlaneShape>)
                {
                    PlaneShape world;
                    world.normal = toWorldDirection(shape.normal);
                    Vector3 pointOnPlane = toWorldPoint(shape.normal * shape.distance);
                    world.distance = Dot(world.normal, pointOnPlane);
                    return world;
                }
                else if constexpr (std::is_same_v<T, LineShape>)
                {
                    return LineShape{ toWorldPoint(shape.start), toWorldVector(shape.diff) };
                }
                else if constexpr (std::is_same_v<T, RayShape>)
                {
                    return RayShape{ toWorldPoint(shape.start), toWorldVector(shape.diff) };
                }
                else if constexpr (std::is_same_v<T, SegmentShape>)
                {
                    return SegmentShape{ toWorldPoint(shape.start), toWorldVector(shape.diff) };
                }
                else if constexpr (std::is_same_v<T, CapsuleShape>)
                {
                    CapsuleShape world;
                    world.start = toWorldPoint(shape.start);
                    world.diff = toWorldVector(shape.diff);
                    world.radius = shape.radius * maxScale;
                    return world;
                }
            }, localShape);
    }
}

/// @brief 更新処理
/// @param registry 
void Detail::CollisionSystem::Update(RegistryECS* registry)
{
    events_.clear();
    currCollisions_.clear();

    // 全コライダーのワールド形状を更新
    UpdateWorldShapes(registry);

    // ColliderComponent を持つエンティティ一覧を取得
    auto* colliderArray = registry->GetComponentArray<ColliderComponent>();
    const auto& entities = colliderArray->GetEntities();
    auto& colliders = colliderArray->GetData();
    const size_t count = entities.size();

    // 総当たりで衝突判定（i < j で重複チェックを防止）
    for (size_t i = 0; i < count; ++i)
    {
        const ColliderComponent& colA = colliders[i];
        if (!colA.isEnabled) continue;

        Entity entityA = entities[i];

        // プレハブ（雛形）はスキップ
        if (registry->HasComponent<PrefabRenderComponent>(entityA)) continue;

        for (size_t j = i + 1; j < count; ++j)
        {
            const ColliderComponent& colB = colliders[j];
            if (!colB.isEnabled) continue;

            Entity entityB = entities[j];

            // プレハブ（雛形）はスキップ
            if (registry->HasComponent<PrefabRenderComponent>(entityB)) continue;

            // レイヤー＆マスクによるフィルタリング
            if (((colA.layer & colB.mask) == 0) || ((colB.layer & colA.mask) == 0))
            {
                continue;
            }

            // std::variant を DispatchCollision へディスパッチ
            CollisionResult result = std::visit([](const auto& shapeA, const auto& shapeB) -> CollisionResult
                {
                    return DispatchCollision(shapeA, shapeB);
                },
                colA.worldShape,
                colB.worldShape
            );

            // 衝突していればイベントを発行
            if (result.isHit)
            {
                Entity entityB = entities[j];
                EntityPair pair = MakePair(entityA, entityB);
                currCollisions_.insert(pair);

                bool isTrigger = colA.isTrigger || colB.isTrigger;

                // 前フレームに存在しなければ Enter、存在すれば Stay
                if (prevCollisions_.find(pair) == prevCollisions_.end())
                {
                    EmitEvent(pair.first, pair.second, CollisionEventType::Enter, isTrigger);
                }
                else
                {
                    EmitEvent(pair.first, pair.second, CollisionEventType::Stay, isTrigger);
                }
            }
        }
    }

    // 前フレームには衝突していたが、今フレームは衝突していないペアを Exit として通知
    for (const auto& pair : prevCollisions_)
    {
        if (currCollisions_.find(pair) == currCollisions_.end())
        {
            bool isTrigger = false;
            auto* colA = registry->GetComponent<ColliderComponent>(pair.first);
            auto* colB = registry->GetComponent<ColliderComponent>(pair.second);

            // どちらか一方がトリガーなら isTrigger を true にする
            if (colA && colB)
            {
                isTrigger = colA->isTrigger || colB->isTrigger;
            }

            // Exit イベントを発行
            EmitEvent(pair.first, pair.second, CollisionEventType::Exit, isTrigger);
        }
    }

    // 履歴を次フレーム用にスワップ
    prevCollisions_.swap(currCollisions_);

    // コールバックが登録されていれば、全イベントを通知する
    if (onCollisionCallback_)
    {
        for (const auto& ev : events_)
        {
            onCollisionCallback_(ev);
        }
    }
}

/// @brief 衝突履歴をリセットする
void Detail::CollisionSystem::Clear()
{
    prevCollisions_.clear();
    currCollisions_.clear();
    events_.clear();
}

/// @brief 指定したワールド形状と重なっているエンティティ一覧を取得する
/// @param registry 
/// @param worldShape 
/// @param layerMask 
/// @param ignoreEntity 
/// @return 
std::vector<Entity> Detail::CollisionSystem::OverlapShape(RegistryECS* registry, const ColliderShape& worldShape, uint32_t layerMask, Entity ignoreEntity) const
{
    std::vector<Entity> hits;
    if (!registry) return hits;

    auto* colliderArray = registry->GetComponentArray<ColliderComponent>();
    const auto& entities = colliderArray->GetEntities();
    const auto& colliders = colliderArray->GetData();

    // 総当たりで衝突判定
    for (size_t i = 0; i < entities.size(); ++i)
    {
        Entity target = entities[i];
        if (target == ignoreEntity) continue;

        const ColliderComponent& col = colliders[i];
        if (!col.isEnabled) continue;
        if ((col.layer & layerMask) == 0) continue;
        if (registry->HasComponent<PrefabRenderComponent>(target)) continue;

        CollisionResult result = std::visit([](const auto& shapeA, const auto& shapeB) -> CollisionResult
            {
                return DispatchCollision(shapeA, shapeB);
            },
            worldShape,
            col.worldShape
        );

        if (result.isHit)
        {
            hits.push_back(target);
        }
    }

    return hits;
}

/// @brief 全コライダーの worldShape を Transform3DComponent から更新する
/// @param registry 
void Detail::CollisionSystem::UpdateWorldShapes(RegistryECS* registry)
{
    auto* colliderArray = registry->GetComponentArray<ColliderComponent>();
    const auto& entities = colliderArray->GetEntities();
    auto& colliders = colliderArray->GetData();

    // 各コライダーのワールド形状を更新
    for (size_t i = 0; i < entities.size(); ++i)
    {
        if (!colliders[i].isEnabled) continue;

        // プレハブ（雛形）はスキップ
        Entity entity = entities[i];
        if (registry->HasComponent<PrefabRenderComponent>(entity)) continue;

        // Transform3DComponent チェーンを取得
        auto chain = CollectTransformChain(registry, entity);
        if (chain.empty()) continue;

        // 階層を考慮してローカル形状をワールド空間へ変換
        colliders[i].worldShape = TransformToWorldHierarchy(colliders[i].localShape, chain, colliders[i].offset);
    }
}

/// @brief 正規化されたエンティティペアを生成する (first < second)
/// @param a 
/// @param b 
/// @return 
Detail::CollisionSystem::EntityPair Detail::CollisionSystem::MakePair(Entity a, Entity b)
{
    return (a < b) ? EntityPair{ a, b } : EntityPair{ b, a };
}

/// @brief イベントを記録し、コールバックがあれば通知する
/// @param a 
/// @param b 
/// @param type 
/// @param isTrigger 
void Detail::CollisionSystem::EmitEvent(Entity a, Entity b, CollisionEventType type, bool isTrigger)
{
    // イベントを記録
    events_.push_back(CollisionEvent{ a, b, type, isTrigger });
}
