#pragma once
#include "ECS/RegistryECS/RegistryECS.hpp"
#include "ECS/ComponentECS/ComponentECS.hpp"
#include "AssetsWindow/AssetsWindow.hpp"
#include "RenderContext/ImGuiRender/ImGuiRender.hpp"

#include "BehaviorTree/BehaviorTreeEditor/BehaviorTreeEditor.hpp"
#include "BehaviorTree/BehaviorTreeViewer/BehaviorTreeViewer.hpp"
#include "ComboTree/ComboTreeEditor/ComboTreeEditor.hpp"

// エンジンの設定
struct EngineConfig;

namespace Detail
{
    // @brief シーンマネージャー
    class SceneManager;

	/// @brief ECSエディタ
	class ECSEditor
	{
	public:

		/// @brief コンストラクタ
		ECSEditor(const EngineConfig& config) { Initialize(config); }

		/// @brief デストラクタ
		~ECSEditor() = default;

		/// @brief 更新
		/// @param registry 
		void Update(SceneManager* sceneManager);

		/// @brief ファイルがドロップされたときの処理
		/// @param filePath 
		void OnTextureDropped(const std::string& filePath){ assetsWindow_->OnFileDropped(filePath); }

        /// @brief アセットウィンドウを取得する
        /// @return 
        AssetsWindow* GetAssetsWindow() { return assetsWindow_.get(); }

        /// @brief ビヘイビアツリーエディタを取得する
        /// @return 
        BehaviorTreeEditor* GetBehaviorTreeEditor() { return assetsWindow_->GetBehaviorTreeEditor(); }

        /// @brief コンボツリーエディタを取得する
        /// @return 
        ComboTreeEditor* GetComboTreeEditor() { return assetsWindow_->GetComboTreeEditor(); }


	private:

		/// @brief 初期化
		void Initialize(const EngineConfig& config);

		/// @brief ヒエラルキーの描画 
		/// @param registry 
		void DrawHierarchy();

		/// @brief インスペクターの描画
		/// @param registry 
		void DrawInspector();

		/// @brief アセットウィンドウの描画
		void DrawAssetsWindow();

		/// @brief エンティティコンポーネントUIの描画
		/// @param entity
		void DrawEntityComponents(Entity entity);

		/// @brief プレイコントロールの描画
		void DrawPlayControls(SceneManager* sceneManager);

        /// @brief エンティティにモデルをアタッチする
        /// @param entity 
        void DetachModelFromEntity(Entity entity);


    private:

        /// @brief エンティティにスクリプトを割り当てる
        /// @param entity 
        /// @param scriptHandle 
        void AssignScriptToEntity(Entity entity, ScriptHandle scriptHandle);

        /// @brief エンティティにモデルを割り当てる
        /// @param entity 
        /// @param modelHandle 
        void AssignModelToEntity(Entity entity, ModelHandle modelHandle);


        /// @brief エンティティからスプライト関連コンポーネントを一括削除する
        /// @param entity 
        void DetachSpriteFromEntity(Entity entity);

        /// @brief エンティティにスプライト（テクスチャ）を割り当てる
        /// @param entity 
        /// @param textureHandle 
        void AssignSpriteToEntity(Entity entity, TextureHandle textureHandle);


        /// @brief ヒエラルキー用の表示ラベルを生成する
        /// @param entity 
        /// @return 
        std::string GetEntityDisplayName(Entity entity) const;


    private:

        // @brief コンポーネントカテゴリ
        enum class ComponentCategory
        {
            // タグ・プレハブ等
            Core,

            // 3D/2Dトランスフォーム・ピボット
            Transform,

            // コライダー・重力
            Physics,

            // モデル・スプライト・カメラ・ライト・描画
            Rendering,

            // スクリプト・入力・AI・コンボ
            Logic,

            // オーディオ・シェイク・ワールドタイム
            Effect,

            // 階層・ジョイント階層
            Hierarchy,

            // オーディオ
            Audio,

            // 入力
            Input
        };

        /// @brief カテゴリごとのアクセントカラーを取得
        /// @param category 
        /// @return 
        static ImVec4 GetCategoryAccentColor(ComponentCategory category);

        /// @brief 検索フィルタに一致するか判定（大文字小文字を無視）
        /// @param label 
        /// @return 
        bool MatchesInspectorFilter(const char* label) const;

