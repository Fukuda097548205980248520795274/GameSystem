#include "../ECSEditor.hpp"
#include "Engine.hpp"
#include "BehaviorTree/BehaviorTreeEditor/BehaviorTreeEditor.hpp"
#include "ComboTree/ComboTreeEditor/ComboTreeEditor.hpp"

namespace
{
    /// @brief 浮動小数点数をAngelScriptのリテラル形式に変換する
    /// @param v 
    /// @return 
    std::string FormatFloatLiteral(float v)
    {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "%.6g", v);
        std::string s(buf);
        if (s.find('.') == std::string::npos && s.find('e') == std::string::npos && s.find('E') == std::string::npos)
        {
            s += ".0";
        }
        return s + "f";
    }

    /// @brief Vector2をAngelScriptのリテラル形式に変換する
    /// @param v 
    /// @return 
    std::string FormatVector2Literal(const Vector2& v)
    {
        return "Vector2(" + FormatFloatLiteral(v.x) + ", " + FormatFloatLiteral(v.y) + ")";
    }

    /// @brief Vector3をAngelScriptのリテラル形式に変換する
    /// @param v 
    /// @return 
    std::string FormatVector3Literal(const Vector3& v)
    {
        return "Vector3(" + FormatFloatLiteral(v.x) + ", " + FormatFloatLiteral(v.y) + ", " + FormatFloatLiteral(v.z) + ")";
    }

    /// @brief 文字列をAngelScriptのリテラル形式に変換する（エスケープ処理を行う）
    /// @param s 
    /// @return 
    std::string FormatStringLiteral(const std::string& s)
    {
        std::string out = "\"";
        for (char c : s)
        {
            if (c == '\\') out += "\\\\";
            else if (c == '\"') out += "\\\"";
            else out += c;
        }
        out += "\"";
        return out;
    }

    /// @brief スクリプトのpublic変数をインスペクターへ露出する共通ヘルパー
    /// @tparam TComp 
    /// @param engine 
    /// @param handle 
    /// @param liveObj 
    /// @param storage 
    /// @param idScope 
    template<typename TComp>
    void DrawScriptPropertiesUI(Engine* engine, Detail::ScriptHandle handle, asIScriptObject* liveObj, TComp* storage, const char* idScope)
    {
        if (!engine || !handle.IsValid() || !storage) return;

        auto scriptManager = engine->GetScriptSystem()->GetScriptManager();
        if (!scriptManager) return;

        // 未ロードのスクリプトはここで遅延ロードする（ドロップ直後でも変数を表示するため）
        if (!scriptManager->EnsureLoaded(handle)) return;

        auto scriptEngine = scriptManager->GetScriptEngine();
        std::string moduleName = scriptManager->GetModuleName(handle);
        std::string className = scriptManager->GetScriptClass(handle);
        if (moduleName.empty() || className.empty()) return;

        asIScriptModule* module = scriptEngine->GetModule(moduleName.c_str());
        if (!module) return;

        asITypeInfo* typeInfo = module->GetTypeInfoByName(className.c_str());
        if (!typeInfo) return;

        const bool isPlaying = engine->IsPlaying();

        // ソース書き換えと再ビルドはループ終了後に行う（typeInfo / defaultObj の無効化を防ぐ）
        bool hasPendingUpdate = false;
        std::string pendingPropName;
        std::string pendingValueLiteral;

        // エディタ停止中のドラッグ・入力中の一時バッファ（確定するまで値を保持する）
        static ImGuiID s_editingId = 0;
        static int s_editInt = 0;
        static float s_editFloat = 0.0f;
        static Vector2 s_editVec2{};
        static Vector3 s_editVec3{};
        static std::string s_editStr;

        ImGui::PushID(idScope);

        asIScriptObject* defaultObj = nullptr;
        auto getDefaultObj = [&]() -> asIScriptObject*
            {
                if (defaultObj) return defaultObj;

                std::string factoryDecl = className + "@ " + className + "()";
                asIScriptFunction* factory = typeInfo->GetFactoryByDecl(factoryDecl.c_str());
                if (!factory) return nullptr;

                asIScriptContext* ctx = scriptEngine->CreateContext();
                if (ctx)
                {
                    ctx->Prepare(factory);
                    if (ctx->Execute() == asEXECUTION_FINISHED)
                    {
                        defaultObj = *(asIScriptObject**)ctx->GetAddressOfReturnValue();
                        if (defaultObj) defaultObj->AddRef();
                    }
                    ctx->Release();
                }
                return defaultObj;
            };

        const int vec2TypeId = scriptEngine->GetTypeIdByDecl("Vector2");
        const int vec3TypeId = scriptEngine->GetTypeIdByDecl("Vector3");
        const int strTypeId = scriptEngine->GetTypeIdByDecl("string");
        const int entityTypeId = scriptEngine->GetTypeIdByDecl("Entity");

        // スクリプトのpublic変数を列挙してUIを描画
        for (asUINT i = 0; i < typeInfo->GetPropertyCount(); i++)
        {
            const char* propName = nullptr;
            int typeId = 0;
            bool isPrivate = false;
            bool isProtected = false;
            typeInfo->GetProperty(i, &propName, &typeId, &isPrivate, &isProtected, nullptr, nullptr, nullptr);

            // private / protected 変数はスキップ
            if (isPrivate || isProtected) continue;

            void* livePropAddr = liveObj ? liveObj->GetAddressOfProperty(i) : nullptr;

            ImGui::Text("%s", propName);
            ImGui::SameLine(100.0f);
            ImGui::PushID(i);

            const ImGuiID itemId = ImGui::GetID("##val");
            const bool isEditingThis = (!livePropAddr && s_editingId == itemId);

            // --- int ---
            if (typeId == asTYPEID_INT32)
            {
                int val = 0;
                if (livePropAddr) val = *(int*)livePropAddr;
                else if (isEditingThis) val = s_editInt;
                else if (auto obj = getDefaultObj()) val = *(int*)obj->GetAddressOfProperty(i);

                ImGui::SetNextItemWidth(-1);
                if (ImGui::DragInt("##val", &val))
                {
                    if (livePropAddr) *(int*)livePropAddr = val;
                    else { s_editingId = itemId; s_editInt = val; }
                }
                if (ImGui::IsItemDeactivatedAfterEdit())
                {
                    hasPendingUpdate = true;
                    pendingPropName = propName;
                    pendingValueLiteral = std::to_string(val);
                    if (s_editingId == itemId) s_editingId = 0;
                }
                else if (ImGui::IsItemDeactivated() && s_editingId == itemId)
                {
                    s_editingId = 0;
                }
            }
            // --- float ---
            else if (typeId == asTYPEID_FLOAT)
            {
                float val = 0.0f;
                if (livePropAddr) val = *(float*)livePropAddr;
                else if (isEditingThis) val = s_editFloat;
                else if (auto obj = getDefaultObj()) val = *(float*)obj->GetAddressOfProperty(i);

                ImGui::SetNextItemWidth(-1);
                if (ImGui::DragFloat("##val", &val, 0.1f))
                {
                    if (livePropAddr) *(float*)livePropAddr = val;
                    else { s_editingId = itemId; s_editFloat = val; }
                }
                if (ImGui::IsItemDeactivatedAfterEdit())
                {
                    hasPendingUpdate = true;
                    pendingPropName = propName;
                    pendingValueLiteral = FormatFloatLiteral(val);
                    if (s_editingId == itemId) s_editingId = 0;
                }
                else if (ImGui::IsItemDeactivated() && s_editingId == itemId)
                {
                    s_editingId = 0;
                }
            }
            // --- bool ---
            else if (typeId == asTYPEID_BOOL)
            {
                bool val = false;
                if (livePropAddr) val = *(bool*)livePropAddr;
                else if (auto obj = getDefaultObj()) val = *(bool*)obj->GetAddressOfProperty(i);

                if (ImGui::Checkbox("##val", &val))
                {
                    if (livePropAddr) *(bool*)livePropAddr = val;
                    hasPendingUpdate = true;
                    pendingPropName = propName;
                    pendingValueLiteral = val ? "true" : "false";
                }
            }
            // --- Vector2 ---
            else if (typeId == vec2TypeId)
            {
                Vector2 val{};
                if (livePropAddr) val = *(Vector2*)livePropAddr;
                else if (isEditingThis) val = s_editVec2;
                else if (auto obj = getDefaultObj()) val = *(Vector2*)obj->GetAddressOfProperty(i);

                ImGui::SetNextItemWidth(-1);
                if (ImGui::DragFloat2("##val", &val.x, 0.1f))
                {
                    if (livePropAddr) *(Vector2*)livePropAddr = val;
                    else { s_editingId = itemId; s_editVec2 = val; }
                }
                if (ImGui::IsItemDeactivatedAfterEdit())
                {
                    hasPendingUpdate = true;
                    pendingPropName = propName;
                    pendingValueLiteral = FormatVector2Literal(val);
                    if (s_editingId == itemId) s_editingId = 0;
                }
                else if (ImGui::IsItemDeactivated() && s_editingId == itemId)
                {
                    s_editingId = 0;
                }
            }
            // --- Vector3 ---
            else if (typeId == vec3TypeId)
            {
                Vector3 val{};
                if (livePropAddr) val = *(Vector3*)livePropAddr;
                else if (isEditingThis) val = s_editVec3;
                else if (auto obj = getDefaultObj()) val = *(Vector3*)obj->GetAddressOfProperty(i);

                ImGui::SetNextItemWidth(-1);
                if (ImGui::DragFloat3("##val", &val.x, 0.1f))
                {
                    if (livePropAddr) *(Vector3*)livePropAddr = val;
                    else { s_editingId = itemId; s_editVec3 = val; }
                }
                if (ImGui::IsItemDeactivatedAfterEdit())
                {
                    hasPendingUpdate = true;
                    pendingPropName = propName;
                    pendingValueLiteral = FormatVector3Literal(val);
                    if (s_editingId == itemId) s_editingId = 0;
                }
                else if (ImGui::IsItemDeactivated() && s_editingId == itemId)
                {
                    s_editingId = 0;
                }
            }
            // --- string ---
            else if (typeId == strTypeId)
            {
                std::string val = "";
                if (livePropAddr) val = *(std::string*)livePropAddr;
                else if (isEditingThis) val = s_editStr;
                else if (auto obj = getDefaultObj()) val = *(std::string*)obj->GetAddressOfProperty(i);

                char buffer[256];
                strncpy_s(buffer, val.c_str(), sizeof(buffer) - 1);
                buffer[sizeof(buffer) - 1] = '\0';

                ImGui::SetNextItemWidth(-1);
                if (ImGui::InputText("##val", buffer, sizeof(buffer)))
                {
                    std::string newVal(buffer);
                    if (livePropAddr) *(std::string*)livePropAddr = newVal;
                    else { s_editingId = itemId; s_editStr = newVal; }
                }
                if (ImGui::IsItemDeactivatedAfterEdit())
                {
                    std::string finalVal = livePropAddr ? *(std::string*)livePropAddr : (isEditingThis ? s_editStr : val);
                    hasPendingUpdate = true;
                    pendingPropName = propName;
                    pendingValueLiteral = FormatStringLiteral(finalVal);
                    if (s_editingId == itemId) s_editingId = 0;
                }
                else if (ImGui::IsItemDeactivated() && s_editingId == itemId)
                {
                    s_editingId = 0;
                }
            }
            // --- Entity（シーン依存のため従来通り savedEntityProperties で管理）---
            else if (typeId == entityTypeId)
            {
                Entity currentEntity = kNullEntity;
                if (livePropAddr) currentEntity = *(Entity*)livePropAddr;
                else if (auto it = storage->savedEntityProperties.find(propName); it != storage->savedEntityProperties.end()) currentEntity = it->second;
                else if (auto obj = getDefaultObj())
                {
                    currentEntity = *(Entity*)obj->GetAddressOfProperty(i);
                    storage->savedEntityProperties[propName] = currentEntity;
                }

                std::string btnLabel = "None (Entity)";
                if (currentEntity != kNullEntity)
                {
                    auto* registry = engine->GetRegistryECS();
                    if (registry)
                    {
                        if (auto* tag = registry->GetComponent<TagComponent>(currentEntity); tag && !tag->tag.empty())
                            btnLabel = tag->tag + " (" + std::to_string(currentEntity) + ")";
                        else
                            btnLabel = "Entity " + std::to_string(currentEntity);

                        if (registry->HasComponent<PrefabRenderComponent>(currentEntity))
                            btnLabel += " [Prefab]";
                    }
                }

                const float clearBtnWidth = 24.0f;
                const float spacing = ImGui::GetStyle().ItemSpacing.x;
                ImGui::Button((btnLabel + "##EntitySlot").c_str(), ImVec2(ImGui::GetContentRegionAvail().x - clearBtnWidth - spacing, 0));

                if (ImGui::BeginDragDropTarget())
                {
                    if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("ENTITY_ID"))
                    {
                        Entity droppedEntity = *(const Entity*)payload->Data;
                        storage->savedEntityProperties[propName] = droppedEntity;
                        if (livePropAddr) *(Entity*)livePropAddr = droppedEntity;
                    }
                    ImGui::EndDragDropTarget();
                }

                ImGui::SameLine();
                if (ImGui::Button("×##ClearEntity", ImVec2(clearBtnWidth, 0)))
                {
                    storage->savedEntityProperties[propName] = kNullEntity;
                    if (livePropAddr) *(Entity*)livePropAddr = kNullEntity;
                }
            }
            else
            {
                ImGui::TextDisabled("Unsupported Type");
            }

            ImGui::PopID();
        }

        // 先に古いモジュールの defaultObj を解放してからソース更新・再ビルドを行う
        if (defaultObj)
        {
            defaultObj->Release();
            defaultObj = nullptr;
        }

        if (hasPendingUpdate)
        {
            scriptManager->UpdateScriptPropertyInSource(handle, pendingPropName, pendingValueLiteral, !isPlaying && !liveObj);
        }

        ImGui::PopID();
    }

    /// @brief スクリプトコンテキストからエンティティIDを取得するヘルパー
    /// @param key 
    /// @return 
    bool IsAutoGeneratedKey(const std::string& key)
    {
        // "Default" または "State_" で始まり、末尾が数字で構成されている場合は自動生成キーとみなす
        if (key.empty() || key == "Default") return true;

        // "State_" で始まり、末尾が数字で構成されている場合は自動生成キーとみなす
        const std::string prefix = "State_";
        if (key.rfind(prefix, 0) != 0 || key.size() <= prefix.size()) return false;

        // 末尾が数字で構成されているか確認
        for (size_t i = prefix.size(); i < key.size(); ++i)
        {
            if (key[i] < '0' || key[i] > '9') return false;
        }
        
        return true;
    }


    /// @brief エンティティの表示名を取得する（TagComponent があればそれを優先）
    /// CollapsingHeader
    bool BeginSubItemSection(const char* label, bool* enabledCheckbox = nullptr, bool defaultOpen = false)
    {
        ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(0.22f, 0.24f, 0.28f, 0.45f));
        ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImVec4(0.28f, 0.31f, 0.36f, 0.70f));
        ImGui::PushStyleColor(ImGuiCol_HeaderActive, ImVec4(0.32f, 0.36f, 0.42f, 0.85f));

        if (enabledCheckbox)
        {
            ImGui::Checkbox("##SubItemEnabled", enabledCheckbox);
            ImGui::SameLine();
        }

        ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_FramePadding;
        if (defaultOpen) flags |= ImGuiTreeNodeFlags_DefaultOpen;

        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(4.0f, 2.0f));
        bool opened = ImGui::TreeNodeEx(label, flags);
        ImGui::PopStyleVar();
        ImGui::PopStyleColor(3);

        return opened;
    }
}


