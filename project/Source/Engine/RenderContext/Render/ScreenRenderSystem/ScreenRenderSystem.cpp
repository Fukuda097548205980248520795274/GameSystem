#include "ScreenRenderSystem.hpp"
#include "Engine.hpp"
#include "ECS/ComponentECS/DataForGPU/DataForGPU.hpp"
#include <cassert>
#include <cstring>
#include <vector>

/// @brief 初期化
/// @param device 
void Detail::ScreenRenderSystem::Initialize(ID3D12Device* device)
{
    assert(device);

    // Engineのインスタンスを取得する
    auto engine = Engine::GetInstance();
    assert(engine);

    // PSOエディタを取得する
    auto psoEditor = engine->GetPSOEditor();
    assert(psoEditor);

    psoEditor_ = psoEditor;

    // 共通の単位矩形バッファを作成する
    CreateQuadMesh(device);
}

/// @brief 更新処理
/// @param commandList 
/// @param frameIndex 
void Detail::ScreenRenderSystem::Update(ID3D12GraphicsCommandList* /*commandList*/, int32_t frameIndex)
{
    // トランスフォームの更新
    UpdateTransform(frameIndex);
}

/// @brief スプライトエンティティを作成する
/// @param textureHandle 
/// @return 
Entity Detail::ScreenRenderSystem::CreateSpriteEntity(TextureHandle textureHandle)
{
    auto engine = Engine::GetInstance();
    if (!engine) return kNullEntity;

    auto registry = engine->GetRegistryECS();
    if (!registry) return kNullEntity;

    // エンティティを作成する
    Entity entity = registry->CreateEntity();

    // テクスチャをエンティティにアタッチする
    if (!AttachTextureToEntity(entity, textureHandle))
    {
        registry->DestroyEntity(entity);
        return kNullEntity;
    }

    return entity;
}

