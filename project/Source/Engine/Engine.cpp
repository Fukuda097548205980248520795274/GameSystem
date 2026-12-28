#include "Engine.hpp"
#include "Func/CrashHandler/CrashHandler.hpp"
#include <scriptstdstring/scriptstdstring.h>

#pragma comment(lib,"winmm.lib")
#pragma comment(lib,"Dbghelp.lib")
#pragma comment(lib,"d3d12.lib")
#pragma comment(lib,"dxgi.lib")
#pragma comment(lib,"dxguid.lib")
#pragma comment(lib,"dxcompiler.lib")
#pragma comment(lib, "dinput8.lib")
#pragma comment(lib, "xinput.lib")
#pragma comment(lib, "Mf.lib")
#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "Mfreadwrite.lib")
#pragma comment(lib, "mfuuid.lib")
#pragma comment(lib, "xaudio2.lib")

// インスタンス
std::unique_ptr<Engine> Engine::sInstance_ = nullptr;

/// @brief デストラクタ
Engine::~Engine()
{
	// レンダーコンテキストを破棄
	renderContext_.reset();
	renderContext_ = nullptr;

#ifdef _DEBUG
	// DirectXデバッグを破棄
	dxDebug_.reset();
	dxDebug_ = nullptr;
#endif

	// オーディオシステムを破棄
	audioSystem_.reset();
	audioSystem_ = nullptr;

	// 入力処理を破棄
	input_.reset();
	input_ = nullptr;

    // コリジョンシステムを破棄
    collisionSystem_.reset();
    collisionSystem_ = nullptr;

    // ビヘイビアツリーシステムを破棄
    behaviorTreeSystem_.reset();
    behaviorTreeSystem_ = nullptr;

    // コンボツリーシステムを破棄
    comboTreeSystem_.reset();
    comboTreeSystem_ = nullptr;

	// スクリプトシステムを破棄
	scriptSystem_.reset();
	scriptSystem_ = nullptr;

	// ECSレジストリを破棄
	registry_.reset();
	registry_ = nullptr;

	// ウィンドウアプリケーションを破棄
	winApp_.reset();
	winApp_ = nullptr;

	// ロガーを破棄
	logger_.reset();
	logger_ = nullptr;

	// COM終了
	CoUninitialize();
}

/// @brief インスタンスを取得する
/// @param screenWidth 
/// @param screenHeight 
/// @param title 
/// @return 
Engine* Engine::GetInstance(const EngineConfig& config)
{
	if (!sInstance_)
	{
		sInstance_ = std::make_unique<Engine>(PassKey());
		sInstance_->Initialize(config);
	}

	return sInstance_.get();
}

/// @brief インスタンスを取得する
/// @return 
Engine* Engine::GetInstance()
{
	if (!sInstance_)
		return nullptr;

	return sInstance_.get();
}

/// @brief 新フレーム処理
void Engine::NewFrame()
{
    // 現在の時間を取得
    auto currentTime = std::chrono::steady_clock::now();

    // 前回のフレームからの実経過時間を計算
    std::chrono::duration<float> elapsedTime = currentTime - lastTime_;
    unscaledDeltaTime_ = elapsedTime.count();
    lastTime_ = currentTime;

    // ブレークポイントなどで長時間停止した場合のスパイクを防ぐ
    if (unscaledDeltaTime_ > maxDeltaTime_)
    {
        unscaledDeltaTime_ = 1.0f / 60.0f;
    }

    // プレイ中のみヒットストップ・タイムスケールを更新し、デルタタイムへ反映する
    if (playState_ == PlayState::Playing)
    {
        UpdateTimeScale();
        deltaTime_ = unscaledDeltaTime_ * currentTimeScale_;
    }
    else
    {
        // エディタ・一時停止中はエディタ操作に影響が出ないよう実時間を使用
        deltaTime_ = unscaledDeltaTime_;
    }

    // 予約用レジストリが存在する場合、差し替えを行う
    if (pendingRestoreRegistry_)
    {
        registry_ = std::move(pendingRestoreRegistry_);
        pendingRestoreRegistry_ = nullptr;
        pendingDestroyEntities_.clear();

        // シーン復元時にヒットストップ・タイムスケールをリセットする
        ResetTimeScale();

        // 復元後のレジストリに残った再生ハンドルも含めて停止・クリアする
        if (audioSystem_)
        {
            audioSystem_->StopAllAudio();
        }

        // 復元後のレジストリに各種リソース解放・カウント減算コールバックを再登録
        renderContext_->BindRegistryCallbacks(registry_.get());

        // コリジョンシステムの履歴をクリアする
        collisionSystem_->Clear();

        // 衝突イベントのコールバックを設定する
        collisionSystem_->SetOnCollisionCallback([this](const Detail::CollisionEvent& ev) {scriptSystem_->OnCollision(ev);});
    }

    // 全ての入力情報を取得する
    input_->CheckInputInfo();

    // オーディオシステムの更新
    audioSystem_->Update();

    // 新フレーム処理
    renderContext_->NewFrame();

    // ウィンドウアプリケーションの更新
    winApp_->Update();
}

