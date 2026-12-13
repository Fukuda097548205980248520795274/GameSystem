#include "Game.hpp"

/// @brief コンストラクタ
/// @param screenWidth スクリーン横幅
/// @param screenHeight スクリーン縦幅
/// @param title タイトル
Game::Game(int32_t screenWidth, int32_t screenHeight, const std::string& title)
{
    // ビヘイビアツリーエディタの生成
    behaviorTreeEditor_ = std::make_unique<BehaviorTreeEditor>();

    // ビヘイビアツリービューアの生成
    behaviorTreeViewer_ = std::make_unique<BehaviorTreeViewer>();

    // コンボツリーエディタの生成
    comboTreeEditor_ = std::make_unique<ComboTreeEditor>();


	// エンジンを取得
    engine_ = Engine::GetInstance(screenWidth, screenHeight, title);
}

/// @brief 初期化
void Game::Initialize()
{
    // アセットウィンドウにエディタを設定
    auto assetsWindow = engine_->GetAssetsWindow();
    assetsWindow->SetBehaviorTreeEditor(behaviorTreeEditor_.get());
    assetsWindow->SetComboTreeEditor(comboTreeEditor_.get());

    Entity grayscale = engine_->CreatePostEffectEntity("Grayscale");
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

    // ビヘイビアツリーエディタのUIを描画
    behaviorTreeEditor_->DrawUI();

    // ビヘイビアツリービューアのUIを描画
    behaviorTreeViewer_->DrawUI();

    // コンボツリーエディタのUIを描画
    comboTreeEditor_->DrawUI();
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
