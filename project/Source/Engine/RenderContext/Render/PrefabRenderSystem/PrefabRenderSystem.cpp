#include "PrefabRenderSystem.hpp"
#include "Engine.hpp"
#include "Func/AnimationFunc/AnimationFunc.hpp"

/// @brief 初期化
/// @param device 
/// @param shaderCompiler 
void Detail::PrefabRenderSystem::Initialize(ID3D12Device* device, ShaderCompiler* shaderCompiler)
{
    // nullptrチェック
    assert(device);
    assert(shaderCompiler);

    // Engineのインスタンスを取得する
    auto  engine = Engine::GetInstance();
    assert(engine);

    // PSOエディタを取得する
    auto psoEditor = engine->GetPSOEditor();
    assert(psoEditor);

    // メンバ変数に代入する
    psoEditor_ = psoEditor;

    // プレハブ用の深度のみPSOを生成する
    depthOnlyPrefabPSO_ = std::make_unique<DepthOnlyPrefabPSO>(device, shaderCompiler);
}

/// @brief 更新処理
/// @param commandList 
/// @param frameIndex 
void Detail::PrefabRenderSystem::Update(ID3D12GraphicsCommandList* commandList, int32_t frameIndex)
{
    // トランスフォームの更新
    UpdateTransform(frameIndex);
}

/// @brief モデルエンティティを作成する
/// @param modelHandle 
/// @param numInstances 
/// @return 
Entity Detail::PrefabRenderSystem::CreateModelEntity(ModelHandle modelHandle, uint32_t numInstances)
{
    // インスタンス数が0の場合はエラーとしてkNullEntityを返す
    if (numInstances == 0) return kNullEntity;

    auto engine = Engine::GetInstance();
    auto renderContext = engine->GetRenderContext();
    auto device = renderContext->GetCore()->GetDevice();
    auto heap = renderContext->GetHeap();
    auto commandList = renderContext->GetCommand()->GetCommandList();
    auto resourceStore = renderContext->GetResourceStore();
    auto uploadBufferAllocator = resourceStore->GetUploadBufferAllocator();
    auto textureStore = renderContext->GetTextureStore();
    auto modelStore = renderContext->GetModelStore();
    uint32_t maxBufferCount = engine->GetMaxBufferCount();

    auto registry = engine->GetRegistryECS();
    if (!registry) return kNullEntity;

    // モデルデータを取得する
    auto modelData = modelStore->GetModelData(modelHandle);
    if (!modelData || modelData->nodes.empty()) return kNullEntity;

    // 親エンティティ（ルートモデルエンティティ）の作成
    Entity rootEntity = registry->CreateEntity();
    registry->AddComponent(rootEntity, Transform3DComponent());
    registry->AddComponent(rootEntity, HierarchyComponent());
    registry->AddComponent(rootEntity, JointHierarchyComponent());

    ModelComponent modelComp;
    modelComp.handle = modelHandle;
    registry->AddComponent(rootEntity, modelComp);

    // プレハブルートとしてコンポーネントを追加
    registry->AddComponent(rootEntity, PrefabRenderComponent());
    registry->AddComponent(rootEntity, InstanceCountComponent(numInstances));


    // アニメーションを持つかどうかを判定する
    if (modelData->hasAnimations)
    {
        auto animationStore = renderContext->GetAnimationStore();

        // アニメーションコンポーネントを追加する
        AnimationComponent animationComp;
        animationComp.handle = animationStore->Load(modelData->filePath);
        registry->AddComponent(rootEntity, animationComp);
    }

    // スケルトンを持つかどうかを判定する
    SkeletonData* skeletonData = nullptr;
    if (modelData->hasSkeleton)
    {
        auto skeletonStore = renderContext->GetSkeletonStore();

        // スケルトンコンポーネントを追加する
        SkeletonComponent skeletonComp;
        skeletonComp.handle = skeletonStore->Load(modelData->filePath);
        skeletonData = skeletonStore->GetSkeletonData(skeletonComp.handle);
        skeletonComp.pose.Initialize(skeletonStore->GetSkeletonData(skeletonComp.handle)->skeleton);
        registry->AddComponent(rootEntity, skeletonComp);
    }

    // ノードを再帰的に構築するためのラムダ関数
    std::function<Entity(int32_t, Entity)> CreateNodeEntity = [&](int32_t nodeIndex, Entity parentEntity) -> Entity
        {
            const auto& node = modelData->nodes[nodeIndex];
            Entity entity = registry->CreateEntity();

            // スケルトンのジョイントかどうかを判定する
            bool isJoint = false;
            if (skeletonData)
            {
                if (skeletonData->skeleton.jointMap.find(node.name) != skeletonData->skeleton.jointMap.end())
                {
                    isJoint = true;
                }
            }

            // 判定結果をもとに親子関係コンポーネントを設定
            if (isJoint)
            {
                JointHierarchyComponent hierarchy;
                hierarchy.parent = parentEntity;
                registry->AddComponent(entity, hierarchy);
            }
            else
            {
                HierarchyComponent hierarchy;
                hierarchy.parent = parentEntity;
                registry->AddComponent(entity, hierarchy);
            }


            // Transform3DComponentにノードの初期トランスフォームを設定
            Transform3DComponent transform;
            transform.scale = node.transform.scale;
            transform.position = node.transform.translate;
            transform.rotation = node.transform.rotate.ToEulerAngles();

            // NodeComponentを追加してノード名とインデックスを保持
            NodeComponent nodeComp;
            nodeComp.name = node.name;
            nodeComp.index = nodeIndex;
            registry->AddComponent(entity, nodeComp);

            registry->AddComponent(entity, transform);

            // ノードがメッシュを持っている、かつ「ジョイントではない」場合のみ描画コンポーネントを追加
            if (node.meshIndex.has_value())
            {
                int32_t meshIdx = node.meshIndex.value();

                // マテリアルコンポーネント, UV変換コンポーネント, テクスチャコンポーネントを追加
                registry->AddComponent(entity, PSOComponent("Default_Prefab3D"));
                registry->AddComponent(entity, MaterialComponent());
                registry->AddComponent(entity, UVTransformComponent());
                registry->AddComponent(entity, TextureComponent(modelData->meshes[meshIdx].material.handle));

                // インスタンスデータ用の構造化バッファを作成して追加
                registry->AddComponent(entity, InstanceDataStructuredBufferComponent(
                    resourceStore->Create<StructuredBufferResource<InstanceDataForGPU>>(uploadBufferAllocator, device, heap, numInstances, maxBufferCount)));

                // スケルトンデータが存在する場合はスキニングインスタンスとスキンクラスターを追加する
                if (skeletonData)
                {
                    auto skinClusterStore = renderContext->GetSkinClusterStore();
                    auto skinInstanceStore = renderContext->GetSkinningInstanceStore();

                    // スキニングインスタンスを追加する
                    SkinningInstanceComponent skinningInstanceComp;
                    skinningInstanceComp.handle = skinInstanceStore->Load(renderContext->GetHeap(), device, skeletonData->skeleton, modelData->meshes[meshIdx], skeletonData->boneData.meshes[meshIdx]);
                    registry->AddComponent(entity, skinningInstanceComp);

                    // スキンクラスターを追加する
                    SkinClusterComponent skinClusterComp;
                    skinClusterComp.handle = skinClusterStore->Load(renderContext->GetHeap(), device, commandList, modelData->meshes[meshIdx], skeletonData->skeleton);
                    registry->AddComponent(entity, skinClusterComp);
                }
            }

            // 子ノードを再帰的に作成
            std::vector<Entity> meshChildEntities;
            std::vector<Entity> jointChildEntities;

            for (int32_t childIndex : node.children)
            {
                const auto& childNode = modelData->nodes[childIndex];
                bool childIsJoint = false;
                if (skeletonData && skeletonData->skeleton.jointMap.find(childNode.name) != skeletonData->skeleton.jointMap.end())
                {
                    childIsJoint = true;
                }

                // 子ノードがジョイントであり、親(自分)がジョイントでない場合は、ルート配下のジョイントツリーとして接続
                if (childIsJoint && !isJoint)
                {
                    Entity jointChild = CreateNodeEntity(childIndex, rootEntity);
                    if (auto rootJointHierarchy = registry->GetComponent<JointHierarchyComponent>(rootEntity))
                    {
                        rootJointHierarchy->children.push_back(jointChild);
                    }
                }
                else
                {
                    Entity childEntity = CreateNodeEntity(childIndex, entity);
                    if (childIsJoint)
                    {
                        jointChildEntities.push_back(childEntity);
                    }
                    else
                    {
                        meshChildEntities.push_back(childEntity);
                    }
                }
            }

            // 追加したコンポーネントに合わせて子エンティティを登録
            if (isJoint)
            {
                if (auto currentHierarchy = registry->GetComponent<JointHierarchyComponent>(entity))
                {
                    currentHierarchy->children = std::move(jointChildEntities);
                }
            }
            else
            {
                if (auto currentHierarchy = registry->GetComponent<HierarchyComponent>(entity))
                {
                    currentHierarchy->children = std::move(meshChildEntities);
                }
            }

            return entity;
        };

    // ルートノードの子エンティティを作成する
    if (!modelData->nodes.empty())
    {
        const auto& rootNode = modelData->nodes[0];
        bool isRootJoint = false;
        if (skeletonData && skeletonData->skeleton.jointMap.find(rootNode.name) != skeletonData->skeleton.jointMap.end())
        {
            isRootJoint = true;
        }

        if (isRootJoint)
        {
            Entity jointRoot = CreateNodeEntity(0, rootEntity);
            if (auto rootJointHierarchy = registry->GetComponent<JointHierarchyComponent>(rootEntity))
            {
                rootJointHierarchy->children.push_back(jointRoot);
            }
        }
        else
        {
            Entity meshRoot = CreateNodeEntity(0, rootEntity);
            if (auto rootMeshHierarchy = registry->GetComponent<HierarchyComponent>(rootEntity))
            {
                rootMeshHierarchy->children.push_back(meshRoot);
            }
        }
    }


    return rootEntity;
}

