#pragma once
#include <functional>
#include <string>
#include "Input/Input.hpp"
#include "Audio/AudioStore/AudioData.hpp"
#include "../EntityECS/EntityECS.hpp"
#include "Store/ModelStore/ModelData.hpp"
#include "Vector/Vector4/Vector4.hpp"
#include "Store/ProceduralMeshStore/ProceduralMeshStore.hpp"
#include "Store/SkeletonStore/SkeletonData.hpp"
#include "Store/AnimationStore/AnimationData.hpp"
#include "Store/SkinningInstanceStore/SkinningInstance/SkinningInstance.hpp"
#include "Store/SkinClusterStore/SkinCluster/SkinCluster.hpp"
#include "Collision/CollisionShape/CollisionShape.hpp"
#include "RenderContext/MultiPass/PostEffectSystem/PostEffectData/PostEffectData.hpp"

#include "ScriptComponent/ScriptComponent.hpp"
#include "BehaviorTreeComponent/BehaviorTreeComponent.hpp"
#include "ComboTreeComponent/ComboTreeComponent.hpp"
#include "ShakeComponent/ShakeComponent.hpp"

/// @brief タグコンポーネント
struct TagComponent
{
    TagComponent() = default;
    TagComponent(const std::string& tag) : tag(tag) {}

    std::string tag = "";
};

/// @brief 3Dトランスフォームコンポーネント
struct Transform3DComponent
{
	/// @brief コンストラクタ
	Transform3DComponent() : position(0.0f, 0.0f, 0.0f), rotation(0.0f, 0.0f, 0.0f), scale(1.0f, 1.0f, 1.0f) {}

	/// @brief 位置
	Vector3 position;

	/// @brief 回転
	Vector3 rotation;

	/// @brief スケール
	Vector3 scale;
};

// @brief 2Dトランスフォームコンポーネント
struct Transform2DComponent
{
    // @brief コンストラクタ
    Transform2DComponent() : position(0.0f, 0.0f), rotation(0.0f), scale(1.0f, 1.0f) {}

    // @brief 位置
    Vector2 position;

    // @brief 回転
    float rotation;

    // スケール
    Vector2 scale;
};

/// @brief ブレンドモードの列挙型
enum class BlendMode
{
	None,
	Normal,
	Add,
	Subtract,
	Multiply,
	Screen,
};

/// @brief 親子関係コンポーネント
struct HierarchyComponent
{
	HierarchyComponent() : parent(kNullEntity) {}

	/// @brief 親エンティティ
	Entity parent;

	/// @brief 子エンティティのリスト
	std::vector<Entity> children;
};

/// @brief ジョイント用親子関係コンポーネント
struct JointHierarchyComponent
{
	JointHierarchyComponent() : parent(kNullEntity) {}

	/// @brief 親エンティティ
	Entity parent;

	/// @brief 子エンティティのリスト
	std::vector<Entity> children;
};

// @brief ノードコンポーネント（モデルのノード情報を保持する）
struct NodeComponent
{
	// @brief ノードの名前
	std::string name;

	// @brief モデル内のノードインデックス
	int32_t index;
};

/// @brief パスの基本的な制御と実行順序
struct RenderPassComponent
{
	RenderPassComponent() : isEnabled(true), priority(0) {}

	/// @brief パスの有効/無効フラグ
	bool isEnabled;

	/// @brief 描画順序（数値が小さいほど先に描画）
	int priority;
};

/// @brief 描画コンポーネント
struct RenderComponent
{
	RenderComponent() : isEnabled(true), priority(0), passPriority(0) {}

    /// @brief 3D描画の有効/無効フラグ
    bool isEnabled;

    /// @brief 同一パス内での描画順序（数値が小さいほど先に描画）
    int priority;

    /// @brief 描画対象のレンダーパス優先度
    int passPriority;
};

/// @brief スプライト描画コンポーネント
struct SpriteComponent
{
    SpriteComponent() : isEnabled(true), priority(0), passPriority(0), size(100.0f, 100.0f), anchor(0.0f, 0.0f), flipX(false), flipY(false) {}

    /// @brief 2D描画の有効/無効フラグ
    bool isEnabled;

    /// @brief 同一パス内での描画順序（数値が小さいほど先に描画）
    int priority;

