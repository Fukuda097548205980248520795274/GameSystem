#include "ScriptSystem.hpp"
#include "Engine.hpp"

#include <unordered_set>

namespace
{
    /// @brief BehaviorTreeComponentに関連付けられたスクリプトオブジェクトを取得する
    /// @tparam TComp 
    /// @param scriptEngine 
    /// @param scriptObj 
    /// @param comp 
    template<typename TComp>
    void ApplySavedProperties(asIScriptEngine* scriptEngine, asIScriptObject* scriptObj, const TComp* comp)
    {
        if (!scriptEngine || !scriptObj || !comp) return;

        // Entity 型の TypeId を取得
        const int entityTypeId = scriptEngine->GetTypeIdByDecl("Entity");
        asITypeInfo* objType = scriptObj->GetObjectType();

        // スクリプトオブジェクトの全プロパティを走査
        for (asUINT i = 0; i < objType->GetPropertyCount(); i++)
        {
            const char* propName = nullptr;
            int typeId = 0;
            bool isPrivate = false;
            bool isProtected = false;
            objType->GetProperty(i, &propName, &typeId, &isPrivate, &isProtected, nullptr, nullptr, nullptr);

            // private/protected プロパティはスクリプト側で管理されるため、保存データから復元しない
            if (isPrivate || isProtected) continue;

            // 数値・文字列・ベクトル等は .as ファイル側の初期値をそのまま使用する
            // シーン依存の Entity 参照のみ保存データから復元する
            if (typeId == entityTypeId && comp->savedEntityProperties.count(propName))
            {
                if (void* propAddr = scriptObj->GetAddressOfProperty(i))
                {
                    *(Entity*)propAddr = comp->savedEntityProperties.at(propName);
                }
            }
        }
    }
}

/// @brief 初期化
void Detail::ScriptSystem::Initialize()
{
	// スクリプトマネージャを作成
	scriptManager_ = std::make_unique<ScriptManager>();
}

/// @brief 更新処理
/// @param registry 
void Detail::ScriptSystem::Update(RegistryECS* registry)
{
    if (!registry) return;

    // Instantiate() による再確保を防ぐため値コピーで走査
    auto activeEntities = registry->GetActiveEntities();
    auto* scriptEngine = scriptManager_->GetScriptEngine();

    for (Entity entity : activeEntities)
    {
        if (IsPrefabEntity(registry, entity)) continue;

        // 1. 未初期化のスクリプトを遅延初期化（シーン読込直後などのエンティティ用）
        if (!InitializeEntity(registry, entity)) return;

        // 2. 初期化中の再確保に備え、必ず再取得してから Update() を実行
        auto* scriptComp = registry->GetComponent<ScriptComponent>(entity);
        if (!scriptComp || !scriptComp->scriptObject || !scriptComp->updateFunc) continue;

        asIScriptObject* scriptObj = scriptComp->scriptObject;
        asIScriptFunction* updateFunc = scriptComp->updateFunc;
        scriptObj->AddRef();

        asIScriptContext* ctx = scriptEngine->RequestContext();
        ctx->Prepare(updateFunc);
        ctx->SetObject(scriptObj);
        ctx->SetUserData(reinterpret_cast<void*>(static_cast<uintptr_t>(entity)));
        ctx->SetExceptionCallback(asFUNCTION(Detail::ScriptSystem::ExceptionCallback), nullptr, asCALL_CDECL);

#ifdef DEVELOPMENT
        auto startTime = std::chrono::steady_clock::now();
        ctx->SetLineCallback(asFUNCTION(Detail::ScriptSystem::LineCallback), &startTime, asCALL_CDECL);
#endif

        int r = ctx->Execute();
        bool hasError = (r != asEXECUTION_FINISHED);
        if (hasError)
        {
            Engine::GetInstance()->Log(LogLevel::Error, "スクリプトの更新処理時にエラーが発生しました");
            Engine::GetInstance()->StopExecution();
        }

#ifdef DEVELOPMENT
        ctx->ClearLineCallback();
#endif

        scriptEngine->ReturnContext(ctx);
        scriptObj->Release();

        if (hasError) return;
    }
}

/// @brief スクリプトのfloat型メソッドを呼び出す
/// @param entity 
/// @param methodName 
/// @param defaultValue 
/// @return 
float Detail::ScriptSystem::CallFloatMethod(Entity entity, const std::string& methodName, float defaultValue)
{
    // エンティティからスクリプトオブジェクトを取得
    asIScriptObject* scriptObj = GetBehaviorTreeScriptObject(entity);
    if (!scriptObj) return defaultValue;

    // 実行時に型情報からメソッドを検索（ホットリロード時のダングリングポインタ防止）
    asITypeInfo* type = scriptObj->GetObjectType();
    if (!type) return defaultValue;

    std::string decl = "float " + methodName + "()";
    asIScriptFunction* func = type->GetMethodByDecl(decl.c_str());
    if (!func)
    {
        Engine::GetInstance()->Log(LogLevel::Warning, "Utilityメソッドが見つかりません: " + decl);
        return defaultValue;
    }

    auto scriptEngine = scriptManager_->GetScriptEngine();
    asIScriptContext* ctx = scriptEngine->RequestContext();
    ctx->Prepare(func);
    ctx->SetObject(scriptObj);
    ctx->SetUserData(reinterpret_cast<void*>(static_cast<uintptr_t>(entity)));
    ctx->SetExceptionCallback(asFUNCTION(Detail::ScriptSystem::ExceptionCallback), nullptr, asCALL_CDECL);

#ifdef DEVELOPMENT
    auto startTime = std::chrono::steady_clock::now();
    ctx->SetLineCallback(asFUNCTION(Detail::ScriptSystem::LineCallback), &startTime, asCALL_CDECL);
#endif

    float result = defaultValue;
    int r = ctx->Execute();
    if (r == asEXECUTION_FINISHED)
    {
        result = ctx->GetReturnFloat();
    }
    else
    {
        Engine::GetInstance()->Log(LogLevel::Error, "Utilityメソッド実行時にエラーが発生しました: " + methodName);
        Engine::GetInstance()->StopExecution();
    }

#ifdef DEVELOPMENT
    ctx->ClearLineCallback();
#endif

    scriptEngine->ReturnContext(ctx);
    return result;
}

