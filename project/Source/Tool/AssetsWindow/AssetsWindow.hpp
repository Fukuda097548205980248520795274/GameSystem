#pragma once
#include <string>
#include <cstdint>
#include <mutex>
#include <vector>
#include <filesystem>
#include "Store/TextureStore/TextureData.hpp"
#include "Store/ModelStore/ModelData.hpp"
#include "Audio/AudioStore/AudioData.hpp"
#include "Script/ScriptManager/ScriptManager.hpp"

// ビヘイビアツリーエディタ
class BehaviorTreeEditor;

// コンボツリーエディタ
class ComboTreeEditor;

namespace Detail
{
	// レンダーコンテキスト
	class RenderContext;

	// テクスチャストア
	class TextureStore;

	// モデルストア
	class ModelStore;

	// スクリプトマネージャ
	class ScriptManager;

    // オーディオストア
    class AudioStore;

	// 将来的なアセット追加を見据えたカテゴリ
	enum class AssetCategory
	{
		Texture,
		Model,
		Audio,
		Script,
        BehaviorTree,
        ComboTree
	};

    // スクリプトの用途
    enum class ScriptUseType
    {
        // 通常の挙動スクリプト (Initialize / Update)
        Component,

        // ビヘイビアツリーAI用 (Condition / Action / Utility)
        BehaviorTree,

        // コンボツリー用 (CanStartCombo / NextInput / Combo)
        ComboTree,

        // 空のクラス（共通処理・データ構造など）
        Empty
    };

	/// @brief アセットウィンドウ
	class AssetsWindow
	{
	public:

		// コンストラクタ
		AssetsWindow() = default;

		// デストラクタ
		~AssetsWindow() = default;

		/// @brief UI描画
		/// @param renderContext 
		/// @param textureStore 
		/// @param modelStore 
		/// @param audioStore 
		/// @param scriptManager 
		void DrawUI(RenderContext* renderContext, TextureStore* textureStore, ModelStore* modelStore, AudioStore* audioStore, ScriptManager* scriptManager);

		/// @brief ドロップされたファイルの処理
		/// @param filePath 
		void OnFileDropped(const std::string& filePath);


        /// @brief ビヘイビアツリーエディタを設定する
        /// @param editor 
        void SetBehaviorTreeEditor(BehaviorTreeEditor* editor) { behaviorTreeEditor_ = editor; }

        /// @brief ビヘイビアツリーエディタを取得する
        /// @return 
        BehaviorTreeEditor* GetBehaviorTreeEditor() { return behaviorTreeEditor_; }


        /// @brief コンボツリーエディタを設定する
        /// @param editor 
        void SetComboTreeEditor(ComboTreeEditor* editor) { comboTreeEditor_ = editor; }

        /// @brief コンボツリーエディタを取得する
        /// @return 
        ComboTreeEditor* GetComboTreeEditor() { return comboTreeEditor_; }


	private:

		/// @brief ドロップされたファイルの処理
		/// @param renderContext 
		/// @param scriptManager 
		void ProcessDroppedFiles(RenderContext* renderContext, ScriptManager* scriptManager, AudioStore* audioStore);

		/// @brief テクスチャタブの描画
		/// @param renderContext 
		/// @param textureStore 
		void DrawTextureTab(RenderContext* renderContext, TextureStore* textureStore);

		/// @brief モデルタブの描画
		/// @param renderContext 
		/// @param modelStore 
		void DrawModelTab(RenderContext* renderContext, ModelStore* modelStore);

        /// @brief オーディオタブの描画
        /// @param audioStore 
        void DrawAudioTab(AudioStore* audioStore);

		/// @brief スクリプトタブの描画
		/// @param scriptManager 
		void DrawScriptTab(ScriptManager* scriptManager);

        /// @brief 新規スクリプト作成時の初期コードを生成
        /// @param className 
        /// @param useType 
        /// @return 
        std::string GenerateInitialScriptCode(const std::string& className, ScriptUseType useType) const;


	private:

		// ドロップされたファイルのキュー
		std::vector<std::string> droppedFilesQueue_;

		// ドロップ処理の排他制御
		std::mutex dropMutex_;

		// 現在表示中のカテゴリ
		AssetCategory currentCategory_ = AssetCategory::Texture;

		// 選択中のハンドル
		TextureHandle selectedTextureHandle_ = TextureHandle::Invalid();
		ModelHandle selectedModelHandle_ = ModelHandle::Invalid();
        AudioHandle selectedAudioHandle_ = AudioHandle::Invalid();
        PlayHandle previewPlayHandle_ = PlayHandle::Invalid();
		ScriptHandle selectedScriptHandle_ = ScriptHandle::Invalid();

		// 各アセットの保存ディレクトリ
        const std::string kTextureDir = "./Assets/Texture/";
		const std::string kModelDir = "./Assets/Model/";
        const std::string kAudioDir = "./Assets/Sound/";
		const std::string kScriptDir = "./Assets/Script/";


    private:

        // 新規スクリプト作成モーダルの表示フラグ
        bool isOpenCreateScriptModal_ = false;

        // 新規スクリプト名のバッファ
        char newScriptNameBuffer_[128] = "";

        // スクリプトの用途
        ScriptUseType selectedScriptUseType_ = ScriptUseType::Component;


    private:

        /// @brief ビヘイビアツリータブの描画
        void DrawBehaviorTreeTab();

        // ビヘイビアツリーエディタ
        BehaviorTreeEditor* behaviorTreeEditor_ = nullptr;


    private:

        /// @brief コンボツリータブの描画
        void DrawComboTreeTab();

        // コンボツリーエディタ
        ComboTreeEditor* comboTreeEditor_ = nullptr;
	};
}
