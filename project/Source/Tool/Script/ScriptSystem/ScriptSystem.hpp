#pragma once
#include <memory>
#include "../ScriptManager/ScriptManager.hpp"

namespace Detail
{
	class RegistryECS;

	class ScriptSystem
	{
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

		/// @brief スクリプトエンジンを登録する
		/// @param moduleName 
		/// @param scriptClass 
		/// @param scriptPath 
		/// @return 
		ScriptHandle BuildScriptModule(const std::string& moduleName, const std::string& scriptClass, const std::string& scriptPath) { return scriptManager_->BuildScriptModule(moduleName, scriptClass, scriptPath); }

		/// @brief スクリプトマネージャを取得する
		/// @return 
		ScriptManager* GetScriptManager() const { return scriptManager_.get(); }

        /// @brief BehaviorTreeComponentに関連付けられたスクリプトオブジェクトを取得する
        /// @param entity 
        /// @return 
        asIScriptObject* GetBehaviorTreeScriptObject(Entity entity);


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

		// @brief スクリプトマネージャ
		std::unique_ptr<ScriptManager> scriptManager_;

	};
}