/// @brief スクリプトのbool型メソッドを呼び出す
/// @param entity 
/// @param methodName 
/// @param defaultValue 
/// @return 
bool Detail::ScriptSystem::CallBoolMethod(Entity entity, const std::string& methodName, bool defaultValue)
{
    // エンティティからスクリプトオブジェクトを取得
    asIScriptObject* scriptObj = GetBehaviorTreeScriptObject(entity);
    if (!scriptObj) return defaultValue;

    // 実行時に型情報からメソッドを検索（ホットリロード時のダングリングポインタ防止）
    asITypeInfo* type = scriptObj->GetObjectType();
    if (!type) return defaultValue;

    std::string decl = "bool " + methodName + "()";
    asIScriptFunction* func = type->GetMethodByDecl(decl.c_str());
    if (!func)
    {
        Engine::GetInstance()->Log(LogLevel::Warning, "Conditionメソッドが見つかりません: " + decl);
        return defaultValue;
    }

    auto scriptEngine = scriptManager_->GetScriptEngine();
    asIScriptContext* ctx = scriptEngine->RequestContext();
    ctx->Prepare(func);
    ctx->SetObject(scriptObj);
    ctx->SetUserData(reinterpret_cast<void*>(static_cast<uintptr_t>(entity)));
    ctx->SetExceptionCallback(asFUNCTION(Detail::ScriptSystem::ExceptionCallback), nullptr, asCALL_CDECL);

#ifdef DEVELOPMENT
    auto startTime = std::chrono::steady_clock::now();
    ctx->SetLineCallback(asFUNCTION(Detail::ScriptSystem::LineCallback), &startTime, asCALL_CDECL);
#endif

    bool result = defaultValue;
    int r = ctx->Execute();
    if (r == asEXECUTION_FINISHED)
    {
        result = (ctx->GetReturnByte() != 0);
    }
    else
    {
        Engine::GetInstance()->Log(LogLevel::Error, "Conditionメソッド実行時にエラーが発生しました: " + methodName);
        Engine::GetInstance()->StopExecution();
    }

#ifdef DEVELOPMENT
    ctx->ClearLineCallback();
#endif

    scriptEngine->ReturnContext(ctx);
    return result;
}

/// @brief スクリプトのvoid型メソッドを呼び出す
/// @param entity 
/// @param methodName 
/// @param isOptional 
/// @return 
bool Detail::ScriptSystem::CallVoidMethod(Entity entity, const std::string& methodName, bool isOptional)
{
    asIScriptObject* scriptObj = GetBehaviorTreeScriptObject(entity);
    if (!scriptObj) return false;

    asITypeInfo* type = scriptObj->GetObjectType();
    if (!type) return false;

    std::string decl = "void " + methodName + "()";
    asIScriptFunction* func = type->GetMethodByDecl(decl.c_str());
    if (!func)
    {
        if (!isOptional)
        {
            Engine::GetInstance()->Log(LogLevel::Warning, "メソッドが見つかりません: " + decl);
        }
        return false;
    }

    auto scriptEngine = scriptManager_->GetScriptEngine();
    asIScriptContext* ctx = scriptEngine->RequestContext();
    ctx->Prepare(func);
    ctx->SetObject(scriptObj);
    ctx->SetUserData(reinterpret_cast<void*>(static_cast<uintptr_t>(entity)));
    ctx->SetExceptionCallback(asFUNCTION(Detail::ScriptSystem::ExceptionCallback), nullptr, asCALL_CDECL);

#ifdef DEVELOPMENT
    auto startTime = std::chrono::steady_clock::now();
    ctx->SetLineCallback(asFUNCTION(Detail::ScriptSystem::LineCallback), &startTime, asCALL_CDECL);
#endif

    int r = ctx->Execute();
    bool succeeded = (r == asEXECUTION_FINISHED);
    if (!succeeded)
    {
        Engine::GetInstance()->Log(LogLevel::Error, "メソッド実行時にエラーが発生しました: " + methodName);
        Engine::GetInstance()->StopExecution();
    }

#ifdef DEVELOPMENT
    ctx->ClearLineCallback();
#endif

    scriptEngine->ReturnContext(ctx);
    return succeeded;
}

/// @brief スクリプトのint型メソッドを呼び出す
/// @param entity 
/// @param methodName 
/// @param defaultValue 
/// @return 
int Detail::ScriptSystem::CallIntMethod(Entity entity, const std::string& methodName, int defaultValue)
{
    asIScriptObject* scriptObj = GetBehaviorTreeScriptObject(entity);
    if (!scriptObj) return defaultValue;

    asITypeInfo* type = scriptObj->GetObjectType();
    if (!type) return defaultValue;

    std::string decl = "int " + methodName + "()";
    asIScriptFunction* func = type->GetMethodByDecl(decl.c_str());
    if (!func)
    {
        Engine::GetInstance()->Log(LogLevel::Warning, "Actionメソッドが見つかりません: " + decl);
        return defaultValue;
    }

    auto scriptEngine = scriptManager_->GetScriptEngine();
    asIScriptContext* ctx = scriptEngine->RequestContext();
    ctx->Prepare(func);
    ctx->SetObject(scriptObj);
    ctx->SetUserData(reinterpret_cast<void*>(static_cast<uintptr_t>(entity)));
    ctx->SetExceptionCallback(asFUNCTION(Detail::ScriptSystem::ExceptionCallback), nullptr, asCALL_CDECL);

#ifdef DEVELOPMENT
    auto startTime = std::chrono::steady_clock::now();
    ctx->SetLineCallback(asFUNCTION(Detail::ScriptSystem::LineCallback), &startTime, asCALL_CDECL);
#endif

    int result = defaultValue;
    int r = ctx->Execute();
    if (r == asEXECUTION_FINISHED)
    {
        result = static_cast<int>(ctx->GetReturnDWord());
    }
    else
    {
        Engine::GetInstance()->Log(LogLevel::Error, "Actionメソッド実行時にエラーが発生しました: " + methodName);
        Engine::GetInstance()->StopExecution();
    }

#ifdef DEVELOPMENT
    ctx->ClearLineCallback();
#endif

    scriptEngine->ReturnContext(ctx);
    return result;
}