    /// @brief 描画対象のレンダーパス優先度
    int passPriority;

    /// @brief 描画サイズ（ピクセル単位）
    Vector2 size;

    /// @brief アンカーポイント（左上(0,0) ～ 右下(1,1)）
    Vector2 anchor;

    /// @brief 左右反転フラグ
    bool flipX;

    /// @brief 上下反転フラグ
    bool flipY;
};

/// @brief プレハブコンポーネント
struct PrefabRenderComponent
{
    PrefabRenderComponent() : priority(0) {}

    /// @brief 同一パス内での描画順序（数値が小さいほど先に描画）
    int priority = 0;

    /// @brief 描画対象のレンダーパス優先度
    int passPriority = 0;
};

// @brief プレハブのインスタンスを示すコンポーネント
struct PrefabRenderInstanceComponent
{
    PrefabRenderInstanceComponent(Entity sourcePrefab) : sourcePrefab(sourcePrefab) {}

    // 参照するPrefabのエンティティ
    Entity sourcePrefab;
};

// @brief インスタンス数を保持するコンポーネント
struct InstanceCountComponent
{
    // @brief コンストラクタ
    InstanceCountComponent(uint32_t maxCount = 0) : count(0), maxCount(maxCount) {}

    // @brief インスタンス数
    uint32_t count = 0;

    // @brief 使用可能な最大インスタンス数
    uint32_t maxCount = 0;
};

/// @brief メッシュコンポーネント
struct MeshComponent
{
	MeshComponent() : meshType(Detail::ProceduralMeshType::Cube) {}

	/// @brief メッシュの種類
	Detail::ProceduralMeshType meshType;
};

/// @brief モデルコンポーネント
struct ModelComponent
{
	ModelComponent() : handle(Detail::ModelHandle::Invalid()) {}
	
	// 世代付きモデルハンドル
	Detail::ModelHandle handle;
};

/// @brief メッシュ描画コンポーネント
struct MeshDrawComponent
{
	MeshDrawComponent(int32_t meshIndex) : handle(Detail::ModelHandle::Invalid()), meshIndex(meshIndex) {}

	// 世代付きモデルハンドル
	Detail::ModelHandle handle;

	// メッシュのインデックス（モデル内のメッシュを指定するために使用される）
	int32_t meshIndex;

	// ルートエンティティの参照
	Entity rootMeshEntity;
};

/// @brief スケルトンコンポーネント
struct SkeletonComponent
{
	SkeletonComponent() : handle(Detail::SkeletonHandle::Invalid()){}

	// スケルトンハンドル
	Detail::SkeletonHandle handle;

	// キャラクター固有の姿勢
	Detail::SkeletonPose pose{};
};

/// @brief アニメーションコンポーネント
struct AnimationComponent
{
	AnimationComponent() : handle(Detail::AnimationHandle::Invalid()), currentTime(0.0f), playbackSpeed(1.0f), isPlaying(true), isLoop(true) {}

	// 再生するアニメーション
	Detail::AnimationHandle handle;

	// 再生時間
	float currentTime;

	// 再生速度
	float playbackSpeed;

	// 再生中かどうか
	bool isPlaying;

	// ループ再生するか
	bool isLoop;
};

/// @brief スキニングクラスターコンポーネント（各エンティティ固有の動的データ）
struct SkinClusterComponent
{
	SkinClusterComponent() : handle(Detail::SkinClusterHandle::Invalid()) {}

	// 動的なボーン行列パレットやスキニング後頂点バッファを保持するハンドル
	Detail::SkinClusterHandle handle;
};

// @brief スキニングインスタンスコンポーネント（各エンティティ固有の動的データ）
struct SkinningInstanceComponent
{
	SkinningInstanceComponent() : handle(Detail::SkinningInstanceHandle::Invalid()) {}

	// スキニングインスタンスハンドル
	Detail::SkinningInstanceHandle handle;
};

// @brief カメラの投影モード
enum class ProjectionMode
{
    // 平行投影 (2D用)
    Orthographic,

    // 透視投影 (3D用)
    Perspective
};

/// @brief カメラコンポーネント
struct CameraComponent
{
    CameraComponent() : projectionMode(ProjectionMode::Perspective),
        orthographicSize(1.0f), fovY(0.35f), aspectRatio(16.0f / 9.0f), nearPlane(0.03f), farPlane(800.0f) {
    }