/// @brief インスペクターUIを描画する
void Detail::ECSEditor::DrawInspector()
{
#ifdef DEVELOPMENT

    ImGui::Begin("インスペクター");

    if (selectedEntity_ == kNullEntity)
    {
        ImGui::TextDisabled("Entityが選択されていません。");
        ImGui::End();
        return;
    }

    // --- 上部固定ヘッダー：選択エンティティ名＋ID ---
    ImGui::TextColored(ImVec4(0.85f, 0.92f, 1.0f, 1.0f), "%s", GetEntityDisplayName(selectedEntity_).c_str());
    ImGui::SameLine();
    ImGui::TextDisabled("(ID: %u)", selectedEntity_);

    // --- 検索フィルタ＆一括展開/折りたたみバー ---
    const float btnWidth = 46.0f;
    const float spacing = ImGui::GetStyle().ItemSpacing.x;
    const float filterWidth = std::max(80.0f, ImGui::GetContentRegionAvail().x - (btnWidth * 2.0f + spacing * 2.0f));

    ImGui::SetNextItemWidth(filterWidth);
    ImGui::InputTextWithHint("##InspectorFilter", "コンポーネント検索...", inspectorFilter_, sizeof(inspectorFilter_));

    ImGui::SameLine();
    if (ImGui::Button("全開", ImVec2(btnWidth, 0))) { inspectorExpandCommand_ = 1; }
    ImGui::SameLine();
    if (ImGui::Button("全閉", ImVec2(btnWidth, 0))) { inspectorExpandCommand_ = -1; }

    ImGui::Separator();

    // スクロール可能なコンポーネント領域（上部バーを固定したままスクロール可能）
    ImGui::BeginChild("##InspectorScrollArea", ImVec2(0, 0), false);

    DrawEntityComponents(selectedEntity_);

    // コマンドは1フレーム適用したらリセット
    inspectorExpandCommand_ = 0;

    // インスペクターの空き領域へのアセット直接ドロップ受付
    ImVec2 remainSize = ImGui::GetContentRegionAvail();
    if (remainSize.y < 40.0f) remainSize.y = 40.0f;
    ImGui::InvisibleButton("##InspectorDropArea", ImVec2(-1.0f, remainSize.y));

    if (ImGui::BeginDragDropTarget())
    {
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("MODEL_HANDLE"))
        {
            IM_ASSERT(payload->DataSize == sizeof(Detail::ModelHandle));
            AssignModelToEntity(selectedEntity_, *(const Detail::ModelHandle*)payload->Data);
        }
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("SCRIPT_HANDLE"))
        {
            IM_ASSERT(payload->DataSize == sizeof(Detail::ScriptHandle));
            AssignScriptToEntity(selectedEntity_, *(const Detail::ScriptHandle*)payload->Data);
        }
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("TEXTURE_HANDLE"))
        {
            IM_ASSERT(payload->DataSize == sizeof(Detail::TextureHandle));
            AssignSpriteToEntity(selectedEntity_, *(const Detail::TextureHandle*)payload->Data);
        }
        ImGui::EndDragDropTarget();
    }

    ImGui::EndChild();
    ImGui::End();

#endif
}