/// @brief 描画後処理
void Engine::PostDraw()
{
	// ゲームプレイ中の処理
	if (playState_ == PlayState::Playing)
	{
        // ワールドタイムの更新
        UpdateWorldTime();

        // シェイクの更新
        UpdateShake();

		// スクリプトシステムの更新
		scriptSystem_->Update(registry_.get());

        // コンボツリーシステムの更新
        comboTreeSystem_->Update(registry_.get());

        // ビヘイビアツリーシステムの更新
        behaviorTreeSystem_->Update(registry_.get());

        // コリジョンシステムの更新
        collisionSystem_->Update(registry_.get());

        // 予約用エンティティの破棄
        if (!pendingDestroyEntities_.empty())
        {
            for (Entity e : pendingDestroyEntities_)
            {
                registry_->DestroyEntity(e);
            }
            pendingDestroyEntities_.clear();
        }
	}

	// 描画後処理
	renderContext_->PostDraw();

	// 全ての入力情報をコピーする
	input_->CopyInputInfo();
}

/// @brief ゲームを停止する
void Engine::StopExecution()
{
#ifdef DEVELOPMENT

	// 開発時はエディタ状態に戻して実行を停止する
	playState_ = PlayState::Editor;
	if (logger_) logger_->Logging(LogLevel::Warning, "スクリプトエラーにより実行を停止し、エディタモードに戻りました。");
#else

    // 終了前に全サウンドを停止する
    if (audioSystem_) audioSystem_->StopAllAudio();

	// リリース版ではウィンドウを閉じる
	if (logger_) logger_->Logging(LogLevel::Error, "致命的なエラーが発生したため、アプリケーションを終了します。");
	CloseWindow(); // ウィンドウアプリケーションに終了要求を送る

#endif
}

/// @brief デルタタイムをリセットする
void Engine::ResetDeltaTime()
{
    // 前回のフレームの時間を現在の時間に更新
    lastTime_ = std::chrono::steady_clock::now();

    // タイムスケールの影響を受けない実経過デルタタイムを初期化（60FPS相当）
    unscaledDeltaTime_ = 1.0f / 60.0f;

    // デルタタイムを初期化（60FPS相当）
    deltaTime_ = 1.0f / 60.0f;
}

/// @brief ベースのタイムスケールを設定する（永続スロー・倍速用）
/// @param scale 
void Engine::SetTimeScale(float scale)
{
    baseTimeScale_ = std::max(0.0f, scale);

    // ヒットストップが有効でない場合、現在のタイムスケールを更新する
    if (!isHitStopActive_)
    {
        currentTimeScale_ = baseTimeScale_;

        // デルタタイムを更新する
        if (playState_ == PlayState::Playing)
        {
            deltaTime_ = unscaledDeltaTime_ * currentTimeScale_;
        }
    }
}

