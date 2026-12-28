#pragma once
#include <memory>
#include <angelscript.h>

#include "Log/Logger/Logger.hpp"
#include "WinApp/WinApp.hpp"
#include "DXDebug/DXDebug.hpp"
#include "Script/ScriptSystem/ScriptSystem.hpp"
#include "ComboTree/ComboTreeSystem/ComboTreeSystem.hpp"
#include "BehaviorTree/BehaviorTreeSystem/BehaviorTreeSystem.hpp"
#include "ECS/RegistryECS/RegistryECS.hpp"
#include "ECS/ECSSerializer/ECSSerializer.hpp"
#include "RenderContext/RenderContext.hpp"
#include "Audio/AudioSystem/AudioSystem.hpp"
#include "Collision/CollisionSystem/CollisionSystem.hpp"
#include "Input/Input.hpp"

// ゲームの状態
enum class PlayState
{
	// 編集中
	Editor,

	// ゲームプレイ中
	Playing,

	// 一時停止
	Paused
};

// エンジンの設定
struct EngineConfig
{
    // スクリーン横幅
    int32_t screenWidth = 1280;

    // スクリーン縦幅
    int32_t screenHeight = 720;

    // ウィンドウタイトル
    std::string title = "Game";

    // ビヘイビアツリーエディタの有効化フラグ
    bool enableBehaviorTree = false;

    // コンボツリーエディタの有効化フラグ
    bool enableComboTree = false;
};

/// @brief エンジン
class Engine
{
public:

	/// @brief パスキー
	struct PassKey
	{
		PassKey() = default;
		friend Engine;
	};

	/// @brief パスキーを受け取るコンストラクタ
	/// @param  
	explicit Engine(PassKey) {}


public:

	/// @brief デストラクタ
	~Engine();

	/// @brief インスタンスを取得する
	/// @param screenWidth 
	/// @param screenHeight 
	/// @param title 
	/// @return 
	static Engine* GetInstance(const EngineConfig& config);

	/// @brief インスタンスを取得する
	/// @return 
	static Engine* GetInstance();

	/// @brief ゲームループ
	/// @return 
	bool GameLoop() { return winApp_->ProcessMessage(); }

    /// @brief ゲームがプレイ中かどうかを取得する
    /// @return 
    bool IsPlaying() const { return playState_ == PlayState::Playing; }

	/// @brief クライアント領域の横幅を取得する
	/// @return 
	int32_t GetClientWidth() const { return winApp_->GetClientWidth(); }

	/// @brief クライアント領域の縦幅を取得する
	/// @return 
	int32_t GetClientHeight() const { return winApp_->GetClientHeight(); }

	/// @brief 最大バッファ数を取得する
	/// @return 
	uint32_t GetMaxBufferCount() const { return renderContext_->GetMaxBufferCount(); }

	/// @brief フレームインデックスを取得する
	/// @return 
	uint32_t GetFrameIndex() const { return renderContext_->GetFrameIndex(); }

	/// @brief 新フレーム処理
	void NewFrame();

	/// @brief 描画後処理
	void PostDraw();

	/// @brief GPUの処理が完了するまで待機する
	void WaitForGPU() { renderContext_->WaitForGPU(); }

	/// @brief ログ出力
	/// @brief level
	/// @param log 
	void Log(LogLevel level, const std::string& log) { logger_->Logging(level, log); }

    /// @brief ロガーを取得する
    /// @return 
    Detail::Logger* GetLogger() { return logger_.get(); }

	/// @brief ウィンドウを閉じる
	void CloseWindow() { winApp_->Close(); }

	/// @brief ゲームを停止する
	void StopExecution();

    /// @brief デルタタイムを取得する
    /// @return 
    float GetDeltaTime() const { return deltaTime_; }

    /// @brief タイムスケールの影響を受けない実経過デルタタイムを取得する
    /// @return 
    float GetUnscaledDeltaTime() const { return unscaledDeltaTime_; }

    /// @brief デルタタイムをリセットする
    void ResetDeltaTime();

    /// @brief ベースのタイムスケールを設定する（永続スロー・倍速用）
    /// @param scale 
    void SetTimeScale(float scale);

    /// @brief ベースのタイムスケールを取得する
    /// @return 
    float GetBaseTimeScale() const { return baseTimeScale_; }