/// @brief プレハブのインスタンスを作成する
/// @param sourcePrefab
/// @return 
Entity Detail::PrefabRenderSystem::Instantiate(Entity prefabEntity)
{
    auto engine = Engine::GetInstance();
    if (!engine) return kNullEntity;

    // プレイ中でなければインスタンス化できない
    if (!engine->IsPlaying())
        return kNullEntity;

    auto registry = engine->GetRegistryECS();
    if (!registry) return kNullEntity;

    // 渡されたエンティティがプレハブかチェック
    if (!registry->HasComponent<PrefabRenderComponent>(prefabEntity)) return kNullEntity;

    // InstanceCountComponent を取得して、インスタンス数が上限に達していないか確認
    if (auto instanceCountComp = registry->GetComponent<InstanceCountComponent>(prefabEntity))
    {
        const uint32_t maxCount = (instanceCountComp->maxCount > 0) ? instanceCountComp->maxCount : GetMaxInstanceCount(prefabEntity);

        // インスタンス数が上限に達している場合はインスタンス化できない
        if (maxCount > 0 && instanceCountComp->count >= maxCount)
        {
            return kNullEntity;
        }

        // インスタンス数をインクリメント
        instanceCountComp->count++;
    }

    // 再帰的にエンティティツリーを複製するラムダ関数
    // 再帰的にエンティティツリーを複製するラムダ関数
    std::function<Entity(Entity, Entity)> CloneEntityTree = [&](Entity source, Entity newParent) -> Entity
        {
            // 新しいエンティティを作成
            Entity newEntity = registry->CreateEntity();

            // 元のエンティティから全コンポーネントをコピー
            registry->CopyComponents(source, newEntity);

            // インスタンス側には不要なひな形用のコンポーネントを削除
            if (registry->HasComponent<PrefabRenderComponent>(newEntity))
                registry->RemoveComponent<PrefabRenderComponent>(newEntity);
            if (registry->HasComponent<InstanceCountComponent>(newEntity))
                registry->RemoveComponent<InstanceCountComponent>(newEntity);
            if (registry->HasComponent<InstanceDataStructuredBufferComponent>(newEntity))
                registry->RemoveComponent<InstanceDataStructuredBufferComponent>(newEntity);

            // ScriptComponent のランタイム状態をリセット（次フレームのScriptSystemで新規生成させる）
            if (auto* scriptComp = registry->GetComponent<ScriptComponent>(newEntity))
            {
                if (scriptComp->scriptObject)
                {
                    scriptComp->scriptObject->Release();
                    scriptComp->scriptObject = nullptr;
                }
                scriptComp->initFunc = nullptr;
                scriptComp->updateFunc = nullptr;
                scriptComp->onCollisionEnterFunc = nullptr;
                scriptComp->onCollisionStayFunc = nullptr;
                scriptComp->onCollisionExitFunc = nullptr;
                scriptComp->onTriggerEnterFunc = nullptr;
                scriptComp->onTriggerStayFunc = nullptr;
                scriptComp->onTriggerExitFunc = nullptr;
            }

            // BehaviorTreeComponent のランタイム状態をリセット
            if (auto* btComp = registry->GetComponent<BehaviorTreeComponent>(newEntity))
            {
                for (auto& entry : btComp->entries)
                {
                    if (entry.aiScriptObject)
                    {
                        entry.aiScriptObject->Release();
                        entry.aiScriptObject = nullptr;
                    }
                    entry.behaviorTree.reset();
                    entry.isLoadFailed = false;
                }
            }

            // ComboTreeComponent のランタイム状態をリセット
            if (auto* ctComp = registry->GetComponent<ComboTreeComponent>(newEntity))
            {
                for (auto& entry : ctComp->entries)
                {
                    if (entry.comboScriptObject)
                    {
                        entry.comboScriptObject->Release();
                        entry.comboScriptObject = nullptr;
                    }
                    entry.comboTree.reset();
                    entry.isLoadFailed = false;
                }
            }

            // AudioComponent の再生中ハンドルをクリア
            if (auto* audioComp = registry->GetComponent<AudioComponent>(newEntity))
            {
                audioComp->playHandles.clear();
            }

            // ルートエンティティの場合のみ、プレハブのインスタンスであることを示すコンポーネントを追加
            if (newParent == kNullEntity)
            {
                PrefabRenderInstanceComponent instanceComp(prefabEntity);
                registry->AddComponent(newEntity, instanceComp);
            }

            // 親子関係コンポーネントの更新
            if (auto hierarchy = registry->GetComponent<HierarchyComponent>(newEntity))
            {
                hierarchy->parent = newParent;
                hierarchy->children.clear(); // 古い子IDをクリア
            }

            // ポインタの無効化を防ぐため、コピー元の子エンティティリストを値コピーしておく
            std::vector<Entity> sourceChildren;
            if (auto sourceHierarchy = registry->GetComponent<HierarchyComponent>(source))
            {
                sourceChildren = sourceHierarchy->children;
            }

            // 子を再帰的に複製し、新しい子IDリストをローカル変数に集める
            std::vector<Entity> newChildren;
            for (Entity sourceChild : sourceChildren)
            {
                Entity newChild = CloneEntityTree(sourceChild, newEntity);
                newChildren.push_back(newChild);
            }

            // 再帰呼び出し（メモリ再確保）が全て終わった後に、再度コンポーネントを取得して書き込む
            if (!newChildren.empty())
            {
                if (auto hierarchy = registry->GetComponent<HierarchyComponent>(newEntity))
                {
                    hierarchy->children = newChildren;
                }
            }

            // ジョイント階層コンポーネントの更新
            if (auto jointHierarchy = registry->GetComponent<JointHierarchyComponent>(newEntity))
            {
                jointHierarchy->parent = newParent;
                jointHierarchy->children.clear();
            }

            // こちらも同様に値コピーと再取得を行う
            std::vector<Entity> sourceJointChildren;
            if (auto sourceJointHierarchy = registry->GetComponent<JointHierarchyComponent>(source))
            {
                sourceJointChildren = sourceJointHierarchy->children;
            }

            std::vector<Entity> newJointChildren;
            for (Entity sourceChild : sourceJointChildren)
            {
                Entity newChild = CloneEntityTree(sourceChild, newEntity);
                newJointChildren.push_back(newChild);
            }

            if (!newJointChildren.empty())
            {
                if (auto jointHierarchy = registry->GetComponent<JointHierarchyComponent>(newEntity))
                {
                    jointHierarchy->children = newJointChildren;
                }
            }

            return newEntity;
        };

    // ルートから再帰的な複製を開始 (親は kNullEntity)
    Entity instanceRootEntity = CloneEntityTree(prefabEntity, kNullEntity);

    return instanceRootEntity;
}