    // @brief 投影モード（Perspective: 透視投影, Orthographic: 平行投影）
    ProjectionMode projectionMode;


	/// @brief 垂直方向の視野角（度）
	float fovY;

	/// @brief アスペクト比（幅 / 高さ）
	float aspectRatio;

	/// @brief ニアクリップ平面
	float nearPlane;

	/// @brief ファークリップ平面
	float farPlane;

    // 平行投影のサイズ（高さ）
    float orthographicSize;
};

// @brief ピボットポイントコンポーネント
struct PivotPointComponent
{
    PivotPointComponent() : pivotPoint(0.0f, 0.0f, 0.0f), length(1.0f), theta(0.0f), phi(0.0f) {}

    // @brief ピボットポイントの位置（ローカル座標系）
    Vector3 pivotPoint;

    // @brief ピボットポイントの長さ（デフォルトは1.0f）
    float length;

    // Yaw（水平回転）
    float theta;

    // Pitch（垂直回転）
    float phi;

    /// @brief 球面座標系の計算
    /// @return 
    Vector3 GetSphericalCoordinates() const
    {
        // カメラの前方ベクトル（Yaw -> Pitch 回転）
        float cosPitch = std::cos(phi);
        Vector3 forward(cosPitch * std::sin(theta), -std::sin(phi), cosPitch * std::cos(theta));

        // ピボットから前方の逆方向に length だけ離れた位置に配置
        return pivotPoint - forward * length;
    }

    /// @brief オイラー角
    /// @return 
    Vector3 GetEulerAngles() const
    {
        return Vector3(phi, theta, 0.0f);
    }
};

// @brief デバッグカメラコンポーネント
struct DebugCameraComponent
{
    DebugCameraComponent() : moveSpeed(10.0f), lookSensitivity(0.005f) {}

    // @brief カメラの移動速度
    float moveSpeed;

    // @brief マウスの感度（回転速度）
    float lookSensitivity;
};


// コンスタントバッファコンポーネント
struct ConstantBufferComponent
{
    ConstantBufferComponent(uint32_t handle) : handle(handle) {}

    // @brief 定数バッファのハンドル
    uint32_t handle;
};

/// @brief トランスフォーム用定数バッファコンポーネント
struct TransformConstantBufferComponent : public ConstantBufferComponent { TransformConstantBufferComponent(uint32_t handle) : ConstantBufferComponent(handle) {} };

/// @brief スプライト用定数バッファコンポーネント
struct SpriteTransformConstantBufferComponent : public ConstantBufferComponent { SpriteTransformConstantBufferComponent(uint32_t handle) : ConstantBufferComponent(handle) {} };

/// @brief マテリアル用定数バッファコンポーネント
struct MaterialConstantBufferComponent : public ConstantBufferComponent { MaterialConstantBufferComponent(uint32_t handle) : ConstantBufferComponent(handle) {} };

/// @brief ポストエフェクト用定数バッファコンポーネント
struct PostEffectConstantBufferComponent : public ConstantBufferComponent { PostEffectConstantBufferComponent(uint32_t handle) : ConstantBufferComponent(handle) {} };


// @brief 構造化バッファコンポーネント
struct StructuredBufferComponent
{
    StructuredBufferComponent(uint32_t handle) : handle(handle) {}

    // @brief 定数バッファのハンドル
    uint32_t handle;
};

// @brief インスタンスデータ用構造化バッファコンポーネント
struct InstanceDataStructuredBufferComponent : public StructuredBufferComponent { InstanceDataStructuredBufferComponent(uint32_t handle) : StructuredBufferComponent(handle) {} };

template<>
inline void ComponentArray<InstanceDataStructuredBufferComponent>::CopyEntity(Entity, Entity)
{
    // 何もしない（RemoveComponent時のReleaseコールバックで雛形バッファが解放されるのを防ぐ）
}


// @brief ポストエフェクトのパラメータをまとめる
using PostEffectParams = std::variant<GrayscaleData, VignettingData>;

// @brief ポストエフェクトコンポーネント
struct PostEffectComponent
{
    PostEffectComponent() : isEnabled(true), priority(0), passPriority(0) {}

    // @brief ポストエフェクトの有効/無効フラグ
    bool isEnabled;

