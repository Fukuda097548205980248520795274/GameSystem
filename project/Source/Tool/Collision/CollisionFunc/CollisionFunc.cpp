#include "CollisionFunc.hpp"

#include <cmath>
#include <algorithm>
#include <limits>

namespace
{
    // 微小値
    constexpr float kEpsilon = 1e-6f;

    /// @brief ワールド座標の点をOBBのローカル空間へ変換（逆行列不要）
    /// @param point 
    /// @param obb 
    /// @return 
    inline Vector3 WorldPointToOBBLocal(const Vector3& point, const OBBShape& obb)
    {
        Vector3 d = point - obb.center;
        return { Dot(d, obb.oriented[0]), Dot(d, obb.oriented[1]), Dot(d, obb.oriented[2]) };
    }

    /// @brief ワールド空間の方向ベクトルをOBBのローカル空間へ変換（平行移動なし）
    /// @param vec 
    /// @param obb 
    /// @return 
    inline Vector3 WorldVectorToOBBLocal(const Vector3& vec, const OBBShape& obb)
    {
        return { Dot(vec, obb.oriented[0]), Dot(vec, obb.oriented[1]), Dot(vec, obb.oriented[2]) };
    }

    /// @brief AABBと直線/半直線/線分の共通スラブ判定（ゼロ除算対策済み）
    /// @param aabb 
    /// @param start 
    /// @param diff 
    /// @param tMinLimit 
    /// @param tMaxLimit 
    /// @return 
    bool IntersectAABBSlab(const AABBShape& aabb, const Vector3& start, const Vector3& diff, float tMinLimit, float tMaxLimit)
    {
        // AABBの最小・最大座標を計算
        const float minBound[3] = { aabb.center.x - aabb.radius.x, aabb.center.y - aabb.radius.y, aabb.center.z - aabb.radius.z };
        const float maxBound[3] = { aabb.center.x + aabb.radius.x, aabb.center.y + aabb.radius.y, aabb.center.z + aabb.radius.z };
        const float s[3] = { start.x, start.y, start.z };
        const float d[3] = { diff.x, diff.y, diff.z };

        // tMinとtMaxの初期値を設定
        float tMin = tMinLimit;
        float tMax = tMaxLimit;

        // 各軸ごとにスラブ判定
        for (int i = 0; i < 3; ++i)
        {
            // 軸に平行な場合、始点がスラブ外なら交差しない
            if (std::fabs(d[i]) < kEpsilon)
            {
                // 軸に平行な場合、始点がスラブ外なら交差しない
                if (s[i] < minBound[i] || s[i] > maxBound[i])
                    return false;
            }
            else
            {
                // 軸に平行でない場合、スラブの交点を計算
                float invD = 1.0f / d[i];
                float t1 = (minBound[i] - s[i]) * invD;
                float t2 = (maxBound[i] - s[i]) * invD;

                if (t1 > t2) std::swap(t1, t2);
                tMin = (std::max)(tMin, t1);
                tMax = (std::min)(tMax, t2);

                if (tMin > tMax)
                    return false;
            }
        }

        return true;
    }
}

/// @brief 衝突判定
/// @param s1 球1
/// @param s2 球2
/// @return 
CollisionResult CollisionCheckFunc(const SphereShape& s1, const SphereShape& s2)
{
    CollisionResult result;
    float radiusSum = s1.radius + s2.radius;
    result.isHit = (s2.center - s1.center).LengthSq() <= (radiusSum * radiusSum);
    return result;
}

/// @brief 衝突判定
/// @param aabb1 AABB1
/// @param aabb2 AABB2
/// @return 
CollisionResult CollisionCheckFunc(const AABBShape& aabb1, const AABBShape& aabb2)
{
    CollisionResult result;
    result.isHit =
        (std::fabs(aabb1.center.x - aabb2.center.x) <= aabb1.radius.x + aabb2.radius.x) &&
        (std::fabs(aabb1.center.y - aabb2.center.y) <= aabb1.radius.y + aabb2.radius.y) &&
        (std::fabs(aabb1.center.z - aabb2.center.z) <= aabb1.radius.z + aabb2.radius.z);
    return result;
}

