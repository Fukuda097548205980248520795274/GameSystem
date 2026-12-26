#pragma once
#include <functional>
#include <string>
#include <angelscript.h>
#include <scriptbuilder/scriptbuilder.h>
#include <scriptstdstring/scriptstdstring.h>
#include "Input/Input.hpp"
#include "Audio/AudioStore/AudioData.hpp"
#include "../EntityECS/EntityECS.hpp"
#include "Store/ModelStore/ModelData.hpp"
#include "Vector/Vector3/Vector3.hpp"
#include "Vector/Vector2/Vector2.hpp"
#include "Vector/Vector4/Vector4.hpp"
#include "BehaviorTree/BehaviorTree.hpp"
#include "ComboTree/ComboTree.hpp"
#include "Store/ProceduralMeshStore/ProceduralMeshStore.hpp"
#include "Script/ScriptManager/ScriptManager.hpp"
#include "Store/SkeletonStore/SkeletonData.hpp"
#include "Store/AnimationStore/AnimationData.hpp"
#include "Store/SkinningInstanceStore/SkinningInstance/SkinningInstance.hpp"
#include "Store/SkinClusterStore/SkinCluster/SkinCluster.hpp"
#include "Collision/CollisionShape/CollisionShape.hpp"
#include "RenderContext/MultiPass/PostEffectSystem/PostEffectData/PostEffectData.hpp"

/// @brief スクリプトコンポーネント
struct ScriptComponent
{
	/// @brief コンストラクタ
	ScriptComponent() = default;

	/// @brief コンストラクタ
	/// @param handle 
    ScriptComponent(Detail::ScriptHandle handle, const std::string& moduleName = "", const std::string& className = "", const std::string& filePath = "")
        : handle(handle), filePath(filePath), moduleName(moduleName), className(className) {
    }

    /// @brief コピーコンストラクタ
    ScriptComponent(const ScriptComponent& other) :
        filePath(other.filePath),
        moduleName(other.moduleName),
        className(other.className),
        handle(other.handle),
        initFunc(other.initFunc),
        updateFunc(other.updateFunc),
        savedEntityProperties(other.savedEntityProperties),
        savedIntProperties(other.savedIntProperties),
        savedFloatProperties(other.savedFloatProperties),
        savedBoolProperties(other.savedBoolProperties),
        savedVector2Properties(other.savedVector2Properties),
        savedVector3Properties(other.savedVector3Properties),
        savedStringProperties(other.savedStringProperties),
        onCollisionEnterFunc(other.onCollisionEnterFunc),
        onCollisionStayFunc(other.onCollisionStayFunc),
        onCollisionExitFunc(other.onCollisionExitFunc),
        onTriggerEnterFunc(other.onTriggerEnterFunc),
        onTriggerStayFunc(other.onTriggerStayFunc),
        onTriggerExitFunc(other.onTriggerExitFunc)
    {
        scriptObject = other.scriptObject;
        if (scriptObject)
        {
            scriptObject->AddRef();
        }
    }

	/// @brief デストラクタ
	~ScriptComponent()
	{
		if (scriptObject)
		{
			scriptObject->Release();
			scriptObject = nullptr;
		}
	}

    // コピー代入演算子
    ScriptComponent& operator=(const ScriptComponent& other)
    {
        if (this == &other) return *this;

        // 既存のオブジェクトを解放
        if (scriptObject) scriptObject->Release();

        filePath = other.filePath;
        moduleName = other.moduleName;
        className = other.className;
        handle = other.handle;
        initFunc = other.initFunc;
        updateFunc = other.updateFunc;
        savedEntityProperties = other.savedEntityProperties;
        savedIntProperties = other.savedIntProperties;
        savedFloatProperties = other.savedFloatProperties;
        savedBoolProperties = other.savedBoolProperties;
        savedVector2Properties = other.savedVector2Properties;
        savedVector3Properties = other.savedVector3Properties;
        savedStringProperties = other.savedStringProperties;
        onCollisionEnterFunc = other.onCollisionEnterFunc;
        onCollisionStayFunc = other.onCollisionStayFunc;
        onCollisionExitFunc = other.onCollisionExitFunc;
        onTriggerEnterFunc = other.onTriggerEnterFunc;
        onTriggerStayFunc = other.onTriggerStayFunc;
        onTriggerExitFunc = other.onTriggerExitFunc;

        scriptObject = other.scriptObject;

        // 参照カウントを増やす
        if (scriptObject)
        {
            scriptObject->AddRef();
        }

        return *this;
    }

