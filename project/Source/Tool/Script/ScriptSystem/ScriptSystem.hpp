#pragma once
#include <memory>
#include "../ScriptManager/ScriptManager.hpp"
#include "Collision/CollisionSystem/CollisionSystem.hpp"

namespace Detail
{
	class RegistryECS;

	class ScriptSystem
	{
    public:

        // @brief BehaviorTreeのメソッド種別
        enum class BTMethodType
        {
            // bool Method()
            Condition,

            // int <Name>_Update() -> <Name> を抽出
            Action,

            // float Method()
            Utility
        };


        // @brief ComboTreeのメソッド種別
        enum class ComboMethodType
        {
            // bool Method()
            NextInput,

            // int <Name>_Combo() -> <Name> を抽出
            Combo
        };


	public:

		/// @brief コンストラクタ
		ScriptSystem() { Initialize(); }

		/// @brief デストラクタ
		~ScriptSystem() = default;

		/// @brief 更新処理
		/// @param registry 
		void Update(RegistryECS* registry);

        /// @brief スクリプトのfloat型メソッドを呼び出す
        /// @param entity 
        /// @param methodName 
        /// @param defaultValue 
        /// @return 
        float CallFloatMethod(Entity entity, const std::string& methodName, float defaultValue = -1.0f);

        /// @brief スクリプトのbool型メソッドを呼び出す
        /// @param entity 
        /// @param methodName 
        /// @param defaultValue 
        /// @return 
        bool CallBoolMethod(Entity entity, const std::string& methodName, bool defaultValue = false);

        /// @brief スクリプトのvoid型メソッドを呼び出す
        /// @param entity 
        /// @param methodName 
        /// @param isOptional 
        /// @return 
        bool CallVoidMethod(Entity entity, const std::string& methodName, bool isOptional = false);

        /// @brief スクリプトのint型メソッドを呼び出す
        /// @param entity 
        /// @param methodName 
        /// @param defaultValue 
        /// @return 
        int CallIntMethod(Entity entity, const std::string& methodName, int defaultValue = 1);

        /// @brief コンボ用のスクリプトのbool型メソッドを呼び出す
        /// @param entity 
        /// @param methodName 
        /// @param defaultValue 
        /// @param isOptional 
        /// @return 
        bool CallComboBoolMethod(Entity entity, const std::string& methodName, bool defaultValue = false, bool isOptional = false);

        /// @brief コンボ用のスクリプトのvoid型メソッドを呼び出す
        /// @param entity 
        /// @param methodName 
        /// @param isOptional 
        void CallComboVoidMethod(Entity entity, const std::string& methodName, bool isOptional = false);

        /// @brief コンボ用のスクリプトのint型メソッドを呼び出す
        /// @param entity 
        /// @param methodName 
        /// @param defaultValue 
        /// @return 
        int CallComboIntMethod(Entity entity, const std::string& methodName, int defaultValue = 1);

        /// @brief ComboTreeComponentに関連付けられたスクリプトオブジェクトを取得する
        /// @param entity 
        /// @return 
        asIScriptObject* GetComboTreeScriptObject(Entity entity);

		/// @brief スクリプトエンジンを登録する
		/// @param moduleName 
		/// @param scriptClass 
		/// @param scriptPath 
		/// @return 
		ScriptHandle BuildScriptModule(const std::string& moduleName, const std::string& scriptClass, const std::string& scriptPath) { return scriptManager_->BuildScriptModule(moduleName, scriptClass, scriptPath); }

		/// @brief スクリプトマネージャを取得する
		/// @return 
		ScriptManager* GetScriptManager() const { return scriptManager_.get(); }


        /// @brief 登録済みのスクリプトファイルパス一覧を取得する
        /// @return 
        std::vector<std::string> GetRegisteredScriptPaths() const;

        /// @brief 指定パスのスクリプトが未ロードならロードする
        /// @param scriptPath 
        /// @return 
        bool EnsureScriptLoaded(const std::string& scriptPath);

        /// @brief 指定したスクリプトファイル内からコンボツリー用のメソッド名一覧を取得する
        /// @param type 
        /// @param scriptPath 
        /// @return 
        std::vector<std::string> GetComboTreeMethodsByFile(ComboMethodType type, const std::string& scriptPath) const;