    // @brief 描画順序（数値が小さいほど先に描画）
    int priority;

    // @brief パスの優先度（数値が小さいほど先に描画）
    int passPriority;

    // @brief ポストエフェクトのパラメータ
    PostEffectParams params;
};

/// @brief スカイボックスコンポーネント
struct SkyboxComponent
{
	SkyboxComponent(){}

	/// @brief スカイボックスの有効/無効フラグ
	bool isEnabled = true;
};

// @brief 影をキャストするライト用のコンポーネント
struct ShadowCasterComponent
{
    ShadowCasterComponent() : lightViewProjectionMatrix(MakeIdentityMatrix4x4()), isEnabled(true) {}

    // ライト視点のビュー射影行列
    Matrix4x4 lightViewProjectionMatrix;

    // シャドウの有効/無効フラグ
    bool isEnabled = true;

    // シャドウマップのテクスチャハンド
    uint32_t shadowMapTextureHandle = 0;
};

// @brief 影を出すかどうかのフラグを持つコンポーネント
struct CastShadowComponent
{
    // シャドウをキャストするかどうかのフラグ
    bool isEnabled = true;
};

/// @brief 合成（ブレンド）のパラメータ
struct BlendComponent
{
	BlendComponent() : opacity(1.0f), blendMode(BlendMode::Normal) {}

	/// @brief 不透明度（0.0f ～ 1.0f）
	float opacity;

	/// @brief ブレンドモード
	BlendMode blendMode;
};

/// @brief 入力テクスチャと出力先レンダーターゲット
struct RenderTargetComponent
{
	RenderTargetComponent() : inputTextureHandle(0), outputTargetHandle(0) {}

	/// @brief 読み込むテクスチャのハンドル（またはID/ポインタ）
	uint32_t inputTextureHandle;

	/// @brief 書き込むレンダーターゲットのハンドル（またはID/ポインタ）
	uint32_t outputTargetHandle;
};

/// @brief テクスチャコンポーネント
struct TextureComponent
{
	/// @brief コンストラクタ
	TextureComponent();

	/// @brief コンストラクタ
	/// @param handle 
	TextureComponent(Detail::TextureHandle handle) : handle(handle), filePath("") {}

	// @brief テクスチャのファイルパス
	std::string filePath;

	/// @brief テクスチャのハンドル（またはID/ポインタ）
	Detail::TextureHandle handle;
};

/// @brief キューブマップコンポーネント
struct CubemapComponent
{
	/// @brief コンストラクタ
	CubemapComponent();

	/// @brief コンストラクタ
	/// @param handle 
	CubemapComponent(Detail::TextureHandle handle) : handle(handle), filePath("") {}

	// @brief キューブマップのファイルパス
	std::string filePath;

	/// @brief キューブマップのハンドル（またはID/ポインタ）
	Detail::TextureHandle handle;
};

/// @brief マテリアルコンポーネント
struct MaterialComponent
{
    // @brief コンストラクタ
	MaterialComponent() : color(1.0f, 1.0f, 1.0f, 1.0f) {}

    // @brief コンストラクタ
    MaterialComponent(const Vector4& color) : color(color) {}

	/// @brief マテリアルの色
	Vector4 color;
};

// @brief PSOコンポーネント
struct PSOComponent
{
    PSOComponent(const std::string& psoName) : psoName(psoName){}

    // @brief 使用するPSOの名前
    std::string psoName;
};

/// @brief UVトランスフォームコンポーネント
struct UVTransformComponent
{
	UVTransformComponent() : offset(0.0f, 0.0f), scale(1.0f, 1.0f), radian(0.0f) {}

	/// @brief UVオフセット
	Vector2 offset;

	/// @brief UVスケール
	Vector2 scale;

	/// @brief 回転角度（ラジアン）
	float radian;
};

/// @brief ディレクショナルライトコンポーネント
struct DirectionalLightComponent
{
    DirectionalLightComponent() : position(0.0f, 0.0f, 0.0f), direction(0.0f, -1.0f, 0.0f), color(1.0f, 1.0f, 1.0f), intensity(1.0f) {}

	/// @brief 有効 / 無効フラグ
	bool isEnabled = true;

    /// @brief 位置
    Vector3 position;

	/// @brief 光の方向（正規化されたベクトル）
	Vector3 direction;