/// @brief プレハブのインスタンスを作成する（位置と回転を指定）
/// @param prefabEntity 
/// @param position 
/// @param rotation 
/// @return 
Entity Detail::PrefabRenderSystem::Instantiate(Entity prefabEntity, const Vector3& position, const Vector3& rotation)
{
    Entity instanceRoot = Instantiate(prefabEntity);
    if (instanceRoot == kNullEntity) return kNullEntity;

    auto registry = Engine::GetInstance()->GetRegistryECS();
    if (auto* transform = registry->GetComponent<Transform3DComponent>(instanceRoot))
    {
        transform->position = position;
        transform->rotation = rotation;
    }
    return instanceRoot;
}

/// @brief すべてのインスタンスを削除する
void Detail::PrefabRenderSystem::DestroyAllInstances()
{
    // Engineのインスタンスを取得する
    auto engine = Engine::GetInstance();
    if (!engine) return;

    auto registry = engine->GetRegistryECS();
    if (!registry) return;

    // 破棄対象のインスタンスルートを収集（イテレーション中の破棄を避けるためコピー）
    auto* instanceArray = registry->GetComponentArray<PrefabRenderInstanceComponent>();
    std::vector<Entity> instanceRoots = instanceArray->GetEntities();

    // 再帰的に子エンティティごと破棄するラムダ
    std::function<void(Entity)> DestroyTree = [&](Entity entity)
        {
            std::vector<Entity> children;
            if (auto h = registry->GetComponent<HierarchyComponent>(entity))
            {
                children.insert(children.end(), h->children.begin(), h->children.end());
            }
            if (auto jh = registry->GetComponent<JointHierarchyComponent>(entity))
            {
                children.insert(children.end(), jh->children.begin(), jh->children.end());
            }

            for (Entity child : children)
            {
                DestroyTree(child);
            }
            registry->DestroyEntity(entity);
        };

    for (Entity root : instanceRoots)
    {
        DestroyTree(root);
    }

    // 全プレハブのインスタンスカウントを 0 にリセット
    for (Entity prefabRoot : registry->GetComponentArray<PrefabRenderComponent>()->GetEntities())
    {
        if (auto countComp = registry->GetComponent<InstanceCountComponent>(prefabRoot))
        {
            countComp->count = 0;
        }
    }
}

