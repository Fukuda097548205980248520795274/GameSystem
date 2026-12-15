#pragma once
#include "Engine.hpp"

/// @brief ゲーム
class Game
{
public:

	/// @brief コンストラクタ
	~Game() = default;

	/// @brief コンストラクタ
	/// @param screenWidth スクリーン横幅
	/// @param screenHeight スクリーン縦幅
	/// @param title タイトル
	Game();

	/// @brief 実行
	/// @return 
	int32_t Run();


private:

	/// @brief 初期化
	void Initialize();

	/// @brief 更新処理
	void Update();

    // @brief エンジンのインスタンス
    Engine* engine_ = nullptr;
};