/// @brief コンボ用のスクリプトのbool型メソッドを呼び出す
/// @param entity 
/// @param methodName 
/// @param defaultValue 
/// @param isOptional 
/// @return 
bool Detail::ScriptSystem::CallComboBoolMethod(Entity entity, const std::string& methodName, bool defaultValue, bool isOptional)
{
    asIScriptObject* scriptObj = GetComboTreeScriptObject(entity);
    if (!scriptObj) return defaultValue;

    asITypeInfo* type = scriptObj->GetObjectType();
    if (!type) return defaultValue;

    std::string decl = "bool " + methodName + "()";
    asIScriptFunction* func = type->GetMethodByDecl(decl.c_str());
    if (!func)
    {
        if (!isOptional)
        {
            Engine::GetInstance()->Log(LogLevel::Warning, "NextInputメソッドが見つかりません: " + decl);
        }
        return defaultValue;
    }

    auto scriptEngine = scriptManager_->GetScriptEngine();
    asIScriptContext* ctx = scriptEngine->RequestContext();
    ctx->Prepare(func);
    ctx->SetObject(scriptObj);
    ctx->SetUserData(reinterpret_cast<void*>(static_cast<uintptr_t>(entity)));
    ctx->SetExceptionCallback(asFUNCTION(Detail::ScriptSystem::ExceptionCallback), nullptr, asCALL_CDECL);

    bool result = defaultValue;
    if (ctx->Execute() == asEXECUTION_FINISHED)
    {
        result = (ctx->GetReturnByte() != 0);
    }
    scriptEngine->ReturnContext(ctx);
    return result;
}

/// @brief コンボ用のスクリプトのvoid型メソッドを呼び出す
/// @param entity 
/// @param methodName 
/// @param isOptional 
void Detail::ScriptSystem::CallComboVoidMethod(Entity entity, const std::string& methodName, bool isOptional)
{
    asIScriptObject* scriptObj = GetComboTreeScriptObject(entity);
    if (!scriptObj) return;

    asITypeInfo* type = scriptObj->GetObjectType();
    if (!type) return;

    std::string decl = "void " + methodName + "()";
    asIScriptFunction* func = type->GetMethodByDecl(decl.c_str());
    if (!func)
    {
        if (!isOptional)
        {
            Engine::GetInstance()->Log(LogLevel::Warning, "メソッドが見つかりません: " + decl);
        }
        return;
    }

    auto scriptEngine = scriptManager_->GetScriptEngine();
    asIScriptContext* ctx = scriptEngine->RequestContext();
    ctx->Prepare(func);
    ctx->SetObject(scriptObj);
    ctx->SetUserData(reinterpret_cast<void*>(static_cast<uintptr_t>(entity)));
    ctx->SetExceptionCallback(asFUNCTION(Detail::ScriptSystem::ExceptionCallback), nullptr, asCALL_CDECL);

    ctx->Execute();
    scriptEngine->ReturnContext(ctx);
}

/// @brief コンボ用のスクリプトのint型メソッドを呼び出す
/// @param entity 
/// @param methodName 
/// @param defaultValue 
/// @return 
int Detail::ScriptSystem::CallComboIntMethod(Entity entity, const std::string& methodName, int defaultValue)
{
    asIScriptObject* scriptObj = GetComboTreeScriptObject(entity);
    if (!scriptObj) return defaultValue;

    asITypeInfo* type = scriptObj->GetObjectType();
    if (!type) return defaultValue;

    std::string decl = "int " + methodName + "()";
    asIScriptFunction* func = type->GetMethodByDecl(decl.c_str());
    if (!func)
    {
        Engine::GetInstance()->Log(LogLevel::Warning, "Comboメソッドが見つかりません: " + decl);
        return defaultValue;
    }

    auto scriptEngine = scriptManager_->GetScriptEngine();
    asIScriptContext* ctx = scriptEngine->RequestContext();
    ctx->Prepare(func);
    ctx->SetObject(scriptObj);
    ctx->SetUserData(reinterpret_cast<void*>(static_cast<uintptr_t>(entity)));
    ctx->SetExceptionCallback(asFUNCTION(Detail::ScriptSystem::ExceptionCallback), nullptr, asCALL_CDECL);

    int result = defaultValue;
    if (ctx->Execute() == asEXECUTION_FINISHED)
    {
        result = static_cast<int>(ctx->GetReturnDWord());
    }
    scriptEngine->ReturnContext(ctx);
    return result;
}

/// @brief ComboTreeComponentに関連付けられたスクリプトオブジェクトを取得する
/// @param entity 
/// @return 
asIScriptObject* Detail::ScriptSystem::GetComboTreeScriptObject(Entity entity)
{
    auto registry = Engine::GetInstance()->GetRegistryECS();
    if (!registry) return nullptr;

    // 現在アクティブなエントリに専用コンボスクリプトがあれば優先して返す
    if (registry->HasComponent<ComboTreeComponent>(entity))
    {
        auto* comboComp = registry->GetComponent<ComboTreeComponent>(entity);
        if (auto* activeEntry = comboComp->GetActiveEntry())
        {
            if (activeEntry->comboScriptObject)
            {
                return activeEntry->comboScriptObject;
            }
        }
    }

    // なければ従来の本体 ScriptComponent のオブジェクトを返す
    return scriptManager_->GetScriptFromEntity(entity);
}


/// @brief 登録済みのスクリプトファイルパス一覧を取得する
/// @return 
std::vector<std::string> Detail::ScriptSystem::GetRegisteredScriptPaths() const
{
    if (!scriptManager_) return {};
    return scriptManager_->GetRegisteredScriptPaths();
}

/// @brief 指定パスのスクリプトが未ロードならロードする
/// @param scriptPath 
/// @return 
bool Detail::ScriptSystem::EnsureScriptLoaded(const std::string& scriptPath)
{
    if (!scriptManager_ || scriptPath.empty()) return false;

    // スクリプトパスからハンドルを取得
    ScriptHandle handle = scriptManager_->FindHandleByPath(scriptPath);
    if (!handle.IsValid()) return false;

    return scriptManager_->EnsureLoaded(handle);
}