	/// @brief 光の色
	Vector3 color;

	/// @brief 光の強さ
	float intensity;
};

/// @brief ポイントライトコンポーネント
struct PointLightComponent
{
	PointLightComponent() : position(0.0f, 0.0f, 0.0f), color(1.0f, 1.0f, 1.0f), intensity(1.0f), radius(1.0f), decay(1.0f) {}

	/// @brief 有効 / 無効フラグ
	bool isEnabled = true;

	/// @brief 光の位置
	Vector3 position;

	/// @brief 光の色
	Vector3 color;

	/// @brief 光の強さ
	float intensity;

	// @brief 半径
	float radius;

	// @brief 減衰率
	float decay;
};

/// @brief スポットライトコンポーネント
struct SpotLightComponent
{
	SpotLightComponent() : position(0.0f, 0.0f, 0.0f), direction(0.0f, -1.0f, 0.0f), color(1.0f, 1.0f, 1.0f),
		intensity(1.0f), distance(1.0f), decay(1.0f), cosAngle(1.0f), cosFalloffStart(1.0f) {}

	/// @brief 有効 / 無効フラグ
	bool isEnabled = true;

	/// @brief 光の位置
	Vector3 position;

	/// @brief 光の方向（正規化されたベクトル）
	Vector3 direction;

	/// @brief 光の色
	Vector3 color;

	/// @brief 光の強さ
	float intensity;

	// @brief 半径
	float distance;

	// @brief 減衰率
	float decay;

	// @brief スポットライトの角度（コサイン値）
	float cosAngle;

	// @brief スポットライトの減衰開始角度（コサイン値）
	float cosFalloffStart;
};


/// @brief オーディオコンポーネント
struct AudioComponent
{
	AudioComponent() :
		filePath(""),
		audioHandle(Detail::AudioHandle::Invalid()),
		volume(1.0f),
		pitch(1.0f),
		isLoop(false),
		allowOverlap(false){
	}

	// @brief 再生するオーディオファイルのパス
	std::string filePath;

	/// @brief 再生するオーディオデータのハンドル（AudioStore::Loadの戻り値）
	Detail::AudioHandle audioHandle;

	// 複数のハンドルを管理するリスト
	std::vector<Detail::PlayHandle> playHandles;

	/// @brief 音量 (0.0f ～ 1.0f)
	float volume;

	/// @brief ピッチ周波数比
	float pitch;

	/// @brief ループ再生するか
	bool isLoop;

	// 重複再生（多重再生）を許可するか
	bool allowOverlap;
};

/// @brief AudioComponent用の特殊化（複製時に再生中ハンドルを引き継がない）
template<>
inline void ComponentArray<AudioComponent>::PostCopyProcess()
{
    for (auto& audioComp : dense_)
    {
        audioComp.playHandles.clear();
    }
}


/// @brief 入力デバイスの種類
enum class InputDeviceType
{
	KeyboardMouse,
	Gamepad
};

/// @brief 入力コンポーネント
struct InputComponent
{
	InputComponent() :
		deviceType(InputDeviceType::KeyboardMouse),
		gamepadNumber(0),
		moveUpKey(DIK_W),      // DIK_W
		moveDownKey(DIK_S),    // DIK_S
		moveLeftKey(DIK_A),    // DIK_A
		moveRightKey(DIK_D),   // DIK_D
		actionKey(DIK_SPACE),      // DIK_SPACE
		actionButton(XINPUT_GAMEPAD_A), // XINPUT_GAMEPAD_A
		moveInput(0.0f, 0.0f),
		cameraInput(0.0f, 0.0f),
		isActionPressed(false),
		isActionTriggered(false) {
	}

	/// @brief 使用する入力デバイス
	InputDeviceType deviceType;

	/// @brief ゲームパッド番号（0～3）
	int gamepadNumber;

	// --- キーボード割り当て（DirectInputの DIK_* を想定） ---
	uint32_t moveUpKey;
	uint32_t moveDownKey;
	uint32_t moveLeftKey;
	uint32_t moveRightKey;
	uint32_t actionKey;

	// --- ゲームパッド割り当て（XInputの XINPUT_GAMEPAD_* を想定） ---
	uint32_t actionButton;

