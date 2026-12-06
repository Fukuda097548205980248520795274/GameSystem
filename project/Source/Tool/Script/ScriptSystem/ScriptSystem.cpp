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

        asITypeInfo* objType = scriptObj->GetObjectType();
        for (asUINT i = 0; i < objType->GetPropertyCount(); i++)
        {
            const char* propName = nullptr;
            int typeId = 0;
            bool isPrivate = false;
            bool isProtected = false;
            objType->GetProperty(i, &propName, &typeId, &isPrivate, &isProtected, nullptr, nullptr, nullptr);

            if (isPrivate || isProtected) continue;

            void* propAddr = scriptObj->GetAddressOfProperty(i);
            if (!propAddr) continue;

            if (typeId == asTYPEID_INT32 && comp->savedIntProperties.count(propName))
                *(int*)propAddr = comp->savedIntProperties.at(propName);
            else if (typeId == asTYPEID_FLOAT && comp->savedFloatProperties.count(propName))
                *(float*)propAddr = comp->savedFloatProperties.at(propName);
            else if (typeId == asTYPEID_BOOL && comp->savedBoolProperties.count(propName))
                *(bool*)propAddr = comp->savedBoolProperties.at(propName);
            else if (typeId == scriptEngine->GetTypeIdByDecl("Vector2") && comp->savedVector2Properties.count(propName))
                *(Vector2*)propAddr = comp->savedVector2Properties.at(propName);
            else if (typeId == scriptEngine->GetTypeIdByDecl("Vector3") && comp->savedVector3Properties.count(propName))
                *(Vector3*)propAddr = comp->savedVector3Properties.at(propName);
            else if (typeId == scriptEngine->GetTypeIdByDecl("string") && comp->savedStringProperties.count(propName))
                *(std::string*)propAddr = comp->savedStringProperties.at(propName);
            else if (typeId == scriptEngine->GetTypeIdByDecl("Entity") && comp->savedEntityProperties.count(propName))
                *(Entity*)propAddr = comp->savedEntityProperties.at(propName);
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
    // 有効なエンティティを取得
    auto activeEntities = registry->GetActiveEntities();

    // スクリプトエンジンを取得
    auto scriptEngine = scriptManager_->GetScriptEngine();

    for (Entity entity : activeEntities)
    {
        // プレハブ（雛形）自体はスクリプトを実行しない
        if (registry->HasComponent<PrefabComponent>(entity)) continue;

        // スクリプトコンポーネントを持っていない場合はスキップ
        if (auto scriptComp = registry->GetComponent<ScriptComponent>(entity))
        {
            // スクリプトハンドルが無効な場合はスキップ
            if (!scriptComp->handle.IsValid()) continue;

            // スクリプトインスタンスの生成（初回のみ）
            if (!scriptComp->scriptObject)
            {
                // スクリプトがロードされていない場合はスキップ
                if (!scriptManager_->EnsureLoaded(scriptComp->handle))continue;

                // スクリプトモジュールを取得
                std::string moduleName = scriptManager_->GetModuleName(scriptComp->handle);
                asIScriptModule* mod = scriptEngine->GetModule(moduleName.c_str());
                if (!mod) continue;

                // スクリプトクラスの型情報を取得
                std::string className = scriptManager_->GetScriptClass(scriptComp->handle);
                asITypeInfo* type = mod->GetTypeInfoByName(className.c_str());
                if (!type) continue;

                // コンストラクタ呼び出し
                asIScriptFunction* factory = type->GetFactoryByDecl((className + "@ " + className + "()").c_str());

                // コンストラクタが見つからない場合はエラーログを出力してスキップ
                if (!factory)
                {
                    Engine::GetInstance()->Log(LogLevel::Error, "スクリプトのコンストラクタが見つかりません: " + className);
                    continue;
                }

                asIScriptContext* ctx = scriptEngine->RequestContext();
                ctx->Prepare(factory);

                // エンティティIDをスクリプト側に渡すためにユーザーデータとして設定
                ctx->SetUserData(reinterpret_cast<void*>(static_cast<uintptr_t>(entity)));

                // 例外コールバック
                ctx->SetExceptionCallback(asFUNCTION(Detail::ScriptSystem::ExceptionCallback), nullptr, asCALL_CDECL);

#ifdef DEVELOPMENT
                // デバッグ用のラインコールバック
                auto startTime = std::chrono::steady_clock::now();
                ctx->SetLineCallback(asFUNCTION(Detail::ScriptSystem::LineCallback), &startTime, asCALL_CDECL);
#endif

                // コンストラクタ
                int r = ctx->Execute();
                bool hasError = (r != asEXECUTION_FINISHED);
                if (hasError)
                {
                    Engine::GetInstance()->Log(LogLevel::Error, "スクリプトのコンストラクタ実行時にエラーが発生しました");
                    Engine::GetInstance()->StopExecution();
                }
                else
                {
                    // 正常終了時のみ取得
                    scriptComp->scriptObject = static_cast<asIScriptObject*>(ctx->GetReturnObject());
                    if (scriptComp->scriptObject) scriptComp->scriptObject->AddRef();
                }

#ifdef DEVELOPMENT

                // デバッグ用のラインコールバックをクリア
                ctx->ClearLineCallback();
#endif

                // コンテキストを返却
                scriptEngine->ReturnContext(ctx);

                // エラー発生時は Initialize や他エンティティの Update に進まず即座に終了
                if (hasError)
                {
                    return;
                }

                // スクリプトのプロパティを保存している場合は、スクリプトオブジェクトに反映する
                ApplySavedProperties(scriptEngine, scriptComp->scriptObject, scriptComp);

                // メソッドの取得
                scriptComp->initFunc = type->GetMethodByDecl("void Initialize()");
                scriptComp->updateFunc = type->GetMethodByDecl("void Update()");

                // 衝突判定関連のメソッドを取得
                scriptComp->onCollisionEnterFunc = type->GetMethodByDecl("void OnCollisionEnter(Entity)");
                scriptComp->onCollisionStayFunc = type->GetMethodByDecl("void OnCollisionStay(Entity)");
                scriptComp->onCollisionExitFunc = type->GetMethodByDecl("void OnCollisionExit(Entity)");
                scriptComp->onTriggerEnterFunc = type->GetMethodByDecl("void OnTriggerEnter(Entity)");
                scriptComp->onTriggerStayFunc = type->GetMethodByDecl("void OnTriggerStay(Entity)");
                scriptComp->onTriggerExitFunc = type->GetMethodByDecl("void OnTriggerExit(Entity)");

                // Initialize の実行
                if (scriptComp->initFunc)
                {
                    asIScriptContext* initCtx = scriptEngine->RequestContext();
                    initCtx->Prepare(scriptComp->initFunc);
                    initCtx->SetObject(scriptComp->scriptObject);

                    // エンティティIDをスクリプト側に渡すためにユーザーデータとして設定
                    initCtx->SetUserData(reinterpret_cast<void*>(static_cast<uintptr_t>(entity)));

                    // 例外コールバックを設定
                    initCtx->SetExceptionCallback(asFUNCTION(Detail::ScriptSystem::ExceptionCallback), nullptr, asCALL_CDECL);

#ifdef DEVELOPMENT
                    // デバッグ用のラインコールバック
                    auto initStartTime = std::chrono::steady_clock::now();
                    initCtx->SetLineCallback(asFUNCTION(Detail::ScriptSystem::LineCallback), &initStartTime, asCALL_CDECL);
#endif

                    // Initialize メソッドの実行
                    int r = initCtx->Execute();
                    bool hasError = (r != asEXECUTION_FINISHED);
                    if (hasError)
                    {
                        Engine::GetInstance()->Log(LogLevel::Error, "スクリプトの初期化時にエラーが発生しました");
                        Engine::GetInstance()->StopExecution();
                    }

#ifdef DEVELOPMENT
                    // デバッグ用のラインコールバックをクリア
                    initCtx->ClearLineCallback();
#endif

                    // コンテキストを返却
                    scriptEngine->ReturnContext(initCtx);

                    // エラー発生時は Initialize や他エンティティの Update に進まず即座に終了
                    if (hasError)
                    {
                        return;
                    }
                }
            }

            // Update メソッドの実行
            if (scriptComp->scriptObject && scriptComp->updateFunc)
            {
                asIScriptContext* ctx = scriptEngine->RequestContext();
                ctx->Prepare(scriptComp->updateFunc);
                ctx->SetObject(scriptComp->scriptObject);

                // エンティティIDをスクリプト側に渡すためにユーザーデータとして設定
                ctx->SetUserData(reinterpret_cast<void*>(static_cast<uintptr_t>(entity)));

                // 例外コールバックを設定
                ctx->SetExceptionCallback(asFUNCTION(Detail::ScriptSystem::ExceptionCallback), nullptr, asCALL_CDECL);

#ifdef DEVELOPMENT
                // デバッグ用のラインコールバック
                auto startTime = std::chrono::steady_clock::now();
                ctx->SetLineCallback(asFUNCTION(Detail::ScriptSystem::LineCallback), &startTime, asCALL_CDECL);
#endif

                // Update メソッドの実行
                int r = ctx->Execute();
                bool hasError = (r != asEXECUTION_FINISHED);
                if (hasError)
                {
                    Engine::GetInstance()->Log(LogLevel::Error, "スクリプトの更新処理時にエラーが発生しました");
                    Engine::GetInstance()->StopExecution();
                }

#ifdef DEVELOPMENT

                // デバッグ用のラインコールバックをクリア
                ctx->ClearLineCallback();
#endif

                // コンテキストを返却
                scriptEngine->ReturnContext(ctx);

                // エラー発生時は Initialize や他エンティティの Update に進まず即座に終了
                if (hasError)
                {
                    return;
                }
            }
        }

        // BehaviorTreeComponentを持っている場合は、AIスクリプトの初期化を行う
        if (auto btComp = registry->GetComponent<BehaviorTreeComponent>(entity))
        {
            if (btComp->aiScriptHandle.IsValid() && !btComp->aiScriptObject)
            {
                if (!scriptManager_->EnsureLoaded(btComp->aiScriptHandle)) continue;

                std::string moduleName = scriptManager_->GetModuleName(btComp->aiScriptHandle);
                asIScriptModule* mod = scriptEngine->GetModule(moduleName.c_str());
                if (!mod) continue;

                std::string className = scriptManager_->GetScriptClass(btComp->aiScriptHandle);
                asITypeInfo* type = mod->GetTypeInfoByName(className.c_str());
                if (!type) continue;

                asIScriptFunction* factory = type->GetFactoryByDecl((className + "@ " + className + "()").c_str());
                if (!factory)
                {
                    Engine::GetInstance()->Log(LogLevel::Error, "AIスクリプトのコンストラクタが見つかりません: " + className);
                    continue;
                }

                asIScriptContext* ctx = scriptEngine->RequestContext();
                ctx->Prepare(factory);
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
                    Engine::GetInstance()->Log(LogLevel::Error, "AIスクリプトのコンストラクタ実行時にエラーが発生しました");
                    Engine::GetInstance()->StopExecution();
                }
                else
                {
                    btComp->aiScriptObject = static_cast<asIScriptObject*>(ctx->GetReturnObject());
                    if (btComp->aiScriptObject) btComp->aiScriptObject->AddRef();
                }
#ifdef DEVELOPMENT
                ctx->ClearLineCallback();
#endif
                scriptEngine->ReturnContext(ctx);
                if (hasError) return;

                // インスペクターで編集した public 変数を反映
                ApplySavedProperties(scriptEngine, btComp->aiScriptObject, btComp);

                // AIスクリプト側に Initialize() があれば実行
                if (asIScriptFunction* initFunc = type->GetMethodByDecl("void Initialize()"))
                {
                    asIScriptContext* initCtx = scriptEngine->RequestContext();
                    initCtx->Prepare(initFunc);
                    initCtx->SetObject(btComp->aiScriptObject);
                    initCtx->SetUserData(reinterpret_cast<void*>(static_cast<uintptr_t>(entity)));
                    initCtx->SetExceptionCallback(asFUNCTION(Detail::ScriptSystem::ExceptionCallback), nullptr, asCALL_CDECL);
#ifdef DEVELOPMENT
                    auto initStartTime = std::chrono::steady_clock::now();
                    initCtx->SetLineCallback(asFUNCTION(Detail::ScriptSystem::LineCallback), &initStartTime, asCALL_CDECL);
#endif
                    int initR = initCtx->Execute();
                    bool initErr = (initR != asEXECUTION_FINISHED);
                    if (initErr)
                    {
                        Engine::GetInstance()->Log(LogLevel::Error, "AIスクリプトの初期化時にエラーが発生しました");
                        Engine::GetInstance()->StopExecution();
                    }
#ifdef DEVELOPMENT
                    initCtx->ClearLineCallback();
#endif
                    scriptEngine->ReturnContext(initCtx);
                    if (initErr) return;
                }
            }
        }

        // ComboTreeComponentを持っている場合は、コンボスクリプトの初期化を行う
        if (auto comboComp = registry->GetComponent<ComboTreeComponent>(entity))
        {
            if (comboComp->comboScriptHandle.IsValid() && !comboComp->comboScriptObject)
            {
                if (!scriptManager_->EnsureLoaded(comboComp->comboScriptHandle)) continue;

                std::string moduleName = scriptManager_->GetModuleName(comboComp->comboScriptHandle);
                asIScriptModule* mod = scriptEngine->GetModule(moduleName.c_str());
                if (!mod) continue;

                std::string className = scriptManager_->GetScriptClass(comboComp->comboScriptHandle);
                asITypeInfo* type = mod->GetTypeInfoByName(className.c_str());
                if (!type) continue;

                asIScriptFunction* factory = type->GetFactoryByDecl((className + "@ " + className + "()").c_str());
                if (!factory)
                {
                    Engine::GetInstance()->Log(LogLevel::Error, "コンボスクリプトのコンストラクタが見つかりません: " + className);
                    continue;
                }

                asIScriptContext* ctx = scriptEngine->RequestContext();
                ctx->Prepare(factory);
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
                    Engine::GetInstance()->Log(LogLevel::Error, "コンボスクリプトのコンストラクタ実行時にエラーが発生しました");
                    Engine::GetInstance()->StopExecution();
                }
                else
                {
                    comboComp->comboScriptObject = static_cast<asIScriptObject*>(ctx->GetReturnObject());
                    if (comboComp->comboScriptObject) comboComp->comboScriptObject->AddRef();
                }
#ifdef DEVELOPMENT
                ctx->ClearLineCallback();
#endif
                scriptEngine->ReturnContext(ctx);
                if (hasError) return;

                // インスペクターで編集した public 変数を反映
                ApplySavedProperties(scriptEngine, comboComp->comboScriptObject, comboComp);

                // コンボスクリプト側に Initialize() があれば実行
                if (asIScriptFunction* initFunc = type->GetMethodByDecl("void Initialize()"))
                {
                    asIScriptContext* initCtx = scriptEngine->RequestContext();
                    initCtx->Prepare(initFunc);
                    initCtx->SetObject(comboComp->comboScriptObject);
                    initCtx->SetUserData(reinterpret_cast<void*>(static_cast<uintptr_t>(entity)));
                    initCtx->SetExceptionCallback(asFUNCTION(Detail::ScriptSystem::ExceptionCallback), nullptr, asCALL_CDECL);
#ifdef DEVELOPMENT
                    auto initStartTime = std::chrono::steady_clock::now();
                    initCtx->SetLineCallback(asFUNCTION(Detail::ScriptSystem::LineCallback), &initStartTime, asCALL_CDECL);
#endif
                    int initR = initCtx->Execute();
                    bool initErr = (initR != asEXECUTION_FINISHED);
                    if (initErr)
                    {
                        Engine::GetInstance()->Log(LogLevel::Error, "コンボスクリプトの初期化時にエラーが発生しました");
                        Engine::GetInstance()->StopExecution();
                    }
#ifdef DEVELOPMENT
                    initCtx->ClearLineCallback();
#endif
                    scriptEngine->ReturnContext(initCtx);
                    if (initErr) return;
                }
            }

            // コンボツリーが存在する場合は、コンボツリーの更新を行う
            if (comboComp->comboTree && GetComboTreeScriptObject(entity))
            {
                if (!comboComp->comboTree->IsAttacking())
                {
                    // スクリプト側の開始判定メソッドが true のときだけコンボを開始する
                    if (CallComboBoolMethod(entity, "CanStartCombo", false, true))
                    {
                        comboComp->comboTree->TryStart();
                    }
                }
                else
                {
                    comboComp->comboTree->Update();
                }
            }
        }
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

    if (registry->HasComponent<ComboTreeComponent>(entity))
    {
        auto* comboComp = registry->GetComponent<ComboTreeComponent>(entity);
        if (comboComp->comboScriptObject)
        {
            return comboComp->comboScriptObject;
        }
    }

    return scriptManager_->GetScriptFromEntity(entity);
}