    // ムーブコンストラクタ
    ScriptComponent(ScriptComponent&& other) noexcept :
        filePath(std::move(other.filePath)),
        moduleName(std::move(other.moduleName)),
        className(std::move(other.className)),
        handle(other.handle),
        scriptObject(other.scriptObject),
        updateFunc(other.updateFunc),
        initFunc(other.initFunc),
        savedEntityProperties(std::move(other.savedEntityProperties)),
        onCollisionEnterFunc(other.onCollisionEnterFunc),
        onCollisionStayFunc(other.onCollisionStayFunc),
        onCollisionExitFunc(other.onCollisionExitFunc),
        onTriggerEnterFunc(other.onTriggerEnterFunc),
        onTriggerStayFunc(other.onTriggerStayFunc),
        onTriggerExitFunc(other.onTriggerExitFunc)
    {
        other.scriptObject = nullptr;
        other.initFunc = nullptr;
        other.updateFunc = nullptr;
        other.onCollisionEnterFunc = nullptr;
        other.onCollisionStayFunc = nullptr;
        other.onCollisionExitFunc = nullptr;
        other.onTriggerEnterFunc = nullptr;
        other.onTriggerStayFunc = nullptr;
        other.onTriggerExitFunc = nullptr;
    }

    // ムーブ代入演算子
    ScriptComponent& operator=(ScriptComponent&& other) noexcept
    {
        if (this == &other) return *this;

        ReleaseScriptRuntime();

        filePath = std::move(other.filePath);
        moduleName = std::move(other.moduleName);
        className = std::move(other.className);
        handle = other.handle;
        scriptObject = other.scriptObject;
        updateFunc = other.updateFunc;
        initFunc = other.initFunc;
        savedEntityProperties = std::move(other.savedEntityProperties);
        onCollisionEnterFunc = other.onCollisionEnterFunc;
        onCollisionStayFunc = other.onCollisionStayFunc;
        onCollisionExitFunc = other.onCollisionExitFunc;
        onTriggerEnterFunc = other.onTriggerEnterFunc;
        onTriggerStayFunc = other.onTriggerStayFunc;
        onTriggerExitFunc = other.onTriggerExitFunc;

        other.scriptObject = nullptr;
        other.initFunc = nullptr;
        other.updateFunc = nullptr;
        other.onCollisionEnterFunc = nullptr;
        other.onCollisionStayFunc = nullptr;
        other.onCollisionExitFunc = nullptr;
        other.onTriggerEnterFunc = nullptr;
        other.onTriggerStayFunc = nullptr;
        other.onTriggerExitFunc = nullptr;

        return *this;
    }


    /// @brief スクリプトランタイムを解放する
    void ReleaseScriptRuntime()
    {
        if (scriptObject)
        {
            scriptObject->Release();
            scriptObject = nullptr;
        }
        initFunc = nullptr;
        updateFunc = nullptr;
        onCollisionEnterFunc = nullptr;
        onCollisionStayFunc = nullptr;
        onCollisionExitFunc = nullptr;
        onTriggerEnterFunc = nullptr;
        onTriggerStayFunc = nullptr;
        onTriggerExitFunc = nullptr;
    }



	// @brief スクリプトのファイルパス
	std::string filePath;

	// スクリプトのモジュール名
	std::string moduleName;

	// スクリプトのクラス名
	std::string className;


	// @brief スクリプトハンドル
	Detail::ScriptHandle handle;


	// スクリプトオブジェクトのインスタンスを保持するためのメンバ変数
	asIScriptObject* scriptObject = nullptr;

	// スクリプトの更新関数（Update）を保持するためのメンバ変数
	asIScriptFunction* updateFunc = nullptr;

	// スクリプトの初期化関数（コンストラクタ）を保持するためのメンバ変数
	asIScriptFunction* initFunc = nullptr;


    // @brief エンティティのプロパティを保存するためのマップ
    std::unordered_map<std::string, Entity> savedEntityProperties;

    // @brief int型のプロパティを保存するためのマップ
    std::unordered_map<std::string, int> savedIntProperties;

    // @brief float型のプロパティを保存するためのマップ
    std::unordered_map<std::string, float> savedFloatProperties;

    // @brief bool型のプロパティを保存するためのマップ
    std::unordered_map<std::string, bool> savedBoolProperties;

    // @brief Vector2型のプロパティを保存するためのマップ
    std::unordered_map<std::string, Vector2> savedVector2Properties;

    // @brief Vector3型のプロパティを保存するためのマップ
    std::unordered_map<std::string, Vector3> savedVector3Properties;

    // @brief Vector4型のプロパティを保存するためのマップ
    std::unordered_map<std::string, std::string> savedStringProperties;


    // @brief 衝突イベントのコールバック関数
    asIScriptFunction* onCollisionEnterFunc = nullptr;