/// @brief ヒットストップ / 一時スローモーションを開始する
/// @param duration 
/// @param timeScale 
/// @param recoveryDuration 
void Engine::StartHitStop(float duration, float timeScale, float recoveryDuration)
{
    duration = std::max(0.0f, duration);
    timeScale = std::max(0.0f, timeScale);
    recoveryDuration = std::max(0.0f, recoveryDuration);

    // 持続時間も復帰時間も0なら解除扱い
    if (duration <= 0.0f && recoveryDuration <= 0.0f)
    {
        StopHitStop();
        return;
    }

    // ヒットストップを有効化
    isHitStopActive_ = true;
    hitStopTimer_ = duration;
    hitStopTimeScale_ = timeScale;
    hitStopRecoveryDuration_ = recoveryDuration;
    hitStopRecoveryTimer_ = (duration <= 0.0f) ? recoveryDuration : 0.0f;

    // 呼び出したフレーム内（後続のComboTree/BehaviorTree等）にも即座に反映する
    currentTimeScale_ = baseTimeScale_ * hitStopTimeScale_;
    if (playState_ == PlayState::Playing)
    {
        deltaTime_ = unscaledDeltaTime_ * currentTimeScale_;
    }
}

/// @brief 実行中のヒットストップ / 一時スローモーションを即座に解除する
void Engine::StopHitStop()
{
    isHitStopActive_ = false;
    hitStopTimer_ = 0.0f;
    hitStopRecoveryDuration_ = 0.0f;
    hitStopRecoveryTimer_ = 0.0f;
    currentTimeScale_ = baseTimeScale_;

    // 呼び出したフレーム内（後続のComboTree/BehaviorTree等）にも即座に反映するs
    if (playState_ == PlayState::Playing)
    {
        deltaTime_ = unscaledDeltaTime_ * currentTimeScale_;
    }
}

/// @brief タイムスケールとヒットストップをすべて初期状態（1.0f）に戻す
void Engine::ResetTimeScale()
{
    baseTimeScale_ = 1.0f;
    StopHitStop();
}

/// @brief プレイ状態を設定
/// @param state 
void Engine::SetPlayState(PlayState state)
{
    PlayState prevState = playState_;
    playState_ = state;

    // エディタモードに切り替わった場合、音声停止とタイムスケールリセットを行う
    if (prevState != PlayState::Editor && state == PlayState::Editor)
    {
        ResetTimeScale();

        if (audioSystem_)
        {
            audioSystem_->StopAllAudio();
        }
    }
}

/// @brief 初期化
/// @param screenWidth 
/// @param screenHeight 
/// @param title
void Engine::Initialize(const EngineConfig& config)
{
	// エンジンの状態を初期化
#ifdef DEVELOPMENT
	playState_ = PlayState::Editor;
#endif

	// 例外が発生したときに起動する
	Detail::InitializeCrashHandler();

	// COM初期化
	CoInitializeEx(0, COINIT_MULTITHREADED);

	// ロガーを作成
	logger_ = std::make_unique<Detail::Logger>();

	// ウィンドウアプリケーションを作成
	winApp_ = std::make_unique<Detail::WinApp>();
	winApp_->Initialize(config.screenWidth, config.screenHeight, config.title);

	// ドロップされたファイルを処理するコールバック関数を設定
	winApp_->SetDropCallback([this](const std::string& filePath) 
		{
			renderContext_->OnTextureDropped(filePath); 
		}
	);


	// ECSレジストリを作成
	registry_ = std::make_unique<Detail::RegistryECS>();

	// スクリプトシステムを作成
	scriptSystem_ = std::make_unique<Detail::ScriptSystem>();

    // コンボツリーシステムを作成
    comboTreeSystem_ = std::make_unique<Detail::ComboTreeSystem>();

    // ビヘイビアツリーシステムを作成
    behaviorTreeSystem_ = std::make_unique<Detail::BehaviorTreeSystem>();

    // コリジョンシステムを作成 
    collisionSystem_ = std::make_unique<Detail::CollisionSystem>();

    // 衝突イベントのコールバックを設定する
    collisionSystem_->SetOnCollisionCallback([this](const Detail::CollisionEvent& ev) {scriptSystem_->OnCollision(ev);});

	// 入力処理を作成
	input_ = std::make_unique<Detail::Input>(winApp_.get());

	// オーディオシステムを作成
	audioSystem_ = std::make_unique<Detail::AudioSystem>();

	// DirectXデバッグのポインタ
	Detail::DXDebug* dxDebug = nullptr;

#ifdef _DEBUG
	// DirectXデバッグを作成
	dxDebug_ = std::make_unique<Detail::DXDebug>();
	dxDebug = dxDebug_.get();
#endif

	// レンダーコンテキストを作成
	renderContext_ = std::make_unique<Detail::RenderContext>();
	renderContext_->Initialize(winApp_.get(), dxDebug, registry_.get(), logger_.get(), config);

    // デルタタイムを初期化
    ResetDeltaTime();
}