/// @brief 指定したスクリプトファイル内からコンボツリー用のメソッド名一覧を取得する
/// @param type 
/// @param scriptPath 
/// @return 
std::vector<std::string> Detail::ScriptSystem::GetComboTreeMethodsByFile(ComboMethodType type, const std::string& scriptPath) const
{
    std::vector<std::string> result;
    if (!scriptManager_ || scriptPath.empty()) return result;

    // 指定パスのハンドルを取得（未ロードの場合は空を返す）
    ScriptHandle handle = scriptManager_->FindHandleByPath(scriptPath);
    if (!handle.IsValid() || !scriptManager_->IsLoaded(handle)) return result;

    asIScriptEngine* engine = scriptManager_->GetScriptEngine();
    if (!engine) return result;

    // 選択されたファイルに対応するモジュールのみを取得
    std::string moduleName = scriptManager_->GetModuleName(handle);
    asIScriptModule* mod = engine->GetModule(moduleName.c_str());
    if (!mod) return result;

    // 指定クラスが存在する場合はそのクラスのみを対象とし、存在しない場合はモジュール内の全ての型を対象とする
    std::vector<asITypeInfo*> targetTypes;
    std::string className = scriptManager_->GetScriptClass(handle);
    if (asITypeInfo* mainType = mod->GetTypeInfoByName(className.c_str()))
    {
        targetTypes.push_back(mainType);
    }
    else
    {
        // 指定クラスが見つからない場合は、モジュール内の全ての型を対象とする
        asUINT typeCount = mod->GetObjectTypeCount();
        for (asUINT t = 0; t < typeCount; ++t)
        {
            if (asITypeInfo* typeInfo = mod->GetObjectTypeByIndex(t))
            {
                targetTypes.push_back(typeInfo);
            }
        }
    }

    // 重複を避けるために一時的にunordered_setを使用
    std::unordered_set<std::string> uniqueMethods;

    // 各型のメソッドを走査して条件に合致するものを収集
    for (asITypeInfo* typeInfo : targetTypes)
    {
        asUINT methodCount = typeInfo->GetMethodCount();
        for (asUINT f = 0; f < methodCount; ++f)
        {
            asIScriptFunction* func = typeInfo->GetMethodByIndex(f);
            if (!func) continue;

            // private / protected や引数ありのメソッドは除外
            if (func->IsPrivate() || func->IsProtected()) continue;
            if (func->GetParamCount() != 0) continue;

            int returnTypeId = func->GetReturnTypeId();
            std::string methodName = func->GetName();

            // NextInputメソッドはbool型、Comboメソッドはint型であることを確認
            if (type == ComboMethodType::NextInput && returnTypeId == asTYPEID_BOOL)
            {
                // 開始判定用の予約メソッドは遷移条件候補から除外
                if (methodName == "CanStartCombo") continue;

                if (uniqueMethods.insert(methodName).second)
                    result.push_back(methodName);
            }
            else if (type == ComboMethodType::Combo && returnTypeId == asTYPEID_INT32)
            {
                // "<ActionName>_Combo" から "<ActionName>" を抽出
                const std::string suffix = "_Combo";
                if (methodName.size() > suffix.size() &&
                    methodName.compare(methodName.size() - suffix.size(), suffix.size(), suffix) == 0)
                {
                    std::string actionName = methodName.substr(0, methodName.size() - suffix.size());
                    if (uniqueMethods.insert(actionName).second)
                        result.push_back(actionName);
                }
            }
        }
    }

    // ソートして返す
    std::sort(result.begin(), result.end());
    return result;
}


/// @brief BehaviorTreeComponentに関連付けられたスクリプトオブジェクトを取得する
/// @param entity 
/// @return 
asIScriptObject* Detail::ScriptSystem::GetBehaviorTreeScriptObject(Entity entity)
{
    auto registry = Engine::GetInstance()->GetRegistryECS();
    if (!registry) return nullptr;

    // 現在アクティブなエントリに専用AIスクリプトがあれば優先して返す
    if (registry->HasComponent<BehaviorTreeComponent>(entity))
    {
        auto* btComp = registry->GetComponent<BehaviorTreeComponent>(entity);
        if (auto* activeEntry = btComp->GetActiveEntry())
        {
            if (activeEntry->aiScriptObject)
            {
                return activeEntry->aiScriptObject;
            }
        }
    }

    // なければ従来の本体 ScriptComponent のオブジェクトを返す
    return scriptManager_->GetScriptFromEntity(entity);
}

/// @brief ロード済みスクリプトから指定種別のメソッド名一覧を取得する
/// @param type 
/// @param filterClassName 
/// @return 
std::vector<std::string> Detail::ScriptSystem::GetBehaviorTreeMethods(BTMethodType type, const std::string& filterClassName) const
{
    // スクリプトマネージャが存在しない場合は空のリストを返す
    std::vector<std::string> result;
    if (!scriptManager_) return result;

    // スクリプトエンジンを取得
    asIScriptEngine* engine = scriptManager_->GetScriptEngine();
    if (!engine) return result;

    // 重複を避けるために一時的にunordered_setを使用
    std::unordered_set<std::string> uniqueMethods;
    asUINT modCount = engine->GetModuleCount();

    // モジュールごとにループ
    for (asUINT m = 0; m < modCount; ++m)
    {
        // モジュールを取得
        asIScriptModule* mod = engine->GetModuleByIndex(m);
        if (!mod) continue;

        // モジュール内の型情報を取得
        asUINT typeCount = mod->GetObjectTypeCount();
        for (asUINT t = 0; t < typeCount; ++t)
        {
            asITypeInfo* typeInfo = mod->GetObjectTypeByIndex(t);
            if (!typeInfo) continue;

            // クラス名フィルタが指定されている場合は一致するもののみ対象
            if (!filterClassName.empty() && filterClassName != typeInfo->GetName())
                continue;

            // メソッドごとにループ
            asUINT methodCount = typeInfo->GetMethodCount();
            for (asUINT f = 0; f < methodCount; ++f)
            {
                asIScriptFunction* func = typeInfo->GetMethodByIndex(f);
                if (!func) continue;

                // private / protected や引数ありのメソッドは除外
                if (func->IsPrivate() || func->IsProtected()) continue;
                if (func->GetParamCount() != 0) continue;

                // 戻り値の型を取得
                int returnTypeId = func->GetReturnTypeId();
                std::string methodName = func->GetName();

                // Conditionメソッドはbool型
                if (type == BTMethodType::Condition && returnTypeId == asTYPEID_BOOL)
                {
                    if (uniqueMethods.insert(methodName).second)
                        result.push_back(methodName);
                }
                else if (type == BTMethodType::Utility && returnTypeId == asTYPEID_FLOAT)
                {
                    // Utilityメソッドはfloat型
                    if (uniqueMethods.insert(methodName).second)
                        result.push_back(methodName);
                }
                else if (type == BTMethodType::Action && returnTypeId == asTYPEID_INT32)
                {
                    // "<ActionName>_Update" から "<ActionName>" を抽出
                    const std::string suffix = "_Update";
                    if (methodName.size() > suffix.size() &&
                        methodName.compare(methodName.size() - suffix.size(), suffix.size(), suffix) == 0)
                    {
                        std::string actionName = methodName.substr(0, methodName.size() - suffix.size());
                        if (uniqueMethods.insert(actionName).second)
                            result.push_back(actionName);
                    }
                }
            }
        }
    }

    // ソートして返す
    std::sort(result.begin(), result.end());
    return result;
}