/// @brief 衝突判定
/// @param obb1 OBB1
/// @param obb2 OBB2
/// @return 
CollisionResult CollisionCheckFunc(const OBBShape& obb1, const OBBShape& obb2)
{
    CollisionResult result;

    const float e1[3] = { obb1.radius.x, obb1.radius.y, obb1.radius.z };
    const float e2[3] = { obb2.radius.x, obb2.radius.y, obb2.radius.z };

    // 相対回転行列 R[i][j] = obb1.oriented[i]・obb2.oriented[j]
    float R[3][3];
    float AbsR[3][3];
    for (int i = 0; i < 3; ++i)
    {
        for (int j = 0; j < 3; ++j)
        {
            R[i][j] = Dot(obb1.oriented[i], obb2.oriented[j]);
            // 平行軸による数値誤差・ゼロベクトル問題を回避するイプシロン加算
            AbsR[i][j] = std::fabs(R[i][j]) + kEpsilon;
        }
    }

    // obb1 のローカル空間での中心間ベクトル t
    Vector3 diff = obb2.center - obb1.center;
    const float t[3] = {
        Dot(diff, obb1.oriented[0]),
        Dot(diff, obb1.oriented[1]),
        Dot(diff, obb1.oriented[2])
    };

    float ra, rb;

    // OBB1 の各軸 (A0, A1, A2)
    for (int i = 0; i < 3; ++i)
    {
        ra = e1[i];
        rb = e2[0] * AbsR[i][0] + e2[1] * AbsR[i][1] + e2[2] * AbsR[i][2];
        if (std::fabs(t[i]) > ra + rb) return result;
    }

    // OBB2 の各軸 (B0, B1, B2)
    for (int i = 0; i < 3; ++i)
    {
        ra = e1[0] * AbsR[0][i] + e1[1] * AbsR[1][i] + e1[2] * AbsR[2][i];
        rb = e2[i];
        if (std::fabs(t[0] * R[0][i] + t[1] * R[1][i] + t[2] * R[2][i]) > ra + rb) return result;
    }


    // 外積軸 (A0 x B0, B1, B2)
    ra = e1[1] * AbsR[2][0] + e1[2] * AbsR[1][0];
    rb = e2[1] * AbsR[0][2] + e2[2] * AbsR[0][1];
    if (std::fabs(t[2] * R[1][0] - t[1] * R[2][0]) > ra + rb) return result;

    ra = e1[1] * AbsR[2][1] + e1[2] * AbsR[1][1];
    rb = e2[0] * AbsR[0][2] + e2[2] * AbsR[0][0];
    if (std::fabs(t[2] * R[1][1] - t[1] * R[2][1]) > ra + rb) return result;

    ra = e1[1] * AbsR[2][2] + e1[2] * AbsR[1][2];
    rb = e2[0] * AbsR[0][1] + e2[1] * AbsR[0][0];
    if (std::fabs(t[2] * R[1][2] - t[1] * R[2][2]) > ra + rb) return result;


    // 外積軸 (A1 x B0, B1, B2)
    ra = e1[0] * AbsR[2][0] + e1[2] * AbsR[0][0];
    rb = e2[1] * AbsR[1][2] + e2[2] * AbsR[1][1];
    if (std::fabs(t[0] * R[2][0] - t[2] * R[0][0]) > ra + rb) return result;

    ra = e1[0] * AbsR[2][1] + e1[2] * AbsR[0][1];
    rb = e2[0] * AbsR[1][2] + e2[2] * AbsR[1][0];
    if (std::fabs(t[0] * R[2][1] - t[2] * R[0][1]) > ra + rb) return result;

    ra = e1[0] * AbsR[2][2] + e1[2] * AbsR[0][2];
    rb = e2[0] * AbsR[1][1] + e2[1] * AbsR[1][0];
    if (std::fabs(t[0] * R[2][2] - t[2] * R[0][2]) > ra + rb) return result;


    // 外積軸 (A2 x B0, B1, B2)
    ra = e1[0] * AbsR[1][0] + e1[1] * AbsR[0][0];
    rb = e2[1] * AbsR[2][2] + e2[2] * AbsR[2][1];
    if (std::fabs(t[1] * R[0][0] - t[0] * R[1][0]) > ra + rb) return result;

    ra = e1[0] * AbsR[1][1] + e1[1] * AbsR[0][1];
    rb = e2[0] * AbsR[2][2] + e2[2] * AbsR[2][0];
    if (std::fabs(t[1] * R[0][1] - t[0] * R[1][1]) > ra + rb) return result;

    ra = e1[0] * AbsR[1][2] + e1[1] * AbsR[0][2];
    rb = e2[0] * AbsR[2][1] + e2[1] * AbsR[2][0];
    if (std::fabs(t[1] * R[0][2] - t[0] * R[1][2]) > ra + rb) return result;

    result.isHit = true;

    return result;
}

