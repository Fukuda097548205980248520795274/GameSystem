#pragma once
#include "../CollisionShape/CollisionShape.hpp"

/// @brief 衝突判定
/// @param s1 球1
/// @param s2 球2
/// @return 
CollisionResult CollisionCheckFunc(const SphereShape& s1, const SphereShape& s2);

/// @brief 衝突判定
/// @param aabb1 AABB1
/// @param aabb2 AABB2
/// @return 
CollisionResult CollisionCheckFunc(const AABBShape& aabb1, const AABBShape& aabb2);

/// @brief 衝突判定
/// @param obb1 OBB1
/// @param obb2 OBB2
/// @return 
CollisionResult CollisionCheckFunc(const OBBShape& obb1, const OBBShape& obb2);

/// @brief 衝突判定
/// @param sphere 球
/// @param aabb AABB
/// @return 
CollisionResult CollisionCheckFunc(const SphereShape& sphere, const AABBShape& aabb);

/// @brief 衝突判定
/// @param sphere 球
/// @param obb OBB
/// @return 
CollisionResult CollisionCheckFunc(const SphereShape& sphere, const OBBShape& obb);

/// @brief 衝突判定
/// @param capsule カプセル
/// @param sphere 球
/// @return 
CollisionResult CollisionCheckFunc(const CapsuleShape& capsule, const SphereShape& sphere);

/// @brief 衝突判定
/// @param capsule カプセル
/// @param aabb AABB
/// @return 
CollisionResult CollisionCheckFunc(const CapsuleShape& capsule, const AABBShape& aabb);

/// @brief 衝突判定
/// @param capsule カプセル
/// @param obb OBB
/// @return 
CollisionResult CollisionCheckFunc(const CapsuleShape& capsule, const OBBShape& obb);

/// @brief 衝突判定
/// @param aabb AABB
/// @param obb OBB
/// @return 
CollisionResult CollisionCheckFunc(const AABBShape& aabb, const OBBShape& obb);

/// @brief 衝突判定
/// @param plane 平面
/// @param sphere 球
/// @return 
CollisionResult CollisionCheckFunc(const PlaneShape& plane, const SphereShape& sphere);

/// @brief 衝突判定
/// @param plane 平面
/// @param line 直線
/// @return 
CollisionResult CollisionCheckFunc(const PlaneShape& plane, const LineShape& line);

/// @brief 衝突判定
/// @param plane 平面
/// @param ray 半直線
/// @return 
CollisionResult CollisionCheckFunc(const PlaneShape& plane, const RayShape& ray);

/// @brief 衝突判定
/// @param plane 平面
/// @param segment 線分
/// @return 
CollisionResult CollisionCheckFunc(const PlaneShape& plane, const SegmentShape& segment);

/// @brief 衝突判定
/// @param aabb AABB
/// @param line 直線
/// @return 
CollisionResult CollisionCheckFunc(const AABBShape& aabb, const LineShape& line);

/// @brief 衝突判定
/// @param aabb AABB
/// @param ray 半直線
/// @return 
CollisionResult CollisionCheckFunc(const AABBShape& aabb, const RayShape& ray);

/// @brief 衝突判定
/// @param aabb AABB
/// @param segment 線分
/// @return 
CollisionResult CollisionCheckFunc(const AABBShape& aabb, const SegmentShape& segment);

/// @brief 衝突判定
/// @param obb OBB
/// @param line 直線
/// @return 
CollisionResult CollisionCheckFunc(const OBBShape& obb, const LineShape& line);

/// @brief 衝突判定
/// @param obb OBB
/// @param ray 半直線
/// @return 
CollisionResult CollisionCheckFunc(const OBBShape& obb, const RayShape& ray);

/// @brief 衝突判定
/// @param obb OBB
/// @param segment 線分
/// @return 
CollisionResult CollisionCheckFunc(const OBBShape& obb, const SegmentShape& segment);

/// @brief 線分とOBBの交差判定を行う
/// @param segment 
/// @param obb 
/// @return 
float IntersectSegmentOBB(const SegmentShape& segment, const OBBShape& obb);

/// @brief 衝突判定をディスパッチする関数
/// @tparam ShapeA 
/// @tparam ShapeB 
/// @param a 
/// @param b 
/// @return 
template<typename ShapeA, typename ShapeB>
CollisionResult DispatchCollision(const ShapeA& a, const ShapeB& b)
{
    // まず、ShapeAとShapeBの型に基づいて適切な衝突判定関数を呼び出す
    if constexpr (requires { CollisionCheckFunc(a, b); })
    {
        return CollisionCheckFunc(a, b);
    }
    else if constexpr (requires { CollisionCheckFunc(b, a); })
    {
        // 逆の順序での衝突判定関数が存在する場合は、それを呼び出す
        return CollisionCheckFunc(b, a);
    }
    else
    {
        // 衝突判定関数が見つからない場合は、デフォルトの結果を返す
        return CollisionResult{ false };
    }
}