/// @brief ロード済みスクリプトからコンボツリー用の指定種別のメソッド名一覧を取得する
/// @param type 
/// @param filterClassName 
/// @return 
std::vector<std::string> Detail::ScriptSystem::GetComboTreeMethods(ComboMethodType type, const std::string& filterClassName) const
{
    std::vector<std::string> result;
    if (!scriptManager_) return result;

    asIScriptEngine* engine = scriptManager_->GetScriptEngine();
    if (!engine) return result;

    std::unordered_set<std::string> uniqueMethods;
    asUINT modCount = engine->GetModuleCount();

    for (asUINT m = 0; m < modCount; ++m)
    {
        asIScriptModule* mod = engine->GetModuleByIndex(m);
        if (!mod) continue;

        asUINT typeCount = mod->GetObjectTypeCount();
        for (asUINT t = 0; t < typeCount; ++t)
        {
            asITypeInfo* typeInfo = mod->GetObjectTypeByIndex(t);
            if (!typeInfo) continue;

            // クラス名フィルタが指定されている場合は一致するもののみ対象
            if (!filterClassName.empty() && filterClassName != typeInfo->GetName())
                continue;

            asUINT methodCount = typeInfo->GetMethodCount();
            for (asUINT f = 0; f < methodCount; ++f)
            {
                asIScriptFunction* func = typeInfo->GetMethodByIndex(f);
                if (!func) continue;

                // private / protected や引数ありのメソッドは除外
                if (func->IsPrivate() || func->IsProtected()) continue;
                if (func->GetParamCount() != 0) continue;

                int returnTypeId = func->GetReturnTypeId();
                std::string methodName = func->GetName();

                if (type == ComboMethodType::NextInput && returnTypeId == asTYPEID_BOOL)
                {
                    // 開始判定用の予約メソッドは遷移条件候補から除外
                    if (methodName == "CanStartCombo") continue;

                    // 遷移条件メソッドは bool Method()
                    if (uniqueMethods.insert(methodName).second)
                        result.push_back(methodName);
                }
                else if (type == ComboMethodType::Combo && returnTypeId == asTYPEID_INT32)
                {
                    // "<ActionName>_Combo" から "<ActionName>" を抽出
                    const std::string suffix = "_Combo";
                    if (methodName.size() > suffix.size() &&
                        methodName.compare(methodName.size() - suffix.size(), suffix.size(), suffix) == 0)
                    {
                        std::string actionName = methodName.substr(0, methodName.size() - suffix.size());
                        if (uniqueMethods.insert(actionName).second)
                            result.push_back(actionName);
                    }
                }
            }
        }
    }

    std::sort(result.begin(), result.end());
    return result;
}

/// @brief ロード済みのスクリプトクラス名一覧を取得する
/// @return 
std::vector<std::string> Detail::ScriptSystem::GetLoadedScriptClassNames() const
{
    // スクリプトマネージャが存在しない場合は空のリストを返す
    std::vector<std::string> classNames;
    if (!scriptManager_) return classNames;

    // スクリプトエンジンを取得
    asIScriptEngine* engine = scriptManager_->GetScriptEngine();
    if (!engine) return classNames;

    // 重複を避けるために一時的にunordered_setを使用
    std::unordered_set<std::string> uniqueNames;

    // モジュールの数を取得
    asUINT modCount = engine->GetModuleCount();
    for (asUINT m = 0; m < modCount; ++m)
    {
        // モジュールを取得
        asIScriptModule* mod = engine->GetModuleByIndex(m);
        if (!mod) continue;

        // モジュール内の型情報を取得
        asUINT typeCount = mod->GetObjectTypeCount();
        for (asUINT t = 0; t < typeCount; ++t)
        {
            // 型情報を取得
            asITypeInfo* typeInfo = mod->GetObjectTypeByIndex(t);
            if (!typeInfo) continue;

            // クラス名を取得して、重複がなければリストに追加
            std::string name = typeInfo->GetName();
            if (uniqueNames.insert(name).second)
            {
                classNames.push_back(name);
            }
        }
    }

    // ソートして返す
    std::sort(classNames.begin(), classNames.end());
    return classNames;
}

/// @brief 衝突判定イベントのコールバック
/// @param ev 
void Detail::ScriptSystem::OnCollision(const CollisionEvent& ev)
{
    InvokeCollisionMethod(ev.entityA, ev.entityB, ev.type, ev.isTrigger);
    InvokeCollisionMethod(ev.entityB, ev.entityA, ev.type, ev.isTrigger);
}

/// @brief 指定エンティティのスクリプト群（本体・BT・Combo）を初期化する
/// @return 
bool Detail::ScriptSystem::InitializeEntity(RegistryECS* registry, Entity entity)
{
    if (!registry || IsPrefabEntity(registry, entity)) return true;

    if (!InitializeScriptComponent(registry, entity)) return false;
    if (!InitializeBehaviorTreeScripts(registry, entity)) return false;
    if (!InitializeComboTreeScripts(registry, entity)) return false;

    return true;
}

/// @brief 指定エンティティ配下（子ノード含む）のスクリプト群を初期化する
/// @return 
bool Detail::ScriptSystem::InitializeEntityTree(RegistryECS* registry, Entity rootEntity)
{
    if (!registry || rootEntity == kNullEntity) return true;
    if (IsPrefabEntity(registry, rootEntity)) return true;

    if (!InitializeEntity(registry, rootEntity)) return false;

    // 子の初期化中に Instantiate() が呼ばれても安全なように値コピーしてから再帰
    std::vector<Entity> children;
    if (auto* h = registry->GetComponent<HierarchyComponent>(rootEntity))
    {
        children.insert(children.end(), h->children.begin(), h->children.end());
    }
    if (auto* jh = registry->GetComponent<JointHierarchyComponent>(rootEntity))
    {
        children.insert(children.end(), jh->children.begin(), jh->children.end());
    }

    for (Entity child : children)
    {
        if (!InitializeEntityTree(registry, child)) return false;
    }

    return true;
}