/// @brief 深度値のみの描画を実行する
/// @param commandList 
/// @param frameIndex 
void Detail::PrefabRenderSystem::ExecuteDepthPrePass(ID3D12GraphicsCommandList* commandList, int32_t frameIndex)
{
    auto engine = Engine::GetInstance();
    if (!engine) return;

    auto renderContext = engine->GetRenderContext();
    if (!renderContext) return;

    auto resourceStore = renderContext->GetResourceStore();
    if (!resourceStore) return;

    auto modelStore = renderContext->GetModelStore();
    if (!modelStore) return;

    auto registry = engine->GetRegistryECS();
    if (!registry) return;

    // プレハブごとに深度描画
    for (Entity rootEntity : registry->GetComponentArray<PrefabRenderComponent>()->GetEntities())
    {
        auto pass = registry->GetComponent<PrefabRenderComponent>(rootEntity);
        auto instanceCountComp = registry->GetComponent<InstanceCountComponent>(rootEntity);
        auto modelComp = registry->GetComponent<ModelComponent>(rootEntity);

        if (!pass || !instanceCountComp || instanceCountComp->count == 0 || !modelComp) continue;

        auto modelData = modelStore->GetModelData(modelComp->handle);
        if (!modelData) continue;

        // 深度のみのPSOを登録する
        depthOnlyPrefabPSO_->Register(commandList);

        // 再帰的にメッシュノードを走査
        std::function<void(Entity)> DrawDepthNodes = [&](Entity currentEntity)
            {
                auto instanceDataComp = registry->GetComponent<InstanceDataStructuredBufferComponent>(currentEntity);
                auto nodeComp = registry->GetComponent<NodeComponent>(currentEntity);

                if (instanceDataComp && nodeComp)
                {
                    auto instanceDataBuffer = resourceStore->Get<StructuredBufferResource<InstanceDataForGPU>>(instanceDataComp->handle);
                    if (instanceDataBuffer)
                    {
                        const auto& node = modelData->nodes[nodeComp->index];
                        if (node.meshIndex.has_value())
                        {
                            int32_t meshIdx = node.meshIndex.value();

                            modelStore->Register(commandList, modelComp->handle, meshIdx);

                            // Transform (InstanceData) 用のリソースをバインド (DepthOnlyPSOのレジスタ0番を想定)
                            instanceDataBuffer->RegisterGraphics(commandList, 0, frameIndex);

                            // プリミティブトポロジーを設定
                            commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

                            // インスタンス数を制限して描画する
                            const UINT drawCount = std::min(instanceCountComp->count, instanceDataBuffer->GetElementCount());
                            if (drawCount > 0)
                            {
                                commandList->DrawIndexedInstanced(modelData->meshes[meshIdx].indexBufferResource->GetNumIndex(), drawCount, 0, 0, 0);
                            }
                        }
                    }
                }

                // 子ノードへ再帰
                if (auto hierarchy = registry->GetComponent<HierarchyComponent>(currentEntity))
                {
                    for (Entity child : hierarchy->children) DrawDepthNodes(child);
                }
                if (auto jointHierarchy = registry->GetComponent<JointHierarchyComponent>(currentEntity))
                {
                    for (Entity child : jointHierarchy->children) DrawDepthNodes(child);
                }
            };

        DrawDepthNodes(rootEntity);
    }
}