/// @brief 衝突判定
/// @param sphere 球
/// @param aabb AABB
/// @return 
CollisionResult CollisionCheckFunc(const SphereShape& sphere, const AABBShape& aabb)
{
    CollisionResult result;

    // 球の中心点をAABBの範囲内にクランプして、最も近い点を求める
    Vector3 closestPoint = {
        std::clamp(sphere.center.x, aabb.center.x - aabb.radius.x, aabb.center.x + aabb.radius.x),
        std::clamp(sphere.center.y, aabb.center.y - aabb.radius.y, aabb.center.y + aabb.radius.y),
        std::clamp(sphere.center.z, aabb.center.z - aabb.radius.z, aabb.center.z + aabb.radius.z)
    };

    result.isHit = (sphere.center - closestPoint).LengthSq() <= (sphere.radius * sphere.radius);
    return result;
}

/// @brief 衝突判定
/// @param sphere 球
/// @param obb OBB
/// @return 
CollisionResult CollisionCheckFunc(const SphereShape& sphere, const OBBShape& obb)
{
    AABBShape aabbOBBLocal = { Vector3(0.0f, 0.0f, 0.0f), obb.radius };
    SphereShape sphereOBBLocal = { WorldPointToOBBLocal(sphere.center, obb), sphere.radius };
    return CollisionCheckFunc(sphereOBBLocal, aabbOBBLocal);
}

/// @brief 衝突判定
/// @param capsule カプセル
/// @param sphere 球
/// @return 
CollisionResult CollisionCheckFunc(const CapsuleShape& capsule, const SphereShape& sphere)
{
    float diffLenSq = capsule.diff.LengthSq();
    Vector3 closestPoint = capsule.start;

    // カプセルの線分上の最近接点を求める
    if (diffLenSq > kEpsilon)
    {
        float t = Dot(sphere.center - capsule.start, capsule.diff) / diffLenSq;
        t = std::clamp(t, 0.0f, 1.0f);
        closestPoint = capsule.start + capsule.diff * t;
    }

    SphereShape sphereCapsule = { closestPoint, capsule.radius };
    return CollisionCheckFunc(sphereCapsule, sphere);
}

/// @brief 衝突判定
/// @param capsule カプセル
/// @param aabb AABB
/// @return 
CollisionResult CollisionCheckFunc(const CapsuleShape& capsule, const AABBShape& aabb)
{
    CollisionResult result;

    const Vector3 min = aabb.center - aabb.radius;
    const Vector3 max = aabb.center + aabb.radius;

    // AABBの範囲内にクランプして、最も近い点を求める関数
    auto GetClosestPointDistanceSq = [&min, &max](const Vector3& p) -> float
        {
            float dx = std::clamp(p.x, min.x, max.x) - p.x;
            float dy = std::clamp(p.y, min.y, max.y) - p.y;
            float dz = std::clamp(p.z, min.z, max.z) - p.z;
            return dx * dx + dy * dy + dz * dz;
        };

    // 三分探索（線分と凸形状の距離関数は単峰性のため有効）
    float low = 0.0f;
    float high = 1.0f;
    constexpr int kNumSamples = 15;

    for (int i = 0; i < kNumSamples; ++i)
    {
        float third = (high - low) * (1.0f / 3.0f);
        float m1 = low + third;
        float m2 = high - third;

        // AABBに最も近い点を求める距離の二乗を比較して、探索範囲を絞る
        if (GetClosestPointDistanceSq(capsule.start + capsule.diff * m1) < GetClosestPointDistanceSq(capsule.start + capsule.diff * m2))
        {
            high = m2;
        }
        else
        {
            low = m1;
        }
    }

    float t = (low + high) * 0.5f;
    float minDistSq = GetClosestPointDistanceSq(capsule.start + capsule.diff * t);
    result.isHit = minDistSq <= (capsule.radius * capsule.radius);

    return result;
}