/// @brief 指定エンティティのスクリプトのメソッドを呼び出す（引数なし、戻り値なし）
/// @param target 
/// @param methodName 
/// @param arg 
/// @return 
bool Detail::ScriptSystem::CallIntArgVoidMethod(Entity target, const std::string& methodName, int arg)
{
    auto registry = Engine::GetInstance()->GetRegistryECS();
    if (!registry || target == kNullEntity || IsPrefabEntity(registry, target)) return false;

    auto* scriptComp = registry->GetComponent<ScriptComponent>(target);
    if (!scriptComp || !scriptComp->scriptObject) return false;

    asIScriptObject* scriptObj = scriptComp->scriptObject;
    asITypeInfo* type = scriptObj->GetObjectType();
    if (!type) return false;

    std::string decl = "void " + methodName + "(int)";
    asIScriptFunction* func = type->GetMethodByDecl(decl.c_str());
    if (!func) return false;

    scriptObj->AddRef();

    auto* scriptEngine = scriptManager_->GetScriptEngine();
    asIScriptContext* ctx = scriptEngine->RequestContext();
    ctx->Prepare(func);
    ctx->SetObject(scriptObj);
    ctx->SetArgDWord(0, static_cast<asDWORD>(arg));
    ctx->SetUserData(reinterpret_cast<void*>(static_cast<uintptr_t>(target)));
    ctx->SetExceptionCallback(asFUNCTION(Detail::ScriptSystem::ExceptionCallback), nullptr, asCALL_CDECL);

#ifdef DEVELOPMENT
    auto startTime = std::chrono::steady_clock::now();
    ctx->SetLineCallback(asFUNCTION(Detail::ScriptSystem::LineCallback), &startTime, asCALL_CDECL);
#endif

    int r = ctx->Execute();
    bool succeeded = (r == asEXECUTION_FINISHED);
    if (!succeeded)
    {
        Engine::GetInstance()->Log(LogLevel::Error, "メソッド呼び出し時にエラーが発生しました: " + decl);
        Engine::GetInstance()->StopExecution();
    }

#ifdef DEVELOPMENT
    ctx->ClearLineCallback();
#endif

    scriptEngine->ReturnContext(ctx);
    scriptObj->Release();
    return succeeded;
}

/// @brief 指定エンティティのスクリプトのメソッドを呼び出す（引数なし、戻り値なし）
/// @param target 
/// @param methodName 
/// @param arg 
/// @return 
bool Detail::ScriptSystem::CallVector3ArgVoidMethod(Entity target, const std::string& methodName, const Vector3& arg)
{
    auto registry = Engine::GetInstance()->GetRegistryECS();
    if (!registry || target == kNullEntity || IsPrefabEntity(registry, target)) return false;

    auto* scriptComp = registry->GetComponent<ScriptComponent>(target);
    if (!scriptComp || !scriptComp->scriptObject) return false;

    asIScriptObject* scriptObj = scriptComp->scriptObject;
    asITypeInfo* type = scriptObj->GetObjectType();
    if (!type) return false;

    std::string decl = "void " + methodName + "(const Vector3 &in)";
    asIScriptFunction* func = type->GetMethodByDecl(decl.c_str());
    if (!func) return false;

    scriptObj->AddRef();

    auto* scriptEngine = scriptManager_->GetScriptEngine();
    asIScriptContext* ctx = scriptEngine->RequestContext();
    ctx->Prepare(func);
    ctx->SetObject(scriptObj);
    ctx->SetArgObject(0, const_cast<Vector3*>(&arg));
    ctx->SetUserData(reinterpret_cast<void*>(static_cast<uintptr_t>(target)));
    ctx->SetExceptionCallback(asFUNCTION(Detail::ScriptSystem::ExceptionCallback), nullptr, asCALL_CDECL);

#ifdef DEVELOPMENT
    auto startTime = std::chrono::steady_clock::now();
    ctx->SetLineCallback(asFUNCTION(Detail::ScriptSystem::LineCallback), &startTime, asCALL_CDECL);
#endif

    int r = ctx->Execute();
    bool succeeded = (r == asEXECUTION_FINISHED);
    if (!succeeded)
    {
        Engine::GetInstance()->Log(LogLevel::Error, "メソッド呼び出し時にエラーが発生しました: " + decl);
        Engine::GetInstance()->StopExecution();
    }

#ifdef DEVELOPMENT
    ctx->ClearLineCallback();
#endif

    scriptEngine->ReturnContext(ctx);
    scriptObj->Release();
    return succeeded;
}

/// @brief 衝突判定イベントに関連するスクリプトメソッドを呼び出す
/// @param self 
/// @param other 
/// @param type 
/// @param isTrigger 
void Detail::ScriptSystem::InvokeCollisionMethod(Entity self, Entity other, CollisionEventType type, bool isTrigger)
{
    auto registry = Engine::GetInstance()->GetRegistryECS();
    if (!registry || IsPrefabEntity(registry, self)) return;

    auto* scriptComp = registry->GetComponent<ScriptComponent>(self);
    if (!scriptComp || !scriptComp->scriptObject) return;

    asIScriptFunction* func = nullptr;
    if (isTrigger)
    {
        if (type == CollisionEventType::Enter) func = scriptComp->onTriggerEnterFunc;
        else if (type == CollisionEventType::Stay) func = scriptComp->onTriggerStayFunc;
        else if (type == CollisionEventType::Exit) func = scriptComp->onTriggerExitFunc;
    }
    else
    {
        if (type == CollisionEventType::Enter) func = scriptComp->onCollisionEnterFunc;
        else if (type == CollisionEventType::Stay) func = scriptComp->onCollisionStayFunc;
        else if (type == CollisionEventType::Exit) func = scriptComp->onCollisionExitFunc;
    }

    if (!func) return;

    asIScriptObject* scriptObj = scriptComp->scriptObject;
    scriptObj->AddRef();

    auto scriptEngine = scriptManager_->GetScriptEngine();
    asIScriptContext* ctx = scriptEngine->RequestContext();
    ctx->Prepare(func);
    ctx->SetObject(scriptObj);
    ctx->SetArgObject(0, &other);
    ctx->SetUserData(reinterpret_cast<void*>(static_cast<uintptr_t>(self)));
    ctx->SetExceptionCallback(asFUNCTION(Detail::ScriptSystem::ExceptionCallback), nullptr, asCALL_CDECL);

#ifdef DEVELOPMENT
    auto startTime = std::chrono::steady_clock::now();
    ctx->SetLineCallback(asFUNCTION(Detail::ScriptSystem::LineCallback), &startTime, asCALL_CDECL);
#endif

    int r = ctx->Execute();
    if (r != asEXECUTION_FINISHED)
    {
        Engine::GetInstance()->Log(LogLevel::Error, "衝突コールバック実行時にエラーが発生しました");
        Engine::GetInstance()->StopExecution();
    }

#ifdef DEVELOPMENT
    ctx->ClearLineCallback();
#endif

    scriptEngine->ReturnContext(ctx);
    scriptObj->Release();
}

