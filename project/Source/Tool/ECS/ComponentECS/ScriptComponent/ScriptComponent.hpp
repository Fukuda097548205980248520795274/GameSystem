#pragma once
#include <angelscript.h>
#include <scriptbuilder/scriptbuilder.h>
#include <scriptstdstring/scriptstdstring.h>

#include "Script/ScriptManager/ScriptManager.hpp"
#include "Vector/Vector2/Vector2.hpp"
#include "Vector/Vector3/Vector3.hpp"

/// @brief スクリプトコンポーネント
struct ScriptComponent
{
    /// @brief コンストラクタ
    ScriptComponent() = default;

    /// @brief コンストラクタ
    /// @param handle 
    /// @param moduleName 
    /// @param className 
    /// @param filePath 
    ScriptComponent(Detail::ScriptHandle handle, const std::string& moduleName = "", const std::string& className = "", const std::string& filePath = "");

    /// @brief コピーコンストラクタ
    /// @param other 
    ScriptComponent(const ScriptComponent& other);

    /// @brief デストラクタ
    ~ScriptComponent();

    /// @brief コピー代入演算子
    /// @param other 
    /// @return 
    ScriptComponent& operator=(const ScriptComponent& other);

    /// @brief ムーブコンストラクタ
    /// @param other 
    ScriptComponent(ScriptComponent&& other) noexcept;

    /// @brief ムーブ代入演算子
    /// @param other 
    /// @return 
    ScriptComponent& operator=(ScriptComponent&& other) noexcept;


    /// @brief スクリプトランタイムを解放する
    void ReleaseScriptRuntime();



    // @brief スクリプトのファイルパス
    std::string filePath;

    // スクリプトのモジュール名
    std::string moduleName;

    // スクリプトのクラス名
    std::string className;


    // @brief スクリプトハンドル
    Detail::ScriptHandle handle;


    // スクリプトオブジェクトのインスタンスを保持するためのメンバ変数
    asIScriptObject* scriptObject = nullptr;

    // スクリプトの更新関数（Update）を保持するためのメンバ変数
    asIScriptFunction* updateFunc = nullptr;

    // スクリプトの初期化関数（コンストラクタ）を保持するためのメンバ変数
    asIScriptFunction* initFunc = nullptr;


    // @brief エンティティのプロパティを保存するためのマップ
    std::unordered_map<std::string, Entity> savedEntityProperties;

    // @brief int型のプロパティを保存するためのマップ
    std::unordered_map<std::string, int> savedIntProperties;

    // @brief float型のプロパティを保存するためのマップ
    std::unordered_map<std::string, float> savedFloatProperties;

    // @brief bool型のプロパティを保存するためのマップ
    std::unordered_map<std::string, bool> savedBoolProperties;

    // @brief Vector2型のプロパティを保存するためのマップ
    std::unordered_map<std::string, Vector2> savedVector2Properties;

    // @brief Vector3型のプロパティを保存するためのマップ
    std::unordered_map<std::string, Vector3> savedVector3Properties;

    // @brief Vector4型のプロパティを保存するためのマップ
    std::unordered_map<std::string, std::string> savedStringProperties;


    // @brief 衝突イベントのコールバック関数
    asIScriptFunction* onCollisionEnterFunc = nullptr;

    // @brief 衝突イベントのコールバック関数
    asIScriptFunction* onCollisionStayFunc = nullptr;

    // @brief 衝突イベントのコールバック関数
    asIScriptFunction* onCollisionExitFunc = nullptr;

    // @brief トリガーイベントのコールバック関数
    asIScriptFunction* onTriggerEnterFunc = nullptr;

    // @brief トリガーイベントのコールバック関数
    asIScriptFunction* onTriggerStayFunc = nullptr;

    // @brief トリガーイベントのコールバック関数
    asIScriptFunction* onTriggerExitFunc = nullptr;
};

/// @brief ScriptComponent用の特殊化
template<>
inline void ComponentArray<ScriptComponent>::PostCopyProcess()
{
    for (auto& scriptComp : dense_)
    {
        scriptComp.ReleaseScriptRuntime();
    }
}