/// @brief 衝突判定
/// @param capsule カプセル
/// @param obb OBB
/// @return 
CollisionResult CollisionCheckFunc(const CapsuleShape& capsule, const OBBShape& obb)
{
    AABBShape aabbOBBLocal = { Vector3(0.0f, 0.0f, 0.0f), obb.radius };
    CapsuleShape capsuleOBBLocal = { WorldPointToOBBLocal(capsule.start, obb),WorldVectorToOBBLocal(capsule.diff, obb),capsule.radius };
    return CollisionCheckFunc(capsuleOBBLocal, aabbOBBLocal);
}

/// @brief 衝突判定
/// @param aabb AABB
/// @param obb OBB
/// @return 
CollisionResult CollisionCheckFunc(const AABBShape& aabb, const OBBShape& obb)
{
    OBBShape aabbAsOBB;
    aabbAsOBB.center = aabb.center;
    aabbAsOBB.radius = aabb.radius;
    aabbAsOBB.oriented[0] = Vector3(1.0f, 0.0f, 0.0f);
    aabbAsOBB.oriented[1] = Vector3(0.0f, 1.0f, 0.0f);
    aabbAsOBB.oriented[2] = Vector3(0.0f, 0.0f, 1.0f);

    return CollisionCheckFunc(aabbAsOBB, obb);
}

/// @brief 衝突判定
/// @param plane 平面
/// @param sphere 球
/// @return 
CollisionResult CollisionCheckFunc(const PlaneShape& plane, const SphereShape& sphere)
{
    CollisionResult result;
    float distance = Dot(sphere.center, plane.normal) - plane.distance;
    result.isHit = std::fabs(distance) <= sphere.radius;
    return result;
}

/// @brief 衝突判定
/// @param plane 平面
/// @param line 直線
/// @return 
CollisionResult CollisionCheckFunc(const PlaneShape& plane, const LineShape& line)
{
    CollisionResult result;
    float NdotD = Dot(plane.normal, line.diff);

    // 直線が平行な場合、始点が平面上にあるかどうかで判定
    if (std::fabs(NdotD) < kEpsilon)
    {
        result.isHit = std::fabs(Dot(plane.normal, line.start) - plane.distance) < kEpsilon;
        return result;
    }

    result.isHit = true;
    return result;

}

/// @brief 衝突判定
/// @param plane 平面
/// @param ray 半直線
/// @return 
CollisionResult CollisionCheckFunc(const PlaneShape& plane, const RayShape& ray)
{
    CollisionResult result;
    float NdotD = Dot(plane.normal, ray.diff);

    // 半直線が平行な場合、始点が平面上にあるかどうかで判定
    if (std::fabs(NdotD) < kEpsilon)
    {
        result.isHit = std::fabs(Dot(plane.normal, ray.start) - plane.distance) < kEpsilon;
        return result;
    }

    float t = (plane.distance - Dot(plane.normal, ray.start)) / NdotD;
    result.isHit = (t >= 0.0f);
    return result;
}

/// @brief 衝突判定
/// @param plane 平面
/// @param segment 線分
/// @return 
CollisionResult CollisionCheckFunc(const PlaneShape& plane, const SegmentShape& segment)
{
    CollisionResult result;
    float NdotD = Dot(plane.normal, segment.diff);

    // 線分が平行な場合、始点が平面上にあるかどうかで判定
    if (std::fabs(NdotD) < kEpsilon)
    {
        result.isHit = std::fabs(Dot(plane.normal, segment.start) - plane.distance) < kEpsilon;
        return result;
    }

    float t = (plane.distance - Dot(plane.normal, segment.start)) / NdotD;
    result.isHit = (t >= 0.0f && t <= 1.0f);
    return result;
}