/// @brief エンティティコンポーネントUIの描画
void Detail::ECSEditor::DrawEntityComponents(Entity entity)
{
    auto engine = Engine::GetInstance();

    // TreeNodeなどを使ってエンティティごとの階層を視覚的に分ける
    std::string nodeName = "Entity " + std::to_string(entity);
    if (ImGui::TreeNodeEx(nodeName.c_str(), ImGuiTreeNodeFlags_DefaultOpen))
    {

        // TagComponent
        DrawComponent<TagComponent>(entity, "タグ", [](TagComponent* tagComp)
            {
                char buffer[256];
                strncpy_s(buffer, tagComp->tag.c_str(), sizeof(buffer) - 1);
                buffer[sizeof(buffer) - 1] = '\0';

                ImGui::Text("タグ名");
                ImGui::SameLine(100.0f);
                ImGui::SetNextItemWidth(-1);
                if (ImGui::InputText("##Tag", buffer, sizeof(buffer)))
                {
                    tagComp->tag = buffer;
                }
            });

        // ScriptComponent
        DrawComponent<ScriptComponent>(entity, "スクリプト", [this, engine , entity](ScriptComponent* script)
            {
                // スクリプトの割り当てUI（Unityのスクリプトスロット風）
                ImGui::Text("スクリプト");
                ImGui::SameLine(100.0f);
                std::string scriptName = script->className.empty() ? "None (Script)" : script->className;
                ImGui::Button(scriptName.c_str(), ImVec2(-1, 0));

                if (ImGui::BeginDragDropTarget())
                {
                    if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("SCRIPT_HANDLE"))
                    {
                        IM_ASSERT(payload->DataSize == sizeof(Detail::ScriptHandle));
                        Detail::ScriptHandle droppedHandle = *(const Detail::ScriptHandle*)payload->Data;

                        if (engine)
                        {
                            if (auto scriptManager = engine->GetScriptSystem()->GetScriptManager())
                            {
                                // スクリプトのハンドル、ファイルパス、モジュール名、クラス名を更新
                                script->handle = droppedHandle;
                                script->filePath = scriptManager->GetFilePath(droppedHandle);
                                script->moduleName = scriptManager->GetModuleName(droppedHandle);
                                script->className = scriptManager->GetScriptClass(droppedHandle);
                            }
                        }
                    }
                    ImGui::EndDragDropTarget();
                }

                ImGui::Separator();

                // 変数の自動露出（UnityのPublic変数表示）
                DrawScriptPropertiesUI(engine, script->handle, script->scriptObject, script, ("ScriptProps_" + std::to_string(entity)).c_str());
            }, true, ComponentCategory::Core);


        // ColliderComponent
        DrawComponent<ColliderComponent>(entity, "コライダー", [](ColliderComponent* collider)
            {
                // ヘッダー行：件数表示＋追加ボタン
                ImGui::TextDisabled("登録数: %zu", collider->colliders.size());
                ImGui::SameLine();
                if (ImGui::SmallButton("+ コライダーを追加"))
                {
                    collider->AddCollider();
                }

                if (collider->colliders.empty())
                {
                    ImGui::TextDisabled("コライダーがありません");
                    return;
                }

                ImGui::Spacing();

                struct LayerEntry { const char* name; uint32_t bit; };
                constexpr LayerEntry kLayers[] = {
                    { "Default",      CollisionLayer::Default },
                    { "Player",       CollisionLayer::Player },
                    { "Enemy",        CollisionLayer::Enemy },
                    { "PlayerAttack", CollisionLayer::PlayerAttack },
                    { "EnemyAttack",  CollisionLayer::EnemyAttack },
                    { "Environment",  CollisionLayer::Environment },
                    { "Interactable", CollisionLayer::Interactable },
                };
                const char* shapeNames[] = { "Sphere", "AABB", "OBB", "Capsule", "Segment", "Ray", "Line" };

                int removeIndex = -1;
                // 1つだけのときはデフォルト展開、複数あるときは一覧性重視で折りたたむ
                const bool defaultOpenEntry = (collider->colliders.size() == 1);

                for (size_t i = 0; i < collider->colliders.size(); ++i)
                {
                    ColliderEntry& entry = collider->colliders[i];
                    ImGui::PushID(static_cast<int>(i));

                    int currentShapeIndex = 0;
                    std::visit([&](const auto& shape)
                        {
                            using T = std::decay_t<decltype(shape)>;
                            if constexpr (std::is_same_v<T, SphereShape>)       currentShapeIndex = 0;
                            else if constexpr (std::is_same_v<T, AABBShape>)    currentShapeIndex = 1;
                            else if constexpr (std::is_same_v<T, OBBShape>)     currentShapeIndex = 2;
                            else if constexpr (std::is_same_v<T, CapsuleShape>) currentShapeIndex = 3;
                            else if constexpr (std::is_same_v<T, SegmentShape>) currentShapeIndex = 4;
                            else if constexpr (std::is_same_v<T, RayShape>)     currentShapeIndex = 5;
                            else if constexpr (std::is_same_v<T, LineShape>)    currentShapeIndex = 6;
                        }, entry.localShape);

                    std::string subLabel = "#" + std::to_string(i) + " ";
                    subLabel += entry.name.empty() ? ("Collider_" + std::to_string(i)) : entry.name;
                    subLabel += "  [" + std::string(shapeNames[currentShapeIndex]) + "]";
                    if (entry.isTrigger) subLabel += " (Trigger)";
                    subLabel += "###ColliderSubItem";

                    bool changed = false;
                    bool prevEnabled = entry.isEnabled;

                    // ★ CollapsingHeader ではなく専用のサブ項目UIを使用
                    if (BeginSubItemSection(subLabel.c_str(), &entry.isEnabled, defaultOpenEntry))
                    {
                        if (prevEnabled != entry.isEnabled) changed = true;

                        ImGui::Spacing();

                        // 名前・削除ボタン
                        char nameBuf[128];
                        strncpy_s(nameBuf, entry.name.c_str(), sizeof(nameBuf) - 1);
                        nameBuf[sizeof(nameBuf) - 1] = '\0';

                        const float deleteBtnWidth = 60.0f;
                        const float spacing = ImGui::GetStyle().ItemSpacing.x;
                        ImGui::SetNextItemWidth(std::max(80.0f, ImGui::GetContentRegionAvail().x - deleteBtnWidth - spacing));
                        if (ImGui::InputText("##ColliderName", nameBuf, sizeof(nameBuf)))
                        {
                            entry.name = nameBuf;
                        }
                        ImGui::SameLine();
                        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.65f, 0.22f, 0.22f, 1.0f));
                        if (ImGui::Button("削除##Collider", ImVec2(deleteBtnWidth, 0)))
                        {
                            removeIndex = static_cast<int>(i);
                        }
                        ImGui::PopStyleColor();

                        // --- クイックプリセット ---
                        ImGui::TextDisabled("プリセット:");
                        ImGui::SameLine();
                        if (ImGui::SmallButton("Player##CP")) { entry.ApplyPreset(ColliderPreset::PlayerBody);   changed = true; }
                        ImGui::SameLine();
                        if (ImGui::SmallButton("PlayerAtk##CP")) { entry.ApplyPreset(ColliderPreset::PlayerAttack); changed = true; }
                        ImGui::SameLine();
                        if (ImGui::SmallButton("Enemy##CP")) { entry.ApplyPreset(ColliderPreset::EnemyBody);    changed = true; }
                        ImGui::SameLine();
                        if (ImGui::SmallButton("EnemyAtk##CP")) { entry.ApplyPreset(ColliderPreset::EnemyAttack);  changed = true; }
                        ImGui::SameLine();
                        if (ImGui::SmallButton("Env##CP")) { entry.ApplyPreset(ColliderPreset::Environment);  changed = true; }

                        // トリガー・オフセット
                        changed |= ImGui::Checkbox("トリガー (Is Trigger)##Collider", &entry.isTrigger);
                        changed |= ImGui::DragFloat3("オフセット##Collider", &entry.offset.x, 0.05f);

                        // 自身のレイヤー
                        std::string currentLayerName = "Custom";
                        for (const auto& layerEntry : kLayers)
                        {
                            if (entry.layer == layerEntry.bit)
                            {
                                currentLayerName = layerEntry.name;
                                break;
                            }
                        }
                        if (ImGui::BeginCombo("レイヤー##Collider", currentLayerName.c_str()))
                        {
                            for (const auto& layerEntry : kLayers)
                            {
                                bool isSelected = (entry.layer == layerEntry.bit);
                                if (ImGui::Selectable(layerEntry.name, isSelected))
                                {
                                    entry.layer = layerEntry.bit;
                                    changed = true;
                                }
                                if (isSelected) ImGui::SetItemDefaultFocus();
                            }
                            ImGui::EndCombo();
                        }

                        // 衝突対象マスク
                        if (ImGui::TreeNode("衝突マスク (Mask)##Collider"))
                        {
                            if (ImGui::SmallButton("全て選択##Collider")) { entry.mask = CollisionLayer::All;  changed = true; }
                            ImGui::SameLine();
                            if (ImGui::SmallButton("全て解除##Collider")) { entry.mask = CollisionLayer::None; changed = true; }

                            for (int l = 0; l < IM_ARRAYSIZE(kLayers); ++l)
                            {
                                bool hit = (entry.mask & kLayers[l].bit) != 0;
                                if (ImGui::Checkbox(kLayers[l].name, &hit))
                                {
                                    if (hit) entry.mask |= kLayers[l].bit;
                                    else     entry.mask &= ~kLayers[l].bit;
                                    changed = true;
                                }
                                if (l % 2 == 0 && l + 1 < IM_ARRAYSIZE(kLayers))
                                {
                                    ImGui::SameLine(180.0f);
                                }
                            }
                            ImGui::TreePop();
                        }

                        // 形状タイプ
                        if (ImGui::Combo("形状##Collider", &currentShapeIndex, shapeNames, IM_ARRAYSIZE(shapeNames)))
                        {
                            switch (currentShapeIndex)
                            {
                            case 0: entry.localShape = SphereShape{};  break;
                            case 1: entry.localShape = AABBShape{};    break;
                            case 2: entry.localShape = OBBShape{};     break;
                            case 3: entry.localShape = CapsuleShape{}; break;
                            case 4: entry.localShape = SegmentShape{}; break;
                            case 5: entry.localShape = RayShape{};     break;
                            case 6: entry.localShape = LineShape{};    break;
                            }
                            changed = true;
                        }

                        // 形状パラメータ
                        std::visit([&](auto& shape)
                            {
                                using T = std::decay_t<decltype(shape)>;
                                if constexpr (std::is_same_v<T, SphereShape>)
                                {
                                    changed |= ImGui::DragFloat3("Center##Collider", &shape.center.x, 0.05f);
                                    changed |= ImGui::DragFloat("Radius##Collider", &shape.radius, 0.05f, 0.01f, 1000.0f);
                                }
                                else if constexpr (std::is_same_v<T, AABBShape> || std::is_same_v<T, OBBShape>)
                                {
                                    changed |= ImGui::DragFloat3("Center##Collider", &shape.center.x, 0.05f);
                                    changed |= ImGui::DragFloat3("Half Size##Collider", &shape.radius.x, 0.05f, 0.01f, 1000.0f);
                                }
                                else if constexpr (std::is_same_v<T, CapsuleShape>)
                                {
                                    changed |= ImGui::DragFloat3("Start##Collider", &shape.start.x, 0.05f);
                                    changed |= ImGui::DragFloat3("Diff##Collider", &shape.diff.x, 0.05f);
                                    changed |= ImGui::DragFloat("Radius##Collider", &shape.radius, 0.05f, 0.01f, 1000.0f);
                                }
                                else if constexpr (std::is_same_v<T, SegmentShape> || std::is_same_v<T, RayShape> || std::is_same_v<T, LineShape>)
                                {
                                    changed |= ImGui::DragFloat3("Start##Collider", &shape.start.x, 0.05f);
                                    changed |= ImGui::DragFloat3("Diff##Collider", &shape.diff.x, 0.05f);
                                }
                            }, entry.localShape);

                        ImGui::Spacing();
                        ImGui::TreePop();
                    }
                    else if (prevEnabled != entry.isEnabled)
                    {
                        changed = true;
                    }

                    if (changed)
                    {
                        entry.worldShape = entry.localShape;
                    }

                    ImGui::PopID();
                }

                if (removeIndex >= 0)
                {
                    collider->RemoveCollider(static_cast<size_t>(removeIndex));
                }
            }, true, ComponentCategory::Physics);


        // BlendComponent
        DrawComponent<BlendComponent>(entity, "ブレンド", [this, engine](BlendComponent* blend)
            {
                ImGui::SliderFloat("Opacity", &blend->opacity, 0.0f, 1.0f);

                const char* blendModes[] = { "None", "Normal", "Add", "Subtract", "Multiply", "Screen" };
                int currentMode = static_cast<int>(blend->blendMode);
                if (ImGui::Combo("Blend Mode", &currentMode, blendModes, IM_ARRAYSIZE(blendModes)))
                {
                    blend->blendMode = static_cast<BlendMode>(currentMode);
                }
            }, true, ComponentCategory::Rendering);

        // RenderPassComponent
        DrawComponent<RenderPassComponent>(entity, "描画パス", [this, engine](RenderPassComponent* renderPass)
            {
                ImGui::Checkbox("描画##描画パス", &renderPass->isEnabled);
                ImGui::DragInt("描画順##描画パス", &renderPass->priority, 1);
            }, true, ComponentCategory::Rendering);

        // RenderComponent
        DrawComponent<RenderComponent>(entity, "描画", [this, engine](RenderComponent* render)
            {
                ImGui::Checkbox("描画##描画", &render->isEnabled);
                ImGui::DragInt("描画パス##描画", &render->passPriority, 1);
                ImGui::DragInt("描画順##描画", &render->priority, 1);
            }, true, ComponentCategory::Rendering);

        // SpriteComponent
        bool shouldDetachSprite = false;
        DrawComponent<SpriteComponent>(entity, "スプライト", [this, engine, entity, &shouldDetachSprite](SpriteComponent* sprite)
            {
                ImGui::Checkbox("描画##スプライト", &sprite->isEnabled);
                ImGui::DragInt("描画パス##スプライト", &sprite->passPriority, 1);
                ImGui::DragInt("描画順##スプライト", &sprite->priority, 1);

                ImGui::DragFloat2("サイズ##スプライト", &sprite->size.x, 1.0f, 0.0f, 10000.0f);

                // 元テクスチャサイズに戻すボタン
                if (ImGui::SmallButton("元サイズに戻す##スプライト"))
                {
                    if (auto texComp = registry_->GetComponent<TextureComponent>(entity))
                    {
                        if (auto textureStore = engine ? engine->GetRenderContext()->GetTextureStore() : nullptr)
                        {
                            size_t w = textureStore->GetTextureWidth(texComp->handle);
                            size_t h = textureStore->GetTextureHeight(texComp->handle);
                            if (w > 0 && h > 0)
                            {
                                sprite->size = Vector2(static_cast<float>(w), static_cast<float>(h));
                            }
                        }
                    }
                }

                ImGui::DragFloat2("アンカー##スプライト", &sprite->anchor.x, 0.01f, 0.0f, 1.0f);
                ImGui::Checkbox("左右反転 (FlipX)##スプライト", &sprite->flipX);
                ImGui::SameLine();
                ImGui::Checkbox("上下反転 (FlipY)##スプライト", &sprite->flipY);


                const bool has3D = registry_->HasComponent<Transform3DComponent>(entity);
                const bool has2D = registry_->HasComponent<Transform2DComponent>(entity);

                if (has3D)
                {
                    ImGui::SameLine();
                    if (ImGui::SmallButton("中央に揃える##スプライト"))
                    {
                        sprite->anchor = Vector2(0.5f, 0.5f);
                    }
                }

                if (has3D && has2D)
                {
                    ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.3f, 1.0f), "※3Dと2Dの両方が付いているため3D座標を優先します");
                }

                if (!has3D)
                {
                    if (ImGui::Button("3Dに切替 (ワールド位置追従)", ImVec2(-1, 0)))
                    {
                        if (has2D) registry_->RemoveComponent<Transform2DComponent>(entity);
                        registry_->AddComponent(entity, Transform3DComponent{});
                        sprite->anchor = Vector2(0.5f, 0.5f); // レティクル向け初期値
                    }
                }
                else
                {
                    if (ImGui::Button("2Dに切替 (画面固定)", ImVec2(-1, 0)))
                    {
                        registry_->RemoveComponent<Transform3DComponent>(entity);
                        if (!has2D) registry_->AddComponent(entity, Transform2DComponent{});
                    }
                }


                ImGui::Separator();

                // スプライト関連コンポーネントの一括削除ボタン
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.7f, 0.2f, 0.2f, 1.0f));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.85f, 0.25f, 0.25f, 1.0f));
                ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.6f, 0.15f, 0.15f, 1.0f));
                if (ImGui::Button("スプライト関連を一括削除", ImVec2(-1, 0)))
                {
                    shouldDetachSprite = true;
                }
                ImGui::PopStyleColor(3);
            }, false, ComponentCategory::Rendering);

        if (shouldDetachSprite)
        {
            DetachSpriteFromEntity(entity);
        }

        // PrefabRenderComponent
        DrawComponent<PrefabRenderComponent>(entity, "プレハブ (雛形)", [this, engine, entity](PrefabRenderComponent* prefab)
            {
                ImGui::TextColored(ImVec4(0.45f, 0.85f, 1.0f, 1.0f), "プレハブ雛形（実行時は直接動作しません）");
                ImGui::DragInt("描画パス##プレハブ", &prefab->passPriority, 1);
                ImGui::DragInt("描画順##プレハブ", &prefab->priority, 1);

                if (ImGui::Button("シーンにインスタンス化", ImVec2(-1, 0)))
                {
                    if (engine)
                    {
                        selectedEntity_ = engine->InstantiatePrefab(entity);
                    }
                }
            }, true, ComponentCategory::Rendering);

        // PrefabRenderInstanceComponent（誤削除を防ぐため canRemove = false）
        DrawComponent<PrefabRenderInstanceComponent>(entity, "プレハブインスタンス", [this](PrefabRenderInstanceComponent* instance)
            {
                std::string sourceLabel = (instance->sourcePrefab != kNullEntity)
                    ? GetEntityDisplayName(instance->sourcePrefab)
                    : "なし (None)";

                ImGui::Text("参照元プレハブ: %s", sourceLabel.c_str());

                if (instance->sourcePrefab != kNullEntity)
                {
                    if (ImGui::Button("参照元プレハブを選択", ImVec2(-1, 0)))
                    {
                        selectedEntity_ = instance->sourcePrefab;
                    }
                }
            }, false, ComponentCategory::Rendering);

        // InstanceCountComponent
        DrawComponent<InstanceCountComponent>(entity, "インスタンス数", [entity, engine](InstanceCountComponent* instanceCount)
            {
                auto prefabSystem = engine ? engine->GetPrefabRenderSystem() : nullptr;
                if (!prefabSystem)
                {
                    ImGui::Text("現在のインスタンス数 : %u", instanceCount->count);
                    ImGui::Text("最大インスタンス数 : %u", instanceCount->maxCount);
                    return;
                }

                const uint32_t activeCount = std::max(instanceCount->count, prefabSystem->GetActiveInstanceCount(entity));
                const uint32_t minAllowed = std::max<uint32_t>(1, activeCount);
                const uint32_t currentMax = prefabSystem->GetMaxInstanceCount(entity);

                ImGui::Text("現在のインスタンス数 : %u / %u", activeCount, currentMax);

                static Entity lastEntity = kNullEntity;
                static uint32_t lastObservedMax = 0;
                static int pendingMaxCount = 1;
                static std::string resizeErrorMsg;

                // 最大インスタンス数の変更があった場合は pendingMaxCount を更新
                if (lastEntity != entity || lastObservedMax != currentMax)
                {
                    lastEntity = entity;
                    lastObservedMax = currentMax;
                    pendingMaxCount = static_cast<int>(std::max<uint32_t>(1, currentMax));
                    resizeErrorMsg.clear();
                }

                // 最大インスタンス数の変更は実行中にはできない
                if (!engine->IsPlaying())
                {
                    ImGui::SetNextItemWidth(140.0f);
                    ImGui::InputInt("最大インスタンス数##PrefabMax", &pendingMaxCount, 1, 10);

                    const bool isUnderMin = (pendingMaxCount <= 0) || (static_cast<uint32_t>(pendingMaxCount) < minAllowed);
                    const bool isUnchanged = (!isUnderMin && static_cast<uint32_t>(pendingMaxCount) == currentMax);

                    ImGui::BeginDisabled(isUnderMin || isUnchanged);
                    const bool applyClicked = ImGui::Button("適用##PrefabMaxApply");
                    ImGui::EndDisabled();

                    // エラー表示
                    if (isUnderMin)
                    {
                        ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.3f, 1.0f),
                            "※配置済み数（最低 %u）未満には変更できません", minAllowed);
                    }

                    // 適用処理
                    if (applyClicked)
                    {
                        if (prefabSystem->ResizeMaxInstanceCount(entity, static_cast<uint32_t>(pendingMaxCount)))
                        {
                            lastObservedMax = prefabSystem->GetMaxInstanceCount(entity);
                            pendingMaxCount = static_cast<int>(lastObservedMax);
                            resizeErrorMsg.clear();
                        }
                        else
                        {
                            resizeErrorMsg = "変更失敗: バッファのリサイズに失敗しました。";
                        }
                    }

                    // エラー表示
                    if (!resizeErrorMsg.empty())
                    {
                        ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.35f, 1.0f), "%s", resizeErrorMsg.c_str());
                    }
                }
                else
                {
                    ImGui::Text("インスタンス数の変更は実行中にはできません。");
                }

                
            }, false, ComponentCategory::Rendering);

        // PostEffectComponent
        DrawComponent<PostEffectComponent>(entity, "ポストエフェクト", [this, engine](PostEffectComponent* postEffect)
            {
                ImGui::Checkbox("描画##ポストエフェクト", &postEffect->isEnabled);
                ImGui::DragInt("描画パス##ポストエフェクト", &postEffect->passPriority, 1);
                ImGui::DragInt("描画順##ポストエフェクト", &postEffect->priority, 1);
            }, true, ComponentCategory::Rendering);

        // SkyboxComponent
        DrawComponent<SkyboxComponent>(entity, "スカイボックス", [this, engine](SkyboxComponent* skybox)
            {
                ImGui::Checkbox("描画##スカイボックス", &skybox->isEnabled);
            }, true, ComponentCategory::Rendering);

        // Transform3DComponent
        DrawComponent<Transform3DComponent>(entity, "3Dトランスフォーム", [this, engine](Transform3DComponent* transform)
            {
                ImGui::DragFloat3("位置##トランスフォーム3D", &transform->position.x, 0.01f);
                ImGui::DragFloat3("回転##トランスフォーム3D", &transform->rotation.x, 0.01f);
                ImGui::DragFloat3("大きさ##トランスフォーム3D", &transform->scale.x, 0.1f);
            }, true, ComponentCategory::Transform);

        // Transform2DComponent
        DrawComponent<Transform2DComponent>(entity, "2Dトランスフォーム", [this, engine](Transform2DComponent* transform)
            {
                ImGui::DragFloat2("位置##トランスフォーム2D", &transform->position.x, 0.01f);
                ImGui::DragFloat("回転##トランスフォーム2D", &transform->rotation, 0.01f);
                ImGui::DragFloat2("大きさ##トランスフォーム2D", &transform->scale.x, 0.1f);
            }, true, ComponentCategory::Transform);

        // CameraComponent
        DrawComponent<CameraComponent>(entity, "カメラ", [this, engine](CameraComponent* camera)
            {
                // 投影モードの選択
                const char* projectionModes[] = { "平行投影（2D）", "透視投影（3D）" };
                int currentMode = static_cast<int>(camera->projectionMode);
                if (ImGui::Combo("投影モード", &currentMode, projectionModes, IM_ARRAYSIZE(projectionModes)))
                {
                    camera->projectionMode = static_cast<ProjectionMode>(currentMode);
                }
                // 投影パラメータの表示
                if (camera->projectionMode == ProjectionMode::Perspective)
                {
                    ImGui::DragFloat("垂直視野角 (fovY)", &camera->fovY, 0.01f);
                    ImGui::DragFloat("アスペクト比", &camera->aspectRatio, 0.01f);
                    ImGui::DragFloat("近平面距離", &camera->nearPlane, 0.01f);
                    ImGui::DragFloat("遠平面距離", &camera->farPlane, 0.01f);
                }
                else if (camera->projectionMode == ProjectionMode::Orthographic)
                {
                    ImGui::DragFloat("平行投影サイズ", &camera->orthographicSize, 0.01f);
                    ImGui::DragFloat("遠平面距離", &camera->farPlane, 0.01f);
                }
            }, true, ComponentCategory::Rendering);

        // PivotPointComponent
        DrawComponent<PivotPointComponent>(entity, "ピボットポイント", [this, engine](PivotPointComponent* pivot)
            {
                ImGui::DragFloat3("ピボット位置", &pivot->pivotPoint.x, 0.01f);
                ImGui::DragFloat("長さ", &pivot->length, 0.01f);
                ImGui::DragFloat("回転角度 Theta", &pivot->theta, 0.01f);
                ImGui::DragFloat("回転角度 Phi", &pivot->phi, 0.01f);

                // 球面座標からデカルト座標への変換結果を表示
                Vector3 cartesian = pivot->GetSphericalCoordinates();
                ImGui::Text("デカルト座標: (%.2f, %.2f, %.2f)", cartesian.x, cartesian.y, cartesian.z);
            }, true, ComponentCategory::Transform);

        // MaterialComponent
        DrawComponent<MaterialComponent>(entity, "マテリアル", [this, engine](MaterialComponent* material)
            {
                ImGui::ColorEdit4("色##マテリアル", &material->color.x);
            }, true, ComponentCategory::Rendering);

        // AnimationComponent
        DrawComponent<AnimationComponent>(entity, "アニメーション", [this, engine](AnimationComponent* animation)
            {
                ImGui::Text("ハンドル : Index(%u), Gen(%u)", animation->handle.index, animation->handle.generation);

                // アニメーションストアを取得
                auto animationStore = engine->GetRenderContext()->GetAnimationStore();
                if (!animationStore)
                {
                    ImGui::Text("アニメーションストアが見つかりません");
                    return;
                }

                // アニメーションデータを取得
                auto animationData = animationStore->GetAnimationData(animation->handle);
                if (!animationStore->GetAnimationData(animation->handle))
                {
                    ImGui::Text("アニメーションデータが見つかりません");
                    return;
                }

                ImGui::DragFloat("再生時間", &animation->currentTime, 0.01f, 0.0f, animationData->duration);
                ImGui::DragFloat("再生速度", &animation->playbackSpeed, 0.01f);

                // 再生・停止ボタンの実装
                if (ImGui::Button("再生", ImVec2(80, 0)))
                {

                }

                ImGui::SameLine();

                if (ImGui::Button("停止", ImVec2(80, 0)))
                {

                }
            }, true, ComponentCategory::Rendering);

        // TextureComponent
        DrawComponent<TextureComponent>(entity, "テクスチャ", [this, engine](TextureComponent* texture)
            {
                // 現在設定されているテクスチャのハンドル番号を表示
                ImGui::Text("ハンドル : Index(%u), Gen(%u)", texture->handle.index, texture->handle.generation);

                // ドロップを受け付けるための専用エリアを作成
                ImGui::Button("テクスチャをドロップ", ImVec2(-1, 30));

                if (ImGui::BeginDragDropTarget())
                {
                    // ペイロード名 "TEXTURE_HANDLE" を受け取る
                    if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("TEXTURE_HANDLE"))
                    {
                        IM_ASSERT(payload->DataSize == sizeof(Detail::TextureHandle));
                        Detail::TextureHandle droppedHandle = *(const Detail::TextureHandle*)payload->Data;

                        if (engine)
                        {
                            if (auto textureStore = engine->GetRenderContext()->GetTextureStore())
                            {
                                // テクスチャ2Dのみ変更する
                                if (textureStore->GetType(droppedHandle) == TextureType::Texture2D)
                                    texture->handle = droppedHandle;
                            }

                        }
                    }
                    ImGui::EndDragDropTarget();
                }
            }, true, ComponentCategory::Rendering);

        // CubemapComponent
        DrawComponent<CubemapComponent>(entity, "キューブマップ", [this, engine](CubemapComponent* cubemap)
            {
                // 現在設定されているキューブマップのハンドル番号を表示
                ImGui::Text("ハンドル : Index(%u), Gen(%u)", cubemap->handle.index, cubemap->handle.generation);

                // ドロップを受け付けるための専用エリアを作成
                ImGui::Button("キューブマップをドロップ", ImVec2(-1, 30));

                if (ImGui::BeginDragDropTarget())
                {
                    // ペイロード名 "TEXTURE_HANDLE" を受け取る
                    if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("TEXTURE_HANDLE"))
                    {
                        IM_ASSERT(payload->DataSize == sizeof(Detail::TextureHandle));
                        Detail::TextureHandle droppedHandle = *(const Detail::TextureHandle*)payload->Data;

                        if (engine)
                        {
                            if (auto textureStore = engine->GetRenderContext()->GetTextureStore())
                            {
                                // キューブマップのみ変更する
                                if (textureStore->GetType(droppedHandle) == TextureType::Cubemap)
                                    cubemap->handle = droppedHandle;
                            }

                        }
                    }
                    ImGui::EndDragDropTarget();
                }
            }, true, ComponentCategory::Rendering);

        // ModelComponent
        bool shouldDetachModel = false;
        DrawComponent<ModelComponent>(entity, "モデル", [this, engine, entity, &shouldDetachModel](ModelComponent* model)
            {
                ImGui::Text("ハンドル : Index(%u), Gen(%u)", model->handle.index, model->handle.generation);

                // ドロップを受け付けるための専用エリアを作成
                ImGui::Button("モデルをドロップ", ImVec2(-1, 30));

                if (ImGui::BeginDragDropTarget())
                {
                    // ペイロード名 "MODEL_HANDLE" を受け取る
                    if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("MODEL_HANDLE"))
                    {
                        IM_ASSERT(payload->DataSize == sizeof(Detail::ModelHandle));
                        Detail::ModelHandle droppedHandle = *(const Detail::ModelHandle*)payload->Data;
                        AssignModelToEntity(entity, droppedHandle);
                    }
                    ImGui::EndDragDropTarget();
                }

                // モデル関連コンポーネントの一括削除ボタン
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.7f, 0.2f, 0.2f, 1.0f));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.85f, 0.25f, 0.25f, 1.0f));
                ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.6f, 0.15f, 0.15f, 1.0f));
                if (ImGui::Button("モデル関連を一括削除", ImVec2(-1, 0)))
                {
                    shouldDetachModel = true;
                }
                ImGui::PopStyleColor(3);
            }, false, ComponentCategory::Rendering);

        if (shouldDetachModel)
        {
            DetachModelFromEntity(entity);
        }

        // UVTransformComponent
        DrawComponent<UVTransformComponent>(entity, "UVトランスフォーム", [this, engine](UVTransformComponent* uvTransform)
            {
                ImGui::DragFloat2("オフセット##UV", &uvTransform->offset.x, 0.1f);
                ImGui::DragFloat("回転##UV", &uvTransform->radian, 0.01f);
                ImGui::DragFloat2("大きさ##UV", &uvTransform->scale.x, 0.1f);
            }, true, ComponentCategory::Rendering);

        // DirectionalLightComponent
        DrawComponent<DirectionalLightComponent>(entity, "平行光源", [this, engine](DirectionalLightComponent* directionalLight)
            {
                ImGui::Checkbox("有効##平行光源", &directionalLight->isEnabled);
                if (ImGui::DragFloat3("方向##平行光源", &directionalLight->direction.x, 0.1f))
                {
                    // 入力された方向ベクトルを正規化する
                    directionalLight->direction = directionalLight->direction.Normalize();
                }
                ImGui::ColorEdit3("色##平行光源", &directionalLight->color.x);
                ImGui::DragFloat("強さ##平行光源", &directionalLight->intensity, 0.1f);
            }, true, ComponentCategory::Rendering);

        // PointLightComponent
        DrawComponent<PointLightComponent>(entity, "ポイントライト", [this, engine](PointLightComponent* pointLight)
            {
                ImGui::Checkbox("有効##ポイントライト", &pointLight->isEnabled);
                ImGui::DragFloat3("位置##ポイントライト", &pointLight->position.x, 0.01f);
                ImGui::ColorEdit3("色##ポイントライト", &pointLight->color.x);
                ImGui::DragFloat("強さ##ポイントライト", &pointLight->intensity, 0.1f);
                ImGui::DragFloat("半径##ポイントライト", &pointLight->radius, 0.1f);
                ImGui::DragFloat("減衰##ポイントライト", &pointLight->decay, 0.1f);
            }, true, ComponentCategory::Rendering);

        // SpotLightComponent
        DrawComponent<SpotLightComponent>(entity, "スポットライト", [this, engine](SpotLightComponent* spotLight)
            {
                ImGui::Checkbox("有効##スポットライト", &spotLight->isEnabled);
                ImGui::DragFloat3("位置##スポットライト", &spotLight->position.x, 0.01f);
                if (ImGui::DragFloat3("方向##スポットライト", &spotLight->direction.x, 0.1f))
                {
                    // 入力された方向ベクトルを正規化する
                    spotLight->direction = spotLight->direction.Normalize();
                }
                ImGui::ColorEdit3("色##スポットライト", &spotLight->color.x);
                ImGui::DragFloat("強さ##スポットライト", &spotLight->intensity, 0.1f);
                ImGui::DragFloat("半径##スポットライト", &spotLight->distance, 0.1f);
                ImGui::DragFloat("減衰##スポットライト", &spotLight->decay, 0.1f);
                ImGui::DragFloat("角度##スポットライト", &spotLight->cosAngle, 0.01f);
                ImGui::DragFloat("減衰開始角度##スポットライト", &spotLight->cosFalloffStart, 0.01f);
            }, true, ComponentCategory::Rendering);

        // AudioComponent
        DrawComponent<AudioComponent>(entity, "オーディオ", [this, engine, entity](AudioComponent* audio)
            {
                // 現在設定されているオーディオのハンドル番号を表示
                ImGui::Text("ハンドル : Index(%u), Gen(%u)", audio->audioHandle.index, audio->audioHandle.generation);

                // ドロップを受け付けるための専用エリアを作成
                ImGui::Button("オーディオをドロップ", ImVec2(-1, 30));
                if (ImGui::BeginDragDropTarget())
                {
                    // ペイロード名 "AUDIO_HANDLE" を受け取る
                    if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("AUDIO_HANDLE"))
                    {
                        IM_ASSERT(payload->DataSize == sizeof(Detail::AudioHandle));
                        Detail::AudioHandle droppedHandle = *(const Detail::AudioHandle*)payload->Data;
                        audio->audioHandle = droppedHandle;

                        // エンジンからAudioSystemを取得してファイルパスを更新
                        audio->filePath = engine->GetAudioSystem()->GetFilePath(droppedHandle);
                    }
                    ImGui::EndDragDropTarget();
                }

                // パラメータ設定
                ImGui::DragFloat("音量##オーディオ", &audio->volume, 0.01f, 0.0f, 1.0f);
                ImGui::DragFloat("ピッチ##オーディオ", &audio->pitch, 0.01f, 0.1f, 4.0f); // ピッチの範囲目安
                ImGui::Checkbox("ループ##オーディオ", &audio->isLoop);

                // 重複再生の許可設定（SE用）
                ImGui::Checkbox("重複再生を許可 (SE用)##オーディオ", &audio->allowOverlap);

                ImGui::Separator();

                // 再生・停止ボタンの実装
                if (ImGui::Button("再生", ImVec2(80, 0)))
                {
                    if (engine)
                    {
                        // エンジンからAudioSystemを取得して再生
                        if (auto audioSystem = engine->GetAudioSystem())
                        {
                            audioSystem->PlayAudio(entity);
                        }
                    }
                }

                ImGui::SameLine();

                if (ImGui::Button("停止", ImVec2(80, 0)))
                {
                    if (engine)
                    {
                        // エンジンからAudioSystemを取得して停止
                        if (auto audioSystem = engine->GetAudioSystem())
                        {
                            audioSystem->StopAudio(entity);
                        }
                    }
                }
            }, true, ComponentCategory::Audio);

        // InputComponent
        DrawComponent<InputComponent>(entity, "入力", [this, engine](InputComponent* input)
            {
                // デバイスの切り替え
                const char* deviceNames[] = { "キーボード＆マウス", "ゲームパッド" };
                int currentDevice = static_cast<int>(input->deviceType);
                if (ImGui::Combo("入力デバイス##入力", &currentDevice, deviceNames, IM_ARRAYSIZE(deviceNames)))
                {
                    input->deviceType = static_cast<InputDeviceType>(currentDevice);
                }

                ImGui::Separator();

                // 選択されたデバイスに応じた割り当て設定
                if (input->deviceType == InputDeviceType::KeyboardMouse)
                {
                    ImGui::Text("【キーボード割り当て】");

                    // キー割り当てUIを描画・処理するためのラムダ式
                    auto DrawKeyBindUI = [&](const char* label, uint32_t& key, int id)
                        {
                            ImGui::PushID(id);

                            ImGui::Text("%s: 0x%02X", label, key);
                            ImGui::SameLine(150.0f); // ボタンの位置を右に揃える

                            // 変更ボタンを押したらポップアップを開く
                            if (ImGui::Button("キーを変更"))
                            {
                                ImGui::OpenPopup("BindPopup");
                            }

                            // ポップアップ内の処理（キー入力待機）
                            if (ImGui::BeginPopupModal("BindPopup", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
                            {
                                ImGui::Text("割り当てたいキーを押してください...");
                                ImGui::TextDisabled("※キャンセルする場合は ESCキー");
                                ImGui::Separator();

                                if (ImGui::Button("キャンセル"))
                                {
                                    ImGui::CloseCurrentPopup();
                                }

                                if (engine && engine->GetInput())
                                {
                                    // ESCキー (DIK_ESCAPE = 0x01) が押されたらキャンセル
                                    if (engine->GetInput()->GetKeyTrigger(0x01))
                                    {
                                        ImGui::CloseCurrentPopup();
                                    }
                                    else
                                    {
                                        // 0x02 〜 0xFF の全キーをループして押されたか判定
                                        for (BYTE i = 0x02; i < 0xFF; ++i)
                                        {
                                            if (engine->GetInput()->GetKeyTrigger(i))
                                            {
                                                key = i; // 新しいキーコードを割り当て
                                                ImGui::CloseCurrentPopup(); // ポップアップを閉じる
                                                break;
                                            }
                                        }
                                    }
                                }
                                ImGui::EndPopup();
                            }
                            ImGui::PopID();
                        };

                    DrawKeyBindUI("前移動キー", input->moveUpKey, 0);
                    DrawKeyBindUI("後移動キー", input->moveDownKey, 1);
                    DrawKeyBindUI("左移動キー", input->moveLeftKey, 2);
                    DrawKeyBindUI("右移動キー", input->moveRightKey, 3);
                    DrawKeyBindUI("アクション", input->actionKey, 4);
                }
                else if (input->deviceType == InputDeviceType::Gamepad)
                {
                    ImGui::Text("【ゲームパッド割り当て】");
                    ImGui::DragInt("コントローラー番号##入力", &input->gamepadNumber, 1, 0, 3);

                    // XINPUTボタンをコンボボックスで選択しやすくする
                    const char* buttonNames[] = { "Aボタン", "Bボタン", "Xボタン", "Yボタン", "START", "BACK" };
                    uint32_t buttonFlags[] = { 0x1000, 0x2000, 0x4000, 0x8000, 0x0010, 0x0020 }; // XINPUT_GAMEPAD_* の値

                    int currentButtonIndex = 0;
                    for (int i = 0; i < IM_ARRAYSIZE(buttonFlags); ++i)
                    {
                        if (input->actionButton == buttonFlags[i])
                        {
                            currentButtonIndex = i;
                            break;
                        }
                    }

                    if (ImGui::Combo("アクションボタン##入力", &currentButtonIndex, buttonNames, IM_ARRAYSIZE(buttonNames)))
                    {
                        input->actionButton = buttonFlags[currentButtonIndex];
                    }
                }

                ImGui::Separator();

                // 実際の入力状態の可視化（デバッグ・疑似操作用）
                ImGui::Text("【現在の入力状態（デバッグ用）】");
                ImGui::DragFloat2("移動入力##入力", &input->moveInput.x, 0.01f);
                ImGui::DragFloat2("視点入力##入力", &input->cameraInput.x, 0.01f);
                ImGui::Checkbox("アクション押下##入力", &input->isActionPressed);
                ImGui::Checkbox("アクショントリガー##入力", &input->isActionTriggered);
            }, true, ComponentCategory::Input);

        // WorldTimeComponent
        DrawComponent<WorldTimeComponent>(entity, "ワールドタイム", [this, engine](WorldTimeComponent* worldTime)
            {
                ImGui::DragFloat("一日の長さ（秒）", &worldTime->dayLengthSeconds, 1.0f, 1.0f, 86400.0f);
                ImGui::DragFloat("時間スケール", &worldTime->timeScale, 0.01f, 0.0f, 10.0f);
                ImGui::Checkbox("一時停止", &worldTime->isPaused);
            }, true, ComponentCategory::Effect);

        // ShakeComponent
        DrawComponent<ShakeComponent>(entity, "シェイク", [this, engine](ShakeComponent* shake)
            {
                // クイックプリセット
                ImGui::Text("プリセット:");
                if (ImGui::SmallButton("減衰(ヒット)"))
                {
                    shake->waveType = ShakeWaveType::SmoothNoise;
                    shake->frequency = 25.0f;
                    shake->fadeInRatio = 0.0f;
                    shake->fadeOutRatio = 1.0f;
                    shake->curvePower = 2.0f;
                }
                ImGui::SameLine();
                if (ImGui::SmallButton("増加(チャージ)"))
                {
                    shake->waveType = ShakeWaveType::SmoothNoise;
                    shake->frequency = 18.0f;
                    shake->fadeInRatio = 1.0f;
                    shake->fadeOutRatio = 0.0f;
                    shake->curvePower = 2.0f;
                }
                ImGui::SameLine();
                if (ImGui::SmallButton("山型(地震)"))
                {
                    shake->waveType = ShakeWaveType::SmoothNoise;
                    shake->frequency = 12.0f;
                    shake->fadeInRatio = 0.3f;
                    shake->fadeOutRatio = 0.5f;
                    shake->curvePower = 1.5f;
                }

                ImGui::Separator();

                ImGui::DragFloat("強さ##シェイク", &shake->intensity, 0.01f, 0.0f, 100.0f);
                ImGui::DragFloat("持続時間##シェイク", &shake->duration, 0.01f, 0.0f, 100.0f);

                const char* waveTypes[] = { "滑らかノイズ (SmoothNoise)", "ランダム (Random)", "サイン波 (Sine)" };
                int currentWave = static_cast<int>(shake->waveType);
                if (ImGui::Combo("波形タイプ##シェイク", &currentWave, waveTypes, IM_ARRAYSIZE(waveTypes)))
                {
                    shake->waveType = static_cast<ShakeWaveType>(currentWave);
                }

                if (shake->waveType != ShakeWaveType::Random)
                {
                    ImGui::DragFloat("振動数 (Hz)##シェイク", &shake->frequency, 0.5f, 0.1f, 120.0f);
                }

                ImGui::SliderFloat("フェードイン割合##シェイク", &shake->fadeInRatio, 0.0f, 1.0f);
                ImGui::SliderFloat("フェードアウト割合##シェイク", &shake->fadeOutRatio, 0.0f, 1.0f);
                ImGui::DragFloat("カーブの強さ##シェイク", &shake->curvePower, 0.05f, 0.1f, 5.0f);
                ImGui::DragFloat3("軸ごとの倍率##シェイク", &shake->axisScale.x, 0.05f, 0.0f, 10.0f);

                // 強さの変化カーブを可視化
                constexpr int kSampleCount = 48;
                float samples[kSampleCount];
                for (int i = 0; i < kSampleCount; ++i)
                {
                    float t = static_cast<float>(i) / static_cast<float>(kSampleCount - 1);
                    samples[i] = shake->EvaluateEnvelope(t);
                }
                ImGui::PlotLines("強さカーブ##シェイク", samples, kSampleCount, 0, nullptr, 0.0f, 1.05f, ImVec2(-1, 50.0f));

                // シェイク開始 / 停止ボタン
                if (ImGui::Button("シェイクを開始", ImVec2(-1, 0))) { shake->Shake(); }
            }, true, ComponentCategory::Effect);

        // GravityComponent
        DrawComponent<GravityComponent>(entity, "重力・接地", [](GravityComponent* grav)
            {
                ImGui::Checkbox("重力有効 (Use Gravity)", &grav->useGravity);
                ImGui::DragFloat("重力加速度", &grav->gravity, 0.5f, -200.0f, 0.0f);
                ImGui::DragFloat("最大落下速度", &grav->maxFallSpeed, 0.5f, 0.0f, 200.0f);
                ImGui::DragFloat("坂の限界 (cos)", &grav->maxSlopeCos, 0.01f, 0.0f, 1.0f);
                ImGui::DragFloat("下り坂吸着速度", &grav->groundStickSpeed, 0.2f, 0.0f, 50.0f);

                ImGui::Separator();
                ImGui::Text("接地状態 (isGrounded): %s", grav->isGrounded ? "TRUE" : "FALSE");
                ImGui::Text("垂直速度 (velocityY): %.2f", grav->velocityY);
                ImGui::Text("床法線: (%.2f, %.2f, %.2f)", grav->groundNormal.x, grav->groundNormal.y, grav->groundNormal.z);
            }, true, ComponentCategory::Physics);

        // BehaviorTreeComponent
        DrawComponent<BehaviorTreeComponent>(entity, "ビヘイビアツリー (AI)", [this, engine , entity](BehaviorTreeComponent* bt)
            {
                auto scriptManager = engine ? engine->GetScriptSystem()->GetScriptManager() : nullptr;
                auto btEditor = GetBehaviorTreeEditor();
                if (!btEditor)
                {
                    ImGui::TextColored(ImVec4(1, 0, 0, 1), "BehaviorTreeEditor が設定されていません。");
                    return;
                }

                const bool isPlaying = engine && engine->IsPlaying();

                // 編集中バッファ＆リネームエラー状態（確定前に入力途中値で key を壊さないため）
                static Entity s_editingEntity = kNullEntity;
                static size_t s_editingIndex = 0;
                static char s_editingBuf[128] = {};
                static Entity s_errorEntity = kNullEntity;
                static size_t s_errorIndex = 0;
                static std::string s_renameError = "";

                if (s_errorEntity != entity)
                {
                    s_errorEntity = kNullEntity;
                    s_renameError.clear();
                }

                auto formatEntryLabel = [](const BehaviorTreeEntry& e) -> std::string
                    {
                        if (e.treeFileName.empty()) return e.key;
                        return e.key + " (" + e.treeFileName + ")";
                    };

                // アクティブツリーの表示と切替UI
                if (!bt->entries.empty())
                {
                    std::string activePreview = "なし (None)";
                    if (const auto* activeEntry = bt->GetActiveEntry())
                    {
                        activePreview = formatEntryLabel(*activeEntry);
                    }
                    else if (!bt->activeKey.empty())
                    {
                        activePreview = bt->activeKey + " [未登録]";
                    }

                    ImGui::Text(isPlaying ? "アクティブ" : "初期アクティブ");
                    ImGui::SameLine(100.0f);
                    ImGui::SetNextItemWidth(-1);
                    if (ImGui::BeginCombo("##ActiveBehaviorTree", activePreview.c_str()))
                    {
                        for (const auto& entry : bt->entries)
                        {
                            bool isSelected = (bt->activeKey == entry.key && !entry.key.empty());
                            std::string label = formatEntryLabel(entry) + "##Sel_" + entry.key;
                            if (ImGui::Selectable(label.c_str(), isSelected))
                            {
                                bt->RequestSwitch(entry.key, !isPlaying);
                            }
                            if (isSelected)
                            {
                                ImGui::SetItemDefaultFocus();
                            }
                        }
                        ImGui::EndCombo();
                    }

                    if (!bt->pendingKey.empty())
                    {
                        ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.3f, 1.0f), "切替待ち: %s", bt->pendingKey.c_str());
                        ImGui::SameLine();
                        if (ImGui::SmallButton("キャンセル##CancelBTSwitch"))
                        {
                            bt->pendingKey.clear();
                        }
                    }

                    ImGui::Separator();
                }

                // ツリー追加ボタン（欠番を再利用して重複しない名前を生成）
                if (ImGui::Button("+ ツリーを追加", ImVec2(-1, 0)))
                {
                    BehaviorTreeEntry newEntry;
                    newEntry.key = bt->GenerateUniqueKey("State_");
                    if (bt->activeKey.empty()) bt->activeKey = newEntry.key;
                    bt->entries.push_back(std::move(newEntry));
                }

                // ツリーファイル割り当て＆必要に応じたツリー名自動反映ヘルパー
                auto applyTreeFile = [&](size_t idx, BehaviorTreeEntry& target, const std::string& fileName)
                    {
                        target.treeFileName = fileName;
                        target.behaviorTree.reset(); // プレイ中なら次フレームのUpdateで自動再生成される
                        target.isLoadFailed = false;

                        if (IsAutoGeneratedKey(target.key))
                        {
                            std::string stem = std::filesystem::path(fileName).stem().string();
                            if (!stem.empty())
                            {
                                std::string uniqueName = bt->GenerateUniqueKey(stem, static_cast<int>(idx));
                                bt->RenameEntry(idx, uniqueName);
                                if (s_editingEntity == entity && s_editingIndex == idx) s_editingEntity = kNullEntity;
                                if (s_errorEntity == entity && s_errorIndex == idx)
                                {
                                    s_errorEntity = kNullEntity;
                                    s_renameError.clear();
                                }
                            }
                        }
                    };

                int removeIndex = -1;
                for (size_t i = 0; i < bt->entries.size(); ++i)
                {
                    auto& entry = bt->entries[i];
                    ImGui::PushID(static_cast<int>(i));

                    bool isActive = (bt->activeKey == entry.key && !entry.key.empty());
                    bool isPending = (bt->pendingKey == entry.key && !entry.key.empty());

                    std::string headerLabel = formatEntryLabel(entry);
                    if (isActive) headerLabel += " [Active]";
                    else if (isPending) headerLabel += " [切替待ち]";
                    headerLabel += "###BTEntryHeader";

                    if (ImGui::CollapsingHeader(headerLabel.c_str(), ImGuiTreeNodeFlags_DefaultOpen))
                    {
                        // アクティブ設定 & 削除ボタン
                        if (ImGui::RadioButton(isPlaying ? "アクティブ切替" : "初期アクティブ", isActive))
                        {
                            bt->RequestSwitch(entry.key, !isPlaying);
                        }
                        ImGui::SameLine();
                        if (ImGui::SmallButton("削除"))
                        {
                            removeIndex = static_cast<int>(i);
                        }

                        const float labelWidth = 100.0f;
                        const float clearBtnWidth = 28.0f;
                        const float reflectBtnWidth = 110.0f;
                        const float spacing = ImGui::GetStyle().ItemSpacing.x;

                        // ツリー名（切替キー）の安全なリネームUI（Enter またはフォーカスアウトで確定）
                        ImGui::Text("ツリー名");
                        ImGui::SameLine(labelWidth);

                        bool isEditingThis = (s_editingEntity == entity && s_editingIndex == i);
                        char localBuf[128];
                        if (!isEditingThis)
                        {
                            strncpy_s(localBuf, entry.key.c_str(), sizeof(localBuf) - 1);
                            localBuf[sizeof(localBuf) - 1] = '\0';
                        }
                        char* activeBuf = isEditingThis ? s_editingBuf : localBuf;
                        size_t activeBufSize = isEditingThis ? sizeof(s_editingBuf) : sizeof(localBuf);

                        ImGui::SetNextItemWidth(std::max(60.0f, ImGui::GetContentRegionAvail().x - reflectBtnWidth - spacing));
                        bool enterPressed = ImGui::InputText("##BTTreeName", activeBuf, activeBufSize, ImGuiInputTextFlags_EnterReturnsTrue);

                        if (ImGui::IsItemActivated())
                        {
                            s_editingEntity = entity;
                            s_editingIndex = i;
                            strncpy_s(s_editingBuf, activeBuf, sizeof(s_editingBuf) - 1);
                            s_editingBuf[sizeof(s_editingBuf) - 1] = '\0';
                            if (s_errorEntity == entity && s_errorIndex == i)
                            {
                                s_errorEntity = kNullEntity;
                                s_renameError.clear();
                            }
                        }

                        if (enterPressed || ImGui::IsItemDeactivatedAfterEdit())
                        {
                            std::string errMsg;
                            if (!bt->RenameEntry(i, activeBuf, &errMsg))
                            {
                                s_errorEntity = entity;
                                s_errorIndex = i;
                                s_renameError = errMsg;
                            }
                            else if (s_errorEntity == entity && s_errorIndex == i)
                            {
                                s_errorEntity = kNullEntity;
                                s_renameError.clear();
                            }
                            s_editingEntity = kNullEntity;
                        }
                        else if (ImGui::IsItemDeactivated())
                        {
                            s_editingEntity = kNullEntity;
                        }

                        // ワンクリックでファイル名（拡張子なし）をツリー名へ反映
                        ImGui::SameLine();
                        ImGui::BeginDisabled(entry.treeFileName.empty());
                        if (ImGui::Button("ファイル名を反映", ImVec2(reflectBtnWidth, 0)))
                        {
                            std::string stem = std::filesystem::path(entry.treeFileName).stem().string();
                            if (!stem.empty())
                            {
                                std::string uniqueName = bt->GenerateUniqueKey(stem, static_cast<int>(i));
                                bt->RenameEntry(i, uniqueName);
                                s_editingEntity = kNullEntity;
                                s_errorEntity = kNullEntity;
                                s_renameError.clear();
                            }
                        }
                        ImGui::EndDisabled();

                        if (s_errorEntity == entity && s_errorIndex == i && !s_renameError.empty())
                        {
                            ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.35f, 1.0f), "%s", s_renameError.c_str());
                        }

                        // ビヘイビアツリーファイル割り当てスロット（コンボ選択 + D&D）
                        ImGui::Text("ツリーファイル");
                        ImGui::SameLine(labelWidth);

                        const char* treeLabel = entry.treeFileName.empty() ? "None (Behavior Tree)" : entry.treeFileName.c_str();

                        ImGui::SetNextItemWidth(std::max(60.0f, ImGui::GetContentRegionAvail().x - clearBtnWidth - spacing));
                        if (ImGui::BeginCombo("##BTTreeSlot", treeLabel))
                        {
                            auto fileList = btEditor->GetBehaviorTreeFileList();
                            for (const auto& fileName : fileList)
                            {
                                bool isSelected = (entry.treeFileName == fileName);
                                if (ImGui::Selectable(fileName.c_str(), isSelected))
                                {
                                    applyTreeFile(i, entry, fileName);
                                }
                                if (isSelected)
                                {
                                    ImGui::SetItemDefaultFocus();
                                }
                            }
                            ImGui::EndCombo();
                        }

                        // AssetsWindow からのドラッグ＆ドロップ受け取り
                        if (ImGui::BeginDragDropTarget())
                        {
                            if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("BEHAVIOR_TREE_FILE"))
                            {
                                std::string droppedFile(static_cast<const char*>(payload->Data));
                                applyTreeFile(i, entry, droppedFile);
                            }
                            ImGui::EndDragDropTarget();
                        }

                        // ツリー割り当て解除ボタン
                        ImGui::SameLine();
                        if (ImGui::Button("×##ClearBTTree", ImVec2(clearBtnWidth, 0)))
                        {
                            entry.treeFileName.clear();
                            entry.behaviorTree.reset();
                            entry.isLoadFailed = false;
                        }

                        // ツリー状態の表示と再読み込みボタン
                        const char* statusText = entry.behaviorTree ? "構築済み (実行中)" : (entry.isLoadFailed ? "読み込み失敗" : (!entry.treeFileName.empty() ? "設定済み (実行時に生成)" : "未設定"));
                        ImGui::Text("ツリー状態: %s", statusText);
                        if (!entry.treeFileName.empty())
                        {
                            ImGui::SameLine();
                            if (ImGui::SmallButton("再読み込み##ReloadBT"))
                            {
                                entry.behaviorTree.reset(); // 次フレームで再構築
                                entry.isLoadFailed = false;
                            }
                        }

                        ImGui::Separator();

                        // AIスクリプト割り当てスロット
                        std::string scriptName = "None (AI Script)";
                        std::string filePath = "";
                        if (entry.aiScriptHandle.IsValid() && scriptManager)
                        {
                            std::string className = scriptManager->GetScriptClass(entry.aiScriptHandle);
                            scriptName = className.empty() ? "Unknown Script" : className;
                            filePath = scriptManager->GetFilePath(entry.aiScriptHandle);
                        }

                        ImGui::Text("AIスクリプト");
                        ImGui::SameLine(labelWidth);

                        ImGui::Button((scriptName + "##AIScriptSlot").c_str(), ImVec2(std::max(60.0f, ImGui::GetContentRegionAvail().x - clearBtnWidth - spacing), 0));

                        if (ImGui::BeginDragDropTarget())
                        {
                            if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("SCRIPT_HANDLE"))
                            {
                                IM_ASSERT(payload->DataSize == sizeof(Detail::ScriptHandle));
                                Detail::ScriptHandle droppedHandle = *(const Detail::ScriptHandle*)payload->Data;

                                if (scriptManager)
                                {
                                    if (entry.aiScriptObject)
                                    {
                                        entry.aiScriptObject->Release();
                                        entry.aiScriptObject = nullptr;
                                    }

                                    entry.aiScriptHandle = droppedHandle;
                                    entry.filePath = scriptManager->GetFilePath(droppedHandle);
                                    entry.moduleName = scriptManager->GetModuleName(droppedHandle);
                                    entry.className = scriptManager->GetScriptClass(droppedHandle);
                                }
                            }
                            ImGui::EndDragDropTarget();
                        }

                        ImGui::SameLine();
                        if (ImGui::Button("×##ClearAIScript", ImVec2(clearBtnWidth, 0)))
                        {
                            entry.aiScriptHandle = Detail::ScriptHandle::Invalid();
                            if (entry.aiScriptObject)
                            {
                                entry.aiScriptObject->Release();
                                entry.aiScriptObject = nullptr;
                            }

                            entry.filePath.clear();
                            entry.moduleName.clear();
                            entry.className.clear();
                        }

                        if (!filePath.empty())
                        {
                            ImGui::TextDisabled("パス: %s", filePath.c_str());
                        }

                        ImGui::Separator();

                        // パラメータ露出
                        std::string scope = "AIScriptProps_" + std::to_string(entity) + "_" + std::to_string(i);
                        DrawScriptPropertiesUI(engine, entry.aiScriptHandle, entry.aiScriptObject, &entry, scope.c_str());
                    }

                    ImGui::PopID();
                }

                // ツリー削除処理
                if (removeIndex >= 0)
                {
                    bt->RemoveEntry(static_cast<size_t>(removeIndex));
                    if (s_editingEntity == entity) s_editingEntity = kNullEntity;
                    if (s_errorEntity == entity)
                    {
                        s_errorEntity = kNullEntity;
                        s_renameError.clear();
                    }
                }
            }, true, ComponentCategory::Logic);

        // ComboTreeComponent
        DrawComponent<ComboTreeComponent>(entity, "コンボツリー", [this, engine, entity](ComboTreeComponent* ct)
            {
                auto scriptManager = engine ? engine->GetScriptSystem()->GetScriptManager() : nullptr;
                auto ctEditor = GetComboTreeEditor();
                if (!ctEditor)
                {
                    ImGui::TextColored(ImVec4(1, 0, 0, 1), "ComboTreeEditor が設定されていません。");
                    return;
                }

                const bool isPlaying = engine && engine->IsPlaying();

                // 編集中バッファ＆リネームエラー状態（確定前に入力途中値で key を壊さないため）
                static Entity s_editingEntity = kNullEntity;
                static size_t s_editingIndex = 0;
                static char s_editingBuf[128] = {};
                static Entity s_errorEntity = kNullEntity;
                static size_t s_errorIndex = 0;
                static std::string s_renameError = "";

                if (s_errorEntity != entity)
                {
                    s_errorEntity = kNullEntity;
                    s_renameError.clear();
                }

                auto formatEntryLabel = [](const ComboTreeEntry& e) -> std::string
                    {
                        if (e.treeFileName.empty()) return e.key;
                        return e.key + " (" + e.treeFileName + ")";
                    };


                // アクティブツリーの表示と切替UI
                if (!ct->entries.empty())
                {
                    std::string activePreview = "なし (None)";
                    if (const auto* activeEntry = ct->GetActiveEntry())
                    {
                        activePreview = formatEntryLabel(*activeEntry);
                    }
                    else if (!ct->activeKey.empty())
                    {
                        activePreview = ct->activeKey + " [未登録]";
                    }

                    ImGui::Text(isPlaying ? "アクティブ" : "初期アクティブ");
                    ImGui::SameLine(100.0f);
                    ImGui::SetNextItemWidth(-1);
                    if (ImGui::BeginCombo("##ActiveComboTree", activePreview.c_str()))
                    {
                        for (const auto& entry : ct->entries)
                        {
                            bool isSelected = (ct->activeKey == entry.key && !entry.key.empty());
                            std::string label = formatEntryLabel(entry) + "##Sel_" + entry.key;
                            if (ImGui::Selectable(label.c_str(), isSelected))
                            {
                                ct->RequestSwitch(entry.key, !isPlaying);
                            }
                            if (isSelected)
                            {
                                ImGui::SetItemDefaultFocus();
                            }
                        }
                        ImGui::EndCombo();
                    }

                    if (!ct->pendingKey.empty())
                    {
                        ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.3f, 1.0f), "切替待ち: %s", ct->pendingKey.c_str());
                        ImGui::SameLine();
                        if (ImGui::SmallButton("キャンセル##CancelCTSwitch"))
                        {
                            ct->pendingKey.clear();
                        }
                    }

                    ImGui::Separator();
                }

                // ツリー追加ボタン（欠番を再利用して重複しない名前を生成）
                if (ImGui::Button("+ ツリーを追加", ImVec2(-1, 0)))
                {
                    ComboTreeEntry newEntry;
                    newEntry.key = ct->GenerateUniqueKey("State_");
                    if (ct->activeKey.empty()) ct->activeKey = newEntry.key;
                    ct->entries.push_back(std::move(newEntry));
                }

                // ツリーファイル割り当て＆必要に応じたツリー名自動反映ヘルパー
                auto applyTreeFile = [&](size_t idx, ComboTreeEntry& target, const std::string& fileName)
                    {
                        target.treeFileName = fileName;
                        target.comboTree.reset(); // プレイ中なら次フレームのUpdateで自動再生成される
                        target.isLoadFailed = false;

                        if (IsAutoGeneratedKey(target.key))
                        {
                            std::string stem = std::filesystem::path(fileName).stem().string();
                            if (!stem.empty())
                            {
                                std::string uniqueName = ct->GenerateUniqueKey(stem, static_cast<int>(idx));
                                ct->RenameEntry(idx, uniqueName);
                                if (s_editingEntity == entity && s_editingIndex == idx) s_editingEntity = kNullEntity;
                                if (s_errorEntity == entity && s_errorIndex == idx)
                                {
                                    s_errorEntity = kNullEntity;
                                    s_renameError.clear();
                                }
                            }
                        }
                    };

                int removeIndex = -1;
                for (size_t i = 0; i < ct->entries.size(); ++i)
                {
                    auto& entry = ct->entries[i];
                    ImGui::PushID(static_cast<int>(i));

                    bool isActive = (ct->activeKey == entry.key && !entry.key.empty());
                    bool isPending = (ct->pendingKey == entry.key && !entry.key.empty());

                    std::string headerLabel = formatEntryLabel(entry);
                    if (isActive) headerLabel += " [Active]";
                    else if (isPending) headerLabel += " [切替待ち]";
                    headerLabel += "###CTEntryHeader";

                    if (ImGui::CollapsingHeader(headerLabel.c_str(), ImGuiTreeNodeFlags_DefaultOpen))
                    {
                        // アクティブ設定 & 削除ボタン
                        if (ImGui::RadioButton(isPlaying ? "アクティブ切替" : "初期アクティブ", isActive))
                        {
                            ct->RequestSwitch(entry.key, !isPlaying);
                        }
                        ImGui::SameLine();
                        if (ImGui::SmallButton("削除"))
                        {
                            removeIndex = static_cast<int>(i);
                        }

                        const float labelWidth = 100.0f;
                        const float clearBtnWidth = 28.0f;
                        const float reflectBtnWidth = 110.0f;
                        const float spacing = ImGui::GetStyle().ItemSpacing.x;

                        // ツリー名（切替キー）の安全なリネームUI（Enter またはフォーカスアウトで確定）
                        ImGui::Text("ツリー名");
                        ImGui::SameLine(labelWidth);

                        bool isEditingThis = (s_editingEntity == entity && s_editingIndex == i);
                        char localBuf[128];
                        if (!isEditingThis)
                        {
                            strncpy_s(localBuf, entry.key.c_str(), sizeof(localBuf) - 1);
                            localBuf[sizeof(localBuf) - 1] = '\0';
                        }
                        char* activeBuf = isEditingThis ? s_editingBuf : localBuf;
                        size_t activeBufSize = isEditingThis ? sizeof(s_editingBuf) : sizeof(localBuf);

                        ImGui::SetNextItemWidth(std::max(60.0f, ImGui::GetContentRegionAvail().x - reflectBtnWidth - spacing));
                        bool enterPressed = ImGui::InputText("##CTTreeName", activeBuf, activeBufSize, ImGuiInputTextFlags_EnterReturnsTrue);

                        if (ImGui::IsItemActivated())
                        {
                            s_editingEntity = entity;
                            s_editingIndex = i;
                            strncpy_s(s_editingBuf, activeBuf, sizeof(s_editingBuf) - 1);
                            s_editingBuf[sizeof(s_editingBuf) - 1] = '\0';
                            if (s_errorEntity == entity && s_errorIndex == i)
                            {
                                s_errorEntity = kNullEntity;
                                s_renameError.clear();
                            }
                        }

                        if (enterPressed || ImGui::IsItemDeactivatedAfterEdit())
                        {
                            std::string errMsg;
                            if (!ct->RenameEntry(i, activeBuf, &errMsg))
                            {
                                s_errorEntity = entity;
                                s_errorIndex = i;
                                s_renameError = errMsg;
                            }
                            else if (s_errorEntity == entity && s_errorIndex == i)
                            {
                                s_errorEntity = kNullEntity;
                                s_renameError.clear();
                            }
                            s_editingEntity = kNullEntity;
                        }
                        else if (ImGui::IsItemDeactivated())
                        {
                            s_editingEntity = kNullEntity;
                        }

                        // ワンクリックでファイル名（拡張子なし）をツリー名へ反映
                        ImGui::SameLine();
                        ImGui::BeginDisabled(entry.treeFileName.empty());
                        if (ImGui::Button("ファイル名を反映", ImVec2(reflectBtnWidth, 0)))
                        {
                            std::string stem = std::filesystem::path(entry.treeFileName).stem().string();
                            if (!stem.empty())
                            {
                                std::string uniqueName = ct->GenerateUniqueKey(stem, static_cast<int>(i));
                                ct->RenameEntry(i, uniqueName);
                                s_editingEntity = kNullEntity;
                                s_errorEntity = kNullEntity;
                                s_renameError.clear();
                            }
                        }
                        ImGui::EndDisabled();

                        if (s_errorEntity == entity && s_errorIndex == i && !s_renameError.empty())
                        {
                            ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.35f, 1.0f), "%s", s_renameError.c_str());
                        }

                        // コンボツリーファイル割り当てスロット（コンボ選択 + D&D）
                        ImGui::Text("ツリーファイル");
                        ImGui::SameLine(labelWidth);

                        const char* treeLabel = entry.treeFileName.empty() ? "None (Combo Tree)" : entry.treeFileName.c_str();

                        ImGui::SetNextItemWidth(std::max(60.0f, ImGui::GetContentRegionAvail().x - clearBtnWidth - spacing));
                        if (ImGui::BeginCombo("##CTTreeSlot", treeLabel))
                        {
                            auto fileList = ctEditor->GetComboTreeFileList();
                            for (const auto& fileName : fileList)
                            {
                                bool isSelected = (entry.treeFileName == fileName);
                                if (ImGui::Selectable(fileName.c_str(), isSelected))
                                {
                                    applyTreeFile(i, entry, fileName);
                                }
                                if (isSelected)
                                {
                                    ImGui::SetItemDefaultFocus();
                                }
                            }
                            ImGui::EndCombo();
                        }

                        // AssetsWindow からのドラッグ＆ドロップ受け取り
                        if (ImGui::BeginDragDropTarget())
                        {
                            if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("COMBO_TREE_FILE"))
                            {
                                std::string droppedFile(static_cast<const char*>(payload->Data));
                                applyTreeFile(i, entry, droppedFile);
                            }
                            ImGui::EndDragDropTarget();
                        }

                        // ツリー割り当て解除ボタン
                        ImGui::SameLine();
                        if (ImGui::Button("×##ClearCTTree", ImVec2(clearBtnWidth, 0)))
                        {
                            entry.treeFileName.clear();
                            entry.comboTree.reset();
                            entry.isLoadFailed = false;
                        }

                        // ツリー状態と再読み込みボタン
                        const char* statusText = entry.comboTree ? "構築済み" : (entry.isLoadFailed ? "読み込み失敗" : (!entry.treeFileName.empty() ? "設定済み (実行時に生成)" : "未設定"));
                        ImGui::Text("ツリー状態: %s", statusText);
                        if (!entry.treeFileName.empty())
                        {
                            ImGui::SameLine();
                            if (ImGui::SmallButton("再読み込み##ReloadCT"))
                            {
                                entry.comboTree.reset(); // 次フレームで再構築
                                entry.isLoadFailed = false;
                            }
                        }

                        ImGui::Separator();

                        // コンボスクリプト割り当てスロット
                        std::string scriptName = "None (Combo Script)";
                        std::string filePath = "";
                        if (entry.comboScriptHandle.IsValid() && scriptManager)
                        {
                            std::string className = scriptManager->GetScriptClass(entry.comboScriptHandle);
                            scriptName = className.empty() ? "Unknown Script" : className;
                            filePath = scriptManager->GetFilePath(entry.comboScriptHandle);
                        }

                        ImGui::Text("コンボスクリプト");
                        ImGui::SameLine(labelWidth);

                        ImGui::Button((scriptName + "##CTScriptSlot").c_str(), ImVec2(std::max(60.0f, ImGui::GetContentRegionAvail().x - clearBtnWidth - spacing), 0));

                        if (ImGui::BeginDragDropTarget())
                        {
                            if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("SCRIPT_HANDLE"))
                            {
                                IM_ASSERT(payload->DataSize == sizeof(Detail::ScriptHandle));
                                Detail::ScriptHandle droppedHandle = *(const Detail::ScriptHandle*)payload->Data;

                                if (scriptManager)
                                {
                                    if (entry.comboScriptObject)
                                    {
                                        entry.comboScriptObject->Release();
                                        entry.comboScriptObject = nullptr;
                                    }

                                    entry.comboScriptHandle = droppedHandle;
                                    entry.filePath = scriptManager->GetFilePath(droppedHandle);
                                    entry.moduleName = scriptManager->GetModuleName(droppedHandle);
                                    entry.className = scriptManager->GetScriptClass(droppedHandle);
                                }
                            }
                            ImGui::EndDragDropTarget();
                        }

                        ImGui::SameLine();
                        if (ImGui::Button("×##ClearCTScript", ImVec2(clearBtnWidth, 0)))
                        {
                            entry.comboScriptHandle = Detail::ScriptHandle::Invalid();
                            if (entry.comboScriptObject)
                            {
                                entry.comboScriptObject->Release();
                                entry.comboScriptObject = nullptr;
                            }

                            entry.filePath.clear();
                            entry.moduleName.clear();
                            entry.className.clear();
                        }

                        if (!filePath.empty())
                        {
                            ImGui::TextDisabled("パス: %s", filePath.c_str());
                        }

                        ImGui::Separator();

                        // パラメータ露出
                        std::string scope = "ComboScriptProps_" + std::to_string(entity) + "_" + std::to_string(i);
                        DrawScriptPropertiesUI(engine, entry.comboScriptHandle, entry.comboScriptObject, &entry, scope.c_str());
                    }

                    ImGui::PopID();
                }

                // ツリー削除処理
                if (removeIndex >= 0)
                {
                    ct->RemoveEntry(static_cast<size_t>(removeIndex));
                    if (s_editingEntity == entity) s_editingEntity = kNullEntity;
                    if (s_errorEntity == entity)
                    {
                        s_errorEntity = kNullEntity;
                        s_renameError.clear();
                    }
                }
            }, true, ComponentCategory::Logic);

        // HierarchyComponent
        DrawComponent<HierarchyComponent>(entity, "階層", [this, engine](HierarchyComponent* hierarchy)
            {
                if (!hierarchy->children.empty())
                {
                    ImGui::Separator();
                    ImGui::Text("子エンティティ");

                    // 子エンティティに対して再帰処理を行う
                    for (Entity child : hierarchy->children)
                    {
                        DrawEntityComponents(child);
                    }
                }
            }, true, ComponentCategory::Hierarchy);

        // JointHierarchyComponent
        DrawComponent<JointHierarchyComponent>(entity, "ジョイント階層", [this, engine](JointHierarchyComponent* jointHierarchy)
            {
                if (!jointHierarchy->children.empty())
                {
                    ImGui::Separator();
                    ImGui::Text("子エンティティ (ジョイント)");
                    // 子エンティティに対して再帰処理を行う
                    for (Entity child : jointHierarchy->children)
                    {
                        DrawEntityComponents(child);
                    }
                }
            }, true, ComponentCategory::Hierarchy);


        ImGui::Separator();
        if (ImGui::Button("コンポーネントを追加", ImVec2(-1, 30)))
        {
            ImGui::OpenPopup("コンポーネント");
        }

        if (ImGui::BeginPopup("コンポーネント"))
        {
            if (ImGui::BeginMenu("基本・移動"))
            {
                if (!registry_->HasComponent<TagComponent>(entity) && ImGui::MenuItem("タグ"))
                    registry_->AddComponent<TagComponent>(entity, TagComponent{});
                if (!registry_->HasComponent<Transform3DComponent>(entity) && ImGui::MenuItem("3Dトランスフォーム"))
                    registry_->AddComponent<Transform3DComponent>(entity, Transform3DComponent{});
                if (!registry_->HasComponent<Transform2DComponent>(entity) && ImGui::MenuItem("2Dトランスフォーム"))
                    registry_->AddComponent<Transform2DComponent>(entity, Transform2DComponent{});
                if (!registry_->HasComponent<PivotPointComponent>(entity) && ImGui::MenuItem("ピボットポイント"))
                    registry_->AddComponent<PivotPointComponent>(entity, PivotPointComponent{});
                if (!registry_->HasComponent<PrefabRenderComponent>(entity) &&
                    !registry_->HasComponent<PrefabRenderInstanceComponent>(entity) &&
                    ImGui::MenuItem("プレハブ (雛形)"))
                {
                    registry_->AddComponent<PrefabRenderComponent>(entity, PrefabRenderComponent{});
                }
                ImGui::EndMenu();
            }

            if (ImGui::BeginMenu("物理・判定"))
            {
                if (!registry_->HasComponent<ColliderComponent>(entity) && ImGui::MenuItem("コライダー"))
                    registry_->AddComponent<ColliderComponent>(entity, ColliderComponent{});
                if (!registry_->HasComponent<GravityComponent>(entity) && ImGui::MenuItem("重力・接地"))
                    registry_->AddComponent<GravityComponent>(entity, GravityComponent{});
                ImGui::EndMenu();
            }

            if (ImGui::BeginMenu("ロジック・AI"))
            {
                if (!registry_->HasComponent<ScriptComponent>(entity) && ImGui::MenuItem("スクリプト"))
                    registry_->AddComponent<ScriptComponent>(entity, ScriptComponent{});
                if (!registry_->HasComponent<InputComponent>(entity) && ImGui::MenuItem("入力"))
                    registry_->AddComponent<InputComponent>(entity, InputComponent{});
                if (!registry_->HasComponent<BehaviorTreeComponent>(entity) && ImGui::MenuItem("ビヘイビアツリー (AI)"))
                    registry_->AddComponent<BehaviorTreeComponent>(entity, BehaviorTreeComponent{});
                if (!registry_->HasComponent<ComboTreeComponent>(entity) && ImGui::MenuItem("コンボツリー"))
                    registry_->AddComponent<ComboTreeComponent>(entity, ComboTreeComponent{});
                ImGui::EndMenu();
            }

            if (ImGui::BeginMenu("描画・カメラ"))
            {
                if (!registry_->HasComponent<CameraComponent>(entity) && ImGui::MenuItem("カメラ"))
                    registry_->AddComponent<CameraComponent>(entity, CameraComponent{});
                if (!registry_->HasComponent<MaterialComponent>(entity) && ImGui::MenuItem("マテリアル"))
                    registry_->AddComponent<MaterialComponent>(entity, MaterialComponent{});

                if (ImGui::BeginMenu("モデル (Model 一括設定)"))
                {
                    auto modelStore = engine ? engine->GetRenderContext()->GetModelStore() : nullptr;

                    if (modelStore)
                    {
                        size_t modelCount = modelStore->GetModelCount();
                        bool hasAnyModel = false;

                        for (uint32_t i = 0; i < static_cast<uint32_t>(modelCount); ++i)
                        {
                            ModelHandle handle = modelStore->GetHandleByIndex(i);
                            if (!handle.IsValid()) continue;

                            std::string filePath = modelStore->GetFilePath(handle);
                            if (filePath.empty()) continue;

                            hasAnyModel = true;

                            std::filesystem::path fsPath(filePath);
                            std::string folderName = fsPath.parent_path().filename().string();
                            std::string fileName = fsPath.filename().string();
                            std::string label = folderName.empty() ? fileName : (folderName + "/" + fileName);

                            if (!modelStore->IsLoaded(handle))
                            {
                                label += " [未ロード]";
                            }
                            label += "##AddModel_" + std::to_string(i);

                            if (ImGui::MenuItem(label.c_str()))
                            {
                                AssignModelToEntity(entity, handle);
                                ImGui::CloseCurrentPopup();
                            }
                        }

                        if (!hasAnyModel)
                        {
                            ImGui::TextDisabled("モデルアセットがありません");
                        }
                    }

                    ImGui::EndMenu();
                }

                if (ImGui::BeginMenu("スプライト (Sprite 一括設定)"))
                {
                    auto textureStore = engine ? engine->GetRenderContext()->GetTextureStore() : nullptr;

                    if (textureStore)
                    {
                        if (ImGui::MenuItem("デフォルト (白矩形)##AddSprite_Default"))
                        {
                            AssignSpriteToEntity(entity, textureStore->GetDefaultTextureHandle());
                            ImGui::CloseCurrentPopup();
                        }
                        ImGui::Separator();

                        size_t texCount = textureStore->GetTextureCount();
                        bool hasAnyTexture = false;

                        for (uint32_t i = 0; i < static_cast<uint32_t>(texCount); ++i)
                        {
                            TextureHandle handle = textureStore->GetHandleByIndex(i);
                            if (!handle.IsValid()) continue;
                            if (textureStore->GetType(handle) != TextureType::Texture2D) continue;

                            std::string filePath = textureStore->GetFilePath(handle);
                            if (filePath.empty()) continue;

                            hasAnyTexture = true;
                            std::string fileName = std::filesystem::path(filePath).filename().string();
                            std::string label = fileName + "##AddSprite_" + std::to_string(i);

                            if (ImGui::MenuItem(label.c_str()))
                            {
                                AssignSpriteToEntity(entity, handle);
                                ImGui::CloseCurrentPopup();
                            }
                        }

                        if (!hasAnyTexture)
                        {
                            ImGui::TextDisabled("2Dテクスチャがありません");
                        }
                    }

                    ImGui::EndMenu();
                }
                
                ImGui::EndMenu();
            }

            if (ImGui::BeginMenu("演出・サウンド"))
            {
                if (!registry_->HasComponent<AudioComponent>(entity) && ImGui::MenuItem("オーディオ"))
                    registry_->AddComponent<AudioComponent>(entity, AudioComponent{});
                if (!registry_->HasComponent<ShakeComponent>(entity) && ImGui::MenuItem("シェイク"))
                    registry_->AddComponent<ShakeComponent>(entity, ShakeComponent{});
                if (!registry_->HasComponent<WorldTimeComponent>(entity) && ImGui::MenuItem("ワールドタイム"))
                    registry_->AddComponent<WorldTimeComponent>(entity, WorldTimeComponent{});
                ImGui::EndMenu();
            }

            ImGui::EndPopup();
        }


        ImGui::TreePop();
    }
}