/// @brief すべての3D描画を実行する
/// @param commandList 
/// @param passPriority 
void Detail::PrefabRenderSystem::ExecuteAll(ID3D12GraphicsCommandList* commandList, int passPriority)
{
    // passPriority が負の値の場合は何もしない
    if (passPriority < 0) return;

    auto engine = Engine::GetInstance();
    if (!engine) return;

    auto renderContext = engine->GetRenderContext();
    if (!renderContext) return;

    auto resourceStore = renderContext->GetResourceStore();
    if (!resourceStore) return;

    auto textureStore = renderContext->GetTextureStore();
    if (!textureStore) return;

    auto lightSystem = renderContext->GetLightSystem();
    if (!lightSystem) return;

    auto modelStore = renderContext->GetModelStore();
    if (!modelStore) return;

    // ECSレジストリを取得する
    auto registry = engine->GetRegistryECS();
    if (!registry) return;

    // PrefabComponentの配列を取得する（プレハブのルートエンティティ）
    auto* passArray = registry->GetComponentArray<PrefabRenderComponent>();
    const auto& entities = passArray->GetEntities();

    // 今のフレームインデックスを取得する
    int32_t frameIndex = engine->GetFrameIndex();

    // 該当パスのプレハブを収集し、パス内の priority でソートする
    std::vector<std::pair<Entity, int>> sortedPrefabs;
    for (Entity entity : entities)
    {
        auto pass = registry->GetComponent<PrefabRenderComponent>(entity);
        auto instanceCountComp = registry->GetComponent<InstanceCountComponent>(entity);

        // passPriority が一致しない場合、またはインスタンスがない場合はスキップ
        if (!(pass && instanceCountComp && pass->passPriority == passPriority)) continue;
        if (instanceCountComp->count == 0) continue;

        sortedPrefabs.push_back({ entity, pass->priority });
    }

    // 描画対象が空の場合は何もしない
    if (sortedPrefabs.empty()) return;

    // 同一パス内の priority に基づいて昇順で安定ソート（数値が小さいほど先に描画）
    std::stable_sort(sortedPrefabs.begin(), sortedPrefabs.end(), [](const auto& a, const auto& b) { return a.second < b.second; });

    // ソートされたプレハブを実行する
    for (const auto& [rootEntity, p] : sortedPrefabs)
    {
        auto instanceCountComp = registry->GetComponent<InstanceCountComponent>(rootEntity);
        auto modelComp = registry->GetComponent<ModelComponent>(rootEntity);
        if (!instanceCountComp || !modelComp) continue;

        // モデルデータを取得する
        auto modelData = modelStore->GetModelData(modelComp->handle);
        if (!modelData) continue;

        // スケルトンコンポーネントはルートに付与されている
        auto skeletonComp = registry->GetComponent<SkeletonComponent>(rootEntity);

        // プレハブ内のメッシュノードを再帰的に走査して描画する関数
        std::function<void(Entity)> DrawMeshNodes = [&](Entity currentEntity)
            {
                auto nodeComp = registry->GetComponent<NodeComponent>(currentEntity);
                auto instanceDataComp = registry->GetComponent<InstanceDataStructuredBufferComponent>(currentEntity);
                auto material = registry->GetComponent<MaterialComponent>(currentEntity);
                auto uvTransform = registry->GetComponent<UVTransformComponent>(currentEntity);
                auto texture = registry->GetComponent<TextureComponent>(currentEntity);

                // メッシュ描画に必要なコンポーネントが揃っているか確認
                if (nodeComp && instanceDataComp && material && uvTransform && texture)
                {
                    auto instanceDataBuffer = resourceStore->Get<StructuredBufferResource<InstanceDataForGPU>>(instanceDataComp->handle);
                    if (instanceDataBuffer)
                    {
                        const auto& node = modelData->nodes[nodeComp->index];
                        if (node.meshIndex.has_value())
                        {
                            int32_t meshIdx = node.meshIndex.value();
                            auto psoComp = registry->GetComponent<PSOComponent>(currentEntity);

                            // PSOを取得する
                            auto psoItem = psoEditor_->GetPSOItem(psoComp->psoName);
                            if (psoItem && psoItem->pso)
                            {
                                // PSOとルートシグネチャを設定する
                                commandList->SetPipelineState(psoItem->pso.Get());
                                commandList->SetGraphicsRootSignature(psoItem->rootSig.Get());

                                auto skinningComp = registry->GetComponent<SkinningInstanceComponent>(currentEntity);
                                auto skinClusterComp = registry->GetComponent<SkinClusterComponent>(currentEntity);

                                // スキニングコンポーネントとスキンクラスターが存在する場合
                                if (skeletonComp && skinningComp && skinClusterComp)
                                {
                                    auto skinClusterStore = engine->GetRenderContext()->GetSkinClusterStore();
                                    if (skinClusterStore)
                                    {
                                        auto skinClusterData = skinClusterStore->GetSkinCluster(skinClusterComp->handle);
                                        if (skinClusterData)
                                        {
                                            skinClusterData->RegisterVertex(commandList, frameIndex);
                                            modelStore->RegisterIndexBuffer(commandList, modelComp->handle, meshIdx);
                                        }
                                    }
                                }
                                else
                                {
                                    // スキニングコンポーネントが存在しない場合は、通常の描画処理を行う
                                    modelStore->Register(commandList, modelComp->handle, meshIdx);
                                }

                                // PSOの要求に従って動的にパラメータをバインドする（現状維持）
                                for (UINT i = 0; i < psoItem->desc.rootParameters.size(); ++i)
                                {
                                    const auto& param = psoItem->desc.rootParameters[i];
                                    switch (param.binding)
                                    {
                                    case RenderBinding::InstaceData:
                                        instanceDataBuffer->RegisterGraphics(commandList, i, frameIndex);
                                        break;
                                    case RenderBinding::Camera:
                                        if (auto cbResource = lightSystem->GetCameraDataBuffer())
                                            cbResource->RegisterGraphics(commandList, i, frameIndex);
                                        break;
                                    case RenderBinding::NumLights:
                                        if (auto cbResource = lightSystem->GetNumLightDataBuffer())
                                            cbResource->RegisterGraphics(commandList, i, frameIndex);
                                        break;
                                    case RenderBinding::DirectionalLight:
                                        if (auto cbResource = lightSystem->GetDirectionalLightDataBuffer())
                                            cbResource->RegisterGraphics(commandList, i, frameIndex);
                                        break;
                                    case RenderBinding::PointLight:
                                        if (auto cbResource = lightSystem->GetPointLightDataBuffer())
                                            cbResource->RegisterGraphics(commandList, i, frameIndex);
                                        break;
                                    case RenderBinding::SpotLight:
                                        if (auto cbResource = lightSystem->GetSpotLightDataBuffer())
                                            cbResource->RegisterGraphics(commandList, i, frameIndex);
                                        break;
                                    case RenderBinding::LightCullingTitle:
                                        if (auto cbResource = lightSystem->GetTileLightIndexBuffer())
                                            cbResource->RegisterGraphicsSRV(commandList, i, frameIndex);
                                        break;
                                    case RenderBinding::Texture:
                                        commandList->SetGraphicsRootDescriptorTable(i, textureStore->GetSrvHandle(texture->handle).gpuHandle);
                                        break;
                                    }
                                }

                                // プリミティブトポロジーを設定する
                                if (psoItem->desc.primitiveTopology == D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE) commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
                                else if (psoItem->desc.primitiveTopology == D3D12_PRIMITIVE_TOPOLOGY_TYPE_LINE) commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_LINELIST);
                                else if (psoItem->desc.primitiveTopology == D3D12_PRIMITIVE_TOPOLOGY_TYPE_POINT) commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_POINTLIST);

                                // インスタンス数を制限して描画する
                                const UINT drawCount = std::min(instanceCountComp->count, instanceDataBuffer->GetElementCount());
                                if (drawCount > 0)
                                {
                                    commandList->DrawIndexedInstanced(modelData->meshes[meshIdx].indexBufferResource->GetNumIndex(), drawCount, 0, 0, 0);
                                }
                            }
                        }
                    }
                }

                // 子ノードへ再帰
                if (auto hierarchy = registry->GetComponent<HierarchyComponent>(currentEntity))
                {
                    for (Entity child : hierarchy->children) DrawMeshNodes(child);
                }
                if (auto jointHierarchy = registry->GetComponent<JointHierarchyComponent>(currentEntity))
                {
                    for (Entity child : jointHierarchy->children) DrawMeshNodes(child);
                }
            };

        // ルートから走査開始
        DrawMeshNodes(rootEntity);
    }
}