/// @brief デバッグ用コールバック
/// @param ctx 
/// @param timeOut 
void Detail::ScriptSystem::LineCallback(asIScriptContext* ctx, void* timeOut)
{
    // timeOutポインタに開始時間を渡して、一定時間経過したら実行を中断する例
    if (timeOut)
    {
        auto startTime = *static_cast<std::chrono::steady_clock::time_point*>(timeOut);
        auto now = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - startTime).count();


        // 3秒以上経過した場合にスクリプトの実行を中断
        if (elapsed > 3000)
        {
            ctx->Suspend(); // スクリプトの実行を中断させる

            auto engine = Engine::GetInstance();
            if (engine)
            {
                const char* scriptSection = nullptr;
                int line = ctx->GetLineNumber(0, nullptr, &scriptSection);
                std::string sectionName = scriptSection ? scriptSection : "Unknown";
                engine->Log(LogLevel::Error, "スクリプトの実行がタイムアウトしました (無限ループの可能性)。ファイル : "
                    + sectionName + ", 行番号: " + std::to_string(line));
            }
        }
    }
}

/// @brief 例外コールバック
/// @param ctx 
/// @param param 
void Detail::ScriptSystem::ExceptionCallback(asIScriptContext* ctx, void* param)
{
    auto engine = Engine::GetInstance();
    if (engine)
    {
        std::string err = ctx->GetExceptionString();
        engine->Log(LogLevel::Error, "スクリプト例外発生: " + err);

        // コールスタック（呼び出し履歴）を取得してログに出力
        engine->Log(LogLevel::Error, "--- コールスタック ---");
        asUINT stackSize = ctx->GetCallstackSize();
        for (asUINT i = 0; i < stackSize; i++)
        {
            asIScriptFunction* func = ctx->GetFunction(i);
            if (func)
            {
                const char* section;
                int line = ctx->GetLineNumber(i, nullptr, &section);

                std::string funcName = func->GetDeclaration();
                std::string sectionName = section ? section : "Unknown";

                engine->Log(LogLevel::Error, "  [" + std::to_string(i) + "] " + funcName
                    + " (ファイル: " + sectionName + ", 行: " + std::to_string(line) + ")");
            }
        }
        engine->Log(LogLevel::Error, "----------------------");
    }
}


/// @brief プレハブ（雛形）またはその子エンティティかを判定する
/// @param registry 
/// @param entity 
/// @return 
bool Detail::ScriptSystem::IsPrefabEntity(RegistryECS* registry, Entity entity)
{
    Entity current = entity;
    while (current != kNullEntity)
    {
        // プレハブレンダーコンポーネントを持っている場合はプレハブエンティティと判定
        if (registry->GetComponent<PrefabRenderComponent>(current)) return true;

        // 親エンティティを辿る
        if (auto* h = registry->GetComponent<HierarchyComponent>(current))
        {
            current = h->parent;
        }
        else if (auto* jh = registry->GetComponent<JointHierarchyComponent>(current))
        {
            current = jh->parent;
        }
        else
        {
            break;
        }
    }

    return false;
}

/// @brief コンストラクタを実行し、AddRef済みのスクリプトオブジェクトを返す
/// @param handle 
/// @param entity 
/// @param outType 
/// @param label 
/// @param outHasError 
/// @return 
asIScriptObject* Detail::ScriptSystem::CreateScriptInstance(const ScriptHandle& handle, Entity entity, asITypeInfo** outType, const std::string& label, bool& outHasError)
{
    outHasError = false;
    if (outType) *outType = nullptr;

    if (!scriptManager_->EnsureLoaded(handle)) return nullptr;

    auto* scriptEngine = scriptManager_->GetScriptEngine();
    std::string moduleName = scriptManager_->GetModuleName(handle);
    asIScriptModule* mod = scriptEngine->GetModule(moduleName.c_str());
    if (!mod) return nullptr;

    std::string className = scriptManager_->GetScriptClass(handle);
    asITypeInfo* type = mod->GetTypeInfoByName(className.c_str());
    if (!type) return nullptr;

    asIScriptFunction* factory = type->GetFactoryByDecl((className + "@ " + className + "()").c_str());
    if (!factory)
    {
        Engine::GetInstance()->Log(LogLevel::Error, label + "のコンストラクタが見つかりません: " + className);
        return nullptr;
    }

    asIScriptContext* ctx = scriptEngine->RequestContext();
    ctx->Prepare(factory);
    ctx->SetUserData(reinterpret_cast<void*>(static_cast<uintptr_t>(entity)));
    ctx->SetExceptionCallback(asFUNCTION(Detail::ScriptSystem::ExceptionCallback), nullptr, asCALL_CDECL);

#ifdef DEVELOPMENT
    auto startTime = std::chrono::steady_clock::now();
    ctx->SetLineCallback(asFUNCTION(Detail::ScriptSystem::LineCallback), &startTime, asCALL_CDECL);
#endif

    asIScriptObject* resultObj = nullptr;
    int r = ctx->Execute();
    if (r != asEXECUTION_FINISHED)
    {
        Engine::GetInstance()->Log(LogLevel::Error, label + "のコンストラクタ実行時にエラーが発生しました");
        Engine::GetInstance()->StopExecution();
        outHasError = true;
    }
    else
    {
        // ReturnContext 前に退避し、AddRef した状態で呼び出し元へ返す
        resultObj = static_cast<asIScriptObject*>(ctx->GetReturnObject());
        if (resultObj) resultObj->AddRef();
    }

#ifdef DEVELOPMENT
    ctx->ClearLineCallback();
#endif

    scriptEngine->ReturnContext(ctx);

    if (!outHasError && resultObj && outType)
    {
        *outType = type;
    }
    return resultObj;
}

/// @brief スクリプトオブジェクトの Initialize() メソッドを実行する
/// @param scriptObj 
/// @param initFunc 
/// @param entity 
/// @param label 
/// @return 
bool Detail::ScriptSystem::ExecuteInitializeMethod(asIScriptObject* scriptObj, asIScriptFunction* initFunc, Entity entity, const std::string& label)
{
    if (!scriptObj || !initFunc) return true;

    auto* scriptEngine = scriptManager_->GetScriptEngine();
    asIScriptContext* ctx = scriptEngine->RequestContext();
    ctx->Prepare(initFunc);
    ctx->SetObject(scriptObj);
    ctx->SetUserData(reinterpret_cast<void*>(static_cast<uintptr_t>(entity)));
    ctx->SetExceptionCallback(asFUNCTION(Detail::ScriptSystem::ExceptionCallback), nullptr, asCALL_CDECL);

#ifdef DEVELOPMENT
    auto startTime = std::chrono::steady_clock::now();
    ctx->SetLineCallback(asFUNCTION(Detail::ScriptSystem::LineCallback), &startTime, asCALL_CDECL);
#endif

    int r = ctx->Execute();
    bool succeeded = (r == asEXECUTION_FINISHED);
    if (!succeeded)
    {
        Engine::GetInstance()->Log(LogLevel::Error, label + "の初期化時にエラーが発生しました");
        Engine::GetInstance()->StopExecution();
    }

#ifdef DEVELOPMENT
    ctx->ClearLineCallback();
#endif

    scriptEngine->ReturnContext(ctx);
    return succeeded;
}