    // @brief 衝突イベントのコールバック関数
    asIScriptFunction* onCollisionStayFunc = nullptr;

    // @brief 衝突イベントのコールバック関数
    asIScriptFunction* onCollisionExitFunc = nullptr;

    // @brief トリガーイベントのコールバック関数
    asIScriptFunction* onTriggerEnterFunc = nullptr;

    // @brief トリガーイベントのコールバック関数
    asIScriptFunction* onTriggerStayFunc = nullptr;

    // @brief トリガーイベントのコールバック関数
    asIScriptFunction* onTriggerExitFunc = nullptr;
};

/// @brief タグコンポーネント
struct TagComponent
{
    TagComponent() = default;
    TagComponent(const std::string& tag) : tag(tag) {}

    std::string tag = "";
};

/// @brief ScriptComponent用の特殊化
template<>
inline void ComponentArray<ScriptComponent>::PostCopyProcess()
{
    for (auto& scriptComp : dense_)
    {
        scriptComp.ReleaseScriptRuntime();
    }
}


/// @brief トランスフォームコンポーネント
struct TransformComponent
{
	/// @brief コンストラクタ
	TransformComponent() : position(0.0f, 0.0f, 0.0f), rotation(0.0f, 0.0f, 0.0f), scale(1.0f, 1.0f, 1.0f) {}

	/// @brief 位置
	Vector3 position;

	/// @brief 回転
	Vector3 rotation;

	/// @brief スケール
	Vector3 scale;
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
	RenderComponent() : isEnabled(true), priority(0) {}

	/// @brief 3D描画の有効/無効フラグ
	bool isEnabled;

	// 描画順序（数値が小さいほど先に描画）
	int priority;
};

/// @brief プレハブコンポーネント
struct PrefabRenderComponent
{
    PrefabRenderComponent() : priority(0) {}

    // 描画順序（数値が小さいほど先に描画）
    int priority = 0;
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
	MaterialComponent() : color(1.0f, 1.0f, 1.0f, 1.0f) {}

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

/// @brief 衝突判定コンポーネント
struct ColliderComponent
{
    ColliderComponent() = default;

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

/// @brief 1つのビヘイビアツリー＋専用AIスクリプトの設定単位
struct BehaviorTreeEntry
{
    // @brief デフォルトコンストラクタ
    BehaviorTreeEntry() = default;

    // @brief コピーコンストラクタ
    BehaviorTreeEntry(const BehaviorTreeEntry& other)
        : key(other.key),
        behaviorTree(other.behaviorTree),
        aiScriptHandle(other.aiScriptHandle),
        aiScriptObject(other.aiScriptObject),
        treeFileName(other.treeFileName),
        filePath(other.filePath),
        moduleName(other.moduleName),
        className(other.className),
        isLoadFailed(other.isLoadFailed), 
        savedEntityProperties(other.savedEntityProperties),
        savedIntProperties(other.savedIntProperties),
        savedFloatProperties(other.savedFloatProperties),
        savedBoolProperties(other.savedBoolProperties),
        savedVector2Properties(other.savedVector2Properties),
        savedVector3Properties(other.savedVector3Properties),
        savedStringProperties(other.savedStringProperties)
    {
        if (aiScriptObject) aiScriptObject->AddRef();
    }

    // @brief デストラクタ
    ~BehaviorTreeEntry()
    {
        if (aiScriptObject)
        {
            aiScriptObject->Release();
            aiScriptObject = nullptr;
        }
    }

    // @brief コピー代入演算子
    BehaviorTreeEntry& operator=(const BehaviorTreeEntry& other)
    {
        if (this == &other) return *this;
        if (aiScriptObject) aiScriptObject->Release();

        key = other.key;
        behaviorTree = other.behaviorTree;
        aiScriptHandle = other.aiScriptHandle;
        aiScriptObject = other.aiScriptObject;
        treeFileName = other.treeFileName;
        filePath = other.filePath;
        moduleName = other.moduleName;
        className = other.className;
        isLoadFailed = other.isLoadFailed;
        savedEntityProperties = other.savedEntityProperties;
        savedIntProperties = other.savedIntProperties;
        savedFloatProperties = other.savedFloatProperties;
        savedBoolProperties = other.savedBoolProperties;
        savedVector2Properties = other.savedVector2Properties;
        savedVector3Properties = other.savedVector3Properties;
        savedStringProperties = other.savedStringProperties;

        if (aiScriptObject) aiScriptObject->AddRef();
        return *this;
    }

