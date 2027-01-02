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
/// @param deltaTime 
void Detail::CollisionSystem::Update(RegistryECS* registry, float deltaTime)
{
    events_.clear();
    currCollisions_.clear();

    // 重力の適用（dt > 0 の時だけ進める）
    std::unordered_map<Entity, float> stickOffsets;
    ApplyGravity(registry, deltaTime, stickOffsets);

    // 全コライダーのワールド形状を更新
    UpdateWorldShapes(registry);

    auto* colliderArray = registry->GetComponentArray<ColliderComponent>();
    if (!colliderArray) return;

    const auto& entities = colliderArray->GetEntities();
    auto& colliders = colliderArray->GetData();
    const size_t count = entities.size();

    // エンティティペアごとの衝突判定ループ（同一エンティティ内のコライダー同士は判定しない）
    for (size_t i = 0; i < count; ++i)
    {
        Entity entityA = entities[i];
        if (registry->HasComponent<PrefabRenderComponent>(entityA)) continue;

        auto& entriesA = colliders[i].colliders;
        if (entriesA.empty()) continue;

        for (size_t j = i + 1; j < count; ++j)
        {
            Entity entityB = entities[j];
            if (registry->HasComponent<PrefabRenderComponent>(entityB)) continue;

            auto& entriesB = colliders[j].colliders;
            if (entriesB.empty()) continue;

            for (auto& entryA : entriesA)
            {
                if (!entryA.isEnabled) continue;

                for (auto& entryB : entriesB)
                {
                    if (!entryB.isEnabled) continue;

                    // マスクとレイヤーの判定
                    if (((entryA.layer & entryB.mask) == 0) || ((entryB.layer & entryA.mask) == 0)) continue;

                    // ワールド形状同士の衝突判定
                    CollisionResult result = std::visit([](const auto& shapeA, const auto& shapeB) -> CollisionResult
                        {
                            return DispatchCollision(shapeA, shapeB);
                        },
                        entryA.worldShape,
                        entryB.worldShape
                    );

                    if (!result.isHit) continue;

                    const bool isTrigger = entryA.isTrigger || entryB.isTrigger;

                    // 押し戻し＆接地・天井更新（非トリガーの環境判定は全サブコライダーで実行）
                    if (!isTrigger)
                    {
                        const bool aIsEnv = (entryA.layer & CollisionLayer::Environment) != 0;
                        const bool bIsEnv = (entryB.layer & CollisionLayer::Environment) != 0;

                        if (aIsEnv != bIsEnv)
                        {
                            Entity dynamicEntity = aIsEnv ? entityB : entityA;
                            Vector3 normal = aIsEnv ? (result.normal * -1.0f) : result.normal;
                            float depth = result.penetration;

                            auto* tf = registry->GetComponent<Transform3DComponent>(dynamicEntity);
                            auto* grav = registry->GetComponent<GravityComponent>(dynamicEntity);
                            const float maxSlopeCos = grav ? grav->maxSlopeCos : 0.7071f;

                            if (tf)
                            {
                                bool moved = false;

                                if (normal.y >= maxSlopeCos)
                                {
                                    // 【床・坂】penetration == 0 でも接地として扱う
                                    if (depth > 0.0f)
                                    {
                                        tf->position.y += depth / normal.y;
                                        moved = true;
                                    }
                                    if (grav)
                                    {
                                        grav->isGrounded = true;
                                        grav->groundNormal = normal;
                                        if (grav->velocityY < 0.0f) grav->velocityY = 0.0f;
                                    }
                                }
                                else if (normal.y > -maxSlopeCos)
                                {
                                    // 【壁・登れない急坂】水平方向にめり込みを完全に解消する距離で押し戻す
                                    if (depth > 0.0f)
                                    {
                                        Vector3 horizNormal = { normal.x, 0.0f, normal.z };
                                        float len = std::sqrt(horizNormal.x * horizNormal.x + horizNormal.z * horizNormal.z);
                                        if (len > 1e-4f)
                                        {
                                            float pushDist = depth / len;
                                            horizNormal.x /= len;
                                            horizNormal.z /= len;
                                            tf->position += horizNormal * pushDist;
                                            moved = true;
                                        }
                                    }
                                }
                                else
                                {
                                    // 【天井】押し戻して上昇速度を止める
                                    if (depth > 0.0f)
                                    {
                                        tf->position += normal * depth;
                                        moved = true;
                                    }
                                    if (grav && grav->velocityY > 0.0f)
                                    {
                                        grav->velocityY = 0.0f;
                                    }
                                }

                                // 押し戻した直後に該当エンティティの全コライダーを更新する
                                if (moved)
                                {
                                    UpdateSingleWorldShape(registry, dynamicEntity);
                                }
                            }
                        }
                    }

                    // イベント登録（同一フレーム・同一Entity対・同一isTrigger種別は1回のみ通知）
                    CollisionKey key = MakeKey(entityA, entityB, isTrigger);
                    if (currCollisions_.insert(key).second)
                    {
                        if (prevCollisions_.find(key) == prevCollisions_.end())
                        {
                            EmitEvent(key.entityA, key.entityB, CollisionEventType::Enter, key.isTrigger);
                        }
                        else
                        {
                            EmitEvent(key.entityA, key.entityB, CollisionEventType::Stay, key.isTrigger);
                        }
                    }
                }
            }
        }
    }

    // 崖外に出たなど床と当たらなかったエンティティは、吸着オフセットを巻き戻す
    for (const auto& [entity, stickOffset] : stickOffsets)
    {
        auto* grav = registry->GetComponent<GravityComponent>(entity);
        auto* tf = registry->GetComponent<Transform3DComponent>(entity);
        if (grav && tf && !grav->isGrounded)
        {
            tf->position.y -= stickOffset;
            UpdateSingleWorldShape(registry, entity);
        }
    }

    // Exit イベント発行と履歴スワップ・コールバック通知
    for (const auto& key : prevCollisions_)
    {
        if (currCollisions_.find(key) == currCollisions_.end())
        {
            EmitEvent(key.entityA, key.entityB, CollisionEventType::Exit, key.isTrigger);
        }
    }
    prevCollisions_.swap(currCollisions_);

    if (onCollisionCallback_)
    {
        for (const auto& ev : events_) onCollisionCallback_(ev);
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
    if (!colliderArray) return hits;

    const auto& entities = colliderArray->GetEntities();
    const auto& colliders = colliderArray->GetData();

    for (size_t i = 0; i < entities.size(); ++i)
    {
        // プレハブ（雛形）はスキップ
        Entity target = entities[i];
        if (target == ignoreEntity) continue;
        if (registry->HasComponent<PrefabRenderComponent>(target)) continue;

        // コライダーが空の場合はスキップ
        for (const auto& entry : colliders[i].colliders)
        {
            if (!entry.isEnabled) continue;
            if ((entry.layer & layerMask) == 0) continue;

            // ワールド形状同士の衝突判定
            CollisionResult result = std::visit([](const auto& shapeA, const auto& shapeB) -> CollisionResult
                {
                    return DispatchCollision(shapeA, shapeB);
                },
                worldShape,
                entry.worldShape
            );

            // 衝突していればヒットリストに追加し、同じエンティティを重複登録しない
            if (result.isHit)
            {
                hits.push_back(target);
                break; // 同じエンティティを重複登録しない
            }
        }
    }

    return hits;
}

/// @brief 全コライダーの worldShape を Transform3DComponent から更新する
/// @param registry 
void Detail::CollisionSystem::UpdateWorldShapes(RegistryECS* registry)
{
    auto* colliderArray = registry->GetComponentArray<ColliderComponent>();
    if (!colliderArray) return;

    const auto& entities = colliderArray->GetEntities();
    auto& colliders = colliderArray->GetData();

    // 各エンティティのコライダーを更新
    for (size_t i = 0; i < entities.size(); ++i)
    {
        // プレハブ（雛形）はスキップ
        Entity entity = entities[i];
        if (registry->HasComponent<PrefabRenderComponent>(entity)) continue;

        // コライダーが空の場合はスキップ
        auto& entries = colliders[i].colliders;
        if (entries.empty()) continue;

        // 自身からルートまでの Transform3DComponent チェーンを収集
        auto chain = CollectTransformChain(registry, entity);
        if (chain.empty()) continue;

        // 各コライダーのワールド形状を更新
        for (auto& entry : entries)
        {
            if (!entry.isEnabled) continue;
            entry.worldShape = TransformToWorldHierarchy(entry.localShape, chain, entry.offset);
        }
    }
}

/// @brief 衝突判定を行い、イベントを発行する
/// @param a 
/// @param b 
/// @param isTrigger 
/// @return 
Detail::CollisionSystem::CollisionKey Detail::CollisionSystem::MakeKey(Entity a, Entity b, bool isTrigger)
{
    // a < b の場合はそのまま返す
    if (a < b) return CollisionKey{ a, b, isTrigger };

    // a > b の場合は順序を入れ替えて正規化する
    return CollisionKey{ b, a, isTrigger };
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

/// @brief 重力を適用する（接地判定も行う）
/// @param registry 
/// @param deltaTime 
/// @param outStickOffsets 
void Detail::CollisionSystem::ApplyGravity(RegistryECS* registry, float deltaTime, std::unordered_map<Entity, float>& outStickOffsets)
{
    outStickOffsets.clear();

    // ヒットストップ中（dt == 0）は落下も isGrounded のリセットも行わず現状維持する
    if (deltaTime <= 0.0f) return;

    auto* gravArray = registry->GetComponentArray<GravityComponent>();
    if (!gravArray) return;

    const auto& entities = gravArray->GetEntities();
    auto& gravities = gravArray->GetData();

    // 重力を適用する
    for (size_t i = 0; i < entities.size(); ++i)
    {
        // プレハブ（雛形）はスキップ
        Entity entity = entities[i];
        if (registry->HasComponent<PrefabRenderComponent>(entity)) continue;

        // GravityComponent が存在するか確認
        GravityComponent& grav = gravities[i];
        auto* tf = registry->GetComponent<Transform3DComponent>(entity);
        if (!tf) continue;

        // 接地状態をリセットし、接地法線を上方向に初期化
        const bool wasGrounded = grav.isGrounded;
        grav.isGrounded = false;
        grav.groundNormal = { 0.0f, 1.0f, 0.0f };

        // 重力を使用しない場合はスキップ
        if (!grav.useGravity) continue;

        // 重力加速度の適用と最大落下速度クランプ
        grav.velocityY += grav.gravity * deltaTime;
        const float maxFall = -std::fabs(grav.maxFallSpeed);
        if (grav.velocityY < maxFall)
        {
            grav.velocityY = maxFall;
        }

        // 接地中かつ上昇していない時だけ、下り坂吸着・接地安定用のオフセットを加える
        float stickOffset = 0.0f;
        if (wasGrounded && grav.velocityY <= 0.0f)
        {
            stickOffset = -std::fabs(grav.groundStickSpeed) * deltaTime;
            outStickOffsets[entity] = stickOffset;
        }

        // Transform3DComponent の Y 座標に重力を適用（接地安定用オフセットも加える）
        tf->position.y += grav.velocityY * deltaTime + stickOffset;
    }
}

/// @brief 指定したエンティティのワールド形状を Transform3DComponent から更新する
/// @param registry 
/// @param entity 
void Detail::CollisionSystem::UpdateSingleWorldShape(RegistryECS* registry, Entity entity)
{
    // ColliderComponent が存在するか確認
    auto* col = registry->GetComponent<ColliderComponent>(entity);
    if (!col || col->colliders.empty()) return;

    // 自身からルートまでの Transform3DComponent チェーンを収集
    auto chain = CollectTransformChain(registry, entity);
    if (chain.empty()) return;

    // 各コライダーのワールド形状を更新
    for (auto& entry : col->colliders)
    {
        if (!entry.isEnabled) continue;
        entry.worldShape = TransformToWorldHierarchy(entry.localShape, chain, entry.offset);
    }
}