	// --- 現在の入力状態（InputSystem側で毎フレーム更新される値） ---
	Vector2 moveInput;
	Vector2 cameraInput;
	bool isActionPressed;
	bool isActionTriggered;
};

/// @brief 衝突レイヤーのビットフラグ定義
namespace CollisionLayer
{
    constexpr uint32_t None = 0;
    constexpr uint32_t Default = 1u << 0;
    constexpr uint32_t Player = 1u << 1;
    constexpr uint32_t Enemy = 1u << 2;
    constexpr uint32_t PlayerAttack = 1u << 3;
    constexpr uint32_t EnemyAttack = 1u << 4;
    constexpr uint32_t Environment = 1u << 5;
    constexpr uint32_t Interactable = 1u << 6;
    constexpr uint32_t All = 0xFFFFFFFFu;
}

/// @brief 用途別コライダープリセット
enum class ColliderPreset
{
    // プレイヤー本体（被弾・地形判定用）
    PlayerBody,

    // プレイヤーの攻撃範囲（敵のみにヒットするトリガー）
    PlayerAttack,

    // 敵本体
    EnemyBody,

    // 敵の攻撃範囲（プレイヤーのみにヒットするトリガー）
    EnemyAttack,

    // 壁・床などの地形
    Environment
};

/// @brief 単一の衝突判定エントリ
struct ColliderEntry
{
    ColliderEntry() = default;

    /// @brief 用途に応じたプリセットを適用する
    /// @param preset 
    void ApplyPreset(ColliderPreset preset)
    {
        switch (preset)
        {
            // プレイヤー本体（被弾・地形判定用）
        case ColliderPreset::PlayerBody:
            isTrigger = false;
            layer = CollisionLayer::Player;
            mask = CollisionLayer::Default | CollisionLayer::Enemy | CollisionLayer::EnemyAttack | CollisionLayer::Environment | CollisionLayer::Interactable;
            break;

            // プレイヤーの攻撃範囲（敵のみにヒットするトリガー）
        case ColliderPreset::PlayerAttack:
            isTrigger = true;
            layer = CollisionLayer::PlayerAttack;
            mask = CollisionLayer::Enemy;
            break;

            // 敵本体
        case ColliderPreset::EnemyBody:
            isTrigger = false;
            layer = CollisionLayer::Enemy;
            mask = CollisionLayer::Default | CollisionLayer::Player | CollisionLayer::PlayerAttack | CollisionLayer::Environment;
            break;

            // 敵の攻撃範囲（プレイヤーのみにヒットするトリガー）
        case ColliderPreset::EnemyAttack:
            isTrigger = true;
            layer = CollisionLayer::EnemyAttack;
            mask = CollisionLayer::Player;
            break;

            // 壁・床などの地形
        case ColliderPreset::Environment:
            isTrigger = false;
            layer = CollisionLayer::Environment;
            mask = CollisionLayer::Default | CollisionLayer::Player | CollisionLayer::Enemy;
            break;
        }
    }

    /// @brief コライダー識別名（エディタ表示・スクリプトからの指定用）
    std::string name = "";

    /// @brief 有効/無効フラグ
    bool isEnabled = true;

    /// @brief トリガー判定か（trueなら押し戻しせずイベント通知のみ）
    bool isTrigger = false;

    /// @brief 自身の衝突レイヤー（ビットフラグ）
    uint32_t layer = 1 << 0;

    /// @brief 衝突対象とするレイヤーマスク（ビットフラグ）
    uint32_t mask = 0xFFFFFFFF;

    /// @brief ローカル空間でのオフセット（Transform.position からのズレ）
    Vector3 offset = { 0.0f, 0.0f, 0.0f };

    /// @brief ローカル空間での形状データ（インスペクターで編集する値）
    ColliderShape localShape = SphereShape{ { 0.0f, 0.0f, 0.0f }, 1.0f };

    /// @brief ワールド空間に変換済みの形状キャッシュ（CollisionSystemが毎フレーム更新）
    ColliderShape worldShape = SphereShape{ { 0.0f, 0.0f, 0.0f }, 1.0f };
};

/// @brief 衝突判定コンポーネント
struct ColliderComponent
{
    ColliderComponent()
    {
        AddCollider();
    }