    /// @brief ヒットストップ等を含めた現在の最終タイムスケールを取得する
    /// @return 
    float GetTimeScale() const { return currentTimeScale_; }

    /// @brief ヒットストップ / 一時スローモーションを開始する
    /// @param duration 
    /// @param timeScale 
    /// @param recoveryDuration 
    void StartHitStop(float duration, float timeScale = 0.0f, float recoveryDuration = 0.0f);

    /// @brief 実行中のヒットストップ / 一時スローモーションを即座に解除する
    void StopHitStop();

    /// @brief ヒットストップ / 一時スローモーション中かどうかを取得する
    /// @return 
    bool IsHitStopActive() const { return isHitStopActive_; }

    /// @brief タイムスケールとヒットストップをすべて初期状態（1.0f）に戻す
    void ResetTimeScale();

	/// @brief ECSレジストリを取得する
	/// @return 
	Detail::RegistryECS* GetRegistryECS() { return registry_.get(); }

    /// @brief コリジョンシステムを取得する
    /// @return 
    Detail::CollisionSystem* GetCollisionSystem() { return collisionSystem_.get(); }

	/// @brief Entity
	/// @return 
	Entity CreateEntity() { return registry_->CreateEntity(); }

	/// @brief レンダーパスを作成する
	/// @param priority 
	/// @param blendMode 
	/// @param drawFunc 
	/// @return 
	Entity CreatePass(int priority, BlendMode blendMode) { return renderContext_->CreatePass(priority, blendMode); }

	/// @brief レンダー3Dエンティティを作成する
	/// @return 
	Entity CreateRender3DEntity() { return renderContext_->CreateRender3DEntity(); }

	/// @brief モデルエンティティを作成する
	/// @param modelHandle 
	/// @return 
	Entity CreateModelEntity(Detail::ModelHandle modelHandle) { return renderContext_->CreateModelEntity(modelHandle); }

    /// @brief モデルプレハブエンティティを作成する
    /// @param modelHandle 
    /// @param instanceCount 
    /// @return 
    Entity CreateModelPrefabEntity(Detail::ModelHandle modelHandle, uint32_t instanceCount) { return renderContext_->CreateModelPrefabEntity(modelHandle, instanceCount); }

    /// @brief プレハブのインスタンスを作成する
    /// @param prefabEntity 
    /// @return 
    Entity InstantiatePrefab(Entity prefabEntity) { return renderContext_->InstantiatePrefab(prefabEntity); }

	/// @brief カメラエンティティを作成する
	/// @return 
	Entity CreateCameraEntity() { return renderContext_->CreateCameraEntity(); }

	/// @brief Skyboxエンティティを作成する
	/// @return 
	Entity CreateSkyboxEntity() { return renderContext_->CreateSkyboxEntity(); }

    /// @brief ポストエフェクトエンティティを作成する
    /// @param name 
    /// @return 
    Entity CreatePostEffectEntity(const std::string& name) { return renderContext_->CreatePostEffectEntity(name); }

	/// @brief オーディオエンティティを作成する
	/// @param audioHandle 
	/// @param volume 
	/// @param pitch 
	/// @param isLoop 
	/// @return 
	Entity CreateAudioEntity(Detail::AudioHandle audioHandle, float volume = 0.5f, float pitch = 1.0f, bool isLoop = false) { return audioSystem_->CreateAudioEntity(audioHandle, volume, pitch, isLoop); }

	/// @brief 平行光源エンティティを作成する
	/// @param direction 
	/// @param color 
	/// @param intensity 
	/// @param isCastShadow 
	/// @return 
	Entity CreateDirectionalLightEntity(const Vector3& position, const Vector3& direction, const Vector4& color, float intensity, bool isCastShadow) { return renderContext_->CreateDirectionalLightEntity(position, direction, color, intensity, isCastShadow); }

	/// @brief ポイントライトエンティティを作成する
	/// @param position 
	/// @param color 
	/// @param intensity 
	/// @param radius 
	/// @param decay 
	/// @return 
	Entity CreatePointLightEntity(const Vector3& position, const Vector4& color, float intensity, float radius, float decay) { return renderContext_->CreatePointLightEntity(position, color, intensity, radius, decay); }

