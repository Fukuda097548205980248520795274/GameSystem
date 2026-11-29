#include "Game.hpp"

/// @brief コンストラクタ
/// @param screenWidth スクリーン横幅
/// @param screenHeight スクリーン縦幅
/// @param title タイトル
Game::Game(int32_t screenWidth, int32_t screenHeight, const std::string& title)
{
	// エンジンを取得
	Engine::GetInstance(screenWidth, screenHeight, title);
}

/// @brief 初期化
void Game::Initialize()
{
    // ビヘイビアツリーエディタの生成
    behaviorTreeEditor_ = std::make_unique<BehaviorTreeEditor>();

    BehaviorTreeComponent btComp;
    auto registry = Engine::GetInstance()->GetRegistryECS();
    btComp.behaviorTree = behaviorTreeEditor_->CreateTree("Test", registry->CreateEntity());
    btEntity_ = registry->CreateEntity();
    registry->AddComponent(btEntity_, btComp);


    // ビヘイビアツリービューアの生成
    behaviorTreeViewer_ = std::make_unique<BehaviorTreeViewer>();
}

/// @brief 更新処理
void Game::Update()
{
    auto  registry = Engine::GetInstance()->GetRegistryECS();
    auto* btComp = registry->GetComponent<BehaviorTreeComponent>(btEntity_);
    if (btComp && btComp->behaviorTree) btComp->behaviorTree->Exec();

    // ビヘイビアツリーエディタのUIを描画
    behaviorTreeEditor_->DrawUI();

    // ビヘイビアツリービューアのUIを描画
    behaviorTreeViewer_->DrawUI();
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
