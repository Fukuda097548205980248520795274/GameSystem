#pragma once
#include <algorithm>
#include <cmath>

#include "Vector/Vector3/Vector3.hpp"

/// @brief シェイクの波形タイプ
enum class ShakeWaveType
{
    SmoothNoise, // 滑らかなランダム揺れ（爆発・地震・手ブレ向け）
    Random,      // 従来のカクカクしたランダム揺れ（激しい衝撃向け）
    Sine,        // 規則的なサイン波（振動・揺さぶり向け）
};

struct ShakeComponent
{
    /// @brief コンストラクタ
    ShakeComponent();

    /// @brief コピー代入演算子（再生状態は上書きせず設定パラメータのみコピー）
    /// @param other 
    /// @return 
    ShakeComponent& operator=(const ShakeComponent& other);

    /// @brief 振動を開始する
    void Shake();

    /// @brief 振動を即座に停止する
    void Stop();

    /// @brief 振動中かどうか
    bool IsShaking() const { return duration > 0.0f && elapsedTime < duration; }

    /// @brief 現在の経過時間からオフセットを計算してキャッシュする
    void UpdateOffset();

    /// @brief 振動オフセットを取得する
    /// @return 
    Vector3 GetShakeOffset() const { return currentOffset; }

    /// @brief 正規化時間 t (0.0 ~ 1.0) に対する強さ倍率 (0.0 ~ 1.0) を計算する
    /// @param t 
    /// @return 
    float EvaluateEnvelope(float t) const;


private:

    /// @brief 整数座標から [-1.0, 1.0] の擬似乱数を返すハッシュ
    /// @param n 
    /// @return 
    static float Hash1D(int n);

    /// @brief Hermite補間による滑らかな1Dノイズ [-1.0, 1.0]
    /// @param x 
    /// @return 
    static float SmoothNoise1D(float x);


public:

    // 振動の最大強さ
    float intensity;

    // 振動の持続時間（秒）
    float duration;

    // 経過時間（秒）
    float elapsedTime;

    // 波形タイプ（滑らかさの切り替え）
    ShakeWaveType waveType;

    // 振動数（Hz：値が小さいほどゆっくり滑らか、大きいほど細かく激しい）
    float frequency;

    // 徐々に強くなる区間の割合（0.0 ~ 1.0）
    float fadeInRatio;

    // 徐々に弱くなる区間の割合（0.0 ~ 1.0）
    float fadeOutRatio;

    // フェードのカーブ指数（1.0=直線、2.0=滑らかな二次曲線、0.5=急激に立ち上がり緩やかに変化）
    float curvePower;

    // 各軸の揺れ倍率（2D画面揺れやカメラのZ揺れ抑制用）
    Vector3 axisScale;

    // ノイズ位相シード（内部状態）
    float seed;

    // 現フレームの計算済みオフセット（内部状態）
    Vector3 currentOffset;
};