	/// @brief スポットライトエンティティを作成する
	/// @param position 
	/// @param direction 
	/// @param color 
	/// @param intensity 
	/// @param radius 
	/// @param decay 
	/// @param cosAngle 
	/// @param cosFalloffStart 
	/// @return 
	Entity CreateSpotLightEntity(const Vector3& position, const Vector3& direction, const Vector4& color, float intensity, float radius, float decay, float cosAngle, float cosFalloffStart) { return renderContext_->CreateSpotLightEntity(position, direction, color, intensity, radius, decay, cosAngle, cosFalloffStart); }

	/// @brief テクスチャを読み込む
	/// @param filePath 
	/// @return 
	Detail::TextureHandle LoadTexture(const std::string& filePath) { return renderContext_->LoadTexture(filePath); }

	/// @brief モデルを読み込む
	/// @param filePath 
	/// @return 
	Detail::ModelHandle LoadModel(const std::string& filePath) { return renderContext_->LoadModel(filePath); }

	/// @brief スケルトンを読み込む
	/// @param filePath 
	/// @return 
	Detail::SkeletonHandle LoadSkeleton(const std::string& filePath) { return renderContext_->LoadSkeleton(filePath); }

	/// @brief レンダーコンテキストを取得する
	/// @return 
	Detail::RenderContext* GetRenderContext() { return renderContext_.get(); }

    /// @brief レンダーシステムを取得する
    /// @return 
    Detail::RenderSystem* GetRenderSystem() { return renderContext_->GetRenderSystem(); }

    /// @brief カメラシステムを取得する
    /// @return 
    Detail::CameraSystem* GetCameraSystem() { return renderContext_->GetCameraSystem(); }

	/// @brief PSOエディタを取得する
	/// @return 
	Detail::PSOEditor* GetPSOEditor() { return renderContext_->GetPSOEditor(); }

	/// @brief 入力処理を取得する
	/// @return 
	Detail::Input* GetInput() { return input_.get(); }

	/// @brief オーディオシステムを取得する
	/// @return 
	Detail::AudioSystem* GetAudioSystem() { return audioSystem_.get(); }

	/// @brief スクリプトシステムを取得する
	/// @return 
	Detail::ScriptSystem* GetScriptSystem() const { return scriptSystem_.get(); }

	/// @brief テクスチャファイルがドロップされたときの処理
	/// @param filePath 
	void OnTextureDropped(const std::string& filePath) { renderContext_->OnTextureDropped(filePath); }

	/// @brief オーディオを読み込む
	/// @param filePath 
	/// @return 
	Detail::AudioHandle LoadAudio(const std::string& filePath) { return audioSystem_->Load(filePath); }


	/// @brief プレイ状態を取得
	/// @return 
	PlayState GetPlayState() const { return playState_; }

	/// @brief プレイ状態を設定
	/// @param state 
    void SetPlayState(PlayState state);

	/// @brief ECSレジストリを設定する
	/// @param registry 
	void SetRegistryECS(std::unique_ptr<Detail::RegistryECS> registry) { registry_ = std::move(registry); }

	/// @brief ECSレジストリの復元を予約する
	/// @param registry 
	void QueueRestoreRegistry(std::unique_ptr<Detail::RegistryECS> registry) { pendingRestoreRegistry_ = std::move(registry); }



	/// @brief 現在のECS状態をファイル（JSON / BIN）に保存する
	/// @param sceneName 
	/// @return 
	bool SaveScene(const std::string& sceneName = "Scene") { return Detail::ToJson(registry_.get(), sceneName); }

	/// @brief JSONからECS状態を読み込む
	/// @param sceneName 
	/// @return 
	bool LoadSceneFromJSON(const std::string& sceneName = "Scene") { return Detail::LoadJson(registry_.get(), sceneName); }

	/// @brief バイナリからECS状態を読み込む（Cookedデータ用）
	/// @param sceneName 
	/// @return 
	bool LoadSceneFromBinary(const std::string& sceneName = "Scene") { return Detail::LoadBin(registry_.get(), sceneName); }

	/// @brief スクリプトエンジンを登録する
	/// @param moduleName 
	/// @param scriptClass 
	/// @param scriptPath 
	/// @return 
	Detail::ScriptHandle BuildScriptModule(const std::string& moduleName, const std::string& scriptClass, const std::string& scriptPath) { return scriptSystem_->BuildScriptModule(moduleName, scriptClass, scriptPath); }