/// @brief プレハブインスタンスの使用可能最大数を変更する
/// @param prefabEntity 
/// @param newMaxCount 
/// @return 
bool Detail::PrefabRenderSystem::ResizeMaxInstanceCount(Entity prefabEntity, uint32_t newMaxCount)
{
    auto engine = Engine::GetInstance();
    if (!engine) return false;

    auto renderContext = engine->GetRenderContext();
    if (!renderContext || !renderContext->GetCore()) return false;

    auto device = renderContext->GetCore()->GetDevice();
    auto resourceStore = renderContext->GetResourceStore();
    if (!device || !resourceStore) return false;

    auto allocator = resourceStore->GetUploadBufferAllocator();
    if (!allocator) return false;

    auto registry = engine->GetRegistryECS();
    if (!registry || !registry->HasComponent<PrefabRenderComponent>(prefabEntity)) return false;

    auto* instanceCountComp = registry->GetComponent<InstanceCountComponent>(prefabEntity);
    if (!instanceCountComp) return false;

    // すでに配置済みのインスタンス数未満（および 0）への縮小を拒否
    const uint32_t actualCount = GetActiveInstanceCount(prefabEntity);
    const uint32_t minAllowed = std::max<uint32_t>(1, std::max(instanceCountComp->count, actualCount));
    if (newMaxCount < minAllowed)
    {
        return false;
    }

    // プレハブ配下の全メッシュノードの構造化バッファハンドルを収集
    std::vector<uint32_t> bufferHandles;

    // 再帰的に構造化バッファコンポーネントを探索するラムダ関数
    std::function<void(Entity)> CollectBufferHandles = [&](Entity currentEntity)
        {
            // 構造化バッファコンポーネントを取得し、ハンドルを収集
            if (const auto* bufferComp = registry->GetComponent<InstanceDataStructuredBufferComponent>(currentEntity))
            {
                bufferHandles.push_back(bufferComp->handle);
            }

            // 子ノードを再帰的に探索
            if (const auto* hierarchy = registry->GetComponent<HierarchyComponent>(currentEntity))
            {
                for (Entity child : hierarchy->children) CollectBufferHandles(child);
            }

            // ジョイント階層の子ノードも再帰的に探索
            if (const auto* jointHierarchy = registry->GetComponent<JointHierarchyComponent>(currentEntity))
            {
                for (Entity child : jointHierarchy->children) CollectBufferHandles(child);
            }
        };

    // プレハブのルートから構造化バッファハンドルを収集
    CollectBufferHandles(prefabEntity);

    // 変更が必要なバッファが1つも無ければそのまま終了
    bool needsResize = false;
    for (uint32_t handle : bufferHandles)
    {
        if (auto buffer = resourceStore->Get<StructuredBufferResource<InstanceDataForGPU>>(handle))
        {
            if (buffer->GetElementCount() != newMaxCount)
            {
                needsResize = true;
                break;
            }
        }
    }

    // 変更が不要な場合は、最大数を更新して終了
    if (!needsResize)
    {
        instanceCountComp->maxCount = newMaxCount;
        return true;
    }

    bool allSucceeded = true;
    bool hasValidBuffer = false;
    uint32_t actualMinCapacity = std::numeric_limits<uint32_t>::max();

    // プレハブ配下の全メッシュノードの構造化バッファをリサイズ
    for (uint32_t handle : bufferHandles)
    {
        auto buffer = resourceStore->Get<StructuredBufferResource<InstanceDataForGPU>>(handle);
        if (!buffer) continue;

        // バッファが存在する場合は有効なバッファとしてフラグを立てる
        hasValidBuffer = true;
        if (buffer->GetElementCount() != newMaxCount)
        {
            buffer->Resize(allocator, device, newMaxCount);
        }

        // 新しい最大数にリサイズした後の要素数を確認し、最小値を更新
        const uint32_t elementCount = buffer->GetElementCount();
        actualMinCapacity = std::min(actualMinCapacity, elementCount);
        if (elementCount != newMaxCount)
        {
            allSucceeded = false;
        }
    }

    instanceCountComp->maxCount = hasValidBuffer ? actualMinCapacity : newMaxCount;
    return allSucceeded;
}

/// @brief プレハブの使用可能最大インスタンス数を取得する
/// @param prefabEntity 
/// @return 
uint32_t Detail::PrefabRenderSystem::GetMaxInstanceCount(Entity prefabEntity)
{
    auto engine = Engine::GetInstance();
    if (!engine) return 0;

    auto renderContext = engine->GetRenderContext();
    if (!renderContext) return 0;

    auto resourceStore = renderContext->GetResourceStore();
    if (!resourceStore) return 0;

    auto registry = engine->GetRegistryECS();
    if (!registry || !registry->HasComponent<PrefabRenderComponent>(prefabEntity)) return 0;

    bool hasBuffer = false;
    uint32_t minElementCount = std::numeric_limits<uint32_t>::max();

    // プレハブのルートから再帰的に構造化バッファを探索し、最小要素数を求めるラムダ関数
    std::function<void(Entity)> CollectMinCapacity = [&](Entity currentEntity)
        {
            // 構造化バッファコンポーネントを取得
            if (const auto* bufferComp = registry->GetComponent<InstanceDataStructuredBufferComponent>(currentEntity))
            {
                // 構造化バッファリソースを取得し、最小要素数を更新
                if (auto buffer = resourceStore->Get<StructuredBufferResource<InstanceDataForGPU>>(bufferComp->handle))
                {
                    hasBuffer = true;
                    minElementCount = std::min(minElementCount, buffer->GetElementCount());
                }
            }

            // 子ノードを再帰的に探索
            if (const auto* hierarchy = registry->GetComponent<HierarchyComponent>(currentEntity))
            {
                for (Entity child : hierarchy->children) CollectMinCapacity(child);
            }

            // ジョイント階層の子ノードも再帰的に探索
            if (const auto* jointHierarchy = registry->GetComponent<JointHierarchyComponent>(currentEntity))
            {
                for (Entity child : jointHierarchy->children) CollectMinCapacity(child);
            }
        };

    // プレハブのルートから最小要素数を収集
    CollectMinCapacity(prefabEntity);

    // 構造化バッファが存在する場合は、その最小要素数を返す
    if (hasBuffer)
    {
        return minElementCount;
    }

    const auto* countComp = registry->GetComponent<InstanceCountComponent>(prefabEntity);
    return countComp ? countComp->maxCount : 0;
}