/// @brief すべての2D描画を実行する
/// @param commandList 
/// @param passPriority 
void Detail::ScreenRenderSystem::ExecuteAll(ID3D12GraphicsCommandList* commandList, int passPriority)
{
    if (passPriority < 0) return;

    auto engine = Engine::GetInstance();
    if (!engine) return;

    auto renderContext = engine->GetRenderContext();
    if (!renderContext) return;

    auto resourceStore = renderContext->GetResourceStore();
    if (!resourceStore) return;

    auto textureStore = renderContext->GetTextureStore();
    if (!textureStore) return;

    auto registry = engine->GetRegistryECS();
    if (!registry) return;

    // SpriteComponentの配列を取得する
    auto* spriteArray = registry->GetComponentArray<SpriteComponent>();
    if (!spriteArray) return;

    const auto& entities = spriteArray->GetEntities();
    int32_t frameIndex = engine->GetFrameIndex();

    // 該当 passPriority の有効なスプライトを収集する
    std::vector<std::pair<Entity, int>> sortedEntities;
    for (Entity entity : entities)
    {
        auto sprite = registry->GetComponent<SpriteComponent>(entity);

        // 3Dスプライトの描画順序を制御するために、描画済みの3Dスプライトを保持するセットを使用して、描画済みの3Dスプライトは描画しないようにする
        if (sprite && sprite->isEnabled && sprite->passPriority == passPriority && culled3DSprites_.find(entity) == culled3DSprites_.end())
        {
            sortedEntities.push_back({ entity, sprite->priority });
        }
    }

    // 描画対象がなければ終了する
    if (sortedEntities.empty()) return;

    // 同一パス内の priority に基づいて昇順で安定ソート（数値が小さいほど先に描画）
    std::stable_sort(sortedEntities.begin(), sortedEntities.end(), [](const auto& a, const auto& b) { return a.second < b.second; });

    // 全スプライト共通の単位矩形バッファをバインドする
    commandList->IASetVertexBuffers(0, 1, &quadVBView_);
    commandList->IASetIndexBuffer(&quadIBView_);


    for (const auto& [entity, priority] : sortedEntities)
    {
        auto spriteComp = registry->GetComponent<SpriteComponent>(entity);
        auto psoComp = registry->GetComponent<PSOComponent>(entity);
        auto material = registry->GetComponent<MaterialComponent>(entity);
        auto uvTransform = registry->GetComponent<UVTransformComponent>(entity);
        auto texture = registry->GetComponent<TextureComponent>(entity);
        auto transformCB = registry->GetComponent<SpriteTransformConstantBufferComponent>(entity);
        auto materialCB = registry->GetComponent<MaterialConstantBufferComponent>(entity);
        if (!spriteComp || !psoComp || !material || !uvTransform || !texture || !transformCB || !materialCB) continue;

        // PSOを取得する
        auto psoItem = psoEditor_->GetPSOItem(psoComp->psoName);
        if (!psoItem || !psoItem->pso || !psoItem->rootSig) continue;

        commandList->SetPipelineState(psoItem->pso.Get());
        commandList->SetGraphicsRootSignature(psoItem->rootSig.Get());

        // PSOの要求に従って動的にパラメータをバインドする
        for (UINT i = 0; i < psoItem->desc.rootParameters.size(); ++i)
        {
            const auto& param = psoItem->desc.rootParameters[i];

            switch (param.binding)
            {
            case RenderBinding::Transform:
            {
                auto cbResource = resourceStore->Get<ConstantBufferResource<Render2DTransformDataForGPU>>(transformCB->handle);
                if (cbResource) cbResource->RegisterGraphics(commandList, i, frameIndex);
                break;
            }
            case RenderBinding::Material:
            {
                Matrix4x4 flipMatrix =
                    Make3DScaleMatrix4x4(Vector3(spriteComp->flipX ? -1.0f : 1.0f, spriteComp->flipY ? -1.0f : 1.0f, 1.0f)) *
                    Make3DTranslateMatrix4x4(Vector3(spriteComp->flipX ? 1.0f : 0.0f, spriteComp->flipY ? 1.0f : 0.0f, 0.0f));

                Matrix4x4 baseUvMatrix =
                    Make3DScaleMatrix4x4(Vector3(uvTransform->scale.x, uvTransform->scale.y, 1.0f)) *
                    Make3DRotateZMatrix4x4(uvTransform->radian) *
                    Make3DTranslateMatrix4x4(Vector3(uvTransform->offset.x, uvTransform->offset.y, 0.0f));

                UnLightingMaterialDataForGPU data;
                data.color = material->color;
                data.uvTransform = flipMatrix * baseUvMatrix;

                if (auto cb = resourceStore->Get<ConstantBufferResource<UnLightingMaterialDataForGPU>>(materialCB->handle))
                {
                    if (auto mappedData = cb->GetData(frameIndex))
                        *mappedData = data;

                    cb->RegisterGraphics(commandList, i, frameIndex);
                }
                break;
            }
            case RenderBinding::Texture:
            {
                commandList->SetGraphicsRootDescriptorTable(i, textureStore->GetSrvHandle(texture->handle).gpuHandle);
                break;
            }
            default:
                break;
            }
        }

        // プリミティブトポロジーを設定する
        if (psoItem->desc.primitiveTopology == D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE) commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        else if (psoItem->desc.primitiveTopology == D3D12_PRIMITIVE_TOPOLOGY_TYPE_LINE) commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_LINELIST);
        else if (psoItem->desc.primitiveTopology == D3D12_PRIMITIVE_TOPOLOGY_TYPE_POINT) commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_POINTLIST);

        // 矩形（6インデックス）を描画する
        commandList->DrawIndexedInstanced(6, 1, 0, 0, 0);
    }
}

