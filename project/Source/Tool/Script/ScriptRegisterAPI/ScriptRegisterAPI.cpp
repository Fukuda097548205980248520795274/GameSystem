#include "ScriptRegisterAPI.hpp"
#include <scriptarray/scriptarray.h>

#include "Engine.hpp"
#include "Matrix/Matrix4x4/Matrix4x4.hpp"
#include "Matrix/Matrix3x3/Matrix3x3.hpp"

namespace
{
    /// @brief 実行中のスクリプトコンテキストに例外を設定する
    void ThrowScriptException(const std::string& message)
    {
        if (asIScriptContext* ctx = asGetActiveContext())
        {
            ctx->SetException(message.c_str());
        }
    }

    /// @brief コンテキストからエンティティIDを取得するヘルパー
    Entity GetActiveEntity()
    {
        asIScriptContext* ctx = asGetActiveContext();
        if (!ctx) return kNullEntity;
        return static_cast<Entity>(reinterpret_cast<uintptr_t>(ctx->GetUserData()));
    }

    /// @brief 自身のコンポーネントを取得する
    template<typename T>
    T GetComponentFromScript()
    {
        Entity entity = GetActiveEntity();
        auto registry = Engine::GetInstance()->GetRegistryECS();

        if (!registry)
        {
            ThrowScriptException("RegistryECS が無効です。");
            return T();
        }
        if (entity == kNullEntity)
        {
            ThrowScriptException("エンティティが無効（kNullEntity）のためコンポーネントを取得できません: " + std::string(typeid(T).name()));
            return T();
        }
        if (!registry->HasComponent<T>(entity))
        {
            ThrowScriptException("エンティティが指定されたコンポーネントを持っていません: " + std::string(typeid(T).name()));
            return T();
        }

        return *registry->GetComponent<T>(entity);
    }

    /// @brief 指定エンティティのコンポーネントを取得する
    template<typename T>
    T GetComponentOfEntity(Entity targetEntity)
    {
        auto registry = Engine::GetInstance()->GetRegistryECS();

        if (!registry)
        {
            ThrowScriptException("RegistryECS が無効です。");
            return T();
        }
        if (targetEntity == kNullEntity)
        {
            ThrowScriptException("指定されたターゲットエンティティが無効（kNullEntity）です: " + std::string(typeid(T).name()));
            return T();
        }
        if (!registry->HasComponent<T>(targetEntity))
        {
            ThrowScriptException("ターゲットエンティティが指定されたコンポーネントを持っていません: " + std::string(typeid(T).name()));
            return T();
        }

        return *registry->GetComponent<T>(targetEntity);
    }

    /// @brief コンポーネントを適用する
    template<typename T>
    void SetComponentFromScript(const T& component)
    {
        Entity entity = GetActiveEntity();
        auto registry = Engine::GetInstance()->GetRegistryECS();

        if (!registry)
        {
            ThrowScriptException("RegistryECS が無効です。");
            return;
        }
        if (entity == kNullEntity)
        {
            ThrowScriptException("エンティティが無効（kNullEntity）のためコンポーネントを設定できません: " + std::string(typeid(T).name()));
            return;
        }
        if (!registry->HasComponent<T>(entity))
        {
            ThrowScriptException("エンティティが指定されたコンポーネントを持っていません: " + std::string(typeid(T).name()));
            return;
        }

        *registry->GetComponent<T>(entity) = component;
    }

    /// @brief 指定エンティティのコンポーネントを設定するヘルパー
    /// @tparam T 
    /// @param targetEntity 
    /// @param component 
    template<typename T>
    void SetComponentOfEntity(Entity targetEntity, const T& component)
    {
        auto registry = Engine::GetInstance()->GetRegistryECS();
        if (!registry || targetEntity == kNullEntity || !registry->HasComponent<T>(targetEntity))
        {
            ThrowScriptException("ターゲットエンティティにコンポーネントを設定できません: " + std::string(typeid(T).name()));
            return;
        }

        *registry->GetComponent<T>(targetEntity) = component;
    }

    /// @brief コンポーネントのGet/Set関数をまとめて登録するヘルパー
    /// @tparam T 
    /// @param engine 
    /// @param typeName 
    template<typename T>
    void RegisterComponentAccessors(asIScriptEngine* scriptEngine, const std::string& typeName)
    {
        // 取得関数
        std::string getDecl = typeName + " Get" + typeName + "()";
        int r = scriptEngine->RegisterGlobalFunction(getDecl.c_str(), asFUNCTION(GetComponentFromScript<T>), asCALL_CDECL);

        // エンティティ指定で取得する関数
        std::string getTargetDecl = typeName + " Get" + typeName + "(Entity target)";
        scriptEngine->RegisterGlobalFunction(getTargetDecl.c_str(), asFUNCTION(GetComponentOfEntity<T>), asCALL_CDECL);

        // 設定関数
        std::string setDecl = "void Set" + typeName + "(const " + typeName + " &in)";
        r = scriptEngine->RegisterGlobalFunction(setDecl.c_str(), asFUNCTION(SetComponentFromScript<T>), asCALL_CDECL);

        // エンティティ指定で設定する関数
        std::string setTargetDecl = "void Set" + typeName + "(Entity target, const " + typeName + " &in)";
        scriptEngine->RegisterGlobalFunction(setTargetDecl.c_str(), asFUNCTION(SetComponentOfEntity<T>), asCALL_CDECL);
    }

    /// @brief 指定されたタグを持つエンティティを検索する関数
    /// @param targetTag 
    /// @return 
    CScriptArray* FindEntitiesWithTag(const std::string& targetTag)
    {
        asIScriptContext* ctx = asGetActiveContext();
        if (!ctx) return nullptr;

        asIScriptEngine* engine = ctx->GetEngine();

        // array<Entity> の型情報を取得
        asITypeInfo* arrayType = engine->GetTypeInfoByDecl("array<Entity>");
        CScriptArray* resultArray = CScriptArray::Create(arrayType);

        auto registry = Engine::GetInstance()->GetRegistryECS();
        if (!registry) return resultArray;

        for (Entity entity : registry->GetActiveEntities())
        {
            // プレハブ（雛形）は除外（ScriptSystemと同様の配慮）
            if (registry->HasComponent<PrefabRenderComponent>(entity)) continue;

            if (registry->HasComponent<TagComponent>(entity))
            {
                auto tagComp = registry->GetComponent<TagComponent>(entity);
                if (tagComp && tagComp->tag == targetTag)
                {
                    resultArray->InsertLast(&entity);
                }
            }
        }

        return resultArray;
    }

    /// @brief 指定エンティティのビヘイビアツリー切り替えを予約するヘルパー
    /// @param entity 
    /// @param key 
    /// @return 
    bool RequestBehaviorTreeSwitch(Entity entity, const std::string& key)
    {
        auto engine = Engine::GetInstance();
        auto registry = engine ? engine->GetRegistryECS() : nullptr;
        if (!registry || entity == kNullEntity) return false;

        // ビヘイビアツリーコンポーネントを持っていない場合はエラー
        if (!registry->HasComponent<BehaviorTreeComponent>(entity))
        {
            engine->Log(LogLevel::Warning, "BehaviorTree::Switch 失敗: エンティティが BehaviorTreeComponent を持っていません (ID: " + std::to_string(entity) + ")");
            return false;
        }

        // ビヘイビアツリーコンポーネントを取得して切り替えをリクエスト
        auto* btComp = registry->GetComponent<BehaviorTreeComponent>(entity);
        if (!btComp || !btComp->RequestSwitch(key, false))
        {
            engine->Log(LogLevel::Warning, "BehaviorTree::Switch 失敗: 指定されたキーが見つかりません: " + key + " (Entity ID: " + std::to_string(entity) + ")");
            return false;
        }

        return true;
    }

    /// @brief 指定エンティティのコンボツリー切り替えを予約するヘルパー
    /// @param entity 
    /// @param key 
    /// @return 
    bool RequestComboTreeSwitch(Entity entity, const std::string& key)
    {
        auto engine = Engine::GetInstance();
        auto registry = engine ? engine->GetRegistryECS() : nullptr;
        if (!registry || entity == kNullEntity) return false;

        // コンボツリーコンポーネントを持っていない場合はエラー
        if (!registry->HasComponent<ComboTreeComponent>(entity))
        {
            engine->Log(LogLevel::Warning, "ComboTree::Switch 失敗: エンティティが ComboTreeComponent を持っていません (ID: " + std::to_string(entity) + ")");
            return false;
        }

        // コンボツリーコンポーネントを取得して切り替えをリクエスト
        auto* ctComp = registry->GetComponent<ComboTreeComponent>(entity);
        if (!ctComp || !ctComp->RequestSwitch(key, false))
        {
            engine->Log(LogLevel::Warning, "ComboTree::Switch 失敗: 指定されたキーが見つかりません: " + key + " (Entity ID: " + std::to_string(entity) + ")");
            return false;
        }

        return true;
    }

    /// @brief 指定されたエンティティの配列をスクリプト用に作成するヘルパー
    /// @param entities 
    /// @return 
    CScriptArray* CreateEntityArray(const std::vector<Entity>& entities)
    {
        asIScriptContext* ctx = asGetActiveContext();
        if (!ctx) return nullptr;

        asIScriptEngine* engine = ctx->GetEngine();
        asITypeInfo* arrayType = engine->GetTypeInfoByDecl("array<Entity>");
        CScriptArray* resultArray = CScriptArray::Create(arrayType);

        for (Entity e : entities)
        {
            resultArray->InsertLast(&e);
        }
        return resultArray;
    }

    /// @brief スクリプトから球体の衝突を検索する
    /// @param center 
    /// @param radius 
    /// @param layerMask 
    /// @return 
    CScriptArray* OverlapSphereFromScript(const Vector3& center, float radius, uint32_t layerMask)
    {
        auto* engine = Engine::GetInstance();
        auto* registry = engine ? engine->GetRegistryECS() : nullptr;
        auto* collision = engine ? engine->GetCollisionSystem() : nullptr;
        if (!registry || !collision) return CreateEntityArray({});

        SphereShape query{ center, radius };
        auto hits = collision->OverlapShape(registry, query, layerMask, GetActiveEntity());
        return CreateEntityArray(hits);
    }

    /// @brief スクリプトからボックスの衝突を検索する
    /// @param center 
    /// @param halfSize 
    /// @param layerMask 
    /// @return 
    CScriptArray* OverlapBoxFromScript(const Vector3& center, const Vector3& halfSize, uint32_t layerMask)
    {
        auto* engine = Engine::GetInstance();
        auto* registry = engine ? engine->GetRegistryECS() : nullptr;
        auto* collision = engine ? engine->GetCollisionSystem() : nullptr;
        if (!registry || !collision) return CreateEntityArray({});

        AABBShape query{ center, halfSize };
        auto hits = collision->OverlapShape(registry, query, layerMask, GetActiveEntity());
        return CreateEntityArray(hits);
    }


    /// @brief 指定エンティティの ColliderComponent を取得する
    ColliderComponent* GetColliderComponent(Entity entity)
    {
        if (entity == kNullEntity) return nullptr;
        auto* engine = Engine::GetInstance();
        auto* registry = engine ? engine->GetRegistryECS() : nullptr;
        if (!registry || !registry->HasComponent<ColliderComponent>(entity)) return nullptr;
        return registry->GetComponent<ColliderComponent>(entity);
    }

    /// @brief インデックス指定で ColliderEntry を取得する
    ColliderEntry* GetColliderEntry(Entity entity, int index)
    {
        if (index < 0) return nullptr;
        auto* col = GetColliderComponent(entity);
        return col ? col->GetCollider(static_cast<size_t>(index)) : nullptr;
    }

    /// @brief 名前指定で ColliderEntry を取得する
    ColliderEntry* GetColliderEntryByName(Entity entity, const std::string& name)
    {
        auto* col = GetColliderComponent(entity);
        return col ? col->FindCollider(name) : nullptr;
    }
}