/// @brief BehaviorTreeComponentに関連付けられたスクリプトオブジェクトを取得する
/// @param entity 
/// @return 
asIScriptObject* Detail::ScriptSystem::GetBehaviorTreeScriptObject(Entity entity)
{
    auto registry = Engine::GetInstance()->GetRegistryECS();
    if (!registry) return nullptr;

    // BehaviorTreeComponent に専用AIスクリプトがあれば優先して返す
    if (registry->HasComponent<BehaviorTreeComponent>(entity))
    {
        auto* btComp = registry->GetComponent<BehaviorTreeComponent>(entity);
        if (btComp->aiScriptObject)
        {
            return btComp->aiScriptObject;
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

/// @brief 衝突判定イベントに関連するスクリプトメソッドを呼び出す
/// @param self 
/// @param other 
/// @param type 
/// @param isTrigger 
void Detail::ScriptSystem::InvokeCollisionMethod(Entity self, Entity other, CollisionEventType type, bool isTrigger)
{
    auto registry = Engine::GetInstance()->GetRegistryECS();
    if (!registry || !registry->HasComponent<ScriptComponent>(self)) return;

    auto* scriptComp = registry->GetComponent<ScriptComponent>(self);
    if (!scriptComp || !scriptComp->scriptObject) return;

    // 呼び出すメソッドを選択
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

    auto scriptEngine = scriptManager_->GetScriptEngine();
    asIScriptContext* ctx = scriptEngine->RequestContext();
    ctx->Prepare(func);
    ctx->SetObject(scriptComp->scriptObject);

    // 値型 (asOBJ_VALUE) として登録されている Entity を第0引数にセット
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
