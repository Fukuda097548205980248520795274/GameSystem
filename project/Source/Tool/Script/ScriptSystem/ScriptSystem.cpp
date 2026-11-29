#include "ScriptSystem.hpp"
#include "Engine.hpp"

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