/// @brief タイムスケールを更新する
void Engine::UpdateTimeScale()
{
    // タイムスケールの影響を受けない実経過デルタタイムを取得
    if (!isHitStopActive_)
    {
        currentTimeScale_ = baseTimeScale_;
        return;
    }

    // 維持フェーズ
    if (hitStopTimer_ > 0.0f)
    {
        currentTimeScale_ = baseTimeScale_ * hitStopTimeScale_;
        hitStopTimer_ -= unscaledDeltaTime_;

        if (hitStopTimer_ <= 0.0f)
        {
            hitStopTimer_ = 0.0f;
            if (hitStopRecoveryDuration_ > 0.0f)
            {
                hitStopRecoveryTimer_ = hitStopRecoveryDuration_;
            }
            else
            {
                isHitStopActive_ = false;
                currentTimeScale_ = baseTimeScale_;
            }
        }
        return;
    }

    // 元の速度への滑らかな復帰フェーズ（スローモーション終了時など）
    if (hitStopRecoveryTimer_ > 0.0f && hitStopRecoveryDuration_ > 0.0f)
    {
        hitStopRecoveryTimer_ -= unscaledDeltaTime_;
        float t = 1.0f - std::clamp(hitStopRecoveryTimer_ / hitStopRecoveryDuration_, 0.0f, 1.0f);
        float scale = hitStopTimeScale_ + (1.0f - hitStopTimeScale_) * t;
        currentTimeScale_ = baseTimeScale_ * scale;

        // 復帰タイマーが0以下になった場合、ヒットストップを終了する
        if (hitStopRecoveryTimer_ <= 0.0f)
        {
            hitStopRecoveryTimer_ = 0.0f;
            isHitStopActive_ = false;
            currentTimeScale_ = baseTimeScale_;
        }

        return;
    }

    // ここに到達した場合、ヒットストップは終了している
    isHitStopActive_ = false;
    currentTimeScale_ = baseTimeScale_;
}

/// @brief ワールドタイムを更新する
void Engine::UpdateWorldTime()
{
    auto* timeArray = registry_->GetComponentArray<WorldTimeComponent>();
    auto& data = timeArray->GetData();

    // シーンに WorldTimeComponent を持つエンティティがなければ何もしない
    if (data.empty()) return;

    // デルタタイムを取得
    float deltaTime = GetDeltaTime();

    // 各 WorldTimeComponent の時間を更新
    for (auto& time : data)
    {
        if (time.isPaused || time.dayLengthSeconds <= 0.0f) continue;

        // 1秒あたりのゲーム内時間の進行量を計算
        float hoursPerSecond = 24.0f / time.dayLengthSeconds;

        // 現在の時刻を更新
        time.currentHour += deltaTime * hoursPerSecond * time.timeScale;

        // 時間が24時間を超えた場合、日数を進める
        while (time.currentHour >= 24.0f)
        {
            time.currentHour -= 24.0f;
            time.dayCount++;
        }
        while (time.currentHour < 0.0f)
        {
            // 時間が0未満になった場合、日数を戻す
            time.currentHour += 24.0f;
            time.dayCount--;
        }
    }
}

/// @brief シェイクを更新する
void Engine::UpdateShake()
{
    auto* shakeArray = registry_->GetComponentArray<ShakeComponent>();
    auto& data = shakeArray->GetData();

    // シーンに ShakeComponent を持つエンティティがなければ何もしない
    if (data.empty()) return;

    // デルタタイムを取得
    float deltaTime = GetUnscaledDeltaTime();

    // 各 ShakeComponent の経過時間を更新
    for (auto& shake : data)
    {
        // 経過時間が持続時間を超えていない場合、経過時間を更新
        if (shake.elapsedTime < shake.duration)
        {
            shake.elapsedTime += deltaTime;

            // 経過時間が持続時間を超えた場合、持続時間に制限
            if (shake.elapsedTime > shake.duration)
            {
                shake.elapsedTime = shake.duration;
            }
        }
    }
}