    // @brief ムーブコンストラクタ
    BehaviorTreeEntry(BehaviorTreeEntry&& other) noexcept
        : key(std::move(other.key)),
        behaviorTree(std::move(other.behaviorTree)),
        aiScriptHandle(std::move(other.aiScriptHandle)),
        aiScriptObject(other.aiScriptObject),
        treeFileName(std::move(other.treeFileName)),
        filePath(std::move(other.filePath)),
        moduleName(std::move(other.moduleName)),
        className(std::move(other.className)),
        isLoadFailed(other.isLoadFailed),
        savedEntityProperties(std::move(other.savedEntityProperties)),
        savedIntProperties(std::move(other.savedIntProperties)),
        savedFloatProperties(std::move(other.savedFloatProperties)),
        savedBoolProperties(std::move(other.savedBoolProperties)),
        savedVector2Properties(std::move(other.savedVector2Properties)),
        savedVector3Properties(std::move(other.savedVector3Properties)),
        savedStringProperties(std::move(other.savedStringProperties))
    {
        other.aiScriptObject = nullptr;
    }

    // @brief ムーブ代入演算子
    BehaviorTreeEntry& operator=(BehaviorTreeEntry&& other) noexcept
    {
        if (this == &other) return *this;
        if (aiScriptObject) aiScriptObject->Release();
        key = std::move(other.key);
        behaviorTree = std::move(other.behaviorTree);
        aiScriptHandle = std::move(other.aiScriptHandle);
        aiScriptObject = other.aiScriptObject;
        treeFileName = std::move(other.treeFileName);
        filePath = std::move(other.filePath);
        moduleName = std::move(other.moduleName);
        className = std::move(other.className);
        isLoadFailed = other.isLoadFailed;
        savedEntityProperties = std::move(other.savedEntityProperties);
        savedIntProperties = std::move(other.savedIntProperties);
        savedFloatProperties = std::move(other.savedFloatProperties);
        savedBoolProperties = std::move(other.savedBoolProperties);
        savedVector2Properties = std::move(other.savedVector2Properties);
        savedVector3Properties = std::move(other.savedVector3Properties);
        savedStringProperties = std::move(other.savedStringProperties);
        other.aiScriptObject = nullptr;
        return *this;
    }


    /// @brief スクリプトランタイムを解放する
    void ReleaseScriptRuntime()
    {
        if (aiScriptObject)
        {
            aiScriptObject->Release();
            aiScriptObject = nullptr;
        }
    }


    /// @brief 切り替え用の識別キー
    std::string key = "Default";


    // @brief ビヘイビアツリー本体
    std::shared_ptr<BehaviorTree> behaviorTree = nullptr;

    // @brief AI専用スクリプトのハンドル
    Detail::ScriptHandle aiScriptHandle = Detail::ScriptHandle::Invalid();

    // @brief AI専用スクリプトのインスタンス
    asIScriptObject* aiScriptObject = nullptr;


    // @brief ビヘイビアツリーのファイル名
    std::string treeFileName = "";

    // @brief スクリプトのファイルパス
    std::string filePath = "";

    // @brief スクリプトのモジュール名
    std::string moduleName = "";

    // @brief スクリプトのクラス名
    std::string className = "";

    // @brief ビヘイビアツリーのロードに失敗したかどうかのフラグ
    bool isLoadFailed = false;


    // @brief インスペクターから編集したpublic変数の保存領域（Entity型）
    std::unordered_map<std::string, Entity> savedEntityProperties;

    // @brief インスペクターから編集したpublic変数の保存領域（int型）
    std::unordered_map<std::string, int> savedIntProperties;

    // @brief インスペクターから編集したpublic変数の保存領域（float型）
    std::unordered_map<std::string, float> savedFloatProperties;

    // @brief インスペクターから編集したpublic変数の保存領域（bool型）
    std::unordered_map<std::string, bool> savedBoolProperties;

    // @brief インスペクターから編集したpublic変数の保存領域（Vector2型）
    std::unordered_map<std::string, Vector2> savedVector2Properties;

    // @brief インスペクターから編集したpublic変数の保存領域（Vector3型）
    std::unordered_map<std::string, Vector3> savedVector3Properties;

    // @brief インスペクターから編集したpublic変数の保存領域（文字列型）
    std::unordered_map<std::string, std::string> savedStringProperties;
};

/// @brief ビヘイビアツリーコンポーネント
struct BehaviorTreeComponent
{
    // ビヘイビアツリーのエントリリスト（複数のツリーを切り替え可能）
    std::vector<BehaviorTreeEntry> entries;

    /// @brief 現在アクティブなエントリのキー（初期状態も兼ねる）
    std::string activeKey = "";

    /// @brief 次フレーム冒頭で切り替える予約キー
    std::string pendingKey = "";

