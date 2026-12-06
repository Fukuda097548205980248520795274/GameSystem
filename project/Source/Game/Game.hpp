#pragma once
#include "Engine.hpp"

#include "BehaviorTree/BehaviorTreeEditor/BehaviorTreeEditor.hpp"
#include "BehaviorTree/BehaviorTreeViewer/BehaviorTreeViewer.hpp"
#include "ComboTree/ComboTreeEditor/ComboTreeEditor.hpp"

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
	Game(int32_t screenWidth, int32_t screenHeight, const std::string& title);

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


private:

    /// @brief ビヘイビアツリーエディタ
    std::unique_ptr<BehaviorTreeEditor> behaviorTreeEditor_;

    /// @brief ビヘイビアツリービューア
    std::unique_ptr<BehaviorTreeViewer> behaviorTreeViewer_;

    /// @brief コンボツリーエディタ
    std::unique_ptr<ComboTreeEditor> comboTreeEditor_;
};

