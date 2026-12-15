#include "Game.hpp"

/// @brief コンストラクタ
/// @param screenWidth スクリーン横幅
/// @param screenHeight スクリーン縦幅
/// @param title タイトル
Game::Game()
{
    // エンジンの設定を作成
    EngineConfig config;
    config.screenWidth = 1280;
    config.screenHeight = 720;
    config.title = "A WAY";
    config.enableBehaviorTree = true;
    config.enableComboTree = true;

	// エンジンを取得
    engine_ = Engine::GetInstance(config);
}

/// @brief 初期化
void Game::Initialize()
{

}

/// @brief 更新処理
void Game::Update()
{
    if (engine_->IsPlaying())
    {
        // ビヘイビアツリーの更新
        auto registry = engine_->GetRegistryECS();
        if (registry)
        {
            auto behaviorTreeComps = registry->GetComponentArray<BehaviorTreeComponent>();
            const auto& entities = behaviorTreeComps->GetEntities();

            for (Entity entity : entities)
            {
                auto btComp = registry->GetComponent<BehaviorTreeComponent>(entity);
                if (btComp && btComp->behaviorTree)
                {
                    // ビヘイビアツリーの更新
                    btComp->behaviorTree->Exec();
                }
            }
        }
    }
}

/// @brief 実行
/// @return 
int32_t Game::Run()
{
	// エンジンを取得
	Engine* engine = Engine::GetInstance();

	// 初期化
	Initialize();

	// ゲームループ
	while (engine->GameLoop())
	{
		// 新フレーム処理
		engine->NewFrame();

		// 更新処理
		Update();

		// 描画後処理
		engine->PostDraw();
	}

	return 0;
}