/// @brief エンティティにテクスチャをアタッチする
/// @param rootEntity 
/// @param textureHandle 
/// @return 
bool Detail::ScreenRenderSystem::AttachTextureToEntity(Entity rootEntity, TextureHandle textureHandle)
{
    if (rootEntity == kNullEntity) return false;

    auto engine = Engine::GetInstance();
    if (!engine) return false;

    auto renderContext = engine->GetRenderContext();
    if (!renderContext) return false;

    auto resourceStore = renderContext->GetResourceStore();
    if (!resourceStore) return false;

    auto uploadBufferAllocator = resourceStore->GetUploadBufferAllocator();
    int32_t maxBufferCount = engine->GetMaxBufferCount();

    auto registry = engine->GetRegistryECS();
    if (!registry) return false;

    auto textureStore = renderContext->GetTextureStore();
    if (!textureStore) return false;

    // 無効なハンドルならデフォルトテクスチャにフォールバック
    if (!textureHandle.IsValid())
    {
        textureHandle = textureStore->GetDefaultTextureHandle();
    }

    // すでにスプライト関連コンポーネントが紐づいている場合はクリーンアップ
    DetachTexturesFromEntity(rootEntity);

    // 位置・階層コンポーネントは不足分のみ追加する
    if (!registry->HasComponent<Transform2DComponent>(rootEntity) && !registry->HasComponent<Transform3DComponent>(rootEntity))
    {
        registry->AddComponent(rootEntity, Transform2DComponent());
    }
    if (!registry->HasComponent<HierarchyComponent>(rootEntity))
    {
        registry->AddComponent(rootEntity, HierarchyComponent());
    }

    // 描画用コンポーネントを追加する（元画像サイズを初期サイズにする）
    SpriteComponent spriteComp;
    renderContext->EnsureTextureLoaded(textureHandle); // 遅延ロードを保証する
    size_t texWidth = textureStore->GetTextureWidth(textureHandle);
    size_t texHeight = textureStore->GetTextureHeight(textureHandle);
    if (texWidth > 0 && texHeight > 0)
    {
        spriteComp.size = Vector2(static_cast<float>(texWidth), static_cast<float>(texHeight));
    }

    registry->AddComponent(rootEntity, spriteComp);
    registry->AddComponent(rootEntity, PSOComponent("Default_Render2D"));
    registry->AddComponent(rootEntity, MaterialComponent());
    registry->AddComponent(rootEntity, UVTransformComponent());

    TextureComponent textureComp(textureHandle);
    textureComp.filePath = textureStore->GetFilePath(textureHandle);
    registry->AddComponent(rootEntity, textureComp);

    registry->AddComponent(rootEntity, SpriteTransformConstantBufferComponent(
        resourceStore->Create<ConstantBufferResource<Render2DTransformDataForGPU>>(uploadBufferAllocator, maxBufferCount)));
    registry->AddComponent(rootEntity, MaterialConstantBufferComponent(
        resourceStore->Create<ConstantBufferResource<UnLightingMaterialDataForGPU>>(uploadBufferAllocator, maxBufferCount)));

    return true;
}

/// @brief テクスチャをエンティティからデタッチする
/// @param rootEntity 
void Detail::ScreenRenderSystem::DetachTexturesFromEntity(Entity rootEntity)
{
    if (rootEntity == kNullEntity) return;

    auto engine = Engine::GetInstance();
    if (!engine) return;

    auto registry = engine->GetRegistryECS();
    if (!registry) return;

    // 親も子も無くなった場合は HierarchyComponent も削除する
    if (auto hierarchy = registry->GetComponent<HierarchyComponent>(rootEntity))
    {
        if (hierarchy->parent == kNullEntity && hierarchy->children.empty())
        {
            registry->RemoveComponent<HierarchyComponent>(rootEntity);
        }
    }

    if (registry->HasComponent<SpriteComponent>(rootEntity))
        registry->RemoveComponent<SpriteComponent>(rootEntity);
    if (registry->HasComponent<PSOComponent>(rootEntity))
        registry->RemoveComponent<PSOComponent>(rootEntity);
    if (registry->HasComponent<MaterialComponent>(rootEntity))
        registry->RemoveComponent<MaterialComponent>(rootEntity);
    if (registry->HasComponent<UVTransformComponent>(rootEntity))
        registry->RemoveComponent<UVTransformComponent>(rootEntity);
    if (registry->HasComponent<TextureComponent>(rootEntity))
        registry->RemoveComponent<TextureComponent>(rootEntity);
    if (registry->HasComponent<SpriteTransformConstantBufferComponent>(rootEntity))
        registry->RemoveComponent<SpriteTransformConstantBufferComponent>(rootEntity);
    if (registry->HasComponent<MaterialConstantBufferComponent>(rootEntity))
        registry->RemoveComponent<MaterialConstantBufferComponent>(rootEntity);
}