    /// @brief キーでエントリを検索
    /// @param key 
    /// @return 
    BehaviorTreeEntry* FindEntry(const std::string& key)
    {
        for (auto& entry : entries)
        {
            if (entry.key == key) return &entry;
        }
        return nullptr;
    }

    /// @brief キーでエントリを検索（const版）
    /// @param key 
    /// @return 
    const BehaviorTreeEntry* FindEntry(const std::string& key) const
    {
        for (const auto& entry : entries)
        {
            if (entry.key == key) return &entry;
        }
        return nullptr;
    }

    /// @brief 現在アクティブなエントリを取得
    BehaviorTreeEntry* GetActiveEntry()
    {
        return FindEntry(activeKey);
    }

    /// @brief 現在アクティブなエントリを取得（const版）
    const BehaviorTreeEntry* GetActiveEntry() const
    {
        return FindEntry(activeKey);
    }

    /// @brief 指定キーが既に存在するか確認（ignoreIndex で自分自身を除外可能）
    /// @param key 
    /// @param ignoreIndex 
    /// @return 
    bool HasKey(const std::string& key, int ignoreIndex = -1) const
    {
        for (size_t i = 0; i < entries.size(); ++i)
        {
            if (static_cast<int>(i) == ignoreIndex) continue;
            if (entries[i].key == key) return true;
        }
        return false;
    }

    /// @brief 重複しないツリー名（キー）を生成する
    /// @param baseName 
    /// @param ignoreIndex 
    /// @return 
    std::string GenerateUniqueKey(const std::string& baseName, int ignoreIndex = -1) const
    {
        std::string base = baseName.empty() ? "State" : baseName;

        // 末尾がアンダースコアの場合はそのまま連番を付ける
        if (base.back() == '_')
        {
            for (int n = 0;; ++n)
            {
                std::string candidate = base + std::to_string(n);
                if (!HasKey(candidate, ignoreIndex)) return candidate;
            }
        }

        // 末尾に連番が付いていない場合はそのまま使えるか確認
        if (!HasKey(base, ignoreIndex)) return base;

        // 末尾に連番を付けて重複しない名前を生成
        for (int n = 1;; ++n)
        {
            std::string candidate = base + "_" + std::to_string(n);
            if (!HasKey(candidate, ignoreIndex)) return candidate;
        }
    }

    /// @brief エントリの名前（切替キー）を安全に変更する
    /// @param index 
    /// @param rawNewKey 
    /// @param outError 
    /// @return 
    bool RenameEntry(size_t index, const std::string& rawNewKey, std::string* outError = nullptr)
    {
        // インデックスが範囲外の場合はエラー
        if (index >= entries.size())
        {
            if (outError) *outError = "対象のエントリが見つかりません。";
            return false;
        }

        // 前後の空白を除去（UTF-8日本語でも安全）
        const size_t first = rawNewKey.find_first_not_of(" \t\r\n");
        if (first == std::string::npos)
        {
            if (outError) *outError = "ツリー名は空にできません。";
            return false;
        }

        const size_t last = rawNewKey.find_last_not_of(" \t\r\n");
        const std::string newKey = rawNewKey.substr(first, last - first + 1);

        auto& entry = entries[index];
        const std::string oldKey = entry.key;

        // 変更前と変更後のキーが同じ場合はツリー名のみ同期
        if (oldKey == newKey)
        {
            if (entry.behaviorTree) entry.behaviorTree->SetName(newKey);
            return true;
        }

        // 既に同じ名前が存在する場合はエラー
        if (HasKey(newKey, static_cast<int>(index)))
        {
            if (outError) *outError = "同じツリー名が既に存在します: " + newKey;
            return false;
        }

        // キーを変更
        if (activeKey == oldKey) activeKey = newKey;
        if (pendingKey == oldKey) pendingKey = newKey;
        entry.key = newKey;

        // ビヘイビアツリーの名前も変更
        if (entry.behaviorTree)
        {
            entry.behaviorTree->SetName(newKey);
        }

        return true;
    }

    /// @brief ツリーを切り替える（エディタ停止中は immediate = true で即時反映、プレイ中は pendingKey に予約）
    /// @param key 
    /// @param immediate 
    /// @return 
    bool RequestSwitch(const std::string& key, bool immediate = false)
    {
        // 指定されたキーが存在しない場合は切り替え不可
        if (!FindEntry(key)) return false;

        if (immediate)
        {
            activeKey = key;
            pendingKey.clear();
        }
        else
        {
            if (activeKey == key) pendingKey.clear();
            else pendingKey = key;
        }

        return true;
    }

