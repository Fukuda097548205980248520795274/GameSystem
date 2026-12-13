#pragma once
#include "Vector/Vector3/Vector3.hpp"

// @brief グレースケールエフェクト用のデータ構造
struct GrayscaleData
{
    // RGBチャンネルの重み
    Vector3 colorWeight = Vector3(0.2125f, 0.7154f, 0.0721f);

    // エフェクトのブレンド強度
    float intensity = 1.0f;

    // ティントカラー
    Vector3 tint = Vector3(1.0f, 1.0f, 1.0f);

    // コントラスト
    float contrast = 1.0f;

    // 明るさ
    float brightness = 0.0f;

    float padding[3]; // 16バイトアラインメントのためのパディング
};