    /// @brief 重複しない名前を生成する
    std::string GenerateUniqueName(const std::string& prefix = "Collider_") const
    {
        for (size_t num = 0; ; ++num)
        {
            std::string candidate = prefix + std::to_string(num);
            if (FindColliderIndex(candidate) < 0)
            {
                return candidate;
            }
        }
    }

    /// @brief コライダーを追加する
    /// @return 追加されたインデックス
    size_t AddCollider(const ColliderEntry& entry = ColliderEntry{})
    {
        ColliderEntry copy = entry;
        if (copy.name.empty())
        {
            copy.name = GenerateUniqueName();
        }
        colliders.push_back(std::move(copy));
        return colliders.size() - 1;
    }

    /// @brief インデックス指定でコライダーを削除する
    bool RemoveCollider(size_t index)
    {
        if (index >= colliders.size()) return false;
        colliders.erase(colliders.begin() + static_cast<std::ptrdiff_t>(index));
        return true;
    }

    /// @brief インデックス指定で取得する
    ColliderEntry* GetCollider(size_t index)
    {
        return (index < colliders.size()) ? &colliders[index] : nullptr;
    }

    const ColliderEntry* GetCollider(size_t index) const
    {
        return (index < colliders.size()) ? &colliders[index] : nullptr;
    }

    /// @brief 名前でインデックスを検索する（見つからない場合は -1）
    int FindColliderIndex(const std::string& targetName) const
    {
        for (size_t i = 0; i < colliders.size(); ++i)
        {
            if (colliders[i].name == targetName) return static_cast<int>(i);
        }
        return -1;
    }

    /// @brief 名前でコライダーを取得する
    ColliderEntry* FindCollider(const std::string& targetName)
    {
        int idx = FindColliderIndex(targetName);
        return (idx >= 0) ? &colliders[static_cast<size_t>(idx)] : nullptr;
    }

    const ColliderEntry* FindCollider(const std::string& targetName) const
    {
        int idx = FindColliderIndex(targetName);
        return (idx >= 0) ? &colliders[static_cast<size_t>(idx)] : nullptr;
    }

    /// @brief 先頭コライダーにプリセットを適用する（既存コード互換用）
    void ApplyPreset(ColliderPreset preset)
    {
        if (colliders.empty()) AddCollider();
        colliders[0].ApplyPreset(preset);
    }

    /// @brief このエンティティが持つコライダー一覧
    std::vector<ColliderEntry> colliders;
};

/// @brief 重力・接地判定コンポーネント
struct GravityComponent
{
    GravityComponent() = default;

    /// @brief 重力を適用するか
    bool useGravity = true;

    /// @brief 接地しているか（CollisionSystemが毎フレーム更新）
    bool isGrounded = false;

    /// @brief 重力加速度（負の値が下向き）
    float gravity = -25.0f;

    /// @brief 現在の垂直速度
    float velocityY = 0.0f;

    /// @brief 最大落下速度（正負どちらを入れても下向き上限として扱う）
    float maxFallSpeed = 30.0f;

    /// @brief 登れる坂の限界（cos角度。0.7071f で約45度）
    float maxSlopeCos = 0.7071f;

    /// @brief 接地中の下り坂吸着・接地安定用の下向き速度
    float groundStickSpeed = 6.0f;

    /// @brief 接地している床・坂の法線
    Vector3 groundNormal = { 0.0f, 1.0f, 0.0f };
};

/// @brief ワールドタイムコンポーネント
struct WorldTimeComponent
{
    /// @brief コンストラクタ
    WorldTimeComponent() : currentHour(6.0f), dayCount(1), dayLengthSeconds(1800.0f), timeScale(1.0f), isPaused(false) {}

    /// @brief 現在の時刻（0.0f ～ 24.0f）
    float currentHour = 6.0f;

    /// @brief 経過日数（1日目から開始）
    int32_t dayCount = 1;

    /// @brief 現実の何秒でゲーム内1日が経過するか
    float dayLengthSeconds = 1800.0f; // デフォルトは30分で1日が経過する設定

    /// @brief 時間経過の倍率（早送り・スロー用）
    float timeScale = 1.0f;

    /// @brief 時間進行の一時停止フラグ
    bool isPaused = false;

    /// @brief 正規化された時刻（0.0f ～ 1.0f）を取得
    /// @return 
    float GetNormalizedTime() const { return currentHour / 24.0f; }
};