/// @brief スプライト共通の単位矩形メッシュを作成する
/// @param device 
void Detail::ScreenRenderSystem::CreateQuadMesh(ID3D12Device* device)
{
    // 左上原点 (0,0) ～ 右下 (1,1) の単位矩形
    const Vertex2DDataForGPU vertices[4] =
    {
        { Vector4(0.0f, 0.0f, 0.0f, 1.0f), Vector2(0.0f, 0.0f) }, // 左上
        { Vector4(1.0f, 0.0f, 0.0f, 1.0f), Vector2(1.0f, 0.0f) }, // 右上
        { Vector4(0.0f, 1.0f, 0.0f, 1.0f), Vector2(0.0f, 1.0f) }, // 左下
        { Vector4(1.0f, 1.0f, 0.0f, 1.0f), Vector2(1.0f, 1.0f) }, // 右下
    };

    // NDC上で時計回り（表面）になるインデックス
    const uint32_t indices[6] = { 0, 1, 2, 2, 1, 3 };

    // アップロード用バッファを作成するラムダ関数
    auto createUploadBuffer = [&](const void* srcData, UINT byteSize, Microsoft::WRL::ComPtr<ID3D12Resource>& outBuffer)
        {
            D3D12_HEAP_PROPERTIES heapProps{};
            heapProps.Type = D3D12_HEAP_TYPE_UPLOAD;

            D3D12_RESOURCE_DESC resDesc{};
            resDesc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
            resDesc.Width = byteSize;
            resDesc.Height = 1;
            resDesc.DepthOrArraySize = 1;
            resDesc.MipLevels = 1;
            resDesc.SampleDesc.Count = 1;
            resDesc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

            HRESULT hr = device->CreateCommittedResource(
                &heapProps,
                D3D12_HEAP_FLAG_NONE,
                &resDesc,
                D3D12_RESOURCE_STATE_GENERIC_READ,
                nullptr,
                IID_PPV_ARGS(&outBuffer));
            assert(SUCCEEDED(hr));

            void* mapped = nullptr;
            hr = outBuffer->Map(0, nullptr, &mapped);
            assert(SUCCEEDED(hr));
            std::memcpy(mapped, srcData, byteSize);
            outBuffer->Unmap(0, nullptr);
        };

    // 頂点バッファを作成する
    const UINT vbSize = sizeof(vertices);
    createUploadBuffer(vertices, vbSize, quadVertexBuffer_);
    quadVBView_.BufferLocation = quadVertexBuffer_->GetGPUVirtualAddress();
    quadVBView_.SizeInBytes = vbSize;
    quadVBView_.StrideInBytes = sizeof(Vertex2DDataForGPU);

    // インデックスバッファを作成する
    const UINT ibSize = sizeof(indices);
    createUploadBuffer(indices, ibSize, quadIndexBuffer_);
    quadIBView_.BufferLocation = quadIndexBuffer_->GetGPUVirtualAddress();
    quadIBView_.SizeInBytes = ibSize;
    quadIBView_.Format = DXGI_FORMAT_R32_UINT;
}