        /// @brief コンポーネントのUI描画と右クリック削除メニューを共通化する
        /// @tparam T 
        /// @tparam UIFunc 
        /// @param entity 
        /// @param label 
        /// @param uiFunc 
        /// @param canRemove 
        template<typename T, typename UIFunc>
        void DrawComponent(Entity entity, const char* label, UIFunc uiFunc, bool canRemove = true, ComponentCategory category = ComponentCategory::Core, bool defaultOpen = true)
        {
            if (!registry_->HasComponent<T>(entity)) return;
            if (!MatchesInspectorFilter(label)) return;

            const ImVec4 accent = GetCategoryAccentColor(category);

            // 一括展開 / 折りたたみコマンドが発行されていれば適用
            if (inspectorExpandCommand_ != 0)
            {
                ImGui::SetNextItemOpen(inspectorExpandCommand_ > 0, ImGuiCond_Always);
            }

            // ヘッダー背景をカテゴリ色でうっすら着色
            ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(accent.x * 0.30f, accent.y * 0.30f, accent.z * 0.30f, 0.85f));
            ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImVec4(accent.x * 0.42f, accent.y * 0.42f, accent.z * 0.42f, 0.95f));
            ImGui::PushStyleColor(ImGuiCol_HeaderActive, ImVec4(accent.x * 0.52f, accent.y * 0.52f, accent.z * 0.52f, 1.00f));

            ImGuiTreeNodeFlags flags = defaultOpen ? ImGuiTreeNodeFlags_DefaultOpen : ImGuiTreeNodeFlags_None;
            bool isOpen = ImGui::CollapsingHeader(label, flags);

            ImGui::PopStyleColor(3);

            // ヘッダー左端にアクセントバーを描画（コンポーネント本体であることを明示）
            ImVec2 headerMin = ImGui::GetItemRectMin();
            ImVec2 headerMax = ImGui::GetItemRectMax();
            ImGui::GetWindowDrawList()->AddRectFilled(
                headerMin,
                ImVec2(headerMin.x + 4.0f, headerMax.y),
                ImGui::ColorConvertFloat4ToU32(accent));

            bool isRemoved = false;

            // 右クリック削除メニュー
            if (canRemove && ImGui::BeginPopupContextItem())
            {
                if (ImGui::MenuItem("コンポーネントを削除"))
                {
                    isRemoved = true;
                }
                ImGui::EndPopup();
            }

            // 中身の描画（少しインデントして左側に薄いガイド線を引く）
            if (isOpen && !isRemoved)
            {
                if (auto component = registry_->GetComponent<T>(entity))
                {
                    const float bodyStartY = ImGui::GetCursorScreenPos().y;
                    const float lineX = headerMin.x + 2.0f;

                    ImGui::Indent(8.0f);
                    ImGui::Spacing();

                    uiFunc(component);

                    ImGui::Spacing();
                    ImGui::Unindent(8.0f);

                    const float bodyEndY = ImGui::GetCursorScreenPos().y;
                    ImGui::GetWindowDrawList()->AddLine(
                        ImVec2(lineX, bodyStartY),
                        ImVec2(lineX, bodyEndY - 2.0f),
                        ImGui::ColorConvertFloat4ToU32(ImVec4(accent.x, accent.y, accent.z, 0.35f)),
                        2.0f);
                }
            }

            ImGui::Spacing();

            if (isRemoved)
            {
                registry_->RemoveComponent<T>(entity);
            }
        }


	private:

		/// @brief 選択中のエンティティ
		Entity selectedEntity_ = kNullEntity;

		/// @brief レジストリ
		RegistryECS* registry_ = nullptr;

		// 状態保存用のレジストリ
		std::unique_ptr<RegistryECS> backupRegistry_ = nullptr;

		// アセットウィンドウ
		std::unique_ptr<AssetsWindow> assetsWindow_ = nullptr;

        // @brief バックアップ用のカメラエンティティ
        Entity backupCameraEntity_ = kNullEntity;

        // インスペクター用の検索フィルタ・一括開閉コマンド
        char inspectorFilter_[128] = {};

        // 1: すべて展開, -1: すべて折りたたむ, 0: なし
        int inspectorExpandCommand_ = 0;



    private:

        /// @brief ビヘイビアツリーエディタ
        std::unique_ptr<BehaviorTreeEditor> behaviorTreeEditor_;

        /// @brief ビヘイビアツリービューア
        std::unique_ptr<BehaviorTreeViewer> behaviorTreeViewer_;

        /// @brief コンボツリーエディタ
        std::unique_ptr<ComboTreeEditor> comboTreeEditor_;
	};
}