        /// @brief BehaviorTreeComponentに関連付けられたスクリプトオブジェクトを取得する
        /// @param entity 
        /// @return 
        asIScriptObject* GetBehaviorTreeScriptObject(Entity entity);

        /// @brief ロード済みスクリプトから指定種別のメソッド名一覧を取得する
        /// @param type 
        /// @param filterClassName 
        /// @return 
        std::vector<std::string> GetBehaviorTreeMethods(BTMethodType type, const std::string& filterClassName = "") const;

        /// @brief ロード済みスクリプトからコンボツリー用の指定種別のメソッド名一覧を取得する
        /// @param type 
        /// @param filterClassName 
        /// @return 
        std::vector<std::string> GetComboTreeMethods(ComboMethodType type, const std::string& filterClassName = "") const;

        /// @brief ロード済みのスクリプトクラス名一覧を取得する
        /// @return 
        std::vector<std::string> GetLoadedScriptClassNames() const;


        /// @brief 衝突判定イベントのコールバック
        /// @param ev 
        void OnCollision(const CollisionEvent& ev);


        /// @brief 指定エンティティのスクリプト群（本体・BT・Combo）を初期化する
        /// @return 
        bool InitializeEntity(RegistryECS* registry, Entity entity);

        /// @brief 指定エンティティ配下（子ノード含む）のスクリプト群を初期化する
        /// @return 
        bool InitializeEntityTree(RegistryECS* registry, Entity rootEntity);


        /// @brief 指定エンティティのスクリプトのメソッドを呼び出す（引数なし、戻り値なし）
        /// @param target 
        /// @param methodName 
        /// @param arg 
        /// @return 
        bool CallIntArgVoidMethod(Entity target, const std::string& methodName, int arg);

        /// @brief 指定エンティティのスクリプトのメソッドを呼び出す（引数なし、戻り値なし）
        /// @param target 
        /// @param methodName 
        /// @param arg 
        /// @return 
        bool CallVector3ArgVoidMethod(Entity target, const std::string& methodName, const Vector3& arg);


	private:

		/// @brief 初期化
		void Initialize();

		/// @brief デバッグ用コールバック
		/// @param ctx 
		/// @param timeOut 
		static void LineCallback(asIScriptContext* ctx, void* timeOut);

		/// @brief 例外コールバック
		/// @param ctx 
		/// @param param 
		static void ExceptionCallback(asIScriptContext* ctx, void* param);

        /// @brief 衝突判定イベントに関連するスクリプトメソッドを呼び出す
        /// @param self 
        /// @param other 
        /// @param type 
        /// @param isTrigger 
        void InvokeCollisionMethod(Entity self, Entity other, CollisionEventType type, bool isTrigger);


        /// @brief プレハブ（雛形）またはその子エンティティかを判定する
        /// @param registry 
        /// @param entity 
        /// @return 
        static bool IsPrefabEntity(RegistryECS* registry, Entity entity);

        /// @brief コンストラクタを実行し、AddRef済みのスクリプトオブジェクトを返す
        /// @param handle 
        /// @param entity 
        /// @param outType 
        /// @param label 
        /// @param outHasError 
        /// @return 
        asIScriptObject* CreateScriptInstance(const ScriptHandle& handle, Entity entity, asITypeInfo** outType, const std::string& label, bool& outHasError);

        /// @brief スクリプトオブジェクトの Initialize() メソッドを実行する
        /// @param scriptObj 
        /// @param initFunc 
        /// @param entity 
        /// @param label 
        /// @return 
        bool ExecuteInitializeMethod(asIScriptObject* scriptObj, asIScriptFunction* initFunc, Entity entity, const std::string& label);

        /// @brief ScriptComponent の初期化
        /// @param registry 
        /// @param entity 
        /// @return 
        bool InitializeScriptComponent(RegistryECS* registry, Entity entity);

        /// @brief BehaviorTreeComponent の各AIスクリプト初期化
        /// @param registry 
        /// @param entity 
        /// @return 
        bool InitializeBehaviorTreeScripts(RegistryECS* registry, Entity entity);

        /// @brief ComboTreeComponent の各コンボスクリプト初期化
        /// @param registry 
        /// @param entity 
        /// @return 
        bool InitializeComboTreeScripts(RegistryECS* registry, Entity entity);



		// @brief スクリプトマネージャ
		std::unique_ptr<ScriptManager> scriptManager_;

	};
}