/// @brief 衝突判定
/// @param aabb AABB
/// @param line 直線
/// @return 
CollisionResult CollisionCheckFunc(const AABBShape& aabb, const LineShape& line)
{
    CollisionResult result;
    constexpr float kInf = std::numeric_limits<float>::infinity();
    result.isHit = IntersectAABBSlab(aabb, line.start, line.diff, -kInf, kInf);
    return result;
}

/// @brief 衝突判定
/// @param aabb AABB
/// @param ray 半直線
/// @return 
CollisionResult CollisionCheckFunc(const AABBShape& aabb, const RayShape& ray)
{
    CollisionResult result;
    constexpr float kInf = std::numeric_limits<float>::infinity();
    result.isHit = IntersectAABBSlab(aabb, ray.start, ray.diff, 0.0f, kInf);
    return result;
}

/// @brief 衝突判定
/// @param aabb AABB
/// @param segment 線分
/// @return 
CollisionResult CollisionCheckFunc(const AABBShape& aabb, const SegmentShape& segment)
{
    CollisionResult result;
    result.isHit = IntersectAABBSlab(aabb, segment.start, segment.diff, 0.0f, 1.0f);
    return result;
}

/// @brief 衝突判定
/// @param obb OBB
/// @param line 直線
/// @return 
CollisionResult CollisionCheckFunc(const OBBShape& obb, const LineShape& line)
{
    AABBShape localAABB = { Vector3(0.0f, 0.0f, 0.0f), obb.radius };
    LineShape localLine = { WorldPointToOBBLocal(line.start, obb), WorldVectorToOBBLocal(line.diff, obb) };
    return CollisionCheckFunc(localAABB, localLine);
}

/// @brief 衝突判定
/// @param obb OBB
/// @param ray 半直線
/// @return 
CollisionResult CollisionCheckFunc(const OBBShape& obb, const RayShape& ray)
{
    AABBShape localAABB = { Vector3(0.0f, 0.0f, 0.0f), obb.radius };
    RayShape localRay = { WorldPointToOBBLocal(ray.start, obb), WorldVectorToOBBLocal(ray.diff, obb) };
    return CollisionCheckFunc(localAABB, localRay);
}

/// @brief 衝突判定
/// @param obb OBB
/// @param segment 線分
/// @return 
CollisionResult CollisionCheckFunc(const OBBShape& obb, const SegmentShape& segment)
{
    AABBShape localAABB = { Vector3(0.0f, 0.0f, 0.0f), obb.radius };
    SegmentShape localSegment = { WorldPointToOBBLocal(segment.start, obb), WorldVectorToOBBLocal(segment.diff, obb) };
    return CollisionCheckFunc(localAABB, localSegment);
}

/// @brief 線分とOBBの交差判定を行う
/// @param segment 
/// @param obb 
/// @return 
float IntersectSegmentOBB(const SegmentShape& segment, const OBBShape& obb)
{
    float tMin = 0.0f;
    float tMax = 1.0f;

    Vector3 p = segment.start - obb.center;
    const float kRadius[3] = { obb.radius.x, obb.radius.y, obb.radius.z };

    // 各軸ごとにスラブ判定
    for (int i = 0; i < 3; ++i)
    {
        const Vector3& axis = obb.oriented[i];
        float e = kRadius[i];

        float f = Dot(p, axis);
        float g = Dot(segment.diff, axis);

        // 軸に平行な場合、始点がスラブ外なら交差しない
        if (std::fabs(g) > kEpsilon)
        {
            float invG = 1.0f / g;
            float t1 = (-e - f) * invG;
            float t2 = (e - f) * invG;

            if (t1 > t2) std::swap(t1, t2);
            if (t1 > tMin) tMin = t1;
            if (t2 < tMax) tMax = t2;

            if (tMin > tMax) return -1.0f;
        }
        else
        {
            if (-e - f > 0.0f || e - f < 0.0f) return -1.0f;
        }
    }

    return tMin;
}