/// @brief 数学APIをスクリプトエンジンに登録する
/// @param scriptEngine 
void Detail::ScriptRegisterAPI::RegisterMathAPI(asIScriptEngine* scriptEngine)
{
    // Vector3 の登録
    scriptEngine->RegisterObjectType("Vector3", sizeof(Vector3), asOBJ_VALUE | asOBJ_POD | asGetTypeTraits<Vector3>());
    scriptEngine->RegisterObjectProperty("Vector3", "float x", asOFFSET(Vector3, x));
    scriptEngine->RegisterObjectProperty("Vector3", "float y", asOFFSET(Vector3, y));
    scriptEngine->RegisterObjectProperty("Vector3", "float z", asOFFSET(Vector3, z));

    // 正規化
    scriptEngine->RegisterObjectMethod("Vector3", "Vector3 Normalize() const", asMETHOD(Vector3, Normalize), asCALL_THISCALL);

    // デフォルトコンストラクタの登録
    scriptEngine->RegisterObjectBehaviour("Vector3", asBEHAVE_CONSTRUCT, "void f()", asFUNCTIONPR([](void* memory) { new(memory) Vector3(); }, (void*), void), asCALL_CDECL_OBJLAST);

    // 引数付きコンストラクタの登録
    scriptEngine->RegisterObjectBehaviour("Vector3", asBEHAVE_CONSTRUCT, "void f(float x, float y, float z)", asFUNCTIONPR([](void* memory, float x, float y, float z) { new(memory) Vector3(x, y, z); }, (void*, float, float, float), void), asCALL_CDECL_OBJFIRST);

    // 自己代入演算子の登録
    scriptEngine->RegisterObjectMethod("Vector3", "Vector3& opAddAssign(const Vector3 &in)", asMETHODPR(Vector3, operator+=, (const Vector3&), Vector3&), asCALL_THISCALL);
    scriptEngine->RegisterObjectMethod("Vector3", "Vector3& opSubAssign(const Vector3 &in)", asMETHODPR(Vector3, operator-=, (const Vector3&), Vector3&), asCALL_THISCALL);
    scriptEngine->RegisterObjectMethod("Vector3", "Vector3& opMulAssign(float)", asMETHODPR(Vector3, operator*=, (float), Vector3&), asCALL_THISCALL);
    scriptEngine->RegisterObjectMethod("Vector3", "Vector3& opDivAssign(float)", asMETHODPR(Vector3, operator/=, (float), Vector3&), asCALL_THISCALL);
    scriptEngine->RegisterObjectMethod("Vector3", "Vector3& opAssign(const Vector3 &in)", asMETHODPR(Vector3, operator=, (const Vector3&), Vector3&), asCALL_THISCALL);

    // 二項演算子の登録
    scriptEngine->RegisterObjectMethod("Vector3", "Vector3 opAdd(const Vector3 &in) const", asFUNCTIONPR(operator+, (const Vector3&, const Vector3&), Vector3), asCALL_CDECL_OBJFIRST);
    scriptEngine->RegisterObjectMethod("Vector3", "Vector3 opSub(const Vector3 &in) const", asFUNCTIONPR(operator-, (const Vector3&, const Vector3&), Vector3), asCALL_CDECL_OBJFIRST);
    scriptEngine->RegisterObjectMethod("Vector3", "Vector3 opMul(float) const", asFUNCTIONPR(operator*, (const Vector3&, float), Vector3), asCALL_CDECL_OBJFIRST);
    scriptEngine->RegisterObjectMethod("Vector3", "Vector3 opMul_r(float) const", asFUNCTIONPR(operator*, (float, const Vector3&), Vector3), asCALL_CDECL_OBJLAST);
    scriptEngine->RegisterObjectMethod("Vector3", "Vector3 opDiv(float) const", asFUNCTIONPR(operator/, (const Vector3&, float), Vector3), asCALL_CDECL_OBJFIRST);


    // Vector2 の登録
    scriptEngine->RegisterObjectType("Vector2", sizeof(Vector2), asOBJ_VALUE | asOBJ_POD | asGetTypeTraits<Vector2>());
    scriptEngine->RegisterObjectProperty("Vector2", "float x", asOFFSET(Vector2, x));
    scriptEngine->RegisterObjectProperty("Vector2", "float y", asOFFSET(Vector2, y));

    // 正規化
    scriptEngine->RegisterObjectMethod("Vector2", "Vector2 Normalize() const", asMETHOD(Vector2, Normalize), asCALL_THISCALL);

    // デフォルトコンストラクタの登録
    scriptEngine->RegisterObjectBehaviour("Vector2", asBEHAVE_CONSTRUCT, "void f()", asFUNCTIONPR([](void* memory) { new(memory) Vector2(); }, (void*), void), asCALL_CDECL_OBJLAST);

    // 引数付きコンストラクタの登録
    scriptEngine->RegisterObjectBehaviour("Vector2", asBEHAVE_CONSTRUCT, "void f(float x, float y)", asFUNCTIONPR([](void* memory, float x, float y) { new(memory) Vector2(x, y); }, (void*, float, float), void), asCALL_CDECL_OBJFIRST);

    // 自己代入演算子の登録
    scriptEngine->RegisterObjectMethod("Vector2", "Vector2& opAddAssign(const Vector2 &in)", asMETHODPR(Vector2, operator+=, (const Vector2&), Vector2&), asCALL_THISCALL);
    scriptEngine->RegisterObjectMethod("Vector2", "Vector2& opSubAssign(const Vector2 &in)", asMETHODPR(Vector2, operator-=, (const Vector2&), Vector2&), asCALL_THISCALL);
    scriptEngine->RegisterObjectMethod("Vector2", "Vector2& opMulAssign(float)", asMETHODPR(Vector2, operator*=, (float), Vector2&), asCALL_THISCALL);
    scriptEngine->RegisterObjectMethod("Vector2", "Vector2& opDivAssign(float)", asMETHODPR(Vector2, operator/=, (float), Vector2&), asCALL_THISCALL);
    scriptEngine->RegisterObjectMethod("Vector2", "Vector2& opAssign(const Vector2 &in)", asMETHODPR(Vector2, operator=, (const Vector2&), Vector2&), asCALL_THISCALL);

    // 二項演算子の登録
    scriptEngine->RegisterObjectMethod("Vector2", "Vector2 opAdd(const Vector2 &in) const", asFUNCTIONPR(operator+, (const Vector2&, const Vector2&), Vector2), asCALL_CDECL_OBJFIRST);
    scriptEngine->RegisterObjectMethod("Vector2", "Vector2 opSub(const Vector2 &in) const", asFUNCTIONPR(operator-, (const Vector2&, const Vector2&), Vector2), asCALL_CDECL_OBJFIRST);
    scriptEngine->RegisterObjectMethod("Vector2", "Vector2 opMul(float) const", asFUNCTIONPR(operator*, (const Vector2&, float), Vector2), asCALL_CDECL_OBJFIRST);
    scriptEngine->RegisterObjectMethod("Vector2", "Vector2 opMul_r(float) const", asFUNCTIONPR(operator*, (float, const Vector2&), Vector2), asCALL_CDECL_OBJLAST);
    scriptEngine->RegisterObjectMethod("Vector2", "Vector2 opDiv(float) const", asFUNCTIONPR(operator/, (const Vector2&, float), Vector2), asCALL_CDECL_OBJFIRST);



    // Matrix3x3 の登録
    scriptEngine->RegisterObjectType("Matrix3x3", sizeof(Matrix3x3), asOBJ_VALUE | asOBJ_POD | asGetTypeTraits<Matrix3x3>());

    // 配列アクセス用メソッドの登録
    scriptEngine->RegisterObjectMethod("Matrix3x3", "float Get(uint row, uint col) const",
        asFUNCTIONPR([](const Matrix3x3& m, uint32_t row, uint32_t col) -> float {
            if (row < 3 && col < 3) return m.m[row][col];
            return 0.0f;
            }, (const Matrix3x3&, uint32_t, uint32_t), float), asCALL_CDECL_OBJFIRST);

    scriptEngine->RegisterObjectMethod("Matrix3x3", "void Set(uint row, uint col, float value)",
        asFUNCTIONPR([](Matrix3x3& m, uint32_t row, uint32_t col, float value) {
            if (row < 3 && col < 3) m.m[row][col] = value;
            }, (Matrix3x3&, uint32_t, uint32_t, float), void), asCALL_CDECL_OBJFIRST);



    // Matrix4x4 の登録
    scriptEngine->RegisterObjectType("Matrix4x4", sizeof(Matrix4x4), asOBJ_VALUE | asOBJ_POD | asGetTypeTraits<Matrix4x4>());

    // デフォルトコンストラクタ
    scriptEngine->RegisterObjectBehaviour("Matrix4x4", asBEHAVE_CONSTRUCT, "void f()",
        asFUNCTIONPR([](void* memory) { new(memory) Matrix4x4(); }, (void*), void), asCALL_CDECL_OBJLAST);

    // 配列アクセス用メソッド
    scriptEngine->RegisterObjectMethod("Matrix4x4", "float Get(uint row, uint col) const",
        asFUNCTIONPR([](const Matrix4x4& m, uint32_t row, uint32_t col) -> float {
            if (row < 4 && col < 4) return m.m[row][col];
            return 0.0f;
            }, (const Matrix4x4&, uint32_t, uint32_t), float), asCALL_CDECL_OBJFIRST);

    scriptEngine->RegisterObjectMethod("Matrix4x4", "void Set(uint row, uint col, float value)",
        asFUNCTIONPR([](Matrix4x4& m, uint32_t row, uint32_t col, float value) {
            if (row < 4 && col < 4) m.m[row][col] = value;
            }, (Matrix4x4&, uint32_t, uint32_t, float), void), asCALL_CDECL_OBJFIRST);

    // メソッドの登録
    scriptEngine->RegisterObjectMethod("Matrix4x4", "Matrix4x4 Inverse() const", asMETHOD(Matrix4x4, Inverse), asCALL_THISCALL);
    scriptEngine->RegisterObjectMethod("Matrix4x4", "Matrix4x4 Transpose() const", asMETHOD(Matrix4x4, Transpose), asCALL_THISCALL);

    // 演算子の登録 (自己代入系)
    scriptEngine->RegisterObjectMethod("Matrix4x4", "Matrix4x4& opAddAssign(const Matrix4x4 &in)", asMETHODPR(Matrix4x4, operator+=, (const Matrix4x4&), Matrix4x4&), asCALL_THISCALL);
    scriptEngine->RegisterObjectMethod("Matrix4x4", "Matrix4x4& opSubAssign(const Matrix4x4 &in)", asMETHODPR(Matrix4x4, operator-=, (const Matrix4x4&), Matrix4x4&), asCALL_THISCALL);
    scriptEngine->RegisterObjectMethod("Matrix4x4", "Matrix4x4& opMulAssign(const Matrix4x4 &in)", asMETHODPR(Matrix4x4, operator*=, (const Matrix4x4&), Matrix4x4&), asCALL_THISCALL);
    scriptEngine->RegisterObjectMethod("Matrix4x4", "Matrix4x4& opMulAssign(float)", asMETHODPR(Matrix4x4, operator*=, (float), Matrix4x4&), asCALL_THISCALL);

    // 演算子の登録 (二項演算子)
    scriptEngine->RegisterObjectMethod("Matrix4x4", "Matrix4x4 opAdd(const Matrix4x4 &in) const", asFUNCTIONPR(operator+, (const Matrix4x4&, const Matrix4x4&), Matrix4x4), asCALL_CDECL_OBJFIRST);
    scriptEngine->RegisterObjectMethod("Matrix4x4", "Matrix4x4 opSub(const Matrix4x4 &in) const", asFUNCTIONPR(operator-, (const Matrix4x4&, const Matrix4x4&), Matrix4x4), asCALL_CDECL_OBJFIRST);
    scriptEngine->RegisterObjectMethod("Matrix4x4", "Matrix4x4 opMul(const Matrix4x4 &in) const", asFUNCTIONPR(operator*, (const Matrix4x4&, const Matrix4x4&), Matrix4x4), asCALL_CDECL_OBJFIRST);
    scriptEngine->RegisterObjectMethod("Matrix4x4", "Matrix4x4 opMul(float) const", asFUNCTIONPR(operator*, (const Matrix4x4&, float), Matrix4x4), asCALL_CDECL_OBJFIRST);
    scriptEngine->RegisterObjectMethod("Matrix4x4", "Matrix4x4 opMul_r(float) const", asFUNCTIONPR(operator*, (float, const Matrix4x4&), Matrix4x4), asCALL_CDECL_OBJLAST);


    // Matrix4x4 生成/変換用 グローバル関数の登録
    scriptEngine->RegisterGlobalFunction("Matrix4x4 MakeIdentityMatrix4x4()", asFUNCTION(MakeIdentityMatrix4x4), asCALL_CDECL);
    scriptEngine->RegisterGlobalFunction("Matrix4x4 Make2DScaleMatrix4x4(const Vector2 &in)", asFUNCTION(Make2DScaleMatrix4x4), asCALL_CDECL);
    scriptEngine->RegisterGlobalFunction("Matrix4x4 Make3DScaleMatrix4x4(const Vector3 &in)", asFUNCTION(Make3DScaleMatrix4x4), asCALL_CDECL);
    scriptEngine->RegisterGlobalFunction("Matrix4x4 Make3DRotateXMatrix4x4(float)", asFUNCTION(Make3DRotateXMatrix4x4), asCALL_CDECL);
    scriptEngine->RegisterGlobalFunction("Matrix4x4 Make3DRotateYMatrix4x4(float)", asFUNCTION(Make3DRotateYMatrix4x4), asCALL_CDECL);
    scriptEngine->RegisterGlobalFunction("Matrix4x4 Make3DRotateZMatrix4x4(float)", asFUNCTION(Make3DRotateZMatrix4x4), asCALL_CDECL);
    scriptEngine->RegisterGlobalFunction("Matrix4x4 Make3DRotateMatrix4x4(const Vector3 &in)", asFUNCTIONPR(Make3DRotateMatrix4x4, (const Vector3&), Matrix4x4), asCALL_CDECL);
    scriptEngine->RegisterGlobalFunction("Matrix4x4 Make2DTranslateMatrix4x4(const Vector2 &in)", asFUNCTION(Make2DTranslateMatrix4x4), asCALL_CDECL);
    scriptEngine->RegisterGlobalFunction("Matrix4x4 Make3DTranslateMatrix4x4(const Vector3 &in)", asFUNCTION(Make3DTranslateMatrix4x4), asCALL_CDECL);
    scriptEngine->RegisterGlobalFunction("Matrix4x4 Make3DAffineMatrix4x4(const Vector2 &in scale, const Vector3 &in rot, const Vector2 &in trans)", asFUNCTIONPR(Make3DAffineMatrix4x4, (const Vector2&, const Vector3&, const Vector2&), Matrix4x4), asCALL_CDECL);
}