/// @brief ScriptComponent の初期化
/// @param registry 
/// @param entity 
/// @return 
bool Detail::ScriptSystem::InitializeScriptComponent(RegistryECS* registry, Entity entity)
{
    auto* scriptComp = registry->GetComponent<ScriptComponent>(entity);
    if (!scriptComp || !scriptComp->handle.IsValid() || scriptComp->scriptObject)
        return true;

    ScriptHandle handle = scriptComp->handle; // 値コピー

    asITypeInfo* type = nullptr;
    bool hasError = false;
    asIScriptObject* newObj = CreateScriptInstance(handle, entity, &type, "スクリプト", hasError);
    if (hasError) return false;
    if (!newObj || !type) return true;

    // コンストラクタ内の Instantiate() によるメモリ再確保に備えて再取得
    scriptComp = registry->GetComponent<ScriptComponent>(entity);
    if (!scriptComp || scriptComp->scriptObject)
    {
        newObj->Release(); // 不要ならリークさせず解放
        return true;
    }

    scriptComp->scriptObject = newObj; // AddRef済みの所有権を移す
    ApplySavedProperties(scriptManager_->GetScriptEngine(), scriptComp->scriptObject, scriptComp);

    scriptComp->initFunc = type->GetMethodByDecl("void Initialize()");
    scriptComp->updateFunc = type->GetMethodByDecl("void Update()");
    scriptComp->onCollisionEnterFunc = type->GetMethodByDecl("void OnCollisionEnter(Entity)");
    scriptComp->onCollisionStayFunc = type->GetMethodByDecl("void OnCollisionStay(Entity)");
    scriptComp->onCollisionExitFunc = type->GetMethodByDecl("void OnCollisionExit(Entity)");
    scriptComp->onTriggerEnterFunc = type->GetMethodByDecl("void OnTriggerEnter(Entity)");
    scriptComp->onTriggerStayFunc = type->GetMethodByDecl("void OnTriggerStay(Entity)");
    scriptComp->onTriggerExitFunc = type->GetMethodByDecl("void OnTriggerExit(Entity)");

    if (scriptComp->initFunc)
    {
        // Initialize() 中にコンポーネントが破棄／再確保されても落ちないように保護
        asIScriptFunction* initFunc = scriptComp->initFunc;
        newObj->AddRef();
        bool ok = ExecuteInitializeMethod(newObj, initFunc, entity, "スクリプト");
        newObj->Release();
        if (!ok) return false;
    }

    return true;
}

/// @brief BehaviorTreeComponent の各AIスクリプト初期化
/// @param registry 
/// @param entity 
/// @return 
bool Detail::ScriptSystem::InitializeBehaviorTreeScripts(RegistryECS* registry, Entity entity)
{
    auto* btComp = registry->GetComponent<BehaviorTreeComponent>(entity);
    if (!btComp) return true;

    size_t entryCount = btComp->entries.size();
    auto* scriptEngine = scriptManager_->GetScriptEngine();

    // 範囲for文ではなくインデックス走査にし、Execute() の前後で btComp を毎回再取得する
    for (size_t i = 0; i < entryCount; ++i)
    {
        btComp = registry->GetComponent<BehaviorTreeComponent>(entity);
        if (!btComp || i >= btComp->entries.size()) return true;

        auto& entry = btComp->entries[i];
        if (!entry.aiScriptHandle.IsValid() || entry.aiScriptObject) continue;

        ScriptHandle handle = entry.aiScriptHandle;

        asITypeInfo* type = nullptr;
        bool hasError = false;
        asIScriptObject* newObj = CreateScriptInstance(handle, entity, &type, "AIスクリプト", hasError);
        if (hasError) return false;
        if (!newObj || !type) continue;

        btComp = registry->GetComponent<BehaviorTreeComponent>(entity);
        if (!btComp || i >= btComp->entries.size() || btComp->entries[i].aiScriptObject)
        {
            newObj->Release();
            continue;
        }

        btComp->entries[i].aiScriptObject = newObj;
        ApplySavedProperties(scriptEngine, btComp->entries[i].aiScriptObject, &btComp->entries[i]);

        if (asIScriptFunction* initFunc = type->GetMethodByDecl("void Initialize()"))
        {
            newObj->AddRef();
            bool ok = ExecuteInitializeMethod(newObj, initFunc, entity, "AIスクリプト");
            newObj->Release();
            if (!ok) return false;
        }
    }

    return true;
}

/// @brief ComboTreeComponent の各コンボスクリプト初期化
/// @param registry 
/// @param entity 
/// @return 
bool Detail::ScriptSystem::InitializeComboTreeScripts(RegistryECS* registry, Entity entity)
{
    auto* comboComp = registry->GetComponent<ComboTreeComponent>(entity);
    if (!comboComp) return true;

    size_t entryCount = comboComp->entries.size();
    auto* scriptEngine = scriptManager_->GetScriptEngine();

    for (size_t i = 0; i < entryCount; ++i)
    {
        comboComp = registry->GetComponent<ComboTreeComponent>(entity);
        if (!comboComp || i >= comboComp->entries.size()) return true;

        auto& entry = comboComp->entries[i];
        if (!entry.comboScriptHandle.IsValid() || entry.comboScriptObject) continue;

        ScriptHandle handle = entry.comboScriptHandle;

        asITypeInfo* type = nullptr;
        bool hasError = false;
        asIScriptObject* newObj = CreateScriptInstance(handle, entity, &type, "コンボスクリプト", hasError);
        if (hasError) return false;
        if (!newObj || !type) continue;

        comboComp = registry->GetComponent<ComboTreeComponent>(entity);
        if (!comboComp || i >= comboComp->entries.size() || comboComp->entries[i].comboScriptObject)
        {
            newObj->Release();
            continue;
        }

        comboComp->entries[i].comboScriptObject = newObj;
        ApplySavedProperties(scriptEngine, comboComp->entries[i].comboScriptObject, &comboComp->entries[i]);

        if (asIScriptFunction* initFunc = type->GetMethodByDecl("void Initialize()"))
        {
            newObj->AddRef();
            bool ok = ExecuteInitializeMethod(newObj, initFunc, entity, "コンボスクリプト");
            newObj->Release();
            if (!ok) return false;
        }
    }

    return true;
}
