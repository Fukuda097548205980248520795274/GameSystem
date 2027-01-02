#pragma once
#include <angelscript.h>
#include <string>
#include <unordered_map>
#include "ECS/EntityECS/EntityECS.hpp"

namespace Detail
{
    namespace ScriptRegisterAPI
    {
        /// @brief 数学APIをスクリプトエンジンに登録する
        /// @param scriptEngine 
        void RegisterMathAPI(asIScriptEngine* scriptEngine);

        /// @brief コンポーネントAPIをスクリプトエンジンに登録する
        /// @param scriptEngine 
        void RegisterComponentAPI(asIScriptEngine* scriptEngine);

        /// @brief エンジンAPIをスクリプトエンジンに登録する
        /// @param scriptEngine 
        void RegisterEngineAPI(asIScriptEngine* scriptEngine);

        /// @brief 入力ボタンAPIをスクリプトエンジンに登録する
        /// @param scriptEngine 
        void RegisterInputButtonAPI(asIScriptEngine* scriptEngine);

        /// @brief 入力処理APIをスクリプトエンジンに登録する
        /// @param scriptEngine 
        void RegisterInputAPI(asIScriptEngine* scriptEngine);

        /// @brief 衝突判定APIをスクリプトエンジンに登録する
        /// @param scriptEngine 
        void RegisterCollisionAPI(asIScriptEngine* scriptEngine);

        /// @brief 重力関連のAPIをスクリプトエンジンに登録する
        /// @param scriptEngine 
        void RegisterGravityAPI(asIScriptEngine* scriptEngine);

        /// @brief シェイク関連のAPIをスクリプトエンジンに登録する
        /// @param scriptEngine 
        void RegisterShakeAPI(asIScriptEngine* scriptEngine);

        /// @brief プレハブ関連のAPIをスクリプトエンジンに登録する
        /// @param scriptEngine 
        void RegisterPrefabAPI(asIScriptEngine* scriptEngine);

        /// @brief オーディオ関連のAPIをスクリプトエンジンに登録する
        /// @param scriptEngine 
        void RegisterAudioAPI(asIScriptEngine* scriptEngine);

        /// @brief シーン関連のAPIをスクリプトエンジンに登録する
        /// @param scriptEngine 
        void RegisterSceneAPI(asIScriptEngine* scriptEngine);

        /// @brief AI関連のAPIをスクリプトエンジンに登録する
        /// @param scriptEngine
        void RegisterAIAPI(asIScriptEngine* scriptEngine);

        /// @brief コンボ関連のAPIをスクリプトエンジンに登録する
        /// @param scriptEngine 
        void RegisterComboAPI(asIScriptEngine* scriptEngine, std::unordered_map<Entity, std::string>& comboInputTriggers);

        /// @brief セーブデータ関連のAPIをスクリプトエンジンに登録する
        /// @param scriptEngine 
        void RegisterSaveDataAPI(asIScriptEngine* scriptEngine);
    }
}
