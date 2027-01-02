#pragma once
#include "Vector/Vector3/Vector3.hpp"
#include <variant>

/// @brief 衝突判定結果
struct CollisionResult
{
    // 衝突しているか
    bool isHit = false;

    // 押し戻し法線（obb2 から obb1 へ向かう単位ベクトル）
    Vector3 normal = { 0.0f, 0.0f, 0.0f };

    // めり込み深さ
    float penetration = 0.0f;
};

/// @brief 球
struct SphereShape
{
    /// @brief 中心点
    Vector3 center;

    /// @brief 半径
    float radius;
};

/// @brief AABB
struct AABBShape
{
    /// @brief 中心地
    Vector3 center;

    /// @brief 半径
    Vector3 radius;
};

/// @brief OBB
struct OBBShape
{
    /// @brief 中心点
    Vector3 center = { 0.0f, 0.0f, 0.0f };

    /// @brief 回転軸
    Vector3 oriented[3] = {
        { 1.0f, 0.0f, 0.0f },
        { 0.0f, 1.0f, 0.0f },
        { 0.0f, 0.0f, 1.0f }
    };

    /// @brief 半径
    Vector3 radius = { 0.5f, 0.5f, 0.5f };
};

/// @brief 平面
struct PlaneShape
{
    /// @brief 法線
    Vector3 normal;

    /// @brief 距離
    float distance;
};

/// @brief 直線
struct LineShape
{
    /// @brief 始点
    Vector3 start;

    /// @brief 終点（差分ベクトル）
    Vector3 diff;
};

/// @brief 半直線
struct RayShape
{
    /// @brief 始点
    Vector3 start;

    /// @brief 終点（差分ベクトル）
    Vector3 diff;
};

/// @brief 線分
struct SegmentShape
{
    /// @brief 始点
    Vector3 start;

    /// @brief 終点（差分ベクトル）
    Vector3 diff;
};

/// @brief カプセル
struct CapsuleShape
{
    /// @brief 始点
    Vector3 start;

    /// @brief 終点（差分ベクトル）
    Vector3 diff;

    /// @brief 半径
    float radius;
};

// @brief 衝突判定用の形状
using ColliderShape = std::variant<SphereShape, AABBShape, OBBShape, PlaneShape, LineShape, RayShape, SegmentShape, CapsuleShape>;