    /// @brief エントリを安全に削除する
    /// @param index 
    void RemoveEntry(size_t index)
    {
        // インデックスが範囲外の場合は何もしない
        if (index >= entries.size()) return;

        const std::string removedKey = entries[index].key;
        const bool wasActive = (activeKey == removedKey);

        // 削除するエントリのビヘイビアツリーを中断・リセット
        if (entries[index].behaviorTree)
        {
            entries[index].behaviorTree->Abort();
        }

        // 削除するエントリが切替予約中だった場合は pendingKey をクリア
        if (pendingKey == removedKey)
        {
            pendingKey.clear();
        }

        entries.erase(entries.begin() + index);

        // 削除したエントリがアクティブだった場合は先頭へ切り替え
        if (wasActive)
        {
            activeKey = entries.empty() ? "" : entries.front().key;
            if (pendingKey == activeKey) pendingKey.clear();
        }
    }
};

/// @brief BehaviorTreeComponent用の特殊化
template<>
inline void ComponentArray<BehaviorTreeComponent>::PostCopyProcess()
{
    for (auto& btComp : dense_)
    {
        for (auto& entry : btComp.entries)
        {
            // スクリプトランタイムを解放しておく
            entry.ReleaseScriptRuntime();

            // 複製時にビヘイビアツリーをリセットしておく
            entry.behaviorTree.reset();
            entry.isLoadFailed = false;
        }
    }
}


/// @brief 1つのコンボツリー＋専用コンボスクリプトの設定単位
struct ComboTreeEntry
{
    /// @brief デフォルトコンストラクタ
    ComboTreeEntry() = default;

    /// @brief コピーコンストラクタ
    ComboTreeEntry(const ComboTreeEntry& other)
        : key(other.key),
        comboTree(other.comboTree),
        comboScriptHandle(other.comboScriptHandle),
        comboScriptObject(other.comboScriptObject),
        treeFileName(other.treeFileName),
        filePath(other.filePath),
        moduleName(other.moduleName),
        className(other.className),
        isLoadFailed(other.isLoadFailed),
        savedEntityProperties(other.savedEntityProperties),
        savedIntProperties(other.savedIntProperties),
        savedFloatProperties(other.savedFloatProperties),
        savedBoolProperties(other.savedBoolProperties),
        savedVector2Properties(other.savedVector2Properties),
        savedVector3Properties(other.savedVector3Properties),
        savedStringProperties(other.savedStringProperties)
    {
        if (comboScriptObject) comboScriptObject->AddRef();
    }

    /// @brief デストラクタ
    ~ComboTreeEntry()
    {
        if (comboScriptObject)
        {
            comboScriptObject->Release();
            comboScriptObject = nullptr;
        }
    }

    /// @brief コピー代入演算子
    ComboTreeEntry& operator=(const ComboTreeEntry& other)
    {
        if (this == &other) return *this;
        if (comboScriptObject) comboScriptObject->Release();

        key = other.key;
        comboTree = other.comboTree;
        comboScriptHandle = other.comboScriptHandle;
        comboScriptObject = other.comboScriptObject;
        treeFileName = other.treeFileName;
        filePath = other.filePath;
        moduleName = other.moduleName;
        className = other.className;
        isLoadFailed = other.isLoadFailed;
        savedEntityProperties = other.savedEntityProperties;
        savedIntProperties = other.savedIntProperties;
        savedFloatProperties = other.savedFloatProperties;
        savedBoolProperties = other.savedBoolProperties;
        savedVector2Properties = other.savedVector2Properties;
        savedVector3Properties = other.savedVector3Properties;
        savedStringProperties = other.savedStringProperties;

        if (comboScriptObject) comboScriptObject->AddRef();
        return *this;
    }

    /// @brief ムーブコンストラクタ
    ComboTreeEntry(ComboTreeEntry&& other) noexcept
        : key(std::move(other.key)),
        comboTree(std::move(other.comboTree)),
        comboScriptHandle(std::move(other.comboScriptHandle)),
        comboScriptObject(other.comboScriptObject),
        treeFileName(std::move(other.treeFileName)),
        filePath(std::move(other.filePath)),
        moduleName(std::move(other.moduleName)),
        className(std::move(other.className)),
        isLoadFailed(other.isLoadFailed),
        savedEntityProperties(std::move(other.savedEntityProperties)),
        savedIntProperties(std::move(other.savedIntProperties)),
        savedFloatProperties(std::move(other.savedFloatProperties)),
        savedBoolProperties(std::move(other.savedBoolProperties)),
        savedVector2Properties(std::move(other.savedVector2Properties)),
        savedVector3Properties(std::move(other.savedVector3Properties)),
        savedStringProperties(std::move(other.savedStringProperties))
    {
        other.comboScriptObject = nullptr;
    }