    /// @brief ECSエディタを取得する
    /// @return 
    Detail::AssetsWindow* GetAssetsWindow() { return renderContext_->GetECSEditor()->GetAssetsWindow(); }

    /// @brief プレハブレンダーシステムを取得する
    /// @return 
    Detail::PrefabRenderSystem* GetPrefabRenderSystem() { return renderContext_->GetPrefabRenderSystem(); }

    /// @brief 次のフレームで破棄するための予約用エンティティを追加する
    /// @param entity 
    void QueueDestroyEntity(Entity entity) { pendingDestroyEntities_.push_back(entity); }



private:

	/// @brief インスタンス
	static std::unique_ptr<Engine> sInstance_;

	/// @brief コンストラクタ
	Engine() = default;
	Engine(const Engine&) = delete;
	Engine& operator=(const Engine&) = delete;


private:

	/// @brief 初期化
	/// @param screenWidth 
	/// @param screenHeight 
	/// @param title 
	void Initialize(const EngineConfig& config);

    /// @brief タイムスケールを更新する
    void UpdateTimeScale();

    /// @brief ワールドタイムを更新する
    void UpdateWorldTime();

    /// @brief シェイクを更新する
    void UpdateShake();

private:

	/// @brief ロガー
	std::unique_ptr<Detail::Logger> logger_;

	/// @brief スクリプトシステム
	std::unique_ptr<Detail::ScriptSystem> scriptSystem_;

    /// @brief コンボツリーシステム
    std::unique_ptr<Detail::ComboTreeSystem> comboTreeSystem_;

    /// @brief ビヘイビアツリーシステム
    std::unique_ptr<Detail::BehaviorTreeSystem> behaviorTreeSystem_;

    /// @brief コリジョンシステム
    std::unique_ptr<Detail::CollisionSystem> collisionSystem_;

	/// @brief ウィンドウアプリケーション
	std::unique_ptr<Detail::WinApp> winApp_;

	/// @brief ECSレジストリ
	std::unique_ptr<Detail::RegistryECS> registry_;

	/// @brief 入力処理
	std::unique_ptr<Detail::Input> input_;

	/// @brief オーディオシステム
	std::unique_ptr<Detail::AudioSystem> audioSystem_;


#ifdef _DEBUG

	/// @brief DirectXデバッグ
	std::unique_ptr<Detail::DXDebug> dxDebug_;

#endif

	/// @brief レンダーコンテキスト
	std::unique_ptr<Detail::RenderContext> renderContext_;



	// ゲームの状態
	PlayState playState_ = PlayState::Playing;

	// 次のフレームで差し替えるための予約用レジストリ
	std::unique_ptr<Detail::RegistryECS> pendingRestoreRegistry_ = nullptr;

    // @brief 次のフレームで破棄するための予約用エンティティリスト
    std::vector<Entity> pendingDestroyEntities_;


private:

    // 前回のフレームの時間
    std::chrono::steady_clock::time_point lastTime_;

    // デルタタイム（秒・タイムスケール適用済み）
    float deltaTime_ = 0.0f;

    // タイムスケール非適用の実経過デルタタイム（秒）
    float unscaledDeltaTime_ = 0.0f;

    // 最大デルタタイム（秒）
    const float maxDeltaTime_ = 0.1f;

    // ベースとなるタイムスケール（通常1.0f）
    float baseTimeScale_ = 1.0f;

    // ヒットストップを含めた現在の最終タイムスケール
    float currentTimeScale_ = 1.0f;

    // ヒットストップ / 一時スローモーションの有効フラグ
    bool isHitStopActive_ = false;

    // ヒットストップ / 一時スローモーションの残り時間（0.0f以上で有効）
    float hitStopTimer_ = 0.0f;

    // ヒットストップ / 一時スローモーションの時間倍率（0.0f以上でスロー）
    float hitStopTimeScale_ = 0.0f;

    // ヒットストップ回復時間（0.0f以上で回復中）
    float hitStopRecoveryDuration_ = 0.0f;

    // ヒットストップ回復タイマー（0.0f以上で回復中）
    float hitStopRecoveryTimer_ = 0.0f;
};

