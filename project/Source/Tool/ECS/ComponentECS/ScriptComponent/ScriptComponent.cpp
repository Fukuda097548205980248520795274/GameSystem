#include "ScriptComponent.hpp"

/// @brief コンストラクタ
/// @param handle 
/// @param moduleName 
/// @param className 
/// @param filePath 
ScriptComponent::ScriptComponent(Detail::ScriptHandle handle, const std::string& moduleName, const std::string& className, const std::string& filePath)
    : handle(handle), filePath(filePath), moduleName(moduleName), className(className) {
}

/// @brief コピーコンストラクタ
/// @param other 
ScriptComponent::ScriptComponent(const ScriptComponent& other) :
    filePath(other.filePath),
    moduleName(other.moduleName),
    className(other.className),
    handle(other.handle),
    initFunc(other.initFunc),
    updateFunc(other.updateFunc),
    savedEntityProperties(other.savedEntityProperties),
    savedIntProperties(other.savedIntProperties),
    savedFloatProperties(other.savedFloatProperties),
    savedBoolProperties(other.savedBoolProperties),
    savedVector2Properties(other.savedVector2Properties),
    savedVector3Properties(other.savedVector3Properties),
    savedStringProperties(other.savedStringProperties),
    onCollisionEnterFunc(other.onCollisionEnterFunc),
    onCollisionStayFunc(other.onCollisionStayFunc),
    onCollisionExitFunc(other.onCollisionExitFunc),
    onTriggerEnterFunc(other.onTriggerEnterFunc),
    onTriggerStayFunc(other.onTriggerStayFunc),
    onTriggerExitFunc(other.onTriggerExitFunc)
{
    scriptObject = other.scriptObject;
    if (scriptObject)
    {
        scriptObject->AddRef();
    }
}

/// @brief デストラクタ
ScriptComponent::~ScriptComponent()
{
    // スクリプトオブジェクトの解放
    ReleaseScriptRuntime();
}

/// @brief コピー代入演算子
/// @param other 
/// @return 
ScriptComponent& ScriptComponent::operator=(const ScriptComponent& other)
{
    if (this == &other) return *this;

    // 既存のオブジェクトを解放
    ReleaseScriptRuntime();

    filePath = other.filePath;
    moduleName = other.moduleName;
    className = other.className;
    handle = other.handle;
    initFunc = other.initFunc;
    updateFunc = other.updateFunc;
    savedEntityProperties = other.savedEntityProperties;
    savedIntProperties = other.savedIntProperties;
    savedFloatProperties = other.savedFloatProperties;
    savedBoolProperties = other.savedBoolProperties;
    savedVector2Properties = other.savedVector2Properties;
    savedVector3Properties = other.savedVector3Properties;
    savedStringProperties = other.savedStringProperties;
    onCollisionEnterFunc = other.onCollisionEnterFunc;
    onCollisionStayFunc = other.onCollisionStayFunc;
    onCollisionExitFunc = other.onCollisionExitFunc;
    onTriggerEnterFunc = other.onTriggerEnterFunc;
    onTriggerStayFunc = other.onTriggerStayFunc;
    onTriggerExitFunc = other.onTriggerExitFunc;

    scriptObject = other.scriptObject;

    // 参照カウントを増やす
    if (scriptObject)
    {
        scriptObject->AddRef();
    }

    return *this;
}

/// @brief ムーブコンストラクタ
/// @param other 
ScriptComponent::ScriptComponent(ScriptComponent&& other) noexcept :
    filePath(std::move(other.filePath)),
    moduleName(std::move(other.moduleName)),
    className(std::move(other.className)),
    handle(other.handle),
    scriptObject(other.scriptObject),
    updateFunc(other.updateFunc),
    initFunc(other.initFunc),
    savedEntityProperties(std::move(other.savedEntityProperties)),
    onCollisionEnterFunc(other.onCollisionEnterFunc),
    onCollisionStayFunc(other.onCollisionStayFunc),
    onCollisionExitFunc(other.onCollisionExitFunc),
    onTriggerEnterFunc(other.onTriggerEnterFunc),
    onTriggerStayFunc(other.onTriggerStayFunc),
    onTriggerExitFunc(other.onTriggerExitFunc)
{
    other.scriptObject = nullptr;
    other.initFunc = nullptr;
    other.updateFunc = nullptr;
    other.onCollisionEnterFunc = nullptr;
    other.onCollisionStayFunc = nullptr;
    other.onCollisionExitFunc = nullptr;
    other.onTriggerEnterFunc = nullptr;
    other.onTriggerStayFunc = nullptr;
    other.onTriggerExitFunc = nullptr;
}

/// @brief ムーブ代入演算子
/// @param other 
/// @return 
ScriptComponent& ScriptComponent::operator=(ScriptComponent&& other) noexcept
{
    if (this == &other) return *this;

    // 既存のオブジェクトを解放
    ReleaseScriptRuntime();

    filePath = std::move(other.filePath);
    moduleName = std::move(other.moduleName);
    className = std::move(other.className);
    handle = other.handle;
    scriptObject = other.scriptObject;
    updateFunc = other.updateFunc;
    initFunc = other.initFunc;
    savedEntityProperties = std::move(other.savedEntityProperties);
    onCollisionEnterFunc = other.onCollisionEnterFunc;
    onCollisionStayFunc = other.onCollisionStayFunc;
    onCollisionExitFunc = other.onCollisionExitFunc;
    onTriggerEnterFunc = other.onTriggerEnterFunc;
    onTriggerStayFunc = other.onTriggerStayFunc;
    onTriggerExitFunc = other.onTriggerExitFunc;

    other.scriptObject = nullptr;
    other.initFunc = nullptr;
    other.updateFunc = nullptr;
    other.onCollisionEnterFunc = nullptr;
    other.onCollisionStayFunc = nullptr;
    other.onCollisionExitFunc = nullptr;
    other.onTriggerEnterFunc = nullptr;
    other.onTriggerStayFunc = nullptr;
    other.onTriggerExitFunc = nullptr;

    return *this;
}

/// @brief スクリプトランタイムを解放する
void ScriptComponent::ReleaseScriptRuntime()
{
    if (scriptObject)
    {
        scriptObject->Release();
        scriptObject = nullptr;
    }

    initFunc = nullptr;
    updateFunc = nullptr;
    onCollisionEnterFunc = nullptr;
    onCollisionStayFunc = nullptr;
    onCollisionExitFunc = nullptr;
    onTriggerEnterFunc = nullptr;
    onTriggerStayFunc = nullptr;
    onTriggerExitFunc = nullptr;
}