    /// @brief ムーブ代入演算子
    ComboTreeEntry& operator=(ComboTreeEntry&& other) noexcept
    {
        if (this == &other) return *this;
        if (comboScriptObject) comboScriptObject->Release();

        key = std::move(other.key);
        comboTree = std::move(other.comboTree);
        comboScriptHandle = std::move(other.comboScriptHandle);
        comboScriptObject = other.comboScriptObject;
        treeFileName = std::move(other.treeFileName);
        filePath = std::move(other.filePath);
        moduleName = std::move(other.moduleName);
        className = std::move(other.className);
        isLoadFailed = other.isLoadFailed;
        savedEntityProperties = std::move(other.savedEntityProperties);
        savedIntProperties = std::move(other.savedIntProperties);
        savedFloatProperties = std::move(other.savedFloatProperties);
        savedBoolProperties = std::move(other.savedBoolProperties);
        savedVector2Properties = std::move(other.savedVector2Properties);
        savedVector3Properties = std::move(other.savedVector3Properties);
        savedStringProperties = std::move(other.savedStringProperties);

        other.comboScriptObject = nullptr;
        return *this;
    }


    /// @brief スクリプトランタイムを解放する
    void ReleaseScriptRuntime()
    {
        if (comboScriptObject)
        {
            comboScriptObject->Release();
            comboScriptObject = nullptr;
        }
    }


    /// @brief 切り替え用の識別キー
    std::string key = "Default";

    /// @brief コンボツリー本体
    std::shared_ptr<ComboTree> comboTree = nullptr;

    /// @brief コンボ専用スクリプトのハンドル
    Detail::ScriptHandle comboScriptHandle = Detail::ScriptHandle::Invalid();

    /// @brief コンボ専用スクリプトのインスタンス
    asIScriptObject* comboScriptObject = nullptr;

    /// @brief コンボツリーのファイル名
    std::string treeFileName = "";

    /// @brief スクリプトのファイルパス
    std::string filePath = "";

    /// @brief スクリプトのモジュール名
    std::string moduleName = "";

    /// @brief スクリプトのクラス名
    std::string className = "";

    // @brief コンボツリーのロードに失敗したかどうかのフラグ
    bool isLoadFailed = false;

    // インスペクターから編集したpublic変数の保存領域
    std::unordered_map<std::string, Entity> savedEntityProperties;
    std::unordered_map<std::string, int> savedIntProperties;
    std::unordered_map<std::string, float> savedFloatProperties;
    std::unordered_map<std::string, bool> savedBoolProperties;
    std::unordered_map<std::string, Vector2> savedVector2Properties;
    std::unordered_map<std::string, Vector3> savedVector3Properties;
    std::unordered_map<std::string, std::string> savedStringProperties;
};

/// @brief コンボツリーコンポーネント
struct ComboTreeComponent
{
    /// @brief コンボツリーのエントリリスト（複数のツリーを切り替え可能）
    std::vector<ComboTreeEntry> entries;

    /// @brief 現在アクティブなエントリのキー（初期状態も兼ねる）
    std::string activeKey = "";

    /// @brief 次フレーム冒頭で切り替える予約キー
    std::string pendingKey = "";

    /// @brief キーでエントリを検索
    /// @param key 
    /// @return 
    ComboTreeEntry* FindEntry(const std::string& key)
    {
        for (auto& entry : entries)
        {
            if (entry.key == key) return &entry;
        }
        return nullptr;
    }

    /// @brief キーでエントリを検索（const版）
    /// @param key 
    /// @return 
    const ComboTreeEntry* FindEntry(const std::string& key) const
    {
        for (const auto& entry : entries)
        {
            if (entry.key == key) return &entry;
        }
        return nullptr;
    }

    /// @brief 現在アクティブなエントリを取得
    ComboTreeEntry* GetActiveEntry()
    {
        return FindEntry(activeKey);
    }

    /// @brief 現在アクティブなエントリを取得（const版）
    const ComboTreeEntry* GetActiveEntry() const
    {
        return FindEntry(activeKey);
    }

    /// @brief 指定キーが既に存在するか確認（ignoreIndex で自分自身を除外可能）
    /// @param key 
    /// @param ignoreIndex 
    /// @return 
    bool HasKey(const std::string& key, int ignoreIndex = -1) const
    {
        for (size_t i = 0; i < entries.size(); ++i)
        {
            if (static_cast<int>(i) == ignoreIndex) continue;
            if (entries[i].key == key) return true;
        }
        return false;
    }

