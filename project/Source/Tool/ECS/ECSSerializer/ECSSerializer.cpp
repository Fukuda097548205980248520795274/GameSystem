#include "ECSSerializer.hpp"
#include <filesystem>
#include <fstream>
#include "Engine.hpp"
#include "ECS/RegistryECS/RegistryECS.hpp"
#include "ECS/ComponentECS/ComponentECS.hpp"

namespace
{
    /// @brief プレハブのインスタンス、またはその子孫エンティティかを判定する
    /// @param registry 
    /// @param entity 
    /// @return 
    bool IsPrefabInstanceEntity(Detail::RegistryECS* registry, Entity entity)
    {
        Entity current = entity;
        while (current != kNullEntity)
        {
            if (registry->HasComponent<PrefabRenderInstanceComponent>(current))
            {
                return true;
            }

            if (auto* h = registry->GetComponent<HierarchyComponent>(current); h && h->parent != kNullEntity)
            {
                current = h->parent;
            }
            else if (auto* jh = registry->GetComponent<JointHierarchyComponent>(current); jh && jh->parent != kNullEntity)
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


    /// @brief 単一の ColliderEntry を JSON 化する
    nlohmann::json SerializeColliderEntry(const ColliderEntry& entry)
    {
        nlohmann::json colliderJson = {
            { "name", entry.name },
            { "isEnabled", entry.isEnabled },
            { "isTrigger", entry.isTrigger },
            { "layer", entry.layer },
            { "mask", entry.mask },
            { "offset",{ entry.offset.x, entry.offset.y, entry.offset.z } }
        };

        std::visit([&colliderJson](const auto& shape)
            {
                using T = std::decay_t<decltype(shape)>;
                if constexpr (std::is_same_v<T, SphereShape>)
                {
                    colliderJson["shapeType"] = "Sphere";
                    colliderJson["shape"] = {
                        { "center",{ shape.center.x, shape.center.y, shape.center.z } },
                        { "radius", shape.radius }
                    };
                }
                else if constexpr (std::is_same_v<T, AABBShape>)
                {
                    colliderJson["shapeType"] = "AABB";
                    colliderJson["shape"] = {
                        { "center",{ shape.center.x, shape.center.y, shape.center.z } },
                        { "radius",{ shape.radius.x, shape.radius.y, shape.radius.z } }
                    };
                }
                else if constexpr (std::is_same_v<T, OBBShape>)
                {
                    colliderJson["shapeType"] = "OBB";
                    colliderJson["shape"] = {
                        { "center",{ shape.center.x, shape.center.y, shape.center.z } },
                        { "radius",{ shape.radius.x, shape.radius.y, shape.radius.z } },
                        { "oriented",{
                            { shape.oriented[0].x, shape.oriented[0].y, shape.oriented[0].z },
                            { shape.oriented[1].x, shape.oriented[1].y, shape.oriented[1].z },
                            { shape.oriented[2].x, shape.oriented[2].y, shape.oriented[2].z }
                        } }
                    };
                }
                else if constexpr (std::is_same_v<T, CapsuleShape>)
                {
                    colliderJson["shapeType"] = "Capsule";
                    colliderJson["shape"] = {
                        { "start",{ shape.start.x, shape.start.y, shape.start.z } },
                        { "diff",{ shape.diff.x, shape.diff.y, shape.diff.z } },
                        { "radius", shape.radius }
                    };
                }
                else if constexpr (std::is_same_v<T, PlaneShape>)
                {
                    colliderJson["shapeType"] = "Plane";
                    colliderJson["shape"] = {
                        { "normal",{ shape.normal.x, shape.normal.y, shape.normal.z } },
                        { "distance", shape.distance }
                    };
                }
                else if constexpr (std::is_same_v<T, LineShape>)
                {
                    colliderJson["shapeType"] = "Line";
                    colliderJson["shape"] = {
                        { "start",{ shape.start.x, shape.start.y, shape.start.z } },
                        { "diff",{ shape.diff.x, shape.diff.y, shape.diff.z } }
                    };
                }
                else if constexpr (std::is_same_v<T, RayShape>)
                {
                    colliderJson["shapeType"] = "Ray";
                    colliderJson["shape"] = {
                        { "start",{ shape.start.x, shape.start.y, shape.start.z } },
                        { "diff",{ shape.diff.x, shape.diff.y, shape.diff.z } }
                    };
                }
                else if constexpr (std::is_same_v<T, SegmentShape>)
                {
                    colliderJson["shapeType"] = "Segment";
                    colliderJson["shape"] = {
                        { "start",{ shape.start.x, shape.start.y, shape.start.z } },
                        { "diff",{ shape.diff.x, shape.diff.y, shape.diff.z } }
                    };
                }
            }, entry.localShape);

        return colliderJson;
    }

    /// @brief JSON から単一の ColliderEntry を復元する
    bool DeserializeColliderEntry(const nlohmann::json& j, ColliderEntry& outEntry)
    {
        if (!j.is_object()) return false;

        outEntry = ColliderEntry{};
        outEntry.name = j.value("name", "");
        outEntry.isEnabled = j.value("isEnabled", true);
        outEntry.isTrigger = j.value("isTrigger", false);
        outEntry.layer = j.value("layer", 1u << 0);
        outEntry.mask = j.value("mask", 0xFFFFFFFFu);

        if (j.contains("offset") && j["offset"].is_array() && j["offset"].size() == 3)
        {
            outEntry.offset = Vector3(j["offset"][0], j["offset"][1], j["offset"][2]);
        }

        if (!j.contains("shape") || !j["shape"].is_object())
        {
            return false;
        }

        const std::string shapeType = j.value("shapeType", "");
        const auto& shapeData = j["shape"];

        if (shapeType == "Sphere")
        {
            SphereShape sphere;
            if (shapeData.contains("center") && shapeData["center"].is_array() && shapeData["center"].size() == 3)
                sphere.center = Vector3(shapeData["center"][0], shapeData["center"][1], shapeData["center"][2]);
            sphere.radius = shapeData.value("radius", 1.0f);
            outEntry.localShape = sphere;
        }
        else if (shapeType == "AABB")
        {
            AABBShape aabb;
            if (shapeData.contains("center") && shapeData["center"].is_array() && shapeData["center"].size() == 3)
                aabb.center = Vector3(shapeData["center"][0], shapeData["center"][1], shapeData["center"][2]);
            if (shapeData.contains("radius") && shapeData["radius"].is_array() && shapeData["radius"].size() == 3)
                aabb.radius = Vector3(shapeData["radius"][0], shapeData["radius"][1], shapeData["radius"][2]);
            outEntry.localShape = aabb;
        }
        else if (shapeType == "OBB")
        {
            OBBShape obb;
            if (shapeData.contains("center") && shapeData["center"].is_array() && shapeData["center"].size() == 3)
                obb.center = Vector3(shapeData["center"][0], shapeData["center"][1], shapeData["center"][2]);
            if (shapeData.contains("radius") && shapeData["radius"].is_array() && shapeData["radius"].size() == 3)
                obb.radius = Vector3(shapeData["radius"][0], shapeData["radius"][1], shapeData["radius"][2]);
            if (shapeData.contains("oriented") && shapeData["oriented"].is_array() && shapeData["oriented"].size() == 3)
            {
                for (size_t axis = 0; axis < 3; ++axis)
                {
                    if (shapeData["oriented"][axis].is_array() && shapeData["oriented"][axis].size() == 3)
                    {
                        obb.oriented[axis] = Vector3(
                            shapeData["oriented"][axis][0],
                            shapeData["oriented"][axis][1],
                            shapeData["oriented"][axis][2]
                        );
                    }
                }
            }
            outEntry.localShape = obb;
        }
        else if (shapeType == "Capsule")
        {
            CapsuleShape capsule;
            if (shapeData.contains("start") && shapeData["start"].is_array() && shapeData["start"].size() == 3)
                capsule.start = Vector3(shapeData["start"][0], shapeData["start"][1], shapeData["start"][2]);
            if (shapeData.contains("diff") && shapeData["diff"].is_array() && shapeData["diff"].size() == 3)
                capsule.diff = Vector3(shapeData["diff"][0], shapeData["diff"][1], shapeData["diff"][2]);
            capsule.radius = shapeData.value("radius", 1.0f);
            outEntry.localShape = capsule;
        }
        else if (shapeType == "Plane")
        {
            PlaneShape plane;
            if (shapeData.contains("normal") && shapeData["normal"].is_array() && shapeData["normal"].size() == 3)
                plane.normal = Vector3(shapeData["normal"][0], shapeData["normal"][1], shapeData["normal"][2]);
            plane.distance = shapeData.value("distance", 0.0f);
            outEntry.localShape = plane;
        }
        else if (shapeType == "Line")
        {
            LineShape line;
            if (shapeData.contains("start") && shapeData["start"].is_array() && shapeData["start"].size() == 3)
                line.start = Vector3(shapeData["start"][0], shapeData["start"][1], shapeData["start"][2]);
            if (shapeData.contains("diff") && shapeData["diff"].is_array() && shapeData["diff"].size() == 3)
                line.diff = Vector3(shapeData["diff"][0], shapeData["diff"][1], shapeData["diff"][2]);
            outEntry.localShape = line;
        }
        else if (shapeType == "Ray")
        {
            RayShape ray;
            if (shapeData.contains("start") && shapeData["start"].is_array() && shapeData["start"].size() == 3)
                ray.start = Vector3(shapeData["start"][0], shapeData["start"][1], shapeData["start"][2]);
            if (shapeData.contains("diff") && shapeData["diff"].is_array() && shapeData["diff"].size() == 3)
                ray.diff = Vector3(shapeData["diff"][0], shapeData["diff"][1], shapeData["diff"][2]);
            outEntry.localShape = ray;
        }
        else if (shapeType == "Segment")
        {
            SegmentShape segment;
            if (shapeData.contains("start") && shapeData["start"].is_array() && shapeData["start"].size() == 3)
                segment.start = Vector3(shapeData["start"][0], shapeData["start"][1], shapeData["start"][2]);
            if (shapeData.contains("diff") && shapeData["diff"].is_array() && shapeData["diff"].size() == 3)
                segment.diff = Vector3(shapeData["diff"][0], shapeData["diff"][1], shapeData["diff"][2]);
            outEntry.localShape = segment;
        }
        else
        {
            return false;
        }

        outEntry.worldShape = outEntry.localShape;
        return true;
    }
}

/// @brief json形式にシリアライズする
/// @param registry 
/// @param sceneName 
/// @return 
bool Detail::ToJson(RegistryECS* registry, const std::string& sceneName)
{
    if (!registry) return false;

	// jsonファイルのパスを作成
    nlohmann::json rootJson;
    rootJson["entities"] = nlohmann::json::array();

    auto engine = Engine::GetInstance();
    auto renderContext = engine ? engine->GetRenderContext() : nullptr;
    auto modelStore = renderContext ? renderContext->GetModelStore() : nullptr;
    auto textureStore = renderContext ? renderContext->GetTextureStore() : nullptr;

    // カメラの記録（有効なカメラコンポーネントを持つエンティティのみ記録）
    Entity currentCamera = kNullEntity;
    if (auto engine = Engine::GetInstance())
    {
        if (auto cameraSystem = engine->GetCameraSystem())
        {
            Entity cam = cameraSystem->GetCurrentCamera();

            // プレハブのインスタンスやその子孫は保存しない
            if (cam != kNullEntity && registry->HasComponent<CameraComponent>(cam) && !IsPrefabInstanceEntity(registry, cam))
            {
                currentCamera = cam;
            }
        }
    }
    rootJson["currentCamera"] = currentCamera;

    // 有効なすべてのエンティティをシリアライズ
    const auto& activeEntities = registry->GetActiveEntities();
    for (Entity entity : activeEntities)
    {
        // プレハブのインスタンスやその子孫は保存しない
        if (IsPrefabInstanceEntity(registry, entity))
            continue;

        nlohmann::json entityJson;
        entityJson["id"] = entity;
        entityJson["components"] = nlohmann::json::object();

        // Transform3DComponent
        if (registry->HasComponent<Transform3DComponent>(entity))
        {
            auto* c = registry->GetComponent<Transform3DComponent>(entity);
            entityJson["components"]["Transform3DComponent"] = {
                {"position", {c->position.x, c->position.y, c->position.z}},
                {"rotation", {c->rotation.x, c->rotation.y, c->rotation.z}},
                {"scale",    {c->scale.x,    c->scale.y,    c->scale.z}}
            };
        }

        // Transform2DComponent
        if (registry->HasComponent<Transform2DComponent>(entity))
        {
            auto* c = registry->GetComponent<Transform2DComponent>(entity);
            entityJson["components"]["Transform2DComponent"] = {
                { "position",{ c->position.x, c->position.y } },
                { "rotation", c->rotation },
                { "scale",{ c->scale.x,    c->scale.y } }
            };
        }

        // CameraComponent
        if (registry->HasComponent<CameraComponent>(entity))
        {
            auto* c = registry->GetComponent<CameraComponent>(entity);
            entityJson["components"]["CameraComponent"] = {
                { "fov", c->fovY },
                { "nearPlane", c->nearPlane },
                { "farPlane", c->farPlane },
                { "aspectRatio", c->aspectRatio },
                { "orthographicSize", c->orthographicSize },
                { "projectionMode", static_cast<int>(c->projectionMode) }
            };
        }

        // PivotPointComponent
        if (registry->HasComponent<PivotPointComponent>(entity))
        {
            auto* c = registry->GetComponent<PivotPointComponent>(entity);
            entityJson["components"]["PivotPointComponent"] = {
                { "pivotPoint",{ c->pivotPoint.x, c->pivotPoint.y, c->pivotPoint.z } },
                { "length", c->length },
                { "theta", c->theta },
                { "phi", c->phi }
            };
        }

        // RenderPassComponent
        if (registry->HasComponent<RenderPassComponent>(entity))
        {
            auto* c = registry->GetComponent<RenderPassComponent>(entity);
            entityJson["components"]["RenderPassComponent"] = {
                { "priority", c->priority },
                { "isEnabled", c->isEnabled }
            };
        }

        // BlendComponent
        if (registry->HasComponent<BlendComponent>(entity))
        {
            auto* c = registry->GetComponent<BlendComponent>(entity);
            entityJson["components"]["BlendComponent"] = {
                { "blendMode", static_cast<int>(c->blendMode) }
            };
        }

        // SkyboxComponent
        if (registry->HasComponent<SkyboxComponent>(entity))
        {
            auto* c = registry->GetComponent<SkyboxComponent>(entity);
            entityJson["components"]["SkyboxComponent"] = {
                { "isEnabled", c->isEnabled }
            };
        }

        // MeshComponent
        if (registry->HasComponent<MeshComponent>(entity))
        {
            auto* c = registry->GetComponent<MeshComponent>(entity);
            entityJson["components"]["MeshComponent"] = {
                {"meshType", static_cast<int>(c->meshType)}
            };
        }

        // ModelComponent
        std::string entityModelFilePath = "";
        if (registry->HasComponent<ModelComponent>(entity))
        {
            auto* c = registry->GetComponent<ModelComponent>(entity);
            if (modelStore)
            {
                if (auto* modelData = modelStore->GetModelData(c->handle))
                {
                    entityModelFilePath = modelData->filePath;
                }
            }
            entityJson["components"]["ModelComponent"] = {
                { "filePath", entityModelFilePath }
            };
        }

        // NodeComponent
        if (registry->HasComponent<NodeComponent>(entity))
        {
            auto* c = registry->GetComponent<NodeComponent>(entity);
            entityJson["components"]["NodeComponent"] = {
                { "name", c->name },
                { "index", c->index }
            };
        }

        // RenderComponent
        if (registry->HasComponent<RenderComponent>(entity))
        {
            auto* c = registry->GetComponent<RenderComponent>(entity);
            entityJson["components"]["RenderComponent"] = {
                { "isEnabled", c->isEnabled },
                { "priority", c->priority },
                { "passPriority", c->passPriority }
            };
        }

        // MeshDrawComponent
        if (registry->HasComponent<MeshDrawComponent>(entity))
        {
            auto* c = registry->GetComponent<MeshDrawComponent>(entity);
            std::string meshModelPath = "";
            if (modelStore)
            {
                if (auto* modelData = modelStore->GetModelData(c->handle))
                {
                    meshModelPath = modelData->filePath;
                }
            }
            entityJson["components"]["MeshDrawComponent"] = {
                { "filePath", meshModelPath },
                { "meshIndex", c->meshIndex },
                { "rootMeshEntity", c->rootMeshEntity }
            };
        }

        // SpriteComponent
        if (registry->HasComponent<SpriteComponent>(entity))
        {
            auto* c = registry->GetComponent<SpriteComponent>(entity);
            entityJson["components"]["SpriteComponent"] = {
                { "isEnabled", c->isEnabled },
                { "priority", c->priority },
                { "passPriority", c->passPriority },
                { "size",{ c->size.x, c->size.y } },
                { "anchor",{ c->anchor.x, c->anchor.y } },
                { "flipX", c->flipX },
                { "flipY", c->flipY }
            };
        }

        // PrefabRenderComponent
        if (registry->HasComponent<PrefabRenderComponent>(entity))
        {
            auto* c = registry->GetComponent<PrefabRenderComponent>(entity);
            entityJson["components"]["PrefabRenderComponent"] = {
                { "priority", c->priority },
                { "passPriority", c->passPriority },
            };
        }

        // InstanceCountComponent
        if (registry->HasComponent<InstanceCountComponent>(entity))
        {
            auto* c = registry->GetComponent<InstanceCountComponent>(entity);
            entityJson["components"]["InstanceCountComponent"] = {
                { "maxCount", c->maxCount }
            };
        }

        // InstanceDataStructuredBufferComponent
        if (registry->HasComponent<InstanceDataStructuredBufferComponent>(entity))
        {
            auto* c = registry->GetComponent<InstanceDataStructuredBufferComponent>(entity);
            uint32_t maxInstances = 1;

            // StructuredBufferResource の要素数を取得して保存する
            if (auto* resourceStore = renderContext ? renderContext->GetResourceStore() : nullptr)
            {
                // StructuredBufferResource の要素数を取得して保存する
                if (auto* sb = resourceStore->Get<StructuredBufferResource<InstanceDataForGPU>>(c->handle))
                {
                    maxInstances = std::max<uint32_t>(1, sb->GetElementCount());
                }
            }

            entityJson["components"]["InstanceDataStructuredBufferComponent"] = {
                { "maxInstances", maxInstances }
            };
        }

        // PSOComponent
        if (registry->HasComponent<PSOComponent>(entity))
        {
            auto* c = registry->GetComponent<PSOComponent>(entity);
            entityJson["components"]["PSOComponent"] = {
                { "psoName", c->psoName }
            };
        }

        // UVTransformComponent
        if (registry->HasComponent<UVTransformComponent>(entity))
        {
            auto* c = registry->GetComponent<UVTransformComponent>(entity);
            entityJson["components"]["UVTransformComponent"] = {
                { "offset",{ c->offset.x, c->offset.y } },
                { "scale",{ c->scale.x,  c->scale.y } },
                { "radian", c->radian }
            };
        }

        // SkeletonComponent
        if (registry->HasComponent<SkeletonComponent>(entity))
        {
            // SkeletonData側にfilePathがある場合はそちらを優先、なければ同エンティティのModelComponentのパスを使用
            entityJson["components"]["SkeletonComponent"] = {
                { "filePath", entityModelFilePath }
            };
        }

        // AnimationComponent
        if (registry->HasComponent<AnimationComponent>(entity))
        {
            auto* c = registry->GetComponent<AnimationComponent>(entity);
            entityJson["components"]["AnimationComponent"] = {
                { "filePath", entityModelFilePath },
                { "currentTime", c->currentTime },
                { "playbackSpeed", c->playbackSpeed },
                { "isPlaying", c->isPlaying },
                { "isLoop", c->isLoop }
            };
        }

        // GPUリソース系（存在することのみ記録し、ロード時に再生成する）
        if (registry->HasComponent<TransformConstantBufferComponent>(entity))
        {
            entityJson["components"]["TransformConstantBufferComponent"] = nlohmann::json::object();
        }
        if (registry->HasComponent<SpriteTransformConstantBufferComponent>(entity))
        {
            entityJson["components"]["SpriteTransformConstantBufferComponent"] = nlohmann::json::object();
        }
        if (registry->HasComponent<MaterialConstantBufferComponent>(entity))
        {
            entityJson["components"]["MaterialConstantBufferComponent"] = nlohmann::json::object();
        }
        if (registry->HasComponent<SkinningInstanceComponent>(entity))
        {
            entityJson["components"]["SkinningInstanceComponent"] = nlohmann::json::object();
        }
        if (registry->HasComponent<SkinClusterComponent>(entity))
        {
            entityJson["components"]["SkinClusterComponent"] = nlohmann::json::object();
        }

        // MaterialComponent
        if (registry->HasComponent<MaterialComponent>(entity))
        {
            auto* c = registry->GetComponent<MaterialComponent>(entity);
            entityJson["components"]["MaterialComponent"] = {
                {"color", {c->color.x, c->color.y, c->color.z, c->color.w}}
            };
        }

        // HierarchyComponent
        if (registry->HasComponent<HierarchyComponent>(entity))
        {
            auto* c = registry->GetComponent<HierarchyComponent>(entity);

            // 子エンティティの中で、プレハブのインスタンスやその子孫は除外して保存する
            std::vector<Entity> validChildren;
            for (Entity child : c->children)
            {
                if (!IsPrefabInstanceEntity(registry, child))
                {
                    validChildren.push_back(child);
                }
            }

            entityJson["components"]["HierarchyComponent"] = {
                { "parent", c->parent },
                { "children", validChildren }
            };
        }

        // JointHierarchyComponent
        if (registry->HasComponent<JointHierarchyComponent>(entity))
        {
            auto* c = registry->GetComponent<JointHierarchyComponent>(entity);

            // 子エンティティの中で、プレハブのインスタンスやその子孫は除外して保存する
            std::vector<Entity> validChildren;
            for (Entity child : c->children)
            {
                if (!IsPrefabInstanceEntity(registry, child))
                {
                    validChildren.push_back(child);
                }
            }

            entityJson["components"]["JointHierarchyComponent"] = {
                { "parent", c->parent },
                { "children", validChildren }
            };
        }

		// ScriptComponent
		if (registry->HasComponent<ScriptComponent>(entity))
		{
            auto* c = registry->GetComponent<ScriptComponent>(entity);
            auto& scriptJson = entityJson["components"]["ScriptComponent"];

            scriptJson["filePath"] = c->filePath;
            scriptJson["moduleName"] = c->moduleName;
            scriptJson["className"] = c->className;

            scriptJson["savedEntityProperties"] = nlohmann::json::object();
            scriptJson["savedIntProperties"] = nlohmann::json::object();
            scriptJson["savedFloatProperties"] = nlohmann::json::object();
            scriptJson["savedBoolProperties"] = nlohmann::json::object();
            scriptJson["savedVector2Properties"] = nlohmann::json::object();
            scriptJson["savedVector3Properties"] = nlohmann::json::object();
            scriptJson["savedStringProperties"] = nlohmann::json::object();

            for (const auto& [propName, entityValue] : c->savedEntityProperties)
                scriptJson["savedEntityProperties"][propName] = entityValue;

            for (const auto& [propName, intValue] : c->savedIntProperties)
                scriptJson["savedIntProperties"][propName] = intValue;

            for (const auto& [propName, floatValue] : c->savedFloatProperties)
                scriptJson["savedFloatProperties"][propName] = floatValue;

            for (const auto& [propName, boolValue] : c->savedBoolProperties)
                scriptJson["savedBoolProperties"][propName] = boolValue;

            for (const auto& [propName, vector2Value] : c->savedVector2Properties)
                scriptJson["savedVector2Properties"][propName] = { vector2Value.x, vector2Value.y };

            for (const auto& [propName, vector3Value] : c->savedVector3Properties)
                scriptJson["savedVector3Properties"][propName] = { vector3Value.x, vector3Value.y, vector3Value.z };

            for (const auto& [propName, stringValue] : c->savedStringProperties)
                scriptJson["savedStringProperties"][propName] = stringValue;
		}

        // ColliderComponent
        if (registry->HasComponent<ColliderComponent>(entity))
        {
            auto* c = registry->GetComponent<ColliderComponent>(entity);
            auto& colliderCompJson = entityJson["components"]["ColliderComponent"];
            colliderCompJson["colliders"] = nlohmann::json::array();

            for (const auto& entry : c->colliders)
            {
                colliderCompJson["colliders"].push_back(SerializeColliderEntry(entry));
            }
        }



        // BehaviorTreeComponent
        if (registry->HasComponent<BehaviorTreeComponent>(entity))
        {
            auto* c = registry->GetComponent<BehaviorTreeComponent>(entity);
            auto& btJson = entityJson["components"]["BehaviorTreeComponent"];
            btJson["activeKey"] = c->activeKey;
            btJson["entries"] = nlohmann::json::array();

            for (const auto& entry : c->entries)
            {
                nlohmann::json eJson;
                eJson["key"] = entry.key;
                eJson["treeFileName"] = entry.treeFileName;
                eJson["filePath"] = entry.filePath;
                eJson["moduleName"] = entry.moduleName;
                eJson["className"] = entry.className;


                eJson["savedEntityProperties"] = nlohmann::json::object();
                eJson["savedIntProperties"] = nlohmann::json::object();
                eJson["savedFloatProperties"] = nlohmann::json::object();
                eJson["savedBoolProperties"] = nlohmann::json::object();
                eJson["savedVector2Properties"] = nlohmann::json::object();
                eJson["savedVector3Properties"] = nlohmann::json::object();
                eJson["savedStringProperties"] = nlohmann::json::object();

                for (const auto& [propName, entityValue] : entry.savedEntityProperties)
                    eJson["savedEntityProperties"][propName] = entityValue;
                for (const auto& [propName, intValue] : entry.savedIntProperties)
                    eJson["savedIntProperties"][propName] = intValue;
                for (const auto& [propName, floatValue] : entry.savedFloatProperties)
                    eJson["savedFloatProperties"][propName] = floatValue;
                for (const auto& [propName, boolValue] : entry.savedBoolProperties)
                    eJson["savedBoolProperties"][propName] = boolValue;
                for (const auto& [propName, vector2Value] : entry.savedVector2Properties)
                    eJson["savedVector2Properties"][propName] = { vector2Value.x, vector2Value.y };
                for (const auto& [propName, vector3Value] : entry.savedVector3Properties)
                    eJson["savedVector3Properties"][propName] = { vector3Value.x, vector3Value.y, vector3Value.z };
                for (const auto& [propName, stringValue] : entry.savedStringProperties)
                    eJson["savedStringProperties"][propName] = stringValue;
                

                btJson["entries"].push_back(std::move(eJson));
            }
        }

        // ComboTreeComponent
        if (registry->HasComponent<ComboTreeComponent>(entity))
        {
            auto* c = registry->GetComponent<ComboTreeComponent>(entity);
            auto& ctJson = entityJson["components"]["ComboTreeComponent"];
            ctJson["activeKey"] = c->activeKey;
            ctJson["entries"] = nlohmann::json::array();

            for (const auto& entry : c->entries)
            {
                nlohmann::json eJson;
                eJson["key"] = entry.key;
                eJson["treeFileName"] = entry.treeFileName;
                eJson["filePath"] = entry.filePath;
                eJson["moduleName"] = entry.moduleName;
                eJson["className"] = entry.className;

                eJson["savedEntityProperties"] = nlohmann::json::object();
                eJson["savedIntProperties"] = nlohmann::json::object();
                eJson["savedFloatProperties"] = nlohmann::json::object();
                eJson["savedBoolProperties"] = nlohmann::json::object();
                eJson["savedVector2Properties"] = nlohmann::json::object();
                eJson["savedVector3Properties"] = nlohmann::json::object();
                eJson["savedStringProperties"] = nlohmann::json::object();

                for (const auto& [propName, entityValue] : entry.savedEntityProperties)
                    eJson["savedEntityProperties"][propName] = entityValue;
                for (const auto& [propName, intValue] : entry.savedIntProperties)
                    eJson["savedIntProperties"][propName] = intValue;
                for (const auto& [propName, floatValue] : entry.savedFloatProperties)
                    eJson["savedFloatProperties"][propName] = floatValue;
                for (const auto& [propName, boolValue] : entry.savedBoolProperties)
                    eJson["savedBoolProperties"][propName] = boolValue;
                for (const auto& [propName, vector2Value] : entry.savedVector2Properties)
                    eJson["savedVector2Properties"][propName] = { vector2Value.x, vector2Value.y };
                for (const auto& [propName, vector3Value] : entry.savedVector3Properties)
                    eJson["savedVector3Properties"][propName] = { vector3Value.x, vector3Value.y, vector3Value.z };
                for (const auto& [propName, stringValue] : entry.savedStringProperties)
                    eJson["savedStringProperties"][propName] = stringValue;

                ctJson["entries"].push_back(std::move(eJson));
            }
        }

        // TagComponent
        if (registry->HasComponent<TagComponent>(entity))
        {
            auto* c = registry->GetComponent<TagComponent>(entity);
            entityJson["components"]["TagComponent"] = {
                { "tag", c->tag }
            };
        }

		// TextureComponent
        if (registry->HasComponent<TextureComponent>(entity))
        {
            auto* c = registry->GetComponent<TextureComponent>(entity);
            std::string filePath = c->filePath;

            // MeshDrawComponentを持たない場合、TextureStoreからファイルパスを取得する
            if (filePath.empty() && textureStore && !registry->HasComponent<MeshDrawComponent>(entity))
            {
                filePath = textureStore->GetFilePath(c->handle);
            }

            entityJson["components"]["TextureComponent"] = {
                { "filePath", filePath }
            };
        }

		// CubemapComponent
        if (registry->HasComponent<CubemapComponent>(entity))
        {
			auto* c = registry->GetComponent<CubemapComponent>(entity);
			entityJson["components"]["CubemapComponent"]["filePath"] = c->filePath;
        }

		// AudioComponent
        if (registry->HasComponent<AudioComponent>(entity))
        {
			auto* c = registry->GetComponent<AudioComponent>(entity);
			entityJson["components"]["AudioComponent"]["filePath"] = c->filePath;
			entityJson["components"]["AudioComponent"]["volume"] = c->volume;
			entityJson["components"]["AudioComponent"]["pitch"] = c->pitch;
			entityJson["components"]["AudioComponent"]["isLoop"] = c->isLoop;
			entityJson["components"]["AudioComponent"]["allowOverlap"] = c->allowOverlap;
        }

        // GravityComponent
        if (registry->HasComponent<GravityComponent>(entity))
        {
            auto* c = registry->GetComponent<GravityComponent>(entity);
            entityJson["components"]["GravityComponent"]["useGravity"] = c->useGravity;
            entityJson["components"]["GravityComponent"]["gravity"] = c->gravity;
            entityJson["components"]["GravityComponent"]["maxFallSpeed"] = c->maxFallSpeed;
            entityJson["components"]["GravityComponent"]["maxSlopeCos"] = c->maxSlopeCos;
            entityJson["components"]["GravityComponent"]["groundStickSpeed"] = c->groundStickSpeed;
        }

        // WorldTimeComponent
        if (registry->HasComponent<WorldTimeComponent>(entity))
        {
            auto* c = registry->GetComponent<WorldTimeComponent>(entity);
            entityJson["components"]["WorldTimeComponent"] = {
                { "currentHour", c->currentHour },
                { "dayCount", c->dayCount },
                { "dayLengthSeconds", c->dayLengthSeconds },
                { "timeScale", c->timeScale },
                { "isPaused", c->isPaused }
            };
        }

        // ShakeComponent
        if (registry->HasComponent<ShakeComponent>(entity))
        {
            auto* c = registry->GetComponent<ShakeComponent>(entity);
            entityJson["components"]["ShakeComponent"] = {
                { "intensity", c->intensity },
                { "duration", c->duration },
                { "waveType", static_cast<int>(c->waveType) },
                { "frequency", c->frequency },
                { "fadeInRatio", c->fadeInRatio },
                { "fadeOutRatio", c->fadeOutRatio },
                { "curvePower", c->curvePower },
                { "axisScale",{ c->axisScale.x, c->axisScale.y, c->axisScale.z } }
            };
        }

        // DirectionalLightComponent
        if (registry->HasComponent<DirectionalLightComponent>(entity))
        {
            auto* c = registry->GetComponent<DirectionalLightComponent>(entity);
            entityJson["components"]["DirectionalLightComponent"] = {
                { "direction",{ c->direction.x, c->direction.y, c->direction.z } },
                { "color",{ c->color.x, c->color.y, c->color.z } },
                { "intensity", c->intensity }
            };
        }

        // PointLightComponent
        if (registry->HasComponent<PointLightComponent>(entity))
        {
            auto* c = registry->GetComponent<PointLightComponent>(entity);
            entityJson["components"]["PointLightComponent"] = {
                { "position",{ c->position.x, c->position.y, c->position.z } },
                { "color",{ c->color.x, c->color.y, c->color.z } },
                { "intensity", c->intensity },
                { "radius", c->radius },
                { "decay", c->decay }
            };
        }

        // SpotLightComponent
        if (registry->HasComponent<SpotLightComponent>(entity))
        {
            auto* c = registry->GetComponent<SpotLightComponent>(entity);
            entityJson["components"]["SpotLightComponent"] = {
                { "position",{ c->position.x, c->position.y, c->position.z } },
                { "direction",{ c->direction.x, c->direction.y, c->direction.z } },
                { "color",{ c->color.x, c->color.y, c->color.z } },
                { "intensity", c->intensity },
                { "distance", c->distance },
                { "decay", c->decay },
                { "cosAngle", c->cosAngle },
                { "cosFalloffStart", c->cosFalloffStart }
            };
        }

        rootJson["entities"].push_back(entityJson);
    }

    // 保存先ディレクトリの作成確認
    std::filesystem::create_directories("./Assets/Data/ECS");
    std::filesystem::create_directories("./Cooked/Data/ECS");

	// JSONファイルとして保存
    std::string jsonPath = "./Assets/Data/ECS/" + sceneName + ".json";
    std::ofstream jsonFile(jsonPath);
    if (jsonFile.is_open())
    {
        jsonFile << rootJson.dump(4); // インデント付きで保存
        jsonFile.close();
    }

	// バイナリファイルとして保存
    std::string binPath = "./Cooked/Data/ECS/" + sceneName + ".bin";
    std::ofstream binFile(binPath, std::ios::binary);
    if (binFile.is_open())
    {
        // MessagePack形式でバイナリデータ化
        std::vector<uint8_t> binaryData = nlohmann::json::to_msgpack(rootJson);
        binFile.write(reinterpret_cast<const char*>(binaryData.data()), binaryData.size());
        binFile.close();
    }

    return true;
}

/// @brief jsonファイルからロードする
/// @param registry 
/// @param sceneName 
/// @return 
bool Detail::LoadJson(RegistryECS* registry, const std::string& sceneName)
{
	// jsonファイルのパスを作成
    std::string jsonPath = "./Assets/Data/ECS/" + sceneName + ".json";
    std::ifstream jsonFile(jsonPath);
    if (!jsonFile.is_open()) return false;

	// JSONファイルを読み込む
    nlohmann::json rootJson;
    jsonFile >> rootJson;
    jsonFile.close();
    
	return Deserialize(registry, rootJson);
}

/// @brief バイナリファイルからロードする
/// @param registry 
/// @param sceneName 
/// @return 
bool Detail::LoadBin(RegistryECS* registry, const std::string& sceneName)
{
	// バイナリファイルのパスを作成
    std::string binPath = "./Cooked/Data/ECS/" + sceneName + ".bin";
    std::ifstream binFile(binPath, std::ios::binary);
    if (!binFile.is_open()) return false;

	// バイナリファイルを読み込む
    std::vector<uint8_t> binaryData((std::istreambuf_iterator<char>(binFile)), std::istreambuf_iterator<char>());
    binFile.close();

	// MessagePack形式のバイナリデータをJSONに変換
    nlohmann::json rootJson = nlohmann::json::from_msgpack(binaryData);

    return Deserialize(registry, rootJson);
}

/// @brief jsonデータからのエンティティ／コンポーネント再構築処理
/// @param registry 
/// @param rootJson 
/// @return 
bool Detail::Deserialize(RegistryECS* registry, const nlohmann::json& rootJson)
{
    if (!rootJson.contains("entities")) return false;

    auto engine = Engine::GetInstance();
    auto renderContext = engine ? engine->GetRenderContext() : nullptr;
    auto resourceStore = renderContext ? renderContext->GetResourceStore() : nullptr;
    auto uploadBufferAllocator = resourceStore ? resourceStore->GetUploadBufferAllocator() : nullptr;
    auto modelStore = renderContext ? renderContext->GetModelStore() : nullptr;
    auto textureStore = renderContext ? renderContext->GetTextureStore() : nullptr;
    auto skeletonStore = renderContext ? renderContext->GetSkeletonStore() : nullptr;
    auto animationStore = renderContext ? renderContext->GetAnimationStore() : nullptr;
    auto skinInstanceStore = renderContext ? renderContext->GetSkinningInstanceStore() : nullptr;
    auto skinClusterStore = renderContext ? renderContext->GetSkinClusterStore() : nullptr;
    int32_t maxBufferCount = engine ? engine->GetMaxBufferCount() : 0;

    // 古いエンティティIDから新しいエンティティIDへの対応表
    std::unordered_map<Entity, Entity> idMap;

    // エンティティの事前生成とIDマッピングの作成
    for (const auto& entityJson : rootJson["entities"])
    {
        Entity oldId = entityJson["id"];
        Entity newId = registry->CreateEntity();
        idMap[oldId] = newId;
    }


    auto device = renderContext ? renderContext->GetCore()->GetDevice() : nullptr;
    auto commandList = renderContext ? renderContext->GetCommand()->GetCommandList() : nullptr;
    auto heap = renderContext ? renderContext->GetHeap() : nullptr;


    // コンポーネントの復元
    for (const auto& entityJson : rootJson["entities"])
    {
        Entity newId = idMap[entityJson["id"]];
        const auto& componentsJson = entityJson["components"];

        // Transform3DComponent の復元
        if (componentsJson.contains("Transform3DComponent"))
        {
            Transform3DComponent comp;
            const auto& cJson = componentsJson["Transform3DComponent"];
            comp.position = Vector3(cJson["position"][0], cJson["position"][1], cJson["position"][2]);
            comp.rotation = Vector3(cJson["rotation"][0], cJson["rotation"][1], cJson["rotation"][2]);
            comp.scale = Vector3(cJson["scale"][0], cJson["scale"][1], cJson["scale"][2]);
            registry->AddComponent<Transform3DComponent>(newId, comp);
        }

        // Transform2DComponent の復元
        if (componentsJson.contains("Transform2DComponent"))
        {
            Transform2DComponent comp;
            const auto& cJson = componentsJson["Transform2DComponent"];
            comp.position = Vector2(cJson["position"][0], cJson["position"][1]);
            comp.rotation = cJson["rotation"];
            comp.scale = Vector2(cJson["scale"][0], cJson["scale"][1]);
            registry->AddComponent<Transform2DComponent>(newId, comp);
        }

        // CameraComponent の復元
        if (componentsJson.contains("CameraComponent"))
        {
            CameraComponent comp;
            const auto& cJson = componentsJson["CameraComponent"];
            comp.fovY = cJson["fov"];
            comp.nearPlane = cJson["nearPlane"];
            comp.farPlane = cJson["farPlane"];
            comp.aspectRatio = cJson["aspectRatio"];
            comp.orthographicSize = cJson["orthographicSize"];
            comp.projectionMode = static_cast<ProjectionMode>(cJson["projectionMode"]);
            registry->AddComponent<CameraComponent>(newId, comp);
        }

        // PivotPointComponent の復元
        if (componentsJson.contains("PivotPointComponent"))
        {
            PivotPointComponent comp;
            const auto& cJson = componentsJson["PivotPointComponent"];
            comp.pivotPoint = Vector3(cJson["pivotPoint"][0], cJson["pivotPoint"][1], cJson["pivotPoint"][2]);
            comp.length = cJson["length"];
            comp.theta = cJson["theta"];
            comp.phi = cJson["phi"];
            registry->AddComponent<PivotPointComponent>(newId, comp);
        }

        // RenderPassComponent の復元
        if (componentsJson.contains("RenderPassComponent"))
        {
            RenderPassComponent comp;
            comp.priority = componentsJson["RenderPassComponent"]["priority"];
            comp.isEnabled = componentsJson["RenderPassComponent"]["isEnabled"];
            registry->AddComponent<RenderPassComponent>(newId, comp);
        }

        // BlendComponent の復元
        if (componentsJson.contains("BlendComponent"))
        {
            BlendComponent comp;
            comp.blendMode = static_cast<BlendMode>(componentsJson["BlendComponent"]["blendMode"]);
            registry->AddComponent<BlendComponent>(newId, comp);
        }

        // SkyboxComponent の復元
        if (componentsJson.contains("SkyboxComponent"))
        {
            SkyboxComponent comp;
            comp.isEnabled = componentsJson["SkyboxComponent"]["isEnabled"];
            registry->AddComponent<SkyboxComponent>(newId, comp);
        }

        // MaterialComponent の復元
        if (componentsJson.contains("MaterialComponent"))
        {
            MaterialComponent comp;
            auto color = componentsJson["MaterialComponent"]["color"];
            comp.color = Vector4(color[0], color[1], color[2], color[3]);
            registry->AddComponent<MaterialComponent>(newId, comp);
        }

		// MeshComponent の復元
		if (componentsJson.contains("MeshComponent"))
		{
			MeshComponent comp;
			comp.meshType = static_cast<Detail::ProceduralMeshType>(componentsJson["MeshComponent"]["meshType"]);
			registry->AddComponent<MeshComponent>(newId, comp);
		}

        // ModelComponent の復元
        if (componentsJson.contains("ModelComponent"))
        {
            ModelComponent comp;
            std::string filePath = componentsJson["ModelComponent"].value("filePath", "");
            if (!filePath.empty() && engine)
            {
                // ※プロジェクトのロード関数名に合わせて調整してください（例: modelStore->Load(filePath) 等）
                comp.handle = engine->LoadModel(filePath);
            }
            registry->AddComponent<ModelComponent>(newId, comp);
        }

        // NodeComponent の復元
        if (componentsJson.contains("NodeComponent"))
        {
            NodeComponent comp;
            const auto& cJson = componentsJson["NodeComponent"];
            comp.name = cJson.value("name", "");
            comp.index = cJson.value("index", 0);
            registry->AddComponent<NodeComponent>(newId, comp);
        }

        // RenderComponent の復元
        if (componentsJson.contains("RenderComponent"))
        {
            RenderComponent comp;
            const auto& cJson = componentsJson["RenderComponent"];
            comp.isEnabled = cJson.value("isEnabled", true);
            comp.priority = cJson.value("priority", 0);
            comp.passPriority = cJson.value("passPriority", 0);
            registry->AddComponent<RenderComponent>(newId, comp);
        }

        // MeshDrawComponent の復元
        if (componentsJson.contains("MeshDrawComponent"))
        {
            const auto& cJson = componentsJson["MeshDrawComponent"];
            MeshDrawComponent comp(cJson.value("meshIndex", 0));

            std::string filePath = cJson.value("filePath", "");
            if (!filePath.empty() && engine)
            {
                // ※プロジェクトのロード関数名に合わせて調整してください
                comp.handle = engine->LoadModel(filePath);
            }

            Entity oldRoot = cJson.value("rootMeshEntity", kNullEntity);
            if (oldRoot != kNullEntity && idMap.find(oldRoot) != idMap.end())
            {
                comp.rootMeshEntity = idMap[oldRoot];
            }
            else
            {
                comp.rootMeshEntity = kNullEntity;
            }

            registry->AddComponent<MeshDrawComponent>(newId, comp);
        }

        // SpriteComponent の復元
        if (componentsJson.contains("SpriteComponent"))
        {
            SpriteComponent comp;
            const auto& cJson = componentsJson["SpriteComponent"];
            comp.isEnabled = cJson.value("isEnabled", true);
            comp.priority = cJson.value("priority", 0);
            comp.passPriority = cJson.value("passPriority", 0);
            if (cJson.contains("size") && cJson["size"].is_array() && cJson["size"].size() == 2)
            {
                comp.size = Vector2(cJson["size"][0].get<float>(), cJson["size"][1].get<float>());
            }
            if (cJson.contains("anchor") && cJson["anchor"].is_array() && cJson["anchor"].size() == 2)
            {
                comp.anchor = Vector2(cJson["anchor"][0].get<float>(), cJson["anchor"][1].get<float>());
            }
            comp.flipX = cJson.value("flipX", false);
            comp.flipY = cJson.value("flipY", false);
            registry->AddComponent<SpriteComponent>(newId, comp);
        }


        // PrefabRenderComponent の復元
        if (componentsJson.contains("PrefabRenderComponent"))
        {
            PrefabRenderComponent comp;
            const auto& cJson = componentsJson["PrefabRenderComponent"];
            comp.priority = cJson.value("priority", 0);
            comp.passPriority = cJson.value("passPriority", 0);
            registry->AddComponent<PrefabRenderComponent>(newId, comp);
        }

        // InstanceCountComponent の復元
        if (componentsJson.contains("InstanceCountComponent"))
        {
            uint32_t maxCount = componentsJson["InstanceCountComponent"].value("maxCount", 0u);
            registry->AddComponent<InstanceCountComponent>(newId, InstanceCountComponent(maxCount));
        }

        // InstanceDataStructuredBufferComponent の再生成
        if (componentsJson.contains("InstanceDataStructuredBufferComponent") && resourceStore && uploadBufferAllocator && device && heap)
        {
            // maxInstances を取得（0の場合は1にする）
            uint32_t maxInstances = componentsJson["InstanceDataStructuredBufferComponent"].value("maxInstances", 1u);
            if (maxInstances == 0) maxInstances = 1;

            // StructuredBufferResource<TransformDataForGPU> を作成してハンドルを取得
            uint32_t sbHandle = resourceStore->Create<StructuredBufferResource<InstanceDataForGPU>>(uploadBufferAllocator, device, heap, maxInstances, maxBufferCount);

            // InstanceDataStructuredBufferComponent を追加
            registry->AddComponent<InstanceDataStructuredBufferComponent>(newId, InstanceDataStructuredBufferComponent(sbHandle));
        }


        // PSOComponent の復元
        if (componentsJson.contains("PSOComponent"))
        {
            std::string psoName = componentsJson["PSOComponent"].value("psoName", "Default_Render3D");
            registry->AddComponent<PSOComponent>(newId, PSOComponent(psoName));
        }

        // UVTransformComponent の復元
        if (componentsJson.contains("UVTransformComponent"))
        {
            UVTransformComponent comp;
            const auto& cJson = componentsJson["UVTransformComponent"];
            comp.offset = Vector2(cJson["offset"][0], cJson["offset"][1]);
            comp.scale = Vector2(cJson["scale"][0], cJson["scale"][1]);
            comp.radian = cJson.value("radian", 0.0f);
            registry->AddComponent<UVTransformComponent>(newId, comp);
        }

        // SkeletonComponent の復元
        if (componentsJson.contains("SkeletonComponent"))
        {
            SkeletonComponent comp;
            std::string filePath = componentsJson["SkeletonComponent"].value("filePath", "");
            if (!filePath.empty() && skeletonStore)
            {
                comp.handle = skeletonStore->Load(filePath);
                if (auto* skeletonData = skeletonStore->GetSkeletonData(comp.handle))
                {
                    comp.pose.Initialize(skeletonData->skeleton);
                }
            }
            registry->AddComponent<SkeletonComponent>(newId, comp);
        }

        // AnimationComponent の復元
        if (componentsJson.contains("AnimationComponent"))
        {
            AnimationComponent comp;
            const auto& cJson = componentsJson["AnimationComponent"];
            std::string filePath = cJson.value("filePath", "");
            if (!filePath.empty() && animationStore)
            {
                comp.handle = animationStore->Load(filePath);
            }
            comp.currentTime = cJson.value("currentTime", 0.0f);
            comp.playbackSpeed = cJson.value("playbackSpeed", 1.0f);
            comp.isPlaying = cJson.value("isPlaying", true);
            comp.isLoop = cJson.value("isLoop", true);
            registry->AddComponent<AnimationComponent>(newId, comp);
        }

        // TransformConstantBufferComponent の再生成
        if (componentsJson.contains("TransformConstantBufferComponent") && resourceStore && uploadBufferAllocator)
        {
            registry->AddComponent<TransformConstantBufferComponent>(newId, TransformConstantBufferComponent(
                resourceStore->Create<ConstantBufferResource<TransformDataForGPU>>(uploadBufferAllocator, maxBufferCount)));
        }

        // SpriteTransformConstantBufferComponent の再生成
        if (componentsJson.contains("SpriteTransformConstantBufferComponent") && resourceStore && uploadBufferAllocator)
        {
            registry->AddComponent<SpriteTransformConstantBufferComponent>(newId, SpriteTransformConstantBufferComponent(
                resourceStore->Create<ConstantBufferResource<Render2DTransformDataForGPU>>(uploadBufferAllocator, maxBufferCount)));
        }

        // MaterialConstantBufferComponent の再生成
        if (componentsJson.contains("MaterialConstantBufferComponent") && resourceStore && uploadBufferAllocator)
        {
            registry->AddComponent<MaterialConstantBufferComponent>(newId, MaterialConstantBufferComponent(
                resourceStore->Create<ConstantBufferResource<UnLightingMaterialDataForGPU>>(uploadBufferAllocator, maxBufferCount)));
        }

		// ScriptComponent の復元
        if (componentsJson.contains("ScriptComponent"))
        {
            const auto& scriptJson = componentsJson["ScriptComponent"];
            ScriptComponent comp(Detail::ScriptHandle::Invalid());
            comp.filePath = scriptJson.value("filePath", "");
            comp.moduleName = scriptJson.value("moduleName", "");
            comp.className = scriptJson.value("className", "");
            comp.handle = engine ? engine->BuildScriptModule(comp.moduleName, comp.className, comp.filePath) : Detail::ScriptHandle::Invalid();

            // Entity型（IDの再マッピングを行う）
            if (scriptJson.contains("savedEntityProperties") && scriptJson["savedEntityProperties"].is_object())
            {
                for (const auto& [propName, entityValue] : scriptJson["savedEntityProperties"].items())
                {
                    Entity oldEntity = entityValue.get<Entity>();
                    if (oldEntity != kNullEntity && idMap.find(oldEntity) != idMap.end())
                    {
                        comp.savedEntityProperties[propName] = idMap[oldEntity];
                    }
                    else
                    {
                        comp.savedEntityProperties[propName] = kNullEntity;
                    }
                }
            }

            // int型
            if (scriptJson.contains("savedIntProperties") && scriptJson["savedIntProperties"].is_object())
            {
                for (const auto& [propName, intValue] : scriptJson["savedIntProperties"].items())
                {
                    comp.savedIntProperties[propName] = intValue.get<int>();
                }
            }

            // float型
            if (scriptJson.contains("savedFloatProperties") && scriptJson["savedFloatProperties"].is_object())
            {
                for (const auto& [propName, floatValue] : scriptJson["savedFloatProperties"].items())
                {
                    comp.savedFloatProperties[propName] = floatValue.get<float>();
                }
            }

            // bool型
            if (scriptJson.contains("savedBoolProperties") && scriptJson["savedBoolProperties"].is_object())
            {
                for (const auto& [propName, boolValue] : scriptJson["savedBoolProperties"].items())
                {
                    comp.savedBoolProperties[propName] = boolValue.get<bool>();
                }
            }

            // Vector2型
            if (scriptJson.contains("savedVector2Properties") && scriptJson["savedVector2Properties"].is_object())
            {
                for (const auto& [propName, vector2Value] : scriptJson["savedVector2Properties"].items())
                {
                    comp.savedVector2Properties[propName] = Vector2(
                        vector2Value[0].get<float>(),
                        vector2Value[1].get<float>()
                    );
                }
            }

            // Vector3型
            if (scriptJson.contains("savedVector3Properties") && scriptJson["savedVector3Properties"].is_object())
            {
                for (const auto& [propName, vector3Value] : scriptJson["savedVector3Properties"].items())
                {
                    comp.savedVector3Properties[propName] = Vector3(
                        vector3Value[0].get<float>(),
                        vector3Value[1].get<float>(),
                        vector3Value[2].get<float>()
                    );
                }
            }

            // string型
            if (scriptJson.contains("savedStringProperties") && scriptJson["savedStringProperties"].is_object())
            {
                for (const auto& [propName, stringValue] : scriptJson["savedStringProperties"].items())
                {
                    comp.savedStringProperties[propName] = stringValue.get<std::string>();
                }
            }

            registry->AddComponent<ScriptComponent>(newId, comp);
        }

        // ColliderComponent
        if (componentsJson.contains("ColliderComponent"))
        {
            ColliderComponent comp;
            comp.colliders.clear(); // コンストラクタで追加されるデフォルト要素をクリア

            const auto& cJson = componentsJson["ColliderComponent"];

            if (cJson.contains("colliders") && cJson["colliders"].is_array())
            {
                // 新形式（複数コライダー配列）
                for (const auto& entryJson : cJson["colliders"])
                {
                    ColliderEntry entry;
                    if (DeserializeColliderEntry(entryJson, entry))
                    {
                        comp.AddCollider(entry);
                    }
                }

                // 新形式のColliderComponentを追加
                registry->AddComponent<ColliderComponent>(newId, comp);
            }
            else
            {
                // 旧形式（単一コライダー）との後方互換ロード
                ColliderEntry entry;
                if (DeserializeColliderEntry(cJson, entry))
                {
                    comp.AddCollider(entry);
                    registry->AddComponent<ColliderComponent>(newId, comp);
                }
            }
        }

        // BehaviorTreeComponent の復元
        if (componentsJson.contains("BehaviorTreeComponent"))
        {
            const auto& btJson = componentsJson["BehaviorTreeComponent"];
            BehaviorTreeComponent comp;
            comp.activeKey = btJson.value("activeKey", "");

            // entriesの復元
            if (btJson.contains("entries") && btJson["entries"].is_array())
            {
                for (const auto& entryJson : btJson["entries"])
                {
                    BehaviorTreeEntry entry;
                    entry.key = entryJson.value("key", "");
                    entry.treeFileName = entryJson.value("treeFileName", "");
                    entry.filePath = entryJson.value("filePath", "");
                    entry.moduleName = entryJson.value("moduleName", "");
                    entry.className = entryJson.value("className", "");

                    // スクリプトハンドルの復元
                    if (engine && !entry.filePath.empty())
                    {
                        entry.aiScriptHandle = engine->BuildScriptModule(entry.moduleName, entry.className, entry.filePath);
                    }

                    // Entity型（IDの再マッピングを行う）
                    if (entryJson.contains("savedEntityProperties") && entryJson["savedEntityProperties"].is_object())
                    {
                        for (const auto& [propName, entityValue] : entryJson["savedEntityProperties"].items())
                        {
                            Entity oldEntity = entityValue.get<Entity>();
                            if (oldEntity != kNullEntity && idMap.find(oldEntity) != idMap.end())
                            {
                                entry.savedEntityProperties[propName] = idMap[oldEntity];
                            }
                            else
                            {
                                entry.savedEntityProperties[propName] = kNullEntity;
                            }
                        }
                    }

                    // int型
                    if (entryJson.contains("savedIntProperties") && entryJson["savedIntProperties"].is_object())
                    {
                        for (const auto& [propName, intValue] : entryJson["savedIntProperties"].items())
                        {
                            entry.savedIntProperties[propName] = intValue.get<int>();
                        }
                    }

                    // float型
                    if (entryJson.contains("savedFloatProperties") && entryJson["savedFloatProperties"].is_object())
                    {
                        for (const auto& [propName, floatValue] : entryJson["savedFloatProperties"].items())
                        {
                            entry.savedFloatProperties[propName] = floatValue.get<float>();
                        }
                    }

                    // bool型
                    if (entryJson.contains("savedBoolProperties") && entryJson["savedBoolProperties"].is_object())
                    {
                        for (const auto& [propName, boolValue] : entryJson["savedBoolProperties"].items())
                        {
                            entry.savedBoolProperties[propName] = boolValue.get<bool>();
                        }
                    }

                    // Vector2型
                    if (entryJson.contains("savedVector2Properties") && entryJson["savedVector2Properties"].is_object())
                    {
                        for (const auto& [propName, vector2Value] : entryJson["savedVector2Properties"].items())
                        {
                            entry.savedVector2Properties[propName] = Vector2(
                                vector2Value[0].get<float>(),
                                vector2Value[1].get<float>()
                            );
                        }
                    }

                    // Vector3型
                    if (entryJson.contains("savedVector3Properties") && entryJson["savedVector3Properties"].is_object())
                    {
                        for (const auto& [propName, vector3Value] : entryJson["savedVector3Properties"].items())
                        {
                            entry.savedVector3Properties[propName] = Vector3(
                                vector3Value[0].get<float>(),
                                vector3Value[1].get<float>(),
                                vector3Value[2].get<float>()
                            );
                        }
                    }

                    // string型
                    if (entryJson.contains("savedStringProperties") && entryJson["savedStringProperties"].is_object())
                    {
                        for (const auto& [propName, stringValue] : entryJson["savedStringProperties"].items())
                        {
                            entry.savedStringProperties[propName] = stringValue.get<std::string>();
                        }
                    }

                    // エントリを追加
                    comp.entries.push_back(std::move(entry));
                }
            }

            // entriesのキーが空または重複していないかチェック
            for (size_t i = 0; i < comp.entries.size(); ++i)
            {
                const std::string& k = comp.entries[i].key;
                if (k.empty() || comp.HasKey(k, static_cast<int>(i)))
                {
                    if (engine)
                    {
                        engine->Log(LogLevel::Warning, "BehaviorTreeComponent のツリー名が空または重複しています: \"" + k + "\" (Entity ID: " + std::to_string(newId) + ")");
                    }
                }
            }

            // activeKey が entries に存在しない場合、最初のエントリのキーを activeKey に設定
            if (!comp.activeKey.empty() && !comp.FindEntry(comp.activeKey))
            {
                if (engine)
                {
                    engine->Log(LogLevel::Warning, "BehaviorTreeComponent の activeKey が entries に見つかりません: \"" + comp.activeKey + "\"");
                }
                if (!comp.entries.empty())
                {
                    comp.activeKey = comp.entries.front().key;
                }
            }

            registry->AddComponent<BehaviorTreeComponent>(newId, comp);
        }

        // ComboTreeComponent の復元
        if (componentsJson.contains("ComboTreeComponent"))
        {
            const auto& ctJson = componentsJson["ComboTreeComponent"];
            ComboTreeComponent comp;
            comp.activeKey = ctJson.value("activeKey", "");

            // entriesの復元
            if (ctJson.contains("entries") && ctJson["entries"].is_array())
            {
                for (const auto& entryJson : ctJson["entries"])
                {
                    ComboTreeEntry entry;
                    entry.key = entryJson.value("key", "");
                    entry.treeFileName = entryJson.value("treeFileName", "");
                    entry.filePath = entryJson.value("filePath", "");
                    entry.moduleName = entryJson.value("moduleName", "");
                    entry.className = entryJson.value("className", "");

                    // スクリプトハンドルの復元
                    if (engine && !entry.filePath.empty())
                    {
                        entry.comboScriptHandle = engine->BuildScriptModule(entry.moduleName, entry.className, entry.filePath);
                    }

                    // Entity型（IDの再マッピングを行う）
                    if (entryJson.contains("savedEntityProperties") && entryJson["savedEntityProperties"].is_object())
                    {
                        for (const auto& [propName, entityValue] : entryJson["savedEntityProperties"].items())
                        {
                            Entity oldEntity = entityValue.get<Entity>();
                            if (oldEntity != kNullEntity && idMap.find(oldEntity) != idMap.end())
                            {
                                entry.savedEntityProperties[propName] = idMap[oldEntity];
                            }
                            else
                            {
                                entry.savedEntityProperties[propName] = kNullEntity;
                            }
                        }
                    }

                    // int型
                    if (entryJson.contains("savedIntProperties") && entryJson["savedIntProperties"].is_object())
                    {
                        for (const auto& [propName, intValue] : entryJson["savedIntProperties"].items())
                        {
                            entry.savedIntProperties[propName] = intValue.get<int>();
                        }
                    }

                    // float型
                    if (entryJson.contains("savedFloatProperties") && entryJson["savedFloatProperties"].is_object())
                    {
                        for (const auto& [propName, floatValue] : entryJson["savedFloatProperties"].items())
                        {
                            entry.savedFloatProperties[propName] = floatValue.get<float>();
                        }
                    }

                    // bool型
                    if (entryJson.contains("savedBoolProperties") && entryJson["savedBoolProperties"].is_object())
                    {
                        for (const auto& [propName, boolValue] : entryJson["savedBoolProperties"].items())
                        {
                            entry.savedBoolProperties[propName] = boolValue.get<bool>();
                        }
                    }

                    // Vector2型
                    if (entryJson.contains("savedVector2Properties") && entryJson["savedVector2Properties"].is_object())
                    {
                        for (const auto& [propName, vector2Value] : entryJson["savedVector2Properties"].items())
                        {
                            entry.savedVector2Properties[propName] = Vector2(
                                vector2Value[0].get<float>(),
                                vector2Value[1].get<float>()
                            );
                        }
                    }

                    // Vector3型
                    if (entryJson.contains("savedVector3Properties") && entryJson["savedVector3Properties"].is_object())
                    {
                        for (const auto& [propName, vector3Value] : entryJson["savedVector3Properties"].items())
                        {
                            entry.savedVector3Properties[propName] = Vector3(
                                vector3Value[0].get<float>(),
                                vector3Value[1].get<float>(),
                                vector3Value[2].get<float>()
                            );
                        }
                    }

                    // string型
                    if (entryJson.contains("savedStringProperties") && entryJson["savedStringProperties"].is_object())
                    {
                        for (const auto& [propName, stringValue] : entryJson["savedStringProperties"].items())
                        {
                            entry.savedStringProperties[propName] = stringValue.get<std::string>();
                        }
                    }

                    comp.entries.push_back(std::move(entry));
                }
            }

            // entriesのキーが空または重複していないかチェック
            for (size_t i = 0; i < comp.entries.size(); ++i)
            {
                const std::string& k = comp.entries[i].key;
                if (k.empty() || comp.HasKey(k, static_cast<int>(i)))
                {
                    if (engine)
                    {
                        engine->Log(LogLevel::Warning, "ComboTreeComponent のツリー名が空または重複しています: \"" + k + "\" (Entity ID: " + std::to_string(newId) + ")");
                    }
                }
            }

            // activeKey が entries に存在しない場合、最初のエントリのキーを activeKey に設定
            if (!comp.activeKey.empty() && !comp.FindEntry(comp.activeKey))
            {
                if (engine)
                {
                    engine->Log(LogLevel::Warning, "ComboTreeComponent の activeKey が entries に見つかりません: \"" + comp.activeKey + "\"");
                }
                if (!comp.entries.empty())
                {
                    comp.activeKey = comp.entries.front().key;
                }
            }

            registry->AddComponent<ComboTreeComponent>(newId, comp);
        }

        // TagComponent の復元
        if (componentsJson.contains("TagComponent"))
        {
            TagComponent comp;
            comp.tag = componentsJson["TagComponent"]["tag"];
            registry->AddComponent<TagComponent>(newId, comp);
        }

		// TextureComponent の復元
        if (componentsJson.contains("TextureComponent"))
        {
            TextureComponent comp(Detail::TextureHandle::Invalid());
            comp.filePath = componentsJson["TextureComponent"].value("filePath", "");

            // ファイルパスが空でない場合、テクスチャをロードする
            if (!comp.filePath.empty())
            {
                if (textureStore && heap && device && commandList)
                {
                    // 未ロードのメタデータスロットを再利用しつつ実データをGPUへアップロードしてロードする
                    comp.handle = textureStore->Load(comp.filePath, heap, device, commandList);
                }
                else if (engine)
                {
                    comp.handle = engine->LoadTexture(comp.filePath);
                }
            }

            // スプライト等（MeshDrawComponent 非所持）で無効なままならデフォルトテクスチャへフォールバック
            if (!comp.handle.IsValid() && textureStore && !componentsJson.contains("MeshDrawComponent"))
            {
                comp.handle = textureStore->GetDefaultTextureHandle();
            }

            registry->AddComponent<TextureComponent>(newId, comp);
        }

		// CubemapComponent の復元
        if (componentsJson.contains("CubemapComponent"))
        {
			CubemapComponent comp(Detail::TextureHandle::Invalid());
			comp.filePath = componentsJson["CubemapComponent"]["filePath"];
			comp.handle = engine ? engine->LoadTexture(comp.filePath) : Detail::TextureHandle::Invalid();
			registry->AddComponent<CubemapComponent>(newId, comp);
        }

		// AudioComponent の復元
        if (componentsJson.contains("AudioComponent"))
        {
			AudioComponent comp;
			comp.filePath = componentsJson["AudioComponent"]["filePath"];
			comp.volume = componentsJson["AudioComponent"]["volume"];
			comp.pitch = componentsJson["AudioComponent"]["pitch"];
			comp.isLoop = componentsJson["AudioComponent"]["isLoop"];
			comp.allowOverlap = componentsJson["AudioComponent"]["allowOverlap"];
			comp.audioHandle = engine ? engine->LoadAudio(comp.filePath) : Detail::AudioHandle::Invalid();
			registry->AddComponent<AudioComponent>(newId, comp);
        }

        // GravityComponent の復元
        if (componentsJson.contains("GravityComponent"))
        {
            GravityComponent comp;
            const auto& cJson = componentsJson["GravityComponent"];
            comp.useGravity = cJson.value("useGravity", true);
            comp.gravity = cJson.value("gravity", 1.0f);
            comp.maxFallSpeed = cJson.value("maxFallSpeed", 50.0f);
            comp.groundStickSpeed = cJson.value("groundStickSpeed", 10.0f);
            comp.maxSlopeCos = cJson.value("maxSlopeCos", 0.5f);
            registry->AddComponent<GravityComponent>(newId, comp);
        }

        // WorldTimeComponent の復元
        if (componentsJson.contains("WorldTimeComponent"))
        {
            WorldTimeComponent comp;
            const auto& cJson = componentsJson["WorldTimeComponent"];
            comp.currentHour = cJson["currentHour"];
            comp.dayCount = cJson["dayCount"];
            comp.dayLengthSeconds = cJson["dayLengthSeconds"];
            comp.timeScale = cJson["timeScale"];
            comp.isPaused = cJson["isPaused"];
            registry->AddComponent<WorldTimeComponent>(newId, comp);
        }

        // ShakeComponent の復元
        if (componentsJson.contains("ShakeComponent"))
        {
            ShakeComponent comp;
            const auto& cJson = componentsJson["ShakeComponent"];
            comp.intensity = cJson.value("intensity", 1.0f);
            comp.duration = cJson.value("duration", 0.5f);
            comp.elapsedTime = comp.duration; // ロード直後に勝手に揺れないようにする
            comp.waveType = static_cast<ShakeWaveType>(cJson.value("waveType", static_cast<int>(ShakeWaveType::SmoothNoise)));
            comp.frequency = cJson.value("frequency", 20.0f);
            comp.fadeInRatio = cJson.value("fadeInRatio", 0.0f);
            comp.fadeOutRatio = cJson.value("fadeOutRatio", 1.0f);
            comp.curvePower = cJson.value("curvePower", 2.0f);
            if (cJson.contains("axisScale") && cJson["axisScale"].is_array() && cJson["axisScale"].size() == 3)
            {
                comp.axisScale = Vector3(cJson["axisScale"][0], cJson["axisScale"][1], cJson["axisScale"][2]);
            }
            registry->AddComponent<ShakeComponent>(newId, comp);
        }

        // DirectionalLightComponent の復元
        if (componentsJson.contains("DirectionalLightComponent"))
        {
            DirectionalLightComponent comp;
            const auto& cJson = componentsJson["DirectionalLightComponent"];
            comp.direction = Vector3(cJson["direction"][0], cJson["direction"][1], cJson["direction"][2]);
            comp.color = Vector3(cJson["color"][0], cJson["color"][1], cJson["color"][2]);
            comp.intensity = cJson["intensity"];
            registry->AddComponent<DirectionalLightComponent>(newId, comp);
        }

        // PointLightComponent の復元
        if (componentsJson.contains("PointLightComponent"))
        {
            PointLightComponent comp;
            const auto& cJson = componentsJson["PointLightComponent"];
            comp.position = Vector3(cJson["position"][0], cJson["position"][1], cJson["position"][2]);
            comp.color = Vector3(cJson["color"][0], cJson["color"][1], cJson["color"][2]);
            comp.intensity = cJson["intensity"];
            comp.radius = cJson["radius"];
            comp.decay = cJson["decay"];
            registry->AddComponent<PointLightComponent>(newId, comp);
        }

        // SpotLightComponent の復元
        if (componentsJson.contains("SpotLightComponent"))
        {
            SpotLightComponent comp;
            const auto& cJson = componentsJson["SpotLightComponent"];
            comp.position = Vector3(cJson["position"][0], cJson["position"][1], cJson["position"][2]);
            comp.direction = Vector3(cJson["direction"][0], cJson["direction"][1], cJson["direction"][2]);
            comp.color = Vector3(cJson["color"][0], cJson["color"][1], cJson["color"][2]);
            comp.intensity = cJson["intensity"];
            comp.distance = cJson["distance"];
            comp.decay = cJson["decay"];
            comp.cosAngle = cJson["cosAngle"];
            comp.cosFalloffStart = cJson["cosFalloffStart"];
            registry->AddComponent<SpotLightComponent>(newId, comp);
        }

        // HierarchyComponent の復元（IDの再マッピングが必須）
        if (componentsJson.contains("HierarchyComponent"))
        {
            HierarchyComponent comp;
            Entity oldParent = componentsJson["HierarchyComponent"]["parent"];

            // 親が kNullEntity でなく、かつ生成済みリストに存在する場合のみ新しいIDをセット
            if (oldParent != kNullEntity && idMap.find(oldParent) != idMap.end())
            {
                comp.parent = idMap[oldParent];
            }
            else
            {
                comp.parent = kNullEntity;
            }

            // 子エンティティのIDも新しいものに変換して復元
            for (Entity oldChild : componentsJson["HierarchyComponent"]["children"])
            {
                if (idMap.find(oldChild) != idMap.end())
                {
                    comp.children.push_back(idMap[oldChild]);
                }
            }

            registry->AddComponent<HierarchyComponent>(newId, comp);
        }

        // JointHierarchyComponent の復元（IDの再マッピングが必須）
        if (componentsJson.contains("JointHierarchyComponent"))
        {
            JointHierarchyComponent comp;
            Entity oldParent = componentsJson["JointHierarchyComponent"]["parent"];

            // 親が kNullEntity でなく、かつ生成済みリストに存在する場合のみ新しいIDをセット
            if (oldParent != kNullEntity && idMap.find(oldParent) != idMap.end())
            {
                comp.parent = idMap[oldParent];
            }
            else
            {
                comp.parent = kNullEntity;
            }

            // 子エンティティのIDも新しいものに変換して復元
            for (Entity oldChild : componentsJson["JointHierarchyComponent"]["children"])
            {
                if (idMap.find(oldChild) != idMap.end())
                {
                    comp.children.push_back(idMap[oldChild]);
                }
            }

            registry->AddComponent<JointHierarchyComponent>(newId, comp);
        }
    }


    

    for (const auto& entityJson : rootJson["entities"])
    {
        Entity newId = idMap[entityJson["id"]];
        const auto& componentsJson = entityJson["components"];

        auto* meshDrawComp = registry->GetComponent<MeshDrawComponent>(newId);
        if (!meshDrawComp || !modelStore) continue;

        auto* modelData = modelStore->GetModelData(meshDrawComp->handle);
        if (!modelData || meshDrawComp->meshIndex < 0 || meshDrawComp->meshIndex >= static_cast<int32_t>(modelData->meshes.size()))
        {
            continue;
        }

        // TextureComponent の復元（MeshDrawComponent 所持時は、モデルのマテリアルに紐づくテクスチャを再ロードする）
        if (auto* texComp = registry->GetComponent<TextureComponent>(newId))
        {
            if (texComp->filePath.empty())
            {
                texComp->handle = modelData->meshes[meshDrawComp->meshIndex].material.handle;
                if (textureStore && heap && device && commandList && texComp->handle.IsValid())
                {
                    textureStore->EnsureLoaded(texComp->handle, heap, device, commandList);
                }
            }
        }

        // スキニング関連の再生成（ルートエンティティの SkeletonComponent を参照）
        bool needSkinInstance = componentsJson.contains("SkinningInstanceComponent");
        bool needSkinCluster = componentsJson.contains("SkinClusterComponent");

        if ((needSkinInstance || needSkinCluster) && skeletonStore && device && commandList && heap)
        {
            auto* skeletonComp = registry->GetComponent<SkeletonComponent>(meshDrawComp->rootMeshEntity);
            auto* skeletonData = skeletonComp ? skeletonStore->GetSkeletonData(skeletonComp->handle) : nullptr;

            if (skeletonData)
            {
                const int32_t meshIdx = meshDrawComp->meshIndex;

                if (needSkinInstance && skinInstanceStore)
                {
                    SkinningInstanceComponent skinningInstanceComp;
                    skinningInstanceComp.handle = skinInstanceStore->Load(
                        heap, device, skeletonData->skeleton,
                        modelData->meshes[meshIdx], skeletonData->boneData.meshes[meshIdx]);
                    registry->AddComponent<SkinningInstanceComponent>(newId, skinningInstanceComp);
                }

                if (needSkinCluster && skinClusterStore)
                {
                    SkinClusterComponent skinClusterComp;
                    skinClusterComp.handle = skinClusterStore->Load(
                        heap, device, commandList,
                        modelData->meshes[meshIdx], skeletonData->skeleton);
                    registry->AddComponent<SkinClusterComponent>(newId, skinClusterComp);
                }
            }
        }
    }


    // カメラの復元
    if (engine && engine->GetCameraSystem())
    {
        Entity restoredCamera = kNullEntity;
        if (rootJson.contains("currentCamera"))
        {
            Entity oldCameraId = rootJson["currentCamera"].get<Entity>();
            if (oldCameraId != kNullEntity && idMap.find(oldCameraId) != idMap.end())
            {
                restoredCamera = idMap[oldCameraId];
            }
        }
        engine->GetCameraSystem()->SetCurrentCamera(restoredCamera);
    }

    return true;
}
