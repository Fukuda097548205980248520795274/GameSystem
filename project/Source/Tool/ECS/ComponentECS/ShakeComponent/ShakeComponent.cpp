#include "ShakeComponent.hpp"

/// @brief コンストラクタ
ShakeComponent::ShakeComponent() :
    intensity(1.0f),
    duration(0.5f),
    elapsedTime(duration),
    waveType(ShakeWaveType::SmoothNoise),
    frequency(20.0f),
    fadeInRatio(0.0f),
    fadeOutRatio(1.0f),
    curvePower(2.0f),
    axisScale(1.0f, 1.0f, 0.0f),
    seed(0.0f),
    currentOffset(0.0f, 0.0f, 0.0f)
{
}

/// @brief コピー代入演算子（再生状態は上書きせず設定パラメータのみコピー）
/// @param other 
/// @return 
ShakeComponent& ShakeComponent::operator=(const ShakeComponent& other)
{
    // 自己代入チェック
    if (this == &other) return *this;

    intensity = other.intensity;
    duration = other.duration;
    waveType = other.waveType;
    frequency = other.frequency;
    fadeInRatio = other.fadeInRatio;
    fadeOutRatio = other.fadeOutRatio;
    curvePower = other.curvePower;
    axisScale = other.axisScale;
    return *this;
}

/// @brief 振動を開始する
void ShakeComponent::Shake()
{
    elapsedTime = 0.0f;

    // 再生ごとに軌道が変わるようランダムシードを更新
    seed = static_cast<float>(rand() % 10000) * 0.1f;
    UpdateOffset();
}

/// @brief 振動を即座に停止する
void ShakeComponent::Stop()
{
    elapsedTime = duration;
    currentOffset = Vector3(0.0f, 0.0f, 0.0f);
}

/// @brief 現在の経過時間からオフセットを計算してキャッシュする
void ShakeComponent::UpdateOffset()
{
    // 振動が終了している場合はオフセットをリセット
    if (!IsShaking())
    {
        currentOffset = Vector3(0.0f, 0.0f, 0.0f);
        return;
    }

    const float progress = std::clamp(elapsedTime / duration, 0.0f, 1.0f);
    const float envelope = EvaluateEnvelope(progress);
    const float currentIntensity = intensity * envelope;

    // 振動のサンプルを生成
    Vector3 sample(0.0f, 0.0f, 0.0f);
    const float phase = elapsedTime * frequency;

    // 振動の波形タイプに応じてサンプルを生成
    switch (waveType)
    {
        // 滑らかなランダム揺れ（爆発・地震・手ブレ向け）
    case ShakeWaveType::SmoothNoise:
        sample.x = SmoothNoise1D(phase + seed);
        sample.y = SmoothNoise1D(phase + seed + 31.7f);
        sample.z = SmoothNoise1D(phase + seed + 73.3f);
        break;

        // 従来のカクカクしたランダム揺れ（激しい衝撃向け）
    case ShakeWaveType::Random:
        sample.x = (static_cast<float>(rand() % 2001) / 1000.0f) - 1.0f;
        sample.y = (static_cast<float>(rand() % 2001) / 1000.0f) - 1.0f;
        sample.z = (static_cast<float>(rand() % 2001) / 1000.0f) - 1.0f;
        break;

        // 規則的なサイン波（振動・揺さぶり向け）
    case ShakeWaveType::Sine:
        // 軸ごとに位相を少しずらして自然な楕円・立体振動にする
        sample.x = std::sin(phase * 6.2831853f + seed);
        sample.y = std::sin(phase * 6.2831853f * 1.13f + seed + 1.5707963f);
        sample.z = std::sin(phase * 6.2831853f * 0.87f + seed + 3.1415926f);
        break;
    }

    currentOffset.x = sample.x * currentIntensity * axisScale.x;
    currentOffset.y = sample.y * currentIntensity * axisScale.y;
    currentOffset.z = sample.z * currentIntensity * axisScale.z;
}

/// @brief 正規化時間 t (0.0 ~ 1.0) に対する強さ倍率 (0.0 ~ 1.0) を計算する
/// @param t 
/// @return 
float ShakeComponent::EvaluateEnvelope(float t) const
{
    const float inRatio = std::clamp(fadeInRatio, 0.0f, 1.0f);
    const float outRatio = std::clamp(fadeOutRatio, 0.0f, 1.0f);
    const float power = std::max(0.1f, curvePower);

    float weight = 1.0f;

    // 徐々に強くなる（フェードイン）
    if (inRatio > 0.0f && t < inRatio)
    {
        float inT = std::clamp(t / inRatio, 0.0f, 1.0f);
        weight *= std::pow(inT, power);
    }

    // 徐々に弱くなる（フェードアウト）
    if (outRatio > 0.0f && t > (1.0f - outRatio))
    {
        float outT = std::clamp((1.0f - t) / outRatio, 0.0f, 1.0f);
        weight *= std::pow(outT, power);
    }

    return weight;
}


/// @brief 整数座標から [-1.0, 1.0] の擬似乱数を返すハッシュ
/// @param n 
/// @return 
float ShakeComponent::Hash1D(int n)
{
    n = (n << 13) ^ n;
    int m = (n * (n * n * 15731 + 789221) + 1376312589) & 0x7fffffff;
    return 1.0f - static_cast<float>(m) / 1073741824.0f;
}

/// @brief Hermite補間による滑らかな1Dノイズ [-1.0, 1.0]
/// @param x 
/// @return 
float ShakeComponent::SmoothNoise1D(float x)
{
    int i = static_cast<int>(std::floor(x));
    float f = x - static_cast<float>(i);

    // Smoothstep (3f^2 - 2f^3) で滑らかに繋ぐ
    float u = f * f * (3.0f - 2.0f * f);
    float a = Hash1D(i);
    float b = Hash1D(i + 1);
    return a + (b - a) * u;
}