    /// @brief 重複しないツリー名（キー）を生成する
    /// @param baseName 
    /// @param ignoreIndex 
    /// @return 
    std::string GenerateUniqueKey(const std::string& baseName, int ignoreIndex = -1) const
    {
        std::string base = baseName.empty() ? "State" : baseName;

        // 末尾がアンダースコアの場合はそのまま連番を付ける
        if (base.back() == '_')
        {
            for (int n = 0;; ++n)
            {
                std::string candidate = base + std::to_string(n);
                if (!HasKey(candidate, ignoreIndex)) return candidate;
            }
        }

        // 末尾に連番が付いていない場合はそのまま使えるか確認
        if (!HasKey(base, ignoreIndex)) return base;

        // 末尾に連番を付けて重複しない名前を生成
        for (int n = 1;; ++n)
        {
            std::string candidate = base + "_" + std::to_string(n);
            if (!HasKey(candidate, ignoreIndex)) return candidate;
        }
    }

    /// @brief エントリの名前（切替キー）を安全に変更する
    /// @param index 
    /// @param rawNewKey 
    /// @param outError 
    /// @return 
    bool RenameEntry(size_t index, const std::string& rawNewKey, std::string* outError = nullptr)
    {
        // インデックスが範囲外の場合はエラー
        if (index >= entries.size())
        {
            if (outError) *outError = "対象のエントリが見つかりません。";
            return false;
        }

        // 前後の空白を除去（UTF-8日本語でも安全）
        const size_t first = rawNewKey.find_first_not_of(" \t\r\n");
        if (first == std::string::npos)
        {
            if (outError) *outError = "ツリー名は空にできません。";
            return false;
        }

        const size_t last = rawNewKey.find_last_not_of(" \t\r\n");
        const std::string newKey = rawNewKey.substr(first, last - first + 1);

        // 変更後のキーが空文字列の場合はエラー
        auto& entry = entries[index];
        const std::string oldKey = entry.key;

        // 変更前と変更後のキーが同じ場合は何もしない
        if (oldKey == newKey)
        {
            if (entry.comboTree) entry.comboTree->SetName(newKey);
            return true;
        }

        // 既に同じ名前が存在する場合はエラー
        if (HasKey(newKey, static_cast<int>(index)))
        {
            if (outError) *outError = "同じツリー名が既に存在します: " + newKey;
            return false;
        }

        // キーを変更
        if (activeKey == oldKey) activeKey = newKey;
        if (pendingKey == oldKey) pendingKey = newKey;
        entry.key = newKey;

        // コンボツリーの名前も変更
        if (entry.comboTree)
        {
            entry.comboTree->SetName(newKey);
        }

        return true;
    }

    /// @brief ツリーを切り替える（エディタ停止中は immediate = true で即時反映、プレイ中は pendingKey に予約）
    /// @param key 
    /// @param immediate 
    /// @return 
    bool RequestSwitch(const std::string& key, bool immediate = false)
    {
        // 指定されたキーが存在しない場合は切り替え不可
        if (!FindEntry(key)) return false;

        // immediate = true の場合は即時切り替え、false の場合は pendingKey に予約
        if (immediate)
        {
            activeKey = key;
            pendingKey.clear();
        }
        else
        {
            // 予約キーが既にアクティブキーと同じ場合は pendingKey をクリア
            if (activeKey == key) pendingKey.clear();
            else pendingKey = key;
        }

        return true;
    }

    /// @brief エントリを安全に削除する
    /// @param index 
    void RemoveEntry(size_t index)
    {
        // インデックスが範囲外の場合は何もしない
        if (index >= entries.size()) return;

        // 削除するエントリのキーとアクティブ状態を保存
        const std::string removedKey = entries[index].key;
        const bool wasActive = (activeKey == removedKey);

        // 削除するエントリのコンボツリーをリセット
        if (entries[index].comboTree)
        {
            entries[index].comboTree->Reset();
        }

        // 削除するエントリがアクティブだった場合は、アクティブキーをクリア
        if (pendingKey == removedKey)
        {
            pendingKey.clear();
        }

        // エントリを削除
        entries.erase(entries.begin() + index);

        // 削除したエントリがアクティブだった場合は、先頭のエントリをアクティブにする（存在しない場合は空文字列）
        if (wasActive)
        {
            activeKey = entries.empty() ? "" : entries.front().key;
        }
    }
};

/// @brief ComboTreeComponent用の特殊化
template<>
inline void ComponentArray<ComboTreeComponent>::PostCopyProcess()
{
    for (auto& comboComp : dense_)
    {
        for (auto& entry : comboComp.entries)
        {
            // スクリプトランタイムを解放しておく
            entry.ReleaseScriptRuntime();

            // 複製時にコンボツリーをリセットしておく
            entry.comboTree.reset();
            entry.isLoadFailed = false;
        }
    }
}