/// @brief プレハブに紐づく実配置済みインスタンス数を取得する
/// @param prefabEntity 
/// @return 
uint32_t Detail::PrefabRenderSystem::GetActiveInstanceCount(Entity prefabEntity)
{
    auto engine = Engine::GetInstance();
    if (!engine) return 0;

    auto registry = engine->GetRegistryECS();
    if (!registry) return 0;

    uint32_t activeCount = 0;
    auto* instanceArray = registry->GetComponentArray<PrefabRenderInstanceComponent>();
    for (Entity instEntity : instanceArray->GetEntities())
    {
        if (const auto* instComp = registry->GetComponent<PrefabRenderInstanceComponent>(instEntity))
        {
            // このインスタンスが指定されたプレハブに紐づいているか確認
            if (instComp->sourcePrefab == prefabEntity)
            {
                ++activeCount;
            }
        }
    }

    return activeCount;
}


/// @brief トランスフォームの更新
/// @param frameIndex 
void Detail::PrefabRenderSystem::UpdateTransform(int32_t frameIndex)
{
    auto engine = Engine::GetInstance();
    if (!engine) return;

    auto renderContext = engine->GetRenderContext();
    if (!renderContext) return;

    auto resourceStore = renderContext->GetResourceStore();
    if (!resourceStore) return;

    auto cameraSystem = renderContext->GetCameraSystem();
    if (!cameraSystem) return;

    auto registry = engine->GetRegistryECS();
    if (!registry) return;

    // カメラのビュー・プロジェクション行列を取得
    Matrix4x4 viewMatrix = cameraSystem->GetViewMatrix();
    Matrix4x4 projMatrix = cameraSystem->GetProjectionMatrix();
    Matrix4x4 viewProj = viewMatrix * projMatrix;

    // インスタンスのルートから再帰的に同名ノードを検索するラムダ関数
    std::function<Entity(Entity, const std::string&)> FindNodeInInstance = [&](Entity current, const std::string& name) -> Entity
        {
            auto nodeC = registry->GetComponent<NodeComponent>(current);
            if (nodeC && nodeC->name == name) return current;

            if (auto hierarchy = registry->GetComponent<HierarchyComponent>(current))
            {
                for (Entity child : hierarchy->children)
                {
                    Entity found = FindNodeInInstance(child, name);
                    if (found != kNullEntity) return found;
                }
            }
            if (auto jointHierarchy = registry->GetComponent<JointHierarchyComponent>(current))
            {
                for (Entity child : jointHierarchy->children)
                {
                    Entity found = FindNodeInInstance(child, name);
                    if (found != kNullEntity) return found;
                }
            }
            return kNullEntity;
        };

    // 1. プレハブ（雛形）のルートエンティティを反復
    for (Entity prefabRoot : registry->GetComponentArray<PrefabRenderComponent>()->GetEntities())
    {
        // プレハブコンポーネントとインスタンスカウントを取得
        auto prefabComp = registry->GetComponent<PrefabRenderComponent>(prefabRoot);
        auto instanceCountComp = registry->GetComponent<InstanceCountComponent>(prefabRoot);
        if (!prefabComp || !instanceCountComp || instanceCountComp->count == 0) continue;

        // このプレハブに属する全インスタンス（ルート）を収集
        std::vector<Entity> instanceRoots;
        for (Entity instEntity : registry->GetComponentArray<PrefabRenderInstanceComponent>()->GetEntities())
        {
            auto instComp = registry->GetComponent<PrefabRenderInstanceComponent>(instEntity);
            if (instComp && instComp->sourcePrefab == prefabRoot)
            {
                instanceRoots.push_back(instEntity);
            }
        }

        // 2. プレハブ内のメッシュエンティティを検索するラムダ関数
        std::function<void(Entity, const std::string&)> ProcessMeshNodes = [&](Entity currentPrefabNode, const std::string& nodeName)
            {
                // メッシュノードなら構造化バッファに書き込む
                if (auto structBufferComp = registry->GetComponent<InstanceDataStructuredBufferComponent>(currentPrefabNode))
                {
                    if (auto cb = resourceStore->Get<StructuredBufferResource<InstanceDataForGPU>>(structBufferComp->handle))
                    {
                        if (auto mappedData = cb->GetData(frameIndex))
                        {
                            // インスタンスのルートごとに同名ノードを検索して、ワールド行列等を計算して構造化バッファに書き込む
                            const size_t maxWritable = std::min(instanceRoots.size(), static_cast<size_t>(cb->GetElementCount()));
                            for (size_t i = 0; i < maxWritable; ++i)
                            {
                                Entity instRoot = instanceRoots[i];

                                // インスタンスの階層ツリーから同名のノードを検索
                                Entity targetInstNode = FindNodeInInstance(instRoot, nodeName);

                                if (targetInstNode != kNullEntity)
                                {
                                    // 構造体をゼロクリア初期化して生成（不要なゴミデータが入るのを防ぐ）
                                    InstanceDataForGPU data{};

                                    // ワールド行列やビュープロジェクション行列を計算して代入
                                    data.world = CalculateGlobalWorldMatrix(targetInstNode, instRoot);
                                    data.worldViewProjection = data.world * viewProj;
                                    data.worldInverseTranspose = data.world.Inverse().Transpose();

                                    // その他必要なマテリアル情報等があればここで代入
                                    if (auto matComp = registry->GetComponent<MaterialComponent>(targetInstNode))
                                    {
                                        data.color = matComp->color;
                                    }
                                    else
                                    {
                                        data.color = { 1.0f, 1.0f, 1.0f, 1.0f };
                                    }

                                    data.textureIndex = 0; // ルートパラメータ仕様に合わせる場合

                                    // 4. ストラクチャードバッファのマップドメモリにデータを書き込む
                                    mappedData[i] = data;
                                }
                            }
                        }
                    }
                }

                // 子ノードへ再帰
                if (auto hierarchy = registry->GetComponent<HierarchyComponent>(currentPrefabNode))
                {
                    for (Entity child : hierarchy->children)
                    {
                        if (auto nodeComp = registry->GetComponent<NodeComponent>(child))
                        {
                            ProcessMeshNodes(child, nodeComp->name);
                        }
                    }
                }

                if (auto jointHierarchy = registry->GetComponent<JointHierarchyComponent>(currentPrefabNode))
                {
                    for (Entity child : jointHierarchy->children)
                    {
                        if (auto nodeComp = registry->GetComponent<NodeComponent>(child))
                        {
                            ProcessMeshNodes(child, nodeComp->name);
                        }
                    }
                }
            };

        // ルートから走査開始
        if (auto rootNodeComp = registry->GetComponent<NodeComponent>(prefabRoot))
        {
            ProcessMeshNodes(prefabRoot, rootNodeComp->name);
        }
        else
        {
            // ルート直下の子から走査
            if (auto hierarchy = registry->GetComponent<HierarchyComponent>(prefabRoot))
            {
                for (Entity child : hierarchy->children)
                {
                    if (auto nodeComp = registry->GetComponent<NodeComponent>(child))
                        ProcessMeshNodes(child, nodeComp->name);
                }
            }
        }
    }
}