/// @brief トランスフォームの更新
/// @param frameIndex 
void Detail::ScreenRenderSystem::UpdateTransform(int32_t frameIndex)
{
    culled3DSprites_.clear();

    auto engine = Engine::GetInstance();
    if (!engine) return;

    auto renderContext = engine->GetRenderContext();
    if (!renderContext) return;

    auto resourceStore = renderContext->GetResourceStore();
    if (!resourceStore) return;

    auto registry = engine->GetRegistryECS();
    if (!registry) return;

    auto* spriteArray = registry->GetComponentArray<SpriteComponent>();
    if (!spriteArray) return;

    auto swapChain = renderContext->GetSwapChain();
    if (!swapChain) return;

    // スクリーンの幅と高さを取得する
    const auto& swapChainDesc = swapChain->GetSwapChainDesc();
    float screenWidth = static_cast<float>(swapChainDesc.Width);
    float screenHeight = static_cast<float>(swapChainDesc.Height);

    // 2D描画用の平行投影行列（左上原点・Y軸下向き）
    Matrix4x4 orthoProjection = MakeOrthographicMatrix4x4(0.0f, 0.0f, screenWidth, screenHeight, 0.0f, 100.0f);

    // 3D追従スプライトが存在するときだけカメラのViewProjectionを取得する
    bool cameraVPInitialized = false;
    bool hasCameraVP = false;
    Matrix4x4 cameraViewProjection = MakeIdentityMatrix4x4();

    for (Entity entity : spriteArray->GetEntities())
    {
        auto spriteComp = registry->GetComponent<SpriteComponent>(entity);
        if (!spriteComp || !spriteComp->isEnabled) continue;

        auto transformCB = registry->GetComponent<SpriteTransformConstantBufferComponent>(entity);
        if (!transformCB) continue;

        Render2DTransformDataForGPU data;

        if (auto* transform3D = registry->GetComponent<Transform3DComponent>(entity))
        {
            if (!cameraVPInitialized)
            {
                hasCameraVP = TryGetCameraViewProjection(cameraViewProjection);
                cameraVPInitialized = true;
            }

            if (!hasCameraVP)
            {
                culled3DSprites_.insert(entity);
                continue;
            }

            // 3Dワールド座標を取得する
            Matrix4x4 globalWorld3D = CalculateGlobalWorldMatrix3D(entity);
            Vector3 worldPos(globalWorld3D.m[3][0], globalWorld3D.m[3][1], globalWorld3D.m[3][2]);

            // 3Dワールド座標を2Dスクリーン座標へ投影する
            Vector2 screenPos{};
            if (!ProjectWorldToScreen(worldPos, cameraViewProjection, screenWidth, screenHeight, screenPos))
            {
                // 画面外に出ている場合は描画しないs
                culled3DSprites_.insert(entity);
                continue;
            }

            // レティクル表示用: サイズはピクセル単位×自身の3DスケールXY、回転はZ軸回転を使用
            Matrix4x4 sizeMatrix = Make3DScaleMatrix4x4(Vector3(spriteComp->size.x * transform3D->scale.x, spriteComp->size.y * transform3D->scale.y, 1.0f));
            Matrix4x4 rotateMatrix = Make3DRotateZMatrix4x4(transform3D->rotation.z);
            Matrix4x4 translateMatrix = Make3DTranslateMatrix4x4(Vector3(screenPos.x, screenPos.y, 0.0f));

            data.worldViewProjection = (sizeMatrix * rotateMatrix * translateMatrix) * orthoProjection;
        }
        else
        {
            // 従来の2Dスプライト処理
            Matrix4x4 globalWorld = CalculateGlobalWorldMatrix(entity);
            Matrix4x4 sizeMatrix = Make3DScaleMatrix4x4(Vector3(spriteComp->size.x, spriteComp->size.y, 1.0f));
            data.worldViewProjection = (sizeMatrix * globalWorld) * orthoProjection;
        }

        // アンカー位置を反映する（Y軸は反転する）
        data.anchor = Vector2(spriteComp->anchor.x, -spriteComp->anchor.y);

        if (auto* cb = resourceStore->Get<ConstantBufferResource<Render2DTransformDataForGPU>>(transformCB->handle))
        {
            if (auto* mappedData = cb->GetData(frameIndex))
                *mappedData = data;
        }
    }
}

/// @brief グローバルなワールド行列を計算する（sizeは含めない）
/// @param entity 
/// @return 
Matrix4x4 Detail::ScreenRenderSystem::CalculateGlobalWorldMatrix(Entity entity)
{
    auto engine = Engine::GetInstance();
    if (!engine) return MakeIdentityMatrix4x4();

    auto registry = engine->GetRegistryECS();
    if (!registry) return MakeIdentityMatrix4x4();

    Matrix4x4 localWorld = MakeIdentityMatrix4x4();
    if (auto transform = registry->GetComponent<Transform2DComponent>(entity))
    {
        localWorld =
            Make3DScaleMatrix4x4(Vector3(transform->scale.x, transform->scale.y, 1.0f)) *
            Make3DRotateZMatrix4x4(transform->rotation) *
            Make3DTranslateMatrix4x4(Vector3(transform->position.x, transform->position.y, 0.0f));
    }

    if (auto hierarchy = registry->GetComponent<HierarchyComponent>(entity))
    {
        if (hierarchy->parent != kNullEntity)
        {
            Matrix4x4 parentWorld = CalculateGlobalWorldMatrix(hierarchy->parent);
            return localWorld * parentWorld;
        }
    }

    return localWorld;
}