/// @brief コンポーネントAPIをスクリプトエンジンに登録する
/// @param scriptEngine 
void Detail::ScriptRegisterAPI::RegisterComponentAPI(asIScriptEngine* scriptEngine)
{
    // Entity の登録
    scriptEngine->RegisterObjectType("Entity", sizeof(Entity), asOBJ_VALUE | asOBJ_POD | asGetTypeTraits<Entity>());

    scriptEngine->RegisterObjectBehaviour("Entity", asBEHAVE_CONSTRUCT, "void f()",
        asFUNCTIONPR([](void* memory) { *static_cast<Entity*>(memory) = kNullEntity; }, (void*), void),
        asCALL_CDECL_OBJLAST);


    // Entity の比較演算子の登録
    scriptEngine->RegisterObjectMethod("Entity", "bool opEquals(const Entity &in) const",
        asFUNCTIONPR([](const Entity& a, const Entity& b) -> bool { return a == b; }, (const Entity&, const Entity&), bool),
        asCALL_CDECL_OBJFIRST);

    // Entity のタグ取得関数の登録
    scriptEngine->RegisterGlobalFunction("string GetTag(Entity target)",
        asFUNCTIONPR([](Entity target) -> std::string {
            auto registry = Engine::GetInstance()->GetRegistryECS();
            if (!registry || !registry->HasComponent<TagComponent>(target)) return "";
            return registry->GetComponent<TagComponent>(target)->tag;
            }, (Entity), std::string), asCALL_CDECL);


    // FindEntitiesWithTag 関数の登録
    scriptEngine->RegisterGlobalFunction("array<Entity>@ FindEntitiesWithTag(const string &in tag)",
        asFUNCTION(FindEntitiesWithTag), asCALL_CDECL);

    // Transform3DComponent の登録
    scriptEngine->RegisterObjectType("Transform3DComponent", sizeof(Transform3DComponent), asOBJ_VALUE | asOBJ_POD | asGetTypeTraits<Transform3DComponent>());
    scriptEngine->RegisterObjectProperty("Transform3DComponent", "Vector3 position", asOFFSET(Transform3DComponent, position));
    scriptEngine->RegisterObjectProperty("Transform3DComponent", "Vector3 rotation", asOFFSET(Transform3DComponent, rotation));
    scriptEngine->RegisterObjectProperty("Transform3DComponent", "Vector3 scale", asOFFSET(Transform3DComponent, scale));
    RegisterComponentAccessors<Transform3DComponent>(scriptEngine, "Transform3DComponent");

    // Transform2DComponent の登録
    scriptEngine->RegisterObjectType("Transform2DComponent", sizeof(Transform2DComponent), asOBJ_VALUE | asOBJ_POD | asGetTypeTraits<Transform2DComponent>());
    scriptEngine->RegisterObjectProperty("Transform2DComponent", "Vector2 position", asOFFSET(Transform2DComponent, position));
    scriptEngine->RegisterObjectProperty("Transform2DComponent", "float rotation", asOFFSET(Transform2DComponent, rotation));
    scriptEngine->RegisterObjectProperty("Transform2DComponent", "Vector2 scale", asOFFSET(Transform2DComponent, scale));
    RegisterComponentAccessors<Transform2DComponent>(scriptEngine, "Transform2DComponent");

    // カメラ投影モード
    scriptEngine->RegisterEnum("ProjectionMode");
    scriptEngine->RegisterEnumValue("ProjectionMode", "Perspective", static_cast<int>(ProjectionMode::Perspective));
    scriptEngine->RegisterEnumValue("ProjectionMode", "Orthographic", static_cast<int>(ProjectionMode::Orthographic));

    // ピボットポイントコンポーネント
    scriptEngine->RegisterObjectType("PivotPointComponent", sizeof(PivotPointComponent), asOBJ_VALUE | asOBJ_POD | asGetTypeTraits<PivotPointComponent>());
    scriptEngine->RegisterObjectProperty("PivotPointComponent", "Vector3 pivotPoint", asOFFSET(PivotPointComponent, pivotPoint));
    scriptEngine->RegisterObjectProperty("PivotPointComponent", "float length", asOFFSET(PivotPointComponent, length));
    scriptEngine->RegisterObjectProperty("PivotPointComponent", "float theta", asOFFSET(PivotPointComponent, theta));
    scriptEngine->RegisterObjectProperty("PivotPointComponent", "float phi", asOFFSET(PivotPointComponent, phi));
    scriptEngine->RegisterObjectMethod("PivotPointComponent", "Vector3 GetSphericalCoordinates() const", asMETHOD(PivotPointComponent, GetSphericalCoordinates), asCALL_THISCALL);
    scriptEngine->RegisterObjectMethod("PivotPointComponent", "Vector3 GetEulerAngles() const", asMETHOD(PivotPointComponent, GetEulerAngles), asCALL_THISCALL);
    RegisterComponentAccessors<PivotPointComponent>(scriptEngine, "PivotPointComponent");

    // CameraComponent の登録
    scriptEngine->RegisterObjectType("CameraComponent", sizeof(CameraComponent), asOBJ_VALUE | asOBJ_POD | asGetTypeTraits<CameraComponent>());
    scriptEngine->RegisterObjectProperty("CameraComponent", "float fovY", asOFFSET(CameraComponent, fovY));
    scriptEngine->RegisterObjectProperty("CameraComponent", "float aspectRatio", asOFFSET(CameraComponent, aspectRatio));
    scriptEngine->RegisterObjectProperty("CameraComponent", "float nearClip", asOFFSET(CameraComponent, nearPlane));
    scriptEngine->RegisterObjectProperty("CameraComponent", "float farClip", asOFFSET(CameraComponent, farPlane));
    scriptEngine->RegisterObjectProperty("CameraComponent", "float orthographicSize", asOFFSET(CameraComponent, orthographicSize));
    scriptEngine->RegisterObjectProperty("CameraComponent", "ProjectionMode projectionMode", asOFFSET(CameraComponent, projectionMode));
    RegisterComponentAccessors<CameraComponent>(scriptEngine, "CameraComponent");

    // WorldTimeComponent の登録
    scriptEngine->RegisterObjectType("WorldTimeComponent", sizeof(WorldTimeComponent), asOBJ_VALUE | asOBJ_POD | asGetTypeTraits<WorldTimeComponent>());
    scriptEngine->RegisterObjectProperty("WorldTimeComponent", "float currentHour", asOFFSET(WorldTimeComponent, currentHour));
    scriptEngine->RegisterObjectProperty("WorldTimeComponent", "int dayCount", asOFFSET(WorldTimeComponent, dayCount));
    scriptEngine->RegisterObjectProperty("WorldTimeComponent", "float dayLengthSeconds", asOFFSET(WorldTimeComponent, dayLengthSeconds));
    scriptEngine->RegisterObjectProperty("WorldTimeComponent", "float timeScale", asOFFSET(WorldTimeComponent, timeScale));
    scriptEngine->RegisterObjectProperty("WorldTimeComponent", "bool isPaused", asOFFSET(WorldTimeComponent, isPaused));
    scriptEngine->RegisterObjectMethod("WorldTimeComponent", "float GetNormalizedTime() const", asMETHOD(WorldTimeComponent, GetNormalizedTime), asCALL_THISCALL);
    RegisterComponentAccessors<WorldTimeComponent>(scriptEngine, "WorldTimeComponent");

    // DirectionalLightComponent の登録
    scriptEngine->RegisterObjectType("DirectionalLightComponent", sizeof(DirectionalLightComponent), asOBJ_VALUE | asOBJ_POD | asGetTypeTraits<DirectionalLightComponent>());
    scriptEngine->RegisterObjectProperty("DirectionalLightComponent", "Vector3 direction", asOFFSET(DirectionalLightComponent, direction));
    scriptEngine->RegisterObjectProperty("DirectionalLightComponent", "Vector3 color", asOFFSET(DirectionalLightComponent, color));
    scriptEngine->RegisterObjectProperty("DirectionalLightComponent", "float intensity", asOFFSET(DirectionalLightComponent, intensity));
    RegisterComponentAccessors<DirectionalLightComponent>(scriptEngine, "DirectionalLightComponent");

    // PointLightComponent の登録
    scriptEngine->RegisterObjectType("PointLightComponent", sizeof(PointLightComponent), asOBJ_VALUE | asOBJ_POD | asGetTypeTraits<PointLightComponent>());
    scriptEngine->RegisterObjectProperty("PointLightComponent", "Vector3 position", asOFFSET(PointLightComponent, position));
    scriptEngine->RegisterObjectProperty("PointLightComponent", "Vector3 color", asOFFSET(PointLightComponent, color));
    scriptEngine->RegisterObjectProperty("PointLightComponent", "float intensity", asOFFSET(PointLightComponent, intensity));
    scriptEngine->RegisterObjectProperty("PointLightComponent", "float radius", asOFFSET(PointLightComponent, radius));
    scriptEngine->RegisterObjectProperty("PointLightComponent", "float decay", asOFFSET(PointLightComponent, decay));
    RegisterComponentAccessors<PointLightComponent>(scriptEngine, "PointLightComponent");

    // SpotLightComponent の登録
    scriptEngine->RegisterObjectType("SpotLightComponent", sizeof(SpotLightComponent), asOBJ_VALUE | asOBJ_POD | asGetTypeTraits<SpotLightComponent>());
    scriptEngine->RegisterObjectProperty("SpotLightComponent", "Vector3 position", asOFFSET(SpotLightComponent, position));
    scriptEngine->RegisterObjectProperty("SpotLightComponent", "Vector3 direction", asOFFSET(SpotLightComponent, direction));
    scriptEngine->RegisterObjectProperty("SpotLightComponent", "Vector3 color", asOFFSET(SpotLightComponent, color));
    scriptEngine->RegisterObjectProperty("SpotLightComponent", "float intensity", asOFFSET(SpotLightComponent, intensity));
    scriptEngine->RegisterObjectProperty("SpotLightComponent", "float distance", asOFFSET(SpotLightComponent, distance));
    scriptEngine->RegisterObjectProperty("SpotLightComponent", "float decay", asOFFSET(SpotLightComponent, decay));
    scriptEngine->RegisterObjectProperty("SpotLightComponent", "float cosAngle", asOFFSET(SpotLightComponent, cosAngle));
    scriptEngine->RegisterObjectProperty("SpotLightComponent", "float cosFalloffStart", asOFFSET(SpotLightComponent, cosFalloffStart));
    RegisterComponentAccessors<SpotLightComponent>(scriptEngine, "SpotLightComponent");

    // GravityComponent の登録
    scriptEngine->RegisterObjectType("GravityComponent", sizeof(GravityComponent),
        asOBJ_VALUE | asOBJ_POD | asGetTypeTraits<GravityComponent>());
    scriptEngine->RegisterObjectProperty("GravityComponent", "bool useGravity", asOFFSET(GravityComponent, useGravity));
    scriptEngine->RegisterObjectProperty("GravityComponent", "bool isGrounded", asOFFSET(GravityComponent, isGrounded));
    scriptEngine->RegisterObjectProperty("GravityComponent", "float gravity", asOFFSET(GravityComponent, gravity));
    scriptEngine->RegisterObjectProperty("GravityComponent", "float velocityY", asOFFSET(GravityComponent, velocityY));
    scriptEngine->RegisterObjectProperty("GravityComponent", "float maxFallSpeed", asOFFSET(GravityComponent, maxFallSpeed));
    scriptEngine->RegisterObjectProperty("GravityComponent", "float maxSlopeCos", asOFFSET(GravityComponent, maxSlopeCos));
    scriptEngine->RegisterObjectProperty("GravityComponent", "float groundStickSpeed", asOFFSET(GravityComponent, groundStickSpeed));
    scriptEngine->RegisterObjectProperty("GravityComponent", "Vector3 groundNormal", asOFFSET(GravityComponent, groundNormal));
    RegisterComponentAccessors<GravityComponent>(scriptEngine, "GravityComponent");



    // ShakeWaveType enum の登録（ShakeComponent 登録の直前に追加）
    scriptEngine->RegisterEnum("ShakeWaveType");
    scriptEngine->RegisterEnumValue("ShakeWaveType", "SmoothNoise", static_cast<int>(ShakeWaveType::SmoothNoise));
    scriptEngine->RegisterEnumValue("ShakeWaveType", "Random", static_cast<int>(ShakeWaveType::Random));
    scriptEngine->RegisterEnumValue("ShakeWaveType", "Sine", static_cast<int>(ShakeWaveType::Sine));

    // ShakeComponent の登録
    scriptEngine->RegisterObjectType("ShakeComponent", sizeof(ShakeComponent),
        asOBJ_VALUE | asGetTypeTraits<ShakeComponent>());

    scriptEngine->RegisterObjectBehaviour("ShakeComponent", asBEHAVE_CONSTRUCT, "void f()",
        asFUNCTIONPR([](void* memory) { new(memory) ShakeComponent(); }, (void*), void), asCALL_CDECL_OBJLAST);
    scriptEngine->RegisterObjectBehaviour("ShakeComponent", asBEHAVE_CONSTRUCT, "void f(const ShakeComponent &in)",
        asFUNCTIONPR([](void* memory, const ShakeComponent& other) { new(memory) ShakeComponent(other); }, (void*, const ShakeComponent&), void), asCALL_CDECL_OBJFIRST);
    scriptEngine->RegisterObjectBehaviour("ShakeComponent", asBEHAVE_DESTRUCT, "void f()",
        asFUNCTIONPR([](void* memory) { static_cast<ShakeComponent*>(memory)->~ShakeComponent(); }, (void*), void), asCALL_CDECL_OBJLAST);
    scriptEngine->RegisterObjectMethod("ShakeComponent", "ShakeComponent& opAssign(const ShakeComponent &in)",
        asFUNCTIONPR([](ShakeComponent& self, const ShakeComponent& other) -> ShakeComponent& {
            self = other;
            return self;
            }, (ShakeComponent&, const ShakeComponent&), ShakeComponent&), asCALL_CDECL_OBJFIRST);

    // プロパティ登録
    scriptEngine->RegisterObjectProperty("ShakeComponent", "float intensity", asOFFSET(ShakeComponent, intensity));
    scriptEngine->RegisterObjectProperty("ShakeComponent", "float duration", asOFFSET(ShakeComponent, duration));
    scriptEngine->RegisterObjectProperty("ShakeComponent", "float elapsedTime", asOFFSET(ShakeComponent, elapsedTime));
    scriptEngine->RegisterObjectProperty("ShakeComponent", "ShakeWaveType waveType", asOFFSET(ShakeComponent, waveType));
    scriptEngine->RegisterObjectProperty("ShakeComponent", "float frequency", asOFFSET(ShakeComponent, frequency));
    scriptEngine->RegisterObjectProperty("ShakeComponent", "float fadeInRatio", asOFFSET(ShakeComponent, fadeInRatio));
    scriptEngine->RegisterObjectProperty("ShakeComponent", "float fadeOutRatio", asOFFSET(ShakeComponent, fadeOutRatio));
    scriptEngine->RegisterObjectProperty("ShakeComponent", "float curvePower", asOFFSET(ShakeComponent, curvePower));
    scriptEngine->RegisterObjectProperty("ShakeComponent", "Vector3 axisScale", asOFFSET(ShakeComponent, axisScale));

    // メソッド登録
    scriptEngine->RegisterObjectMethod("ShakeComponent", "void Shake()",
        asMETHOD(ShakeComponent, Shake), asCALL_THISCALL);
    scriptEngine->RegisterObjectMethod("ShakeComponent", "Vector3 GetShakeOffset() const",
        asMETHOD(ShakeComponent, GetShakeOffset), asCALL_THISCALL);

    // GetShakeComponent / SetShakeComponent の登録
    RegisterComponentAccessors<ShakeComponent>(scriptEngine, "ShakeComponent");


    // AudioComponent の登録（非POD型のため asOBJ_POD は付けない）
    scriptEngine->RegisterObjectType("AudioComponent", sizeof(AudioComponent),
        asOBJ_VALUE | asGetTypeTraits<AudioComponent>());

    scriptEngine->RegisterObjectBehaviour("AudioComponent", asBEHAVE_CONSTRUCT, "void f()",
        asFUNCTIONPR([](void* memory) { new(memory) AudioComponent(); }, (void*), void), asCALL_CDECL_OBJLAST);
    scriptEngine->RegisterObjectBehaviour("AudioComponent", asBEHAVE_CONSTRUCT, "void f(const AudioComponent &in)",
        asFUNCTIONPR([](void* memory, const AudioComponent& other) { new(memory) AudioComponent(other); }, (void*, const AudioComponent&), void), asCALL_CDECL_OBJFIRST);
    scriptEngine->RegisterObjectBehaviour("AudioComponent", asBEHAVE_DESTRUCT, "void f()",
        asFUNCTIONPR([](void* memory) { static_cast<AudioComponent*>(memory)->~AudioComponent(); }, (void*), void), asCALL_CDECL_OBJLAST);
    scriptEngine->RegisterObjectMethod("AudioComponent", "AudioComponent& opAssign(const AudioComponent &in)",
        asMETHODPR(AudioComponent, operator=, (const AudioComponent&), AudioComponent&), asCALL_THISCALL);

    // プロパティ登録
    scriptEngine->RegisterObjectProperty("AudioComponent", "string filePath", asOFFSET(AudioComponent, filePath));
    scriptEngine->RegisterObjectProperty("AudioComponent", "float volume", asOFFSET(AudioComponent, volume));
    scriptEngine->RegisterObjectProperty("AudioComponent", "float pitch", asOFFSET(AudioComponent, pitch));
    scriptEngine->RegisterObjectProperty("AudioComponent", "bool isLoop", asOFFSET(AudioComponent, isLoop));
    scriptEngine->RegisterObjectProperty("AudioComponent", "bool allowOverlap", asOFFSET(AudioComponent, allowOverlap));

    RegisterComponentAccessors<AudioComponent>(scriptEngine, "AudioComponent");



    // SpriteComponent の登録
    scriptEngine->SetDefaultNamespace("Sprite");

    scriptEngine->RegisterGlobalFunction("void SetEnabled(Entity target, bool enabled)",
        asFUNCTIONPR([](Entity target, bool enabled) {
            auto registry = Engine::GetInstance()->GetRegistryECS();
            if (registry && target != kNullEntity && registry->HasComponent<SpriteComponent>(target))
            {
                registry->GetComponent<SpriteComponent>(target)->isEnabled = enabled;
            }
            }, (Entity, bool), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("void SetAlpha(Entity target, float alpha)",
        asFUNCTIONPR([](Entity target, float alpha) {
            auto registry = Engine::GetInstance()->GetRegistryECS();
            if (registry && target != kNullEntity && registry->HasComponent<MaterialComponent>(target))
            {
                if (alpha < 0.0f) alpha = 0.0f;
                if (alpha > 1.0f) alpha = 1.0f;
                registry->GetComponent<MaterialComponent>(target)->color.w = alpha; // Alpha成分
            }
            }, (Entity, float), void), asCALL_CDECL);

    scriptEngine->SetDefaultNamespace("");
}

/// @brief エンジンAPIをスクリプトエンジンに登録する
/// @param scriptEngine 
void Detail::ScriptRegisterAPI::RegisterEngineAPI(asIScriptEngine* scriptEngine)
{
    // Log 関数の登録
    scriptEngine->RegisterGlobalFunction("void Log(const string &in)",
        asFUNCTIONPR([](const std::string& str)
            {
                Engine::GetInstance()->Log(LogLevel::Info, str);
            },
            (const std::string&), void), asCALL_CDECL);

    // ゲームを終了する関数の登録
    scriptEngine->RegisterGlobalFunction("void QuitGame()",
        asFUNCTIONPR([]()
            {
                Engine::GetInstance()->CloseWindow();
            },
            (), void), asCALL_CDECL);

    // DeltaTime 関数の登録（タイムスケール適用済み）
    scriptEngine->RegisterGlobalFunction("float GetDeltaTime()",
        asFUNCTIONPR([]() -> float
            {
                return Engine::GetInstance()->GetDeltaTime();
            },
            (), float), asCALL_CDECL);

    // UnscaledDeltaTime 関数の登録（実経過時間）
    scriptEngine->RegisterGlobalFunction("float GetUnscaledDeltaTime()",
        asFUNCTIONPR([]() -> float
            {
                return Engine::GetInstance()->GetUnscaledDeltaTime();
            },
            (), float), asCALL_CDECL);

    // Time 名前空間（ヒットストップ・スローモーション・タイムスケール制御）
    scriptEngine->SetDefaultNamespace("Time");

    // ベースのタイムスケール設定（永続スロー・倍速など）
    scriptEngine->RegisterGlobalFunction("void SetScale(float scale)",
        asFUNCTIONPR([](float scale) {
            Engine::GetInstance()->SetTimeScale(scale);
            }, (float), void), asCALL_CDECL);

    // 現在の最終タイムスケール取得
    scriptEngine->RegisterGlobalFunction("float GetScale()",
        asFUNCTIONPR([]() -> float {
            return Engine::GetInstance()->GetTimeScale();
            }, (), float), asCALL_CDECL);

    // ベースのタイムスケール取得
    scriptEngine->RegisterGlobalFunction("float GetBaseScale()",
        asFUNCTIONPR([]() -> float {
            return Engine::GetInstance()->GetBaseTimeScale();
            }, (), float), asCALL_CDECL);

    // 実経過デルタタイム取得
    scriptEngine->RegisterGlobalFunction("float GetUnscaledDeltaTime()",
        asFUNCTIONPR([]() -> float {
            return Engine::GetInstance()->GetUnscaledDeltaTime();
            }, (), float), asCALL_CDECL);

    // ヒットストップ開始（デフォルトは完全停止・即時復帰）
    scriptEngine->RegisterGlobalFunction("void HitStop(float duration, float timeScale = 0.0f, float recoveryDuration = 0.0f)",
        asFUNCTIONPR([](float duration, float timeScale, float recoveryDuration) {
            Engine::GetInstance()->StartHitStop(duration, timeScale, recoveryDuration);
            }, (float, float, float), void), asCALL_CDECL);

    // スローモーション開始（デフォルトは0.2倍速・0.2秒かけて元の速度へ復帰）
    scriptEngine->RegisterGlobalFunction("void SlowMotion(float duration, float timeScale = 0.2f, float recoveryDuration = 0.2f)",
        asFUNCTIONPR([](float duration, float timeScale, float recoveryDuration) {
            Engine::GetInstance()->StartHitStop(duration, timeScale, recoveryDuration);
            }, (float, float, float), void), asCALL_CDECL);

    // ヒットストップ / 一時スローモーションの即時解除
    scriptEngine->RegisterGlobalFunction("void StopHitStop()",
        asFUNCTIONPR([]() {
            Engine::GetInstance()->StopHitStop();
            }, (), void), asCALL_CDECL);

    // ヒットストップ / 一時スローモーション中かどうか
    scriptEngine->RegisterGlobalFunction("bool IsHitStopActive()",
        asFUNCTIONPR([]() -> bool {
            return Engine::GetInstance()->IsHitStopActive();
            }, (), bool), asCALL_CDECL);

    // タイムスケール・ヒットストップをすべて初期化
    scriptEngine->RegisterGlobalFunction("void Reset()",
        asFUNCTIONPR([]() {
            Engine::GetInstance()->ResetTimeScale();
            }, (), void), asCALL_CDECL);

    scriptEngine->SetDefaultNamespace("");
}

/// @brief 入力ボタンAPIをスクリプトエンジンに登録する
/// @param scriptEngine 
void Detail::ScriptRegisterAPI::RegisterInputButtonAPI(asIScriptEngine* scriptEngine)
{
    // キーボード定数
    scriptEngine->RegisterEnum("Key");
    scriptEngine->RegisterEnumValue("Key", "W", DIK_W);
    scriptEngine->RegisterEnumValue("Key", "A", DIK_A);
    scriptEngine->RegisterEnumValue("Key", "S", DIK_S);
    scriptEngine->RegisterEnumValue("Key", "D", DIK_D);
    scriptEngine->RegisterEnumValue("Key", "Q", DIK_Q);
    scriptEngine->RegisterEnumValue("Key", "E", DIK_E);
    scriptEngine->RegisterEnumValue("Key", "R", DIK_R);
    scriptEngine->RegisterEnumValue("Key", "J", DIK_J);
    scriptEngine->RegisterEnumValue("Key", "K", DIK_K);
    scriptEngine->RegisterEnumValue("Key", "L", DIK_L);
    scriptEngine->RegisterEnumValue("Key", "Tab", DIK_TAB);
    scriptEngine->RegisterEnumValue("Key", "Space", DIK_SPACE);
    scriptEngine->RegisterEnumValue("Key", "Enter", DIK_RETURN);
    scriptEngine->RegisterEnumValue("Key", "Escape", DIK_ESCAPE);
    scriptEngine->RegisterEnumValue("Key", "LShift", DIK_LSHIFT);
    scriptEngine->RegisterEnumValue("Key", "Up", DIK_UP);
    scriptEngine->RegisterEnumValue("Key", "Down", DIK_DOWN);
    scriptEngine->RegisterEnumValue("Key", "Left", DIK_LEFT);
    scriptEngine->RegisterEnumValue("Key", "Right", DIK_RIGHT);

    // マウスボタン定数
    scriptEngine->RegisterEnum("MouseButton");
    scriptEngine->RegisterEnumValue("MouseButton", "Left", 0);
    scriptEngine->RegisterEnumValue("MouseButton", "Right", 1);
    scriptEngine->RegisterEnumValue("MouseButton", "Middle", 2);

    // ゲームパッドボタン定数
    scriptEngine->RegisterEnum("GamepadButton");
    scriptEngine->RegisterEnumValue("GamepadButton", "DPadUp", XINPUT_GAMEPAD_DPAD_UP);
    scriptEngine->RegisterEnumValue("GamepadButton", "DPadDown", XINPUT_GAMEPAD_DPAD_DOWN);
    scriptEngine->RegisterEnumValue("GamepadButton", "DPadLeft", XINPUT_GAMEPAD_DPAD_LEFT);
    scriptEngine->RegisterEnumValue("GamepadButton", "DPadRight", XINPUT_GAMEPAD_DPAD_RIGHT);
    scriptEngine->RegisterEnumValue("GamepadButton", "Start", XINPUT_GAMEPAD_START);
    scriptEngine->RegisterEnumValue("GamepadButton", "Back", XINPUT_GAMEPAD_BACK);
    scriptEngine->RegisterEnumValue("GamepadButton", "LeftThumb", XINPUT_GAMEPAD_LEFT_THUMB);
    scriptEngine->RegisterEnumValue("GamepadButton", "RightThumb", XINPUT_GAMEPAD_RIGHT_THUMB);
    scriptEngine->RegisterEnumValue("GamepadButton", "LeftShoulder", XINPUT_GAMEPAD_LEFT_SHOULDER);
    scriptEngine->RegisterEnumValue("GamepadButton", "RightShoulder", XINPUT_GAMEPAD_RIGHT_SHOULDER);
    scriptEngine->RegisterEnumValue("GamepadButton", "A", XINPUT_GAMEPAD_A);
    scriptEngine->RegisterEnumValue("GamepadButton", "B", XINPUT_GAMEPAD_B);
    scriptEngine->RegisterEnumValue("GamepadButton", "X", XINPUT_GAMEPAD_X);
    scriptEngine->RegisterEnumValue("GamepadButton", "Y", XINPUT_GAMEPAD_Y);
}

/// @brief 入力処理APIをスクリプトエンジンに登録する
/// @param scriptEngine 
void Detail::ScriptRegisterAPI::RegisterInputAPI(asIScriptEngine* scriptEngine)
{
    // Input 名前空間を設定
    scriptEngine->SetDefaultNamespace("Input");

    // キーボード
    scriptEngine->RegisterGlobalFunction("bool GetKeyPress(uint8 key)",
        asFUNCTIONPR([](uint8_t key) -> bool {
            return Engine::GetInstance()->GetInput()->GetKeyPress(key);
            }, (uint8_t), bool), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("bool GetKeyTrigger(uint8 key)",
        asFUNCTIONPR([](uint8_t key) -> bool {
            return Engine::GetInstance()->GetInput()->GetKeyTrigger(key);
            }, (uint8_t), bool), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("bool GetKeyRelease(uint8 key)",
        asFUNCTIONPR([](uint8_t key) -> bool {
            return Engine::GetInstance()->GetInput()->GetKeyRelease(key);
            }, (uint8_t), bool), asCALL_CDECL);

    // マウス
    scriptEngine->RegisterGlobalFunction("bool GetMousePress(uint button)",
        asFUNCTIONPR([](uint32_t button) -> bool {
            return Engine::GetInstance()->GetInput()->GetMousePress(button);
            }, (uint32_t), bool), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("bool GetMouseTrigger(uint button)",
        asFUNCTIONPR([](uint32_t button) -> bool {
            return Engine::GetInstance()->GetInput()->GetMouseTrigger(button);
            }, (uint32_t), bool), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("bool GetMouseRelease(uint button)",
        asFUNCTIONPR([](uint32_t button) -> bool {
            return Engine::GetInstance()->GetInput()->GetMouseRelease(button);
            }, (uint32_t), bool), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("Vector2 GetMouseVelocity()",
        asFUNCTIONPR([]() -> Vector2 {
            return Engine::GetInstance()->GetInput()->GetMouseVelocity();
            }, (), Vector2), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("bool GetMouseWheelUp()",
        asFUNCTIONPR([]() -> bool {
            return Engine::GetInstance()->GetInput()->GetMouseWheelUp();
            }, (), bool), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("bool GetMouseWheelDown()",
        asFUNCTIONPR([]() -> bool {
            return Engine::GetInstance()->GetInput()->GetMouseWheelDown();
            }, (), bool), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("float GetMouseWheelVelocity()",
        asFUNCTIONPR([]() -> float {
            return Engine::GetInstance()->GetInput()->GetMouseWheelVelocity();
            }, (), float), asCALL_CDECL);

    // ゲームパッド
    scriptEngine->RegisterGlobalFunction("bool IsGamepadEnable(uint padIndex = 0)",
        asFUNCTIONPR([](uint32_t padIndex) -> bool {
            return Engine::GetInstance()->GetInput()->IsGamepadEnable(padIndex);
            }, (uint32_t), bool), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("bool GetGamepadButtonPress(uint button, uint padIndex = 0)",
        asFUNCTIONPR([](uint32_t button, uint32_t padIndex) -> bool {
            return Engine::GetInstance()->GetInput()->GetGamepadButtonPress(padIndex, button);
            }, (uint32_t, uint32_t), bool), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("bool GetGamepadButtonTrigger(uint button, uint padIndex = 0)",
        asFUNCTIONPR([](uint32_t button, uint32_t padIndex) -> bool {
            return Engine::GetInstance()->GetInput()->GetGamepadButtonTrigger(padIndex, button);
            }, (uint32_t, uint32_t), bool), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("bool GetGamepadButtonRelease(uint button, uint padIndex = 0)",
        asFUNCTIONPR([](uint32_t button, uint32_t padIndex) -> bool {
            return Engine::GetInstance()->GetInput()->GetGamepadButtonRelease(padIndex, button);
            }, (uint32_t, uint32_t), bool), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("Vector2 GetGamepadLeftStick(uint padIndex = 0)",
        asFUNCTIONPR([](uint32_t padIndex) -> Vector2 {
            return Engine::GetInstance()->GetInput()->GetGamepadLeftStick(padIndex);
            }, (uint32_t), Vector2), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("Vector2 GetGamepadRightStick(uint padIndex = 0)",
        asFUNCTIONPR([](uint32_t padIndex) -> Vector2 {
            return Engine::GetInstance()->GetInput()->GetGamepadRightStick(padIndex);
            }, (uint32_t), Vector2), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("float GetGamepadLeftTrigger(uint padIndex = 0)",
        asFUNCTIONPR([](uint32_t padIndex) -> float {
            return Engine::GetInstance()->GetInput()->GetGamepadLeftTrigger(padIndex);
            }, (uint32_t), float), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("float GetGamepadRightTrigger(uint padIndex = 0)",
        asFUNCTIONPR([](uint32_t padIndex) -> float {
            return Engine::GetInstance()->GetInput()->GetGamepadRightTrigger(padIndex);
            }, (uint32_t), float), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("void GamepadVibration(float leftPower, float rightPower, uint padIndex = 0)",
        asFUNCTIONPR([](float left, float right, uint32_t padIndex) {
            Engine::GetInstance()->GetInput()->GamepadVibration(padIndex, left, right);
            }, (float, float, uint32_t), void), asCALL_CDECL);

    // デフォルトの名前空間に戻す
    scriptEngine->SetDefaultNamespace("");
}

/// @brief 衝突判定APIをスクリプトエンジンに登録する
/// @param scriptEngine 
void Detail::ScriptRegisterAPI::RegisterCollisionAPI(asIScriptEngine* scriptEngine)
{
    // CollisionLayer enum の登録
    scriptEngine->RegisterEnum("CollisionLayer");
    scriptEngine->RegisterEnumValue("CollisionLayer", "None", static_cast<int>(CollisionLayer::None));
    scriptEngine->RegisterEnumValue("CollisionLayer", "Default", static_cast<int>(CollisionLayer::Default));
    scriptEngine->RegisterEnumValue("CollisionLayer", "Player", static_cast<int>(CollisionLayer::Player));
    scriptEngine->RegisterEnumValue("CollisionLayer", "Enemy", static_cast<int>(CollisionLayer::Enemy));
    scriptEngine->RegisterEnumValue("CollisionLayer", "PlayerAttack", static_cast<int>(CollisionLayer::PlayerAttack));
    scriptEngine->RegisterEnumValue("CollisionLayer", "EnemyAttack", static_cast<int>(CollisionLayer::EnemyAttack));
    scriptEngine->RegisterEnumValue("CollisionLayer", "Environment", static_cast<int>(CollisionLayer::Environment));
    scriptEngine->RegisterEnumValue("CollisionLayer", "Interactable", static_cast<int>(CollisionLayer::Interactable));

    scriptEngine->SetDefaultNamespace("Collider");

    // コライダー数取得
    scriptEngine->RegisterGlobalFunction("int GetCount()",
        asFUNCTIONPR([]() -> int {
            auto* col = GetColliderComponent(GetActiveEntity());
            return col ? static_cast<int>(col->colliders.size()) : 0;
            }, (), int), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("int GetCount(Entity target)",
        asFUNCTIONPR([](Entity target) -> int {
            auto* col = GetColliderComponent(target);
            return col ? static_cast<int>(col->colliders.size()) : 0;
            }, (Entity), int), asCALL_CDECL);

    // 名前による存在確認・インデックス検索
    scriptEngine->RegisterGlobalFunction("bool HasCollider(const string &in name)",
        asFUNCTIONPR([](const std::string& name) -> bool {
            return GetColliderEntryByName(GetActiveEntity(), name) != nullptr;
            }, (const std::string&), bool), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("bool HasCollider(Entity target, const string &in name)",
        asFUNCTIONPR([](Entity target, const std::string& name) -> bool {
            return GetColliderEntryByName(target, name) != nullptr;
            }, (Entity, const std::string&), bool), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("int FindIndex(const string &in name)",
        asFUNCTIONPR([](const std::string& name) -> int {
            auto* col = GetColliderComponent(GetActiveEntity());
            return col ? col->FindColliderIndex(name) : -1;
            }, (const std::string&), int), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("int FindIndex(Entity target, const string &in name)",
        asFUNCTIONPR([](Entity target, const std::string& name) -> int {
            auto* col = GetColliderComponent(target);
            return col ? col->FindColliderIndex(name) : -1;
            }, (Entity, const std::string&), int), asCALL_CDECL);

    // インデックスから名前取得
    scriptEngine->RegisterGlobalFunction("string GetName(int index)",
        asFUNCTIONPR([](int index) -> std::string {
            auto* entry = GetColliderEntry(GetActiveEntity(), index);
            return entry ? entry->name : "";
            }, (int), std::string), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("string GetName(Entity target, int index)",
        asFUNCTIONPR([](Entity target, int index) -> std::string {
            auto* entry = GetColliderEntry(target, index);
            return entry ? entry->name : "";
            }, (Entity, int), std::string), asCALL_CDECL);

    // 全コライダー一括の有効・無効
    scriptEngine->RegisterGlobalFunction("void SetAllEnabled(bool enabled)",
        asFUNCTIONPR([](bool enabled) {
            if (auto* col = GetColliderComponent(GetActiveEntity()))
                for (auto& entry : col->colliders)
                    entry.isEnabled = enabled;
            }, (bool), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("void SetAllEnabled(Entity target, bool enabled)",
        asFUNCTIONPR([](Entity target, bool enabled) {
            if (auto* col = GetColliderComponent(target))
                for (auto& entry : col->colliders)
                    entry.isEnabled = enabled;
            }, (Entity, bool), void), asCALL_CDECL);

    // --- 有効・無効（省略時は先頭0番 / インデックス指定 / 名前指定） ---

    scriptEngine->RegisterGlobalFunction("void SetEnabled(bool enabled)",
        asFUNCTIONPR([](bool enabled) {
            if (auto* entry = GetColliderEntry(GetActiveEntity(), 0)) entry->isEnabled = enabled;
            }, (bool), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("void SetEnabled(Entity target, bool enabled)",
        asFUNCTIONPR([](Entity target, bool enabled) {
            if (auto* entry = GetColliderEntry(target, 0)) entry->isEnabled = enabled;
            }, (Entity, bool), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("void SetEnabled(int index, bool enabled)",
        asFUNCTIONPR([](int index, bool enabled) {
            if (auto* entry = GetColliderEntry(GetActiveEntity(), index)) entry->isEnabled = enabled;
            }, (int, bool), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("void SetEnabled(Entity target, int index, bool enabled)",
        asFUNCTIONPR([](Entity target, int index, bool enabled) {
            if (auto* entry = GetColliderEntry(target, index)) entry->isEnabled = enabled;
            }, (Entity, int, bool), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("void SetEnabled(const string &in name, bool enabled)",
        asFUNCTIONPR([](const std::string& name, bool enabled) {
            if (auto* entry = GetColliderEntryByName(GetActiveEntity(), name)) entry->isEnabled = enabled;
            }, (const std::string&, bool), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("void SetEnabled(Entity target, const string &in name, bool enabled)",
        asFUNCTIONPR([](Entity target, const std::string& name, bool enabled) {
            if (auto* entry = GetColliderEntryByName(target, name)) entry->isEnabled = enabled;
            }, (Entity, const std::string&, bool), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("bool IsEnabled()",
        asFUNCTIONPR([]() -> bool {
            auto* entry = GetColliderEntry(GetActiveEntity(), 0);
            return entry ? entry->isEnabled : false;
            }, (), bool), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("bool IsEnabled(Entity target)",
        asFUNCTIONPR([](Entity target) -> bool {
            auto* entry = GetColliderEntry(target, 0);
            return entry ? entry->isEnabled : false;
            }, (Entity), bool), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("bool IsEnabled(int index)",
        asFUNCTIONPR([](int index) -> bool {
            auto* entry = GetColliderEntry(GetActiveEntity(), index);
            return entry ? entry->isEnabled : false;
            }, (int), bool), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("bool IsEnabled(Entity target, int index)",
        asFUNCTIONPR([](Entity target, int index) -> bool {
            auto* entry = GetColliderEntry(target, index);
            return entry ? entry->isEnabled : false;
            }, (Entity, int), bool), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("bool IsEnabled(const string &in name)",
        asFUNCTIONPR([](const std::string& name) -> bool {
            auto* entry = GetColliderEntryByName(GetActiveEntity(), name);
            return entry ? entry->isEnabled : false;
            }, (const std::string&), bool), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("bool IsEnabled(Entity target, const string &in name)",
        asFUNCTIONPR([](Entity target, const std::string& name) -> bool {
            auto* entry = GetColliderEntryByName(target, name);
            return entry ? entry->isEnabled : false;
            }, (Entity, const std::string&), bool), asCALL_CDECL);

    // --- トリガー設定・取得 ---

    scriptEngine->RegisterGlobalFunction("void SetTrigger(bool isTrigger)",
        asFUNCTIONPR([](bool isTrigger) {
            if (auto* entry = GetColliderEntry(GetActiveEntity(), 0)) entry->isTrigger = isTrigger;
            }, (bool), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("void SetTrigger(Entity target, bool isTrigger)",
        asFUNCTIONPR([](Entity target, bool isTrigger) {
            if (auto* entry = GetColliderEntry(target, 0)) entry->isTrigger = isTrigger;
            }, (Entity, bool), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("void SetTrigger(int index, bool isTrigger)",
        asFUNCTIONPR([](int index, bool isTrigger) {
            if (auto* entry = GetColliderEntry(GetActiveEntity(), index)) entry->isTrigger = isTrigger;
            }, (int, bool), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("void SetTrigger(Entity target, int index, bool isTrigger)",
        asFUNCTIONPR([](Entity target, int index, bool isTrigger) {
            if (auto* entry = GetColliderEntry(target, index)) entry->isTrigger = isTrigger;
            }, (Entity, int, bool), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("void SetTrigger(const string &in name, bool isTrigger)",
        asFUNCTIONPR([](const std::string& name, bool isTrigger) {
            if (auto* entry = GetColliderEntryByName(GetActiveEntity(), name)) entry->isTrigger = isTrigger;
            }, (const std::string&, bool), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("void SetTrigger(Entity target, const string &in name, bool isTrigger)",
        asFUNCTIONPR([](Entity target, const std::string& name, bool isTrigger) {
            if (auto* entry = GetColliderEntryByName(target, name)) entry->isTrigger = isTrigger;
            }, (Entity, const std::string&, bool), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("bool IsTrigger()",
        asFUNCTIONPR([]() -> bool {
            auto* entry = GetColliderEntry(GetActiveEntity(), 0);
            return entry ? entry->isTrigger : false;
            }, (), bool), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("bool IsTrigger(Entity target)",
        asFUNCTIONPR([](Entity target) -> bool {
            auto* entry = GetColliderEntry(target, 0);
            return entry ? entry->isTrigger : false;
            }, (Entity), bool), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("bool IsTrigger(int index)",
        asFUNCTIONPR([](int index) -> bool {
            auto* entry = GetColliderEntry(GetActiveEntity(), index);
            return entry ? entry->isTrigger : false;
            }, (int), bool), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("bool IsTrigger(Entity target, int index)",
        asFUNCTIONPR([](Entity target, int index) -> bool {
            auto* entry = GetColliderEntry(target, index);
            return entry ? entry->isTrigger : false;
            }, (Entity, int), bool), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("bool IsTrigger(const string &in name)",
        asFUNCTIONPR([](const std::string& name) -> bool {
            auto* entry = GetColliderEntryByName(GetActiveEntity(), name);
            return entry ? entry->isTrigger : false;
            }, (const std::string&), bool), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("bool IsTrigger(Entity target, const string &in name)",
        asFUNCTIONPR([](Entity target, const std::string& name) -> bool {
            auto* entry = GetColliderEntryByName(target, name);
            return entry ? entry->isTrigger : false;
            }, (Entity, const std::string&), bool), asCALL_CDECL);

    // --- オフセット設定・取得 ---

    scriptEngine->RegisterGlobalFunction("void SetOffset(const Vector3 &in offset)",
        asFUNCTIONPR([](const Vector3& offset) {
            if (auto* entry = GetColliderEntry(GetActiveEntity(), 0)) entry->offset = offset;
            }, (const Vector3&), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("void SetOffset(Entity target, const Vector3 &in offset)",
        asFUNCTIONPR([](Entity target, const Vector3& offset) {
            if (auto* entry = GetColliderEntry(target, 0)) entry->offset = offset;
            }, (Entity, const Vector3&), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("void SetOffset(int index, const Vector3 &in offset)",
        asFUNCTIONPR([](int index, const Vector3& offset) {
            if (auto* entry = GetColliderEntry(GetActiveEntity(), index)) entry->offset = offset;
            }, (int, const Vector3&), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("void SetOffset(Entity target, int index, const Vector3 &in offset)",
        asFUNCTIONPR([](Entity target, int index, const Vector3& offset) {
            if (auto* entry = GetColliderEntry(target, index)) entry->offset = offset;
            }, (Entity, int, const Vector3&), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("void SetOffset(const string &in name, const Vector3 &in offset)",
        asFUNCTIONPR([](const std::string& name, const Vector3& offset) {
            if (auto* entry = GetColliderEntryByName(GetActiveEntity(), name)) entry->offset = offset;
            }, (const std::string&, const Vector3&), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("void SetOffset(Entity target, const string &in name, const Vector3 &in offset)",
        asFUNCTIONPR([](Entity target, const std::string& name, const Vector3& offset) {
            if (auto* entry = GetColliderEntryByName(target, name)) entry->offset = offset;
            }, (Entity, const std::string&, const Vector3&), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("Vector3 GetOffset()",
        asFUNCTIONPR([]() -> Vector3 {
            auto* entry = GetColliderEntry(GetActiveEntity(), 0);
            return entry ? entry->offset : Vector3(0.0f, 0.0f, 0.0f);
            }, (), Vector3), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("Vector3 GetOffset(Entity target)",
        asFUNCTIONPR([](Entity target) -> Vector3 {
            auto* entry = GetColliderEntry(target, 0);
            return entry ? entry->offset : Vector3(0.0f, 0.0f, 0.0f);
            }, (Entity), Vector3), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("Vector3 GetOffset(int index)",
        asFUNCTIONPR([](int index) -> Vector3 {
            auto* entry = GetColliderEntry(GetActiveEntity(), index);
            return entry ? entry->offset : Vector3(0.0f, 0.0f, 0.0f);
            }, (int), Vector3), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("Vector3 GetOffset(Entity target, int index)",
        asFUNCTIONPR([](Entity target, int index) -> Vector3 {
            auto* entry = GetColliderEntry(target, index);
            return entry ? entry->offset : Vector3(0.0f, 0.0f, 0.0f);
            }, (Entity, int), Vector3), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("Vector3 GetOffset(const string &in name)",
        asFUNCTIONPR([](const std::string& name) -> Vector3 {
            auto* entry = GetColliderEntryByName(GetActiveEntity(), name);
            return entry ? entry->offset : Vector3(0.0f, 0.0f, 0.0f);
            }, (const std::string&), Vector3), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("Vector3 GetOffset(Entity target, const string &in name)",
        asFUNCTIONPR([](Entity target, const std::string& name) -> Vector3 {
            auto* entry = GetColliderEntryByName(target, name);
            return entry ? entry->offset : Vector3(0.0f, 0.0f, 0.0f);
            }, (Entity, const std::string&), Vector3), asCALL_CDECL);

    // --- レイヤー設定・取得 ---

    scriptEngine->RegisterGlobalFunction("void SetLayer(uint layer)",
        asFUNCTIONPR([](uint32_t layer) {
            if (auto* entry = GetColliderEntry(GetActiveEntity(), 0)) entry->layer = layer;
            }, (uint32_t), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("void SetLayer(Entity target, uint layer)",
        asFUNCTIONPR([](Entity target, uint32_t layer) {
            if (auto* entry = GetColliderEntry(target, 0)) entry->layer = layer;
            }, (Entity, uint32_t), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("void SetLayer(int index, uint layer)",
        asFUNCTIONPR([](int index, uint32_t layer) {
            if (auto* entry = GetColliderEntry(GetActiveEntity(), index)) entry->layer = layer;
            }, (int, uint32_t), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("void SetLayer(Entity target, int index, uint layer)",
        asFUNCTIONPR([](Entity target, int index, uint32_t layer) {
            if (auto* entry = GetColliderEntry(target, index)) entry->layer = layer;
            }, (Entity, int, uint32_t), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("void SetLayer(const string &in name, uint layer)",
        asFUNCTIONPR([](const std::string& name, uint32_t layer) {
            if (auto* entry = GetColliderEntryByName(GetActiveEntity(), name)) entry->layer = layer;
            }, (const std::string&, uint32_t), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("void SetLayer(Entity target, const string &in name, uint layer)",
        asFUNCTIONPR([](Entity target, const std::string& name, uint32_t layer) {
            if (auto* entry = GetColliderEntryByName(target, name)) entry->layer = layer;
            }, (Entity, const std::string&, uint32_t), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("uint GetLayer()",
        asFUNCTIONPR([]() -> uint32_t {
            auto* entry = GetColliderEntry(GetActiveEntity(), 0);
            return entry ? entry->layer : 0;
            }, (), uint32_t), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("uint GetLayer(Entity target)",
        asFUNCTIONPR([](Entity target) -> uint32_t {
            auto* entry = GetColliderEntry(target, 0);
            return entry ? entry->layer : 0;
            }, (Entity), uint32_t), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("uint GetLayer(int index)",
        asFUNCTIONPR([](int index) -> uint32_t {
            auto* entry = GetColliderEntry(GetActiveEntity(), index);
            return entry ? entry->layer : 0;
            }, (int), uint32_t), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("uint GetLayer(Entity target, int index)",
        asFUNCTIONPR([](Entity target, int index) -> uint32_t {
            auto* entry = GetColliderEntry(target, index);
            return entry ? entry->layer : 0;
            }, (Entity, int), uint32_t), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("uint GetLayer(const string &in name)",
        asFUNCTIONPR([](const std::string& name) -> uint32_t {
            auto* entry = GetColliderEntryByName(GetActiveEntity(), name);
            return entry ? entry->layer : 0;
            }, (const std::string&), uint32_t), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("uint GetLayer(Entity target, const string &in name)",
        asFUNCTIONPR([](Entity target, const std::string& name) -> uint32_t {
            auto* entry = GetColliderEntryByName(target, name);
            return entry ? entry->layer : 0;
            }, (Entity, const std::string&), uint32_t), asCALL_CDECL);

    // --- マスク設定・取得 ---

    scriptEngine->RegisterGlobalFunction("void SetMask(uint mask)",
        asFUNCTIONPR([](uint32_t mask) {
            if (auto* entry = GetColliderEntry(GetActiveEntity(), 0)) entry->mask = mask;
            }, (uint32_t), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("void SetMask(Entity target, uint mask)",
        asFUNCTIONPR([](Entity target, uint32_t mask) {
            if (auto* entry = GetColliderEntry(target, 0)) entry->mask = mask;
            }, (Entity, uint32_t), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("void SetMask(int index, uint mask)",
        asFUNCTIONPR([](int index, uint32_t mask) {
            if (auto* entry = GetColliderEntry(GetActiveEntity(), index)) entry->mask = mask;
            }, (int, uint32_t), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("void SetMask(Entity target, int index, uint mask)",
        asFUNCTIONPR([](Entity target, int index, uint32_t mask) {
            if (auto* entry = GetColliderEntry(target, index)) entry->mask = mask;
            }, (Entity, int, uint32_t), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("void SetMask(const string &in name, uint mask)",
        asFUNCTIONPR([](const std::string& name, uint32_t mask) {
            if (auto* entry = GetColliderEntryByName(GetActiveEntity(), name)) entry->mask = mask;
            }, (const std::string&, uint32_t), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("void SetMask(Entity target, const string &in name, uint mask)",
        asFUNCTIONPR([](Entity target, const std::string& name, uint32_t mask) {
            if (auto* entry = GetColliderEntryByName(target, name)) entry->mask = mask;
            }, (Entity, const std::string&, uint32_t), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("uint GetMask()",
        asFUNCTIONPR([]() -> uint32_t {
            auto* entry = GetColliderEntry(GetActiveEntity(), 0);
            return entry ? entry->mask : 0;
            }, (), uint32_t), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("uint GetMask(Entity target)",
        asFUNCTIONPR([](Entity target) -> uint32_t {
            auto* entry = GetColliderEntry(target, 0);
            return entry ? entry->mask : 0;
            }, (Entity), uint32_t), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("uint GetMask(int index)",
        asFUNCTIONPR([](int index) -> uint32_t {
            auto* entry = GetColliderEntry(GetActiveEntity(), index);
            return entry ? entry->mask : 0;
            }, (int), uint32_t), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("uint GetMask(Entity target, int index)",
        asFUNCTIONPR([](Entity target, int index) -> uint32_t {
            auto* entry = GetColliderEntry(target, index);
            return entry ? entry->mask : 0;
            }, (Entity, int), uint32_t), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("uint GetMask(const string &in name)",
        asFUNCTIONPR([](const std::string& name) -> uint32_t {
            auto* entry = GetColliderEntryByName(GetActiveEntity(), name);
            return entry ? entry->mask : 0;
            }, (const std::string&), uint32_t), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("uint GetMask(Entity target, const string &in name)",
        asFUNCTIONPR([](Entity target, const std::string& name) -> uint32_t {
            auto* entry = GetColliderEntryByName(target, name);
            return entry ? entry->mask : 0;
            }, (Entity, const std::string&), uint32_t), asCALL_CDECL);

    // --- 形状サイズ変更（球） ---

    scriptEngine->RegisterGlobalFunction("void SetSphereRadius(float radius)",
        asFUNCTIONPR([](float radius) {
            if (auto* entry = GetColliderEntry(GetActiveEntity(), 0))
                if (auto* sphere = std::get_if<SphereShape>(&entry->localShape))
                    sphere->radius = radius;
            }, (float), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("void SetSphereRadius(Entity target, float radius)",
        asFUNCTIONPR([](Entity target, float radius) {
            if (auto* entry = GetColliderEntry(target, 0))
                if (auto* sphere = std::get_if<SphereShape>(&entry->localShape))
                    sphere->radius = radius;
            }, (Entity, float), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("void SetSphereRadius(int index, float radius)",
        asFUNCTIONPR([](int index, float radius) {
            if (auto* entry = GetColliderEntry(GetActiveEntity(), index))
                if (auto* sphere = std::get_if<SphereShape>(&entry->localShape))
                    sphere->radius = radius;
            }, (int, float), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("void SetSphereRadius(Entity target, int index, float radius)",
        asFUNCTIONPR([](Entity target, int index, float radius) {
            if (auto* entry = GetColliderEntry(target, index))
                if (auto* sphere = std::get_if<SphereShape>(&entry->localShape))
                    sphere->radius = radius;
            }, (Entity, int, float), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("void SetSphereRadius(const string &in name, float radius)",
        asFUNCTIONPR([](const std::string& name, float radius) {
            if (auto* entry = GetColliderEntryByName(GetActiveEntity(), name))
                if (auto* sphere = std::get_if<SphereShape>(&entry->localShape))
                    sphere->radius = radius;
            }, (const std::string&, float), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("void SetSphereRadius(Entity target, const string &in name, float radius)",
        asFUNCTIONPR([](Entity target, const std::string& name, float radius) {
            if (auto* entry = GetColliderEntryByName(target, name))
                if (auto* sphere = std::get_if<SphereShape>(&entry->localShape))
                    sphere->radius = radius;
            }, (Entity, const std::string&, float), void), asCALL_CDECL);

    // --- 即時範囲判定・ダメージ・ノックバック ---

    // 即時範囲判定：球（攻撃判定・索敵などに使用）
    scriptEngine->RegisterGlobalFunction("array<Entity>@ OverlapSphere(const Vector3 &in center, float radius, uint layerMask = 0xFFFFFFFF)",
        asFUNCTION(OverlapSphereFromScript), asCALL_CDECL);

    // 即時範囲判定：AABBボックス
    scriptEngine->RegisterGlobalFunction("array<Entity>@ OverlapBox(const Vector3 &in center, const Vector3 &in halfSize, uint layerMask = 0xFFFFFFFF)",
        asFUNCTION(OverlapBoxFromScript), asCALL_CDECL);

    // 指定エンティティの TakeDamage(int) を呼び出す
    scriptEngine->RegisterGlobalFunction("bool ApplyDamage(Entity target, int damage)",
        asFUNCTIONPR([](Entity target, int damage) -> bool {
            auto* engine = Engine::GetInstance();
            auto* scriptSystem = engine ? engine->GetScriptSystem() : nullptr;
            if (!scriptSystem) return false;
            return scriptSystem->CallIntArgVoidMethod(target, "TakeDamage", damage);
            }, (Entity, int), bool), asCALL_CDECL);

    // 指定エンティティの OnKnockback(const Vector3 &in) を呼び出す
    scriptEngine->RegisterGlobalFunction("bool ApplyKnockback(Entity target, const Vector3 &in impulse)",
        asFUNCTIONPR([](Entity target, const Vector3& impulse) -> bool {
            auto* engine = Engine::GetInstance();
            auto* scriptSystem = engine ? engine->GetScriptSystem() : nullptr;
            if (!scriptSystem) return false;
            return scriptSystem->CallVector3ArgVoidMethod(target, "OnKnockback", impulse);
            }, (Entity, const Vector3&), bool), asCALL_CDECL);

    scriptEngine->SetDefaultNamespace("");
}

/// @brief 重力関連のAPIをスクリプトエンジンに登録する
/// @param scriptEngine 
void Detail::ScriptRegisterAPI::RegisterGravityAPI(asIScriptEngine* scriptEngine)
{
    // 安全に操作できる Gravity 名前空間
    scriptEngine->SetDefaultNamespace("Gravity");

    // Entity を指定せずに 地面に接地しているかどうかを取得する関数の登録
    scriptEngine->RegisterGlobalFunction("bool IsGrounded()",
        asFUNCTIONPR([]() -> bool {
            auto registry = Engine::GetInstance()->GetRegistryECS();
            Entity entity = GetActiveEntity();
            if (registry && registry->HasComponent<GravityComponent>(entity))
                return registry->GetComponent<GravityComponent>(entity)->isGrounded;
            return false;
            }, (), bool), asCALL_CDECL);

    // Entity を指定して 地面に接地しているかどうかを取得する関数の登録
    scriptEngine->RegisterGlobalFunction("bool IsGrounded(Entity target)",
        asFUNCTIONPR([](Entity target) -> bool {
            auto registry = Engine::GetInstance()->GetRegistryECS();
            if (registry && target != kNullEntity && registry->HasComponent<GravityComponent>(target))
                return registry->GetComponent<GravityComponent>(target)->isGrounded;
            return false;
            }, (Entity), bool), asCALL_CDECL);

    // Entity を指定して 地面の法線ベクトルを取得する関数の登録
    scriptEngine->RegisterGlobalFunction("Vector3 GetGroundNormal()",
        asFUNCTIONPR([]() -> Vector3 {
            auto registry = Engine::GetInstance()->GetRegistryECS();
            Entity entity = GetActiveEntity();
            if (registry && registry->HasComponent<GravityComponent>(entity))
                return registry->GetComponent<GravityComponent>(entity)->groundNormal;
            return Vector3(0.0f, 1.0f, 0.0f);
            }, (), Vector3), asCALL_CDECL);

    // Entity を指定して Y 方向の速度を取得する関数の登録
    scriptEngine->RegisterGlobalFunction("float GetVelocityY()",
        asFUNCTIONPR([]() -> float {
            auto registry = Engine::GetInstance()->GetRegistryECS();
            Entity entity = GetActiveEntity();
            if (registry && registry->HasComponent<GravityComponent>(entity))
                return registry->GetComponent<GravityComponent>(entity)->velocityY;
            return 0.0f;
            }, (), float), asCALL_CDECL);

    // Entity を指定して Y 方向の速度を取得する関数の登録
    scriptEngine->RegisterGlobalFunction("void SetVelocityY(float velocityY)",
        asFUNCTIONPR([](float velocityY) {
            auto registry = Engine::GetInstance()->GetRegistryECS();
            Entity entity = GetActiveEntity();
            if (registry && registry->HasComponent<GravityComponent>(entity))
            {
                auto* grav = registry->GetComponent<GravityComponent>(entity);
                grav->velocityY = velocityY;
                if (velocityY > 0.0f) grav->isGrounded = false;
            }
            }, (float), void), asCALL_CDECL);

    // Entity を指定して Y 方向の速度を設定する関数の登録
    scriptEngine->RegisterGlobalFunction("void AddVelocityY(float deltaY)",
        asFUNCTIONPR([](float deltaY) {
            auto registry = Engine::GetInstance()->GetRegistryECS();
            Entity entity = GetActiveEntity();
            if (registry && registry->HasComponent<GravityComponent>(entity))
            {
                auto* grav = registry->GetComponent<GravityComponent>(entity);
                grav->velocityY += deltaY;
                if (grav->velocityY > 0.0f) grav->isGrounded = false;
            }
            }, (float), void), asCALL_CDECL);

    // Entity を指定して Y 方向の速度を加算する関数の登録
    scriptEngine->RegisterGlobalFunction("void AddVelocityY(Entity target, float deltaY)",
        asFUNCTIONPR([](Entity target, float deltaY) {
            auto registry = Engine::GetInstance()->GetRegistryECS();
            if (registry && target != kNullEntity && registry->HasComponent<GravityComponent>(target))
            {
                auto* grav = registry->GetComponent<GravityComponent>(target);
                grav->velocityY += deltaY;
                if (grav->velocityY > 0.0f) grav->isGrounded = false;
            }
            }, (Entity, float), void), asCALL_CDECL);

    // ジャンプ処理を行う関数の登録
    scriptEngine->RegisterGlobalFunction("bool Jump(float jumpPower)",
        asFUNCTIONPR([](float jumpPower) -> bool {
            auto registry = Engine::GetInstance()->GetRegistryECS();
            Entity entity = GetActiveEntity();
            if (registry && registry->HasComponent<GravityComponent>(entity))
            {
                auto* grav = registry->GetComponent<GravityComponent>(entity);
                if (grav->isGrounded)
                {
                    grav->velocityY = jumpPower;
                    grav->isGrounded = false;
                    return true;
                }
            }
            return false;
            }, (float), bool), asCALL_CDECL);

    // GravityComponent が有効かどうかを設定する関数の登録
    scriptEngine->RegisterGlobalFunction("void SetEnabled(bool enabled)",
        asFUNCTIONPR([](bool enabled) {
            auto registry = Engine::GetInstance()->GetRegistryECS();
            Entity entity = GetActiveEntity();
            if (registry && registry->HasComponent<GravityComponent>(entity))
                registry->GetComponent<GravityComponent>(entity)->useGravity = enabled;
            }, (bool), void), asCALL_CDECL);

    // GravityComponent が有効かどうかを取得する関数の登録
    scriptEngine->RegisterGlobalFunction("bool IsEnabled()",
        asFUNCTIONPR([]() -> bool {
            auto registry = Engine::GetInstance()->GetRegistryECS();
            Entity entity = GetActiveEntity();
            if (registry && registry->HasComponent<GravityComponent>(entity))
                return registry->GetComponent<GravityComponent>(entity)->useGravity;
            return false;
            }, (), bool), asCALL_CDECL);

    scriptEngine->SetDefaultNamespace("");
}

/// @brief シェイク関連のAPIをスクリプトエンジンに登録する
/// @param scriptEngine 
void Detail::ScriptRegisterAPI::RegisterShakeAPI(asIScriptEngine* scriptEngine)
{
    // シェイクAPI用の名前空間を設定
    scriptEngine->SetDefaultNamespace("Shake");

    // 振動開始（現在の設定値で再生：自身 / 指定エンティティ）
    scriptEngine->RegisterGlobalFunction("void Start()",
        asFUNCTIONPR([]() {
            auto registry = Engine::GetInstance()->GetRegistryECS();
            Entity entity = GetActiveEntity();
            if (registry && registry->HasComponent<ShakeComponent>(entity))
                registry->GetComponent<ShakeComponent>(entity)->Shake();
            }, (), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("void Start(Entity target)",
        asFUNCTIONPR([](Entity target) {
            auto registry = Engine::GetInstance()->GetRegistryECS();
            if (registry && target != kNullEntity && registry->HasComponent<ShakeComponent>(target))
                registry->GetComponent<ShakeComponent>(target)->Shake();
            }, (Entity), void), asCALL_CDECL);

    // 振動開始（強さ・持続時間を指定して再生：自身 / 指定エンティティ）
    scriptEngine->RegisterGlobalFunction("void Start(float intensity, float duration)",
        asFUNCTIONPR([](float intensity, float duration) {
            auto registry = Engine::GetInstance()->GetRegistryECS();
            Entity entity = GetActiveEntity();
            if (registry && registry->HasComponent<ShakeComponent>(entity))
            {
                auto* shake = registry->GetComponent<ShakeComponent>(entity);
                shake->intensity = intensity;
                shake->duration = duration;
                shake->Shake();
            }
            }, (float, float), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("void Start(Entity target, float intensity, float duration)",
        asFUNCTIONPR([](Entity target, float intensity, float duration) {
            auto registry = Engine::GetInstance()->GetRegistryECS();
            if (registry && target != kNullEntity && registry->HasComponent<ShakeComponent>(target))
            {
                auto* shake = registry->GetComponent<ShakeComponent>(target);
                shake->intensity = intensity;
                shake->duration = duration;
                shake->Shake();
            }
            }, (Entity, float, float), void), asCALL_CDECL);

    // 振動停止（自身 / 指定エンティティ）
    scriptEngine->RegisterGlobalFunction("void Stop()",
        asFUNCTIONPR([]() {
            auto registry = Engine::GetInstance()->GetRegistryECS();
            Entity entity = GetActiveEntity();
            if (registry && registry->HasComponent<ShakeComponent>(entity))
            {
                auto* shake = registry->GetComponent<ShakeComponent>(entity);
                shake->elapsedTime = shake->duration;
            }
            }, (), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("void Stop(Entity target)",
        asFUNCTIONPR([](Entity target) {
            auto registry = Engine::GetInstance()->GetRegistryECS();
            if (registry && target != kNullEntity && registry->HasComponent<ShakeComponent>(target))
            {
                auto* shake = registry->GetComponent<ShakeComponent>(target);
                shake->elapsedTime = shake->duration;
            }
            }, (Entity), void), asCALL_CDECL);

    // 振動中かどうか（自身 / 指定エンティティ）
    scriptEngine->RegisterGlobalFunction("bool IsShaking()",
        asFUNCTIONPR([]() -> bool {
            auto registry = Engine::GetInstance()->GetRegistryECS();
            Entity entity = GetActiveEntity();
            if (registry && registry->HasComponent<ShakeComponent>(entity))
            {
                auto* shake = registry->GetComponent<ShakeComponent>(entity);
                return shake->elapsedTime < shake->duration;
            }
            return false;
            }, (), bool), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("bool IsShaking(Entity target)",
        asFUNCTIONPR([](Entity target) -> bool {
            auto registry = Engine::GetInstance()->GetRegistryECS();
            if (registry && target != kNullEntity && registry->HasComponent<ShakeComponent>(target))
            {
                auto* shake = registry->GetComponent<ShakeComponent>(target);
                return shake->elapsedTime < shake->duration;
            }
            return false;
            }, (Entity), bool), asCALL_CDECL);

    // 振動オフセット取得（自身 / 指定エンティティ）
    scriptEngine->RegisterGlobalFunction("Vector3 GetOffset()",
        asFUNCTIONPR([]() -> Vector3 {
            auto registry = Engine::GetInstance()->GetRegistryECS();
            Entity entity = GetActiveEntity();
            if (registry && registry->HasComponent<ShakeComponent>(entity))
                return registry->GetComponent<ShakeComponent>(entity)->GetShakeOffset();
            return Vector3(0.0f, 0.0f, 0.0f);
            }, (), Vector3), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("Vector3 GetOffset(Entity target)",
        asFUNCTIONPR([](Entity target) -> Vector3 {
            auto registry = Engine::GetInstance()->GetRegistryECS();
            if (registry && target != kNullEntity && registry->HasComponent<ShakeComponent>(target))
                return registry->GetComponent<ShakeComponent>(target)->GetShakeOffset();
            return Vector3(0.0f, 0.0f, 0.0f);
            }, (Entity), Vector3), asCALL_CDECL);

    scriptEngine->SetDefaultNamespace("");
}

/// @brief プレハブ関連のAPIをスクリプトエンジンに登録する
/// @param scriptEngine 
void Detail::ScriptRegisterAPI::RegisterPrefabAPI(asIScriptEngine* scriptEngine)
{
    // プレハブのインスタンス生成
    scriptEngine->RegisterGlobalFunction("Entity Instantiate(Entity prefab)",
        asFUNCTIONPR([](Entity prefab) -> Entity {
            return Engine::GetInstance()->InstantiatePrefab(prefab);
            }, (Entity), Entity), asCALL_CDECL);

    // プレハブのインスタンス生成（位置・回転指定）
    scriptEngine->RegisterGlobalFunction("Entity Instantiate(Entity prefab, const Vector3 &in pos, const Vector3 &in rot)",
        asFUNCTIONPR([](Entity prefab, const Vector3& pos, const Vector3& rot) -> Entity {
            return Engine::GetInstance()->GetRenderContext()->InstantiatePrefab(prefab, pos, rot);
            }, (Entity, const Vector3&, const Vector3&), Entity), asCALL_CDECL);

    // エンティティの破棄（遅延破棄キューへ積む）
    scriptEngine->RegisterGlobalFunction("void Destroy(Entity target)",
        asFUNCTIONPR([](Entity target) {
            Engine::GetInstance()->QueueDestroyEntity(target);
            }, (Entity), void), asCALL_CDECL);

    // 自身のエンティティIDを取得
    scriptEngine->RegisterGlobalFunction("Entity GetSelfEntity()",
        asFUNCTION(GetActiveEntity), asCALL_CDECL);
}

/// @brief オーディオ関連のAPIをスクリプトエンジンに登録する
/// @param scriptEngine 
void Detail::ScriptRegisterAPI::RegisterAudioAPI(asIScriptEngine* scriptEngine)
{
    scriptEngine->SetDefaultNamespace("Audio");

    // 再生（自身 / 指定エンティティ）
    scriptEngine->RegisterGlobalFunction("void Play()",
        asFUNCTIONPR([]() {
            if (auto* audio = Engine::GetInstance()->GetAudioSystem())
                audio->PlayAudio(GetActiveEntity());
            }, (), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("void Play(Entity target)",
        asFUNCTIONPR([](Entity target) {
            if (auto* audio = Engine::GetInstance()->GetAudioSystem())
                audio->PlayAudio(target);
            }, (Entity), void), asCALL_CDECL);

    // 停止（自身 / 指定エンティティ）
    scriptEngine->RegisterGlobalFunction("void Stop()",
        asFUNCTIONPR([]() {
            if (auto* audio = Engine::GetInstance()->GetAudioSystem())
                audio->StopAudio(GetActiveEntity());
            }, (), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("void Stop(Entity target)",
        asFUNCTIONPR([](Entity target) {
            if (auto* audio = Engine::GetInstance()->GetAudioSystem())
                audio->StopAudio(target);
            }, (Entity), void), asCALL_CDECL);

    // 再生中判定（自身 / 指定エンティティ）
    scriptEngine->RegisterGlobalFunction("bool IsPlaying()",
        asFUNCTIONPR([]() -> bool {
            if (auto* audio = Engine::GetInstance()->GetAudioSystem())
                return audio->IsPlaying(GetActiveEntity());
            return false;
            }, (), bool), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("bool IsPlaying(Entity target)",
        asFUNCTIONPR([](Entity target) -> bool {
            if (auto* audio = Engine::GetInstance()->GetAudioSystem())
                return audio->IsPlaying(target);
            return false;
            }, (Entity), bool), asCALL_CDECL);

    // 音量設定（再生中にも即時反映）
    scriptEngine->RegisterGlobalFunction("void SetVolume(float volume)",
        asFUNCTIONPR([](float volume) {
            if (auto* audio = Engine::GetInstance()->GetAudioSystem())
                audio->SetVolume(GetActiveEntity(), volume);
            }, (float), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("void SetVolume(Entity target, float volume)",
        asFUNCTIONPR([](Entity target, float volume) {
            if (auto* audio = Engine::GetInstance()->GetAudioSystem())
                audio->SetVolume(target, volume);
            }, (Entity, float), void), asCALL_CDECL);

    // ピッチ設定（再生中にも即時反映）
    scriptEngine->RegisterGlobalFunction("void SetPitch(float pitch)",
        asFUNCTIONPR([](float pitch) {
            if (auto* audio = Engine::GetInstance()->GetAudioSystem())
                audio->SetPitch(GetActiveEntity(), pitch);
            }, (float), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("void SetPitch(Entity target, float pitch)",
        asFUNCTIONPR([](Entity target, float pitch) {
            if (auto* audio = Engine::GetInstance()->GetAudioSystem())
                audio->SetPitch(target, pitch);
            }, (Entity, float), void), asCALL_CDECL);

    // ループ・重複再生の設定
    scriptEngine->RegisterGlobalFunction("void SetLoop(bool isLoop)",
        asFUNCTIONPR([](bool isLoop) {
            auto registry = Engine::GetInstance()->GetRegistryECS();
            Entity entity = GetActiveEntity();
            if (registry && registry->HasComponent<AudioComponent>(entity))
                registry->GetComponent<AudioComponent>(entity)->isLoop = isLoop;
            }, (bool), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("void SetAllowOverlap(bool allowOverlap)",
        asFUNCTIONPR([](bool allowOverlap) {
            auto registry = Engine::GetInstance()->GetRegistryECS();
            Entity entity = GetActiveEntity();
            if (registry && registry->HasComponent<AudioComponent>(entity))
                registry->GetComponent<AudioComponent>(entity)->allowOverlap = allowOverlap;
            }, (bool), void), asCALL_CDECL);

    // 音声ファイルの差し替え
    scriptEngine->RegisterGlobalFunction("bool SetFile(const string &in filePath)",
        asFUNCTIONPR([](const std::string& filePath) -> bool {
            if (auto* audio = Engine::GetInstance()->GetAudioSystem())
                return audio->SetAudioFile(GetActiveEntity(), filePath);
            return false;
            }, (const std::string&), bool), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("bool SetFile(Entity target, const string &in filePath)",
        asFUNCTIONPR([](Entity target, const std::string& filePath) -> bool {
            if (auto* audio = Engine::GetInstance()->GetAudioSystem())
                return audio->SetAudioFile(target, filePath);
            return false;
            }, (Entity, const std::string&), bool), asCALL_CDECL);

    // ワンショット再生（コンポーネント不要でSEを鳴らす）
    scriptEngine->RegisterGlobalFunction("void PlayOneShot(const string &in filePath, float volume = 1.0f, float pitch = 1.0f)",
        asFUNCTIONPR([](const std::string& filePath, float volume, float pitch) {
            if (auto* audio = Engine::GetInstance()->GetAudioSystem())
                audio->PlayOneShot(filePath, volume, pitch);
            }, (const std::string&, float, float), void), asCALL_CDECL);

    scriptEngine->SetDefaultNamespace("");
}

/// @brief シーン関連のAPIをスクリプトエンジンに登録する
/// @param scriptEngine 
void Detail::ScriptRegisterAPI::RegisterSceneAPI(asIScriptEngine* scriptEngine)
{
    scriptEngine->SetDefaultNamespace("Scene");

    // 指定したシーンへ遷移を予約する
    scriptEngine->RegisterGlobalFunction("bool Load(const string &in sceneName)",
        asFUNCTIONPR([](const std::string& sceneName) -> bool {
            auto* engine = Engine::GetInstance();
            auto* renderContext = engine ? engine->GetRenderContext() : nullptr;
            auto* sceneManager = renderContext ? renderContext->GetSceneManager() : nullptr;
            if (!sceneManager) return false;

            if (sceneName.empty() || !sceneManager->HasScene(sceneName))
            {
                engine->Log(LogLevel::Warning, "Scene::Load 失敗: 未登録のシーン名が指定されました : " + sceneName);
                return false;
            }

            sceneManager->LoadScene(sceneName);
            return true;
            }, (const std::string&), bool), asCALL_CDECL);

    // 現在のシーンを再読み込みする
    scriptEngine->RegisterGlobalFunction("void Reload()",
        asFUNCTIONPR([]() {
            auto* engine = Engine::GetInstance();
            auto* renderContext = engine ? engine->GetRenderContext() : nullptr;
            auto* sceneManager = renderContext ? renderContext->GetSceneManager() : nullptr;
            if (sceneManager)
            {
                sceneManager->ReloadCurrentScene();
            }
            }, (), void), asCALL_CDECL);

    // 現在のシーン名を取得する
    scriptEngine->RegisterGlobalFunction("string GetCurrentName()",
        asFUNCTIONPR([]() -> std::string {
            auto* engine = Engine::GetInstance();
            auto* renderContext = engine ? engine->GetRenderContext() : nullptr;
            auto* sceneManager = renderContext ? renderContext->GetSceneManager() : nullptr;
            if (sceneManager)
            {
                return sceneManager->GetCurrentSceneName();
            }
            return "";
            }, (), std::string), asCALL_CDECL);

    // 指定したシーンが存在するか確認する
    scriptEngine->RegisterGlobalFunction("bool Exists(const string &in sceneName)",
        asFUNCTIONPR([](const std::string& sceneName) -> bool {
            auto* engine = Engine::GetInstance();
            auto* renderContext = engine ? engine->GetRenderContext() : nullptr;
            auto* sceneManager = renderContext ? renderContext->GetSceneManager() : nullptr;
            if (sceneManager)
            {
                return sceneManager->HasScene(sceneName);
            }
            return false;
            }, (const std::string&), bool), asCALL_CDECL);

    // シーン遷移が予約中かどうかを取得する
    scriptEngine->RegisterGlobalFunction("bool IsTransitioning()",
        asFUNCTIONPR([]() -> bool {
            auto* engine = Engine::GetInstance();
            auto* renderContext = engine ? engine->GetRenderContext() : nullptr;
            auto* sceneManager = renderContext ? renderContext->GetSceneManager() : nullptr;
            if (sceneManager)
            {
                return sceneManager->IsTransitionPending();
            }
            return false;
            }, (), bool), asCALL_CDECL);

    scriptEngine->SetDefaultNamespace("");
}

/// @brief AI関連のAPIをスクリプトエンジンに登録する
/// @param scriptEngine
void Detail::ScriptRegisterAPI::RegisterAIAPI(asIScriptEngine* scriptEngine)
{
    // BehaviorState enum の登録
    scriptEngine->RegisterEnum("BehaviorState");
    scriptEngine->RegisterEnumValue("BehaviorState", "Running", static_cast<int>(BehaviorTree::State::Running));
    scriptEngine->RegisterEnumValue("BehaviorState", "Success", static_cast<int>(BehaviorTree::State::Success));
    scriptEngine->RegisterEnumValue("BehaviorState", "Failure", static_cast<int>(BehaviorTree::State::Failure));

    // BehaviorTree 名前空間を設定
    scriptEngine->SetDefaultNamespace("BehaviorTree");

    // 自身のツリー切り替えを予約する
    scriptEngine->RegisterGlobalFunction("bool Switch(const string &in key)",
        asFUNCTIONPR([](const std::string& key) -> bool {
            return RequestBehaviorTreeSwitch(GetActiveEntity(), key);
            }, (const std::string&), bool), asCALL_CDECL);

    // 指定エンティティのツリー切り替えを予約する
    scriptEngine->RegisterGlobalFunction("bool Switch(Entity target, const string &in key)",
        asFUNCTIONPR([](Entity target, const std::string& key) -> bool {
            return RequestBehaviorTreeSwitch(target, key);
            }, (Entity, const std::string&), bool), asCALL_CDECL);

    // 自身の現在アクティブなキーを取得する
    scriptEngine->RegisterGlobalFunction("string GetActiveKey()",
        asFUNCTIONPR([]() -> std::string {
            auto registry = Engine::GetInstance()->GetRegistryECS();
            Entity entity = GetActiveEntity();
            if (registry && registry->HasComponent<BehaviorTreeComponent>(entity))
            {
                return registry->GetComponent<BehaviorTreeComponent>(entity)->activeKey;
            }
            return "";
            }, (), std::string), asCALL_CDECL);

    // 指定エンティティの現在アクティブなキーを取得する
    scriptEngine->RegisterGlobalFunction("string GetActiveKey(Entity target)",
        asFUNCTIONPR([](Entity target) -> std::string {
            auto registry = Engine::GetInstance()->GetRegistryECS();
            if (registry && target != kNullEntity && registry->HasComponent<BehaviorTreeComponent>(target))
            {
                return registry->GetComponent<BehaviorTreeComponent>(target)->activeKey;
            }
            return "";
            }, (Entity), std::string), asCALL_CDECL);

    // 自身の切替予約中キーを取得する（未予約なら空文字）
    scriptEngine->RegisterGlobalFunction("string GetPendingKey()",
        asFUNCTIONPR([]() -> std::string {
            auto registry = Engine::GetInstance()->GetRegistryECS();
            Entity entity = GetActiveEntity();
            if (registry && registry->HasComponent<BehaviorTreeComponent>(entity))
            {
                return registry->GetComponent<BehaviorTreeComponent>(entity)->pendingKey;
            }
            return "";
            }, (), std::string), asCALL_CDECL);

    // 指定キーのエントリが存在するか確認する
    scriptEngine->RegisterGlobalFunction("bool HasKey(const string &in key)",
        asFUNCTIONPR([](const std::string& key) -> bool {
            auto registry = Engine::GetInstance()->GetRegistryECS();
            Entity entity = GetActiveEntity();
            if (registry && registry->HasComponent<BehaviorTreeComponent>(entity))
            {
                return registry->GetComponent<BehaviorTreeComponent>(entity)->FindEntry(key) != nullptr;
            }
            return false;
            }, (const std::string&), bool), asCALL_CDECL);

    // 指定エンティティに指定キーのエントリが存在するか確認する
    scriptEngine->RegisterGlobalFunction("bool HasKey(Entity target, const string &in key)",
        asFUNCTIONPR([](Entity target, const std::string& key) -> bool {
            auto registry = Engine::GetInstance()->GetRegistryECS();
            if (registry && target != kNullEntity && registry->HasComponent<BehaviorTreeComponent>(target))
            {
                return registry->GetComponent<BehaviorTreeComponent>(target)->FindEntry(key) != nullptr;
            }
            return false;
            }, (Entity, const std::string&), bool), asCALL_CDECL);

    // 切り替え予約をキャンセルする
    scriptEngine->RegisterGlobalFunction("void CancelSwitch()",
        asFUNCTIONPR([]() -> void {
            auto registry = Engine::GetInstance()->GetRegistryECS();
            Entity entity = GetActiveEntity();
            if (registry && registry->HasComponent<BehaviorTreeComponent>(entity))
            {
                registry->GetComponent<BehaviorTreeComponent>(entity)->pendingKey.clear();
            }
            }, (), void), asCALL_CDECL);

    // デフォルトの名前空間に戻す
    scriptEngine->SetDefaultNamespace("");
}

/// @brief コンボ関連のAPIをスクリプトエンジンに登録する
/// @param scriptEngine 
void Detail::ScriptRegisterAPI::RegisterComboAPI(asIScriptEngine* scriptEngine, std::unordered_map<Entity, std::string>& comboInputTriggers)
{
    // ComboState enum の登録
    scriptEngine->RegisterEnum("ComboState");
    scriptEngine->RegisterEnumValue("ComboState", "Running", static_cast<int>(ComboState::Running));
    scriptEngine->RegisterEnumValue("ComboState", "Success", static_cast<int>(ComboState::Success));
    scriptEngine->RegisterEnumValue("ComboState", "Failure", static_cast<int>(ComboState::Failure));
    scriptEngine->RegisterEnumValue("ComboState", "Cancelable", static_cast<int>(ComboState::Cancelable));

    scriptEngine->SetDefaultNamespace("ComboTree");

    // ツリー切り替え予約（自身 / 指定エンティティ）
    scriptEngine->RegisterGlobalFunction("bool Switch(const string &in key)",
        asFUNCTIONPR([](const std::string& key) -> bool {
            return RequestComboTreeSwitch(GetActiveEntity(), key);
            }, (const std::string&), bool), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("bool Switch(Entity target, const string &in key)",
        asFUNCTIONPR([](Entity target, const std::string& key) -> bool {
            return RequestComboTreeSwitch(target, key);
            }, (Entity, const std::string&), bool), asCALL_CDECL);

    // 強制リセット（被弾・回避キャンセル時など）
    scriptEngine->RegisterGlobalFunction("void Reset()",
        asFUNCTIONPR([]() {
            auto registry = Engine::GetInstance()->GetRegistryECS();
            Entity entity = GetActiveEntity();
            if (registry && registry->HasComponent<ComboTreeComponent>(entity))
            {
                if (auto* entry = registry->GetComponent<ComboTreeComponent>(entity)->GetActiveEntry())
                {
                    if (entry->comboTree) entry->comboTree->Reset();
                }
            }
            }, (), void), asCALL_CDECL);

    // コンボ実行中かどうか（移動スクリプト側での攻撃中判定に便利）
    scriptEngine->RegisterGlobalFunction("bool IsAttacking()",
        asFUNCTIONPR([]() -> bool {
            auto registry = Engine::GetInstance()->GetRegistryECS();
            Entity entity = GetActiveEntity();
            if (registry && registry->HasComponent<ComboTreeComponent>(entity))
            {
                if (auto* entry = registry->GetComponent<ComboTreeComponent>(entity)->GetActiveEntry())
                {
                    return entry->comboTree && entry->comboTree->IsAttacking();
                }
            }
            return false;
            }, (), bool), asCALL_CDECL);

    // 現在のアクティブキー取得
    scriptEngine->RegisterGlobalFunction("string GetActiveKey()",
        asFUNCTIONPR([]() -> std::string {
            auto registry = Engine::GetInstance()->GetRegistryECS();
            Entity entity = GetActiveEntity();
            if (registry && registry->HasComponent<ComboTreeComponent>(entity))
            {
                return registry->GetComponent<ComboTreeComponent>(entity)->activeKey;
            }
            return "";
            }, (), std::string), asCALL_CDECL);

    // 指定エンティティの現在のアクティブキー取得
    scriptEngine->RegisterGlobalFunction("string GetActiveKey(Entity target)",
        asFUNCTIONPR([](Entity target) -> std::string {
            auto registry = Engine::GetInstance()->GetRegistryECS();
            if (registry && target != kNullEntity && registry->HasComponent<ComboTreeComponent>(target))
            {
                return registry->GetComponent<ComboTreeComponent>(target)->activeKey;
            }
            return "";
            }, (Entity), std::string), asCALL_CDECL);

    // 切替予約中キー取得
    scriptEngine->RegisterGlobalFunction("string GetPendingKey()",
        asFUNCTIONPR([]() -> std::string {
            auto registry = Engine::GetInstance()->GetRegistryECS();
            Entity entity = GetActiveEntity();
            if (registry && registry->HasComponent<ComboTreeComponent>(entity))
            {
                return registry->GetComponent<ComboTreeComponent>(entity)->pendingKey;
            }
            return "";
            }, (), std::string), asCALL_CDECL);

    // 指定キーのエントリが存在するか確認
    scriptEngine->RegisterGlobalFunction("bool HasKey(const string &in key)",
        asFUNCTIONPR([](const std::string& key) -> bool {
            auto registry = Engine::GetInstance()->GetRegistryECS();
            Entity entity = GetActiveEntity();
            if (registry && registry->HasComponent<ComboTreeComponent>(entity))
            {
                return registry->GetComponent<ComboTreeComponent>(entity)->FindEntry(key) != nullptr;
            }
            return false;
            }, (const std::string&), bool), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("bool HasKey(Entity target, const string &in key)",
        asFUNCTIONPR([](Entity target, const std::string& key) -> bool {
            auto registry = Engine::GetInstance()->GetRegistryECS();
            if (registry && target != kNullEntity && registry->HasComponent<ComboTreeComponent>(target))
            {
                return registry->GetComponent<ComboTreeComponent>(target)->FindEntry(key) != nullptr;
            }
            return false;
            }, (Entity, const std::string&), bool), asCALL_CDECL);

    // 切り替え予約のキャンセル
    scriptEngine->RegisterGlobalFunction("void CancelSwitch()",
        asFUNCTIONPR([]() {
            auto registry = Engine::GetInstance()->GetRegistryECS();
            Entity entity = GetActiveEntity();
            if (registry && registry->HasComponent<ComboTreeComponent>(entity))
            {
                registry->GetComponent<ComboTreeComponent>(entity)->pendingKey.clear();
            }
            }, (), void), asCALL_CDECL);

    using ComboTriggerMap = std::unordered_map<Entity, std::string>;

    // 指定キーのコンボに対して入力があったことを通知する
    scriptEngine->RegisterGlobalFunction("void NotifyInput(const string &in key)",
        asFUNCTIONPR([](ComboTriggerMap* triggers, const std::string& key) {
            Entity entity = GetActiveEntity();
            if (triggers && entity != kNullEntity)
            {
                (*triggers)[entity] = key;
            }
            }, (ComboTriggerMap*, const std::string&), void),
        asCALL_CDECL_OBJFIRST, &comboInputTriggers);

    // 指定キーへの入力を消費して取得する
    scriptEngine->RegisterGlobalFunction("bool ConsumeInput(const string &in key)",
        asFUNCTIONPR([](ComboTriggerMap* triggers, const std::string& key) -> bool {
            if (!triggers) return false;
            Entity entity = GetActiveEntity();
            auto it = triggers->find(entity);
            if (it != triggers->end() && it->second == key)
            {
                it->second.clear();
                return true;
            }
            return false;
            }, (ComboTriggerMap*, const std::string&), bool),
        asCALL_CDECL_OBJFIRST, &comboInputTriggers);

    // 保留中のコンボ入力をクリアする
    scriptEngine->RegisterGlobalFunction("void ClearInput()",
        asFUNCTIONPR([](ComboTriggerMap* triggers) {
            if (!triggers) return;
            Entity entity = GetActiveEntity();
            triggers->erase(entity);
            }, (ComboTriggerMap*), void),
        asCALL_CDECL_OBJFIRST, &comboInputTriggers);


    scriptEngine->SetDefaultNamespace("");
}