/// @brief グローバルなワールド行列を計算する
/// @param entity 
/// @param isAnimation 
/// @param meshIndex 
/// @return 
Matrix4x4 Detail::PrefabRenderSystem::CalculateGlobalWorldMatrix(Entity entity, Entity rootEntity)
{
    auto registry = Engine::GetInstance()->GetRegistryECS();
    if (!registry) return Matrix4x4();

    auto transform = registry->GetComponent<Transform3DComponent>(entity);
    if (!transform) return Matrix4x4(); // Transform3DComponentが存在しない場合は単位行列を返す

    auto shakeComp = registry->GetComponent<ShakeComponent>(entity);
    Vector3 shakeOffset = shakeComp ? shakeComp->GetShakeOffset() : Vector3(0.0f, 0.0f, 0.0f);

    // 自身のローカル行列を計算
    Quaternion rotation =
        ToQuaternion(transform->rotation.z, Vector3(0.0f, 0.0f, 1.0f)) *
        ToQuaternion(transform->rotation.y, Vector3(0.0f, 1.0f, 0.0f)) *
        ToQuaternion(transform->rotation.x, Vector3(1.0f, 0.0f, 0.0f));

    // ローカル行列を計算
    Matrix4x4 localWorld = Make3DAffineMatrix4x4(transform->scale, rotation, transform->position + shakeOffset);



    // アニメーションが存在する場合はアニメーションの変換を適用
    auto animationComp = registry->GetComponent<AnimationComponent>(rootEntity);
    auto nodeComp = registry->GetComponent<NodeComponent>(entity);

    // アニメーションが存在する場合はアニメーションの変換を適用
    if (animationComp)
    {
        auto animationStore = Engine::GetInstance()->GetRenderContext()->GetAnimationStore();
        auto animationData = animationStore->GetAnimationData(animationComp->handle);

        if (animationData)
        {
            int32_t animNodeIndex = -1;

            // NodeComponentが存在する場合は、ノード名からアニメーションノードのインデックスを取得
            if (nodeComp)
            {
                auto it = animationData->indices.find(nodeComp->name);
                if (it != animationData->indices.end())
                {
                    animNodeIndex = it->second;
                }
            }

            // アニメーションノードが見つかった場合は、アニメーションの変換を適用
            if (animNodeIndex >= 0 && animNodeIndex < static_cast<int32_t>(animationData->nodes.size()))
            {
                const auto& animNode = animationData->nodes[animNodeIndex];

                Vector3 animationTranslate = animNode.translate.empty() ? Vector3() : CalculateValue(animNode.translate, animationComp->currentTime);
                Quaternion animationRotate = animNode.rotate.empty() ? Quaternion() : CalculateValue(animNode.rotate, animationComp->currentTime);
                Vector3 animationScale = animNode.scale.empty() ? Vector3(1.0f, 1.0f, 1.0f) : CalculateValue(animNode.scale, animationComp->currentTime);

                // アニメーションの変換をローカル行列に適用
                Matrix4x4 animationMatrix = Make3DAffineMatrix4x4(animationScale, animationRotate, animationTranslate);
                localWorld = animationMatrix * localWorld;
            }
        }
    }


    // 親子関係コンポーネントがあり、かつ親が設定されている場合は親の行列を掛ける
    Entity parentEntity = kNullEntity;

    if (registry->HasComponent<HierarchyComponent>(entity))
    {
        auto hierarchy = registry->GetComponent<HierarchyComponent>(entity);
        if (hierarchy) parentEntity = hierarchy->parent;
    }
    else if (registry->HasComponent<JointHierarchyComponent>(entity))
    {
        auto hierarchy = registry->GetComponent<JointHierarchyComponent>(entity);
        if (hierarchy) parentEntity = hierarchy->parent;
    }

    if (parentEntity != kNullEntity)
    {
        Matrix4x4 parentWorld = CalculateGlobalWorldMatrix(parentEntity, rootEntity);
        return localWorld * parentWorld;
    }

    return localWorld;
}