/// @brief グローバルなワールド行列を計算する（3D用）
/// @param entity 
/// @return 
Matrix4x4 Detail::ScreenRenderSystem::CalculateGlobalWorldMatrix3D(Entity entity)
{
    auto engine = Engine::GetInstance();
    if (!engine) return MakeIdentityMatrix4x4();

    auto registry = engine->GetRegistryECS();
    if (!registry) return MakeIdentityMatrix4x4();

    Matrix4x4 localWorld = MakeIdentityMatrix4x4();
    if (auto transform = registry->GetComponent<Transform3DComponent>(entity))
    {
        // 3Dスケール・回転・平行移動を組み合わせてローカルワールド行列を計算する
        localWorld = Make3DScaleMatrix4x4(transform->scale) *
            Make3DRotateXMatrix4x4(transform->rotation.x) * Make3DRotateYMatrix4x4(transform->rotation.y) * Make3DRotateZMatrix4x4(transform->rotation.z) *
            Make3DTranslateMatrix4x4(transform->position);
    }

    // 親が存在する場合は親のワールド行列を取得して掛け合わせる
    if (auto hierarchy = registry->GetComponent<HierarchyComponent>(entity))
    {
        if (hierarchy->parent != kNullEntity)
        {
            Matrix4x4 parentWorld = CalculateGlobalWorldMatrix3D(hierarchy->parent);
            return localWorld * parentWorld;
        }
    }

    return localWorld;
}

/// @brief 現在のアクティブカメラのビュー射影行列を取得する
/// @param outViewProjection 
/// @return 
bool Detail::ScreenRenderSystem::TryGetCameraViewProjection(Matrix4x4& outViewProjection) const
{
    auto engine = Engine::GetInstance();
    if (!engine) return false;

    auto cameraSystem = engine->GetCameraSystem();
    if (!cameraSystem) return false;

    Entity currentCam = cameraSystem->GetCurrentCamera();
    if (currentCam == kNullEntity) return false;

    
    // カメラのビュー行列と射影行列を取得して掛け合わせる
    outViewProjection = cameraSystem->GetViewMatrix() * cameraSystem->GetProjectionMatrix();
    return true;
}

/// @brief 3Dワールド座標を2Dスクリーン座標（左上原点）へ投影する
/// @param worldPos 
/// @param viewProjection 
/// @param screenWidth 
/// @param screenHeight 
/// @param outScreenPos 
/// @return 
bool Detail::ScreenRenderSystem::ProjectWorldToScreen(const Vector3& worldPos, const Matrix4x4& viewProjection, float screenWidth, float screenHeight, Vector2& outScreenPos) const
{
    // 3Dワールド座標をクリップ空間に変換する
    const float clipX = worldPos.x * viewProjection.m[0][0] + worldPos.y * viewProjection.m[1][0] + worldPos.z * viewProjection.m[2][0] + viewProjection.m[3][0];
    const float clipY = worldPos.x * viewProjection.m[0][1] + worldPos.y * viewProjection.m[1][1] + worldPos.z * viewProjection.m[2][1] + viewProjection.m[3][1];
    const float clipZ = worldPos.x * viewProjection.m[0][2] + worldPos.y * viewProjection.m[1][2] + worldPos.z * viewProjection.m[2][2] + viewProjection.m[3][2];
    const float clipW = worldPos.x * viewProjection.m[0][3] + worldPos.y * viewProjection.m[1][3] + worldPos.z * viewProjection.m[2][3] + viewProjection.m[3][3];

    // クリップ空間のWが0に近い場合は投影できない
    if (clipW <= 0.0001f) return false;

    const float invW = 1.0f / clipW;
    const float ndcX = clipX * invW;
    const float ndcY = clipY * invW;
    const float ndcZ = clipZ * invW;

    // ニア・ファークリップ平面の外側
    if (ndcZ < 0.0f || ndcZ > 1.0f) return false;

    // NDC座標をスクリーン座標に変換する（左上原点）
    outScreenPos.x = (ndcX * 0.5f + 0.5f) * screenWidth;
    outScreenPos.y = (1.0f - (ndcY * 0.5f + 0.5f)) * screenHeight;
    return true;
}
