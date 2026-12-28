#include "PSOEditor.hpp"
#include "Engine.hpp"
#include "Func/ConvertString/ConvertString.hpp"

/// @brief 初期化
/// @param device 
/// @param compiler 
void Detail::PSOEditor::Initialize(ID3D12Device* device, ShaderCompiler* compiler)
{
    // PSOファイルリストとシェーダファイルリストを更新する
    RefreshPsoFileList();
    RefreshShaderFileList();


    /*-------------------------------
        デフォルト用の描画PSOを追加
    -------------------------------*/

    // エディタ生成時に初期用のシェーダを読み込んだデフォルトPSOを追加する
    PSOItem defaultRender3DItem;
    defaultRender3DItem.name = "Default_Render3D";

    // デフォルトのシェーダパスを設定する
    defaultRender3DItem.desc.vsPath = L"./Assets/Internal/Shader/Render/Render3D/Render3D.VS.hlsl";
    defaultRender3DItem.desc.psPath = L"./Assets/Internal/Shader/Render/Render3D/Render3D.PS.hlsl";
    AutoSetupRootParameters(defaultRender3DItem.desc);

    // ルートパラメータのバインディングを自動設定する
    defaultRender3DItem.desc.rootParameters[0].binding = RenderBinding::Transform;
    defaultRender3DItem.desc.rootParameters[1].binding = RenderBinding::Material;
    defaultRender3DItem.desc.rootParameters[2].binding = RenderBinding::Camera;
    defaultRender3DItem.desc.rootParameters[3].binding = RenderBinding::NumLights;
    defaultRender3DItem.desc.rootParameters[4].binding = RenderBinding::DirectionalLight;
    defaultRender3DItem.desc.rootParameters[5].binding = RenderBinding::PointLight;
    defaultRender3DItem.desc.rootParameters[6].binding = RenderBinding::SpotLight;
    defaultRender3DItem.desc.rootParameters[7].binding = RenderBinding::LightCullingTitle;
    defaultRender3DItem.desc.rootParameters[8].binding = RenderBinding::Texture;

    // 自動再構築のフラグを立てておき、最初にDrawUIが呼ばれたタイミングでビルドを走らせる
    defaultRender3DItem.isDirty = true;

    // リストに追加して選択状態にする
    psoItems_.push_back(defaultRender3DItem);


    /*------------------------
        2D描画用のPSOを追加
    ------------------------*/

    // エディタ生成時に初期用のシェーダを読み込んだデフォルトPSOを追加する
    PSOItem defaultRender2DItem;
    defaultRender2DItem.name = "Default_Render2D";

    // デフォルトのシェーダパスを設定する
    defaultRender2DItem.desc.vsPath = L"./Assets/Internal/Shader/Render/Render2D/Render2D.VS.hlsl";
    defaultRender2DItem.desc.psPath = L"./Assets/Internal/Shader/Render/Render2D/Render2D.PS.hlsl";
    AutoSetupRootParameters(defaultRender2DItem.desc);

    // ルートパラメータのバインディングを自動設定する
    defaultRender2DItem.desc.rootParameters[0].binding = RenderBinding::Transform;
    defaultRender2DItem.desc.rootParameters[1].binding = RenderBinding::Material;
    defaultRender2DItem.desc.rootParameters[2].binding = RenderBinding::Texture;

    // 2D描画用のPSOは深度テストを無効化する
    defaultRender2DItem.desc.depthEnable = false;
    defaultRender2DItem.desc.depthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;
    defaultRender2DItem.desc.cullMode = D3D12_CULL_MODE_NONE;

    // 自動再構築のフラグを立てておき、最初にDrawUIが呼ばれたタイミングでビルドを走らせる
    defaultRender2DItem.isDirty = true;

    // リストに追加して選択状態にする
    psoItems_.push_back(defaultRender2DItem);


    /*--------------------------------------
        デフォルト用のプレハブ描画PSOを追加
    --------------------------------------*/

    // エディタ生成時に初期用のシェーダを読み込んだデフォルトPSOを追加する
    PSOItem defaultPrefab3DItem;
    defaultPrefab3DItem.name = "Default_Prefab3D";

    // デフォルトのシェーダパスを設定する
    defaultPrefab3DItem.desc.vsPath = L"./Assets/Internal/Shader/Prefab/Prefab3D/Prefab3D.VS.hlsl";
    defaultPrefab3DItem.desc.psPath = L"./Assets/Internal/Shader/Prefab/Prefab3D/Prefab3D.PS.hlsl";
    AutoSetupRootParameters(defaultPrefab3DItem.desc);

    // ルートパラメータのバインディングを自動設定する
    defaultPrefab3DItem.desc.rootParameters[0].binding = RenderBinding::InstaceData;
    defaultPrefab3DItem.desc.rootParameters[1].binding = RenderBinding::Camera;
    defaultPrefab3DItem.desc.rootParameters[2].binding = RenderBinding::NumLights;
    defaultPrefab3DItem.desc.rootParameters[3].binding = RenderBinding::DirectionalLight;
    defaultPrefab3DItem.desc.rootParameters[4].binding = RenderBinding::PointLight;
    defaultPrefab3DItem.desc.rootParameters[5].binding = RenderBinding::SpotLight;
    defaultPrefab3DItem.desc.rootParameters[6].binding = RenderBinding::LightCullingTitle;
    defaultPrefab3DItem.desc.rootParameters[7].binding = RenderBinding::Texture;

    // 自動再構築のフラグを立てておき、最初にDrawUIが呼ばれたタイミングでビルドを走らせる
    defaultPrefab3DItem.isDirty = true;

    // リストに追加して選択状態にする
    psoItems_.push_back(defaultPrefab3DItem);



    /*-------------------------------
        グレースケール用PSOを追加
    -------------------------------*/

    // エディタ生成時に初期用のシェーダを読み込んだデフォルトPSOを追加する
    PSOItem grayscaleItem;
    grayscaleItem.name = "GrayscalePSO";
    grayscaleItem.desc.vsPath = L"./Assets/Shader/PostEffect/Fullscreen.VS.hlsl";
    grayscaleItem.desc.psPath = L"./Assets/Shader/PostEffect/Grayscale/Grayscale.PS.hlsl";
    AutoSetupRootParameters(grayscaleItem.desc);

    // ルートパラメータのバインディング設定
    for (auto& param : grayscaleItem.desc.rootParameters)
    {
        if (param.type == CustomRootParamType::CBV && param.shaderRegister == 0)
        {
            param.binding = RenderBinding::Custom;
        }
        else if (param.type == CustomRootParamType::DescriptorTable && !param.descriptorRanges.empty() && param.descriptorRanges[0].baseShaderRegister == 0)
        {
            param.binding = RenderBinding::PostEffectSource;
        }
    }

    // ポストエフェクト用のパイプライン設定
    grayscaleItem.desc.depthEnable = false;
    grayscaleItem.desc.depthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;
    grayscaleItem.desc.cullMode = D3D12_CULL_MODE_NONE; // フルスクリーン三角形のカリング防止
    grayscaleItem.desc.inputLayouts.clear(); // SV_VertexIDのみ使用するため空
    grayscaleItem.isDirty = true;

    psoItems_.push_back(grayscaleItem);



    /*-------------------------------
        ヴィネッティング用PSOを追加
    -------------------------------*/

    // エディタ生成時に初期用のシェーダを読み込んだデフォルトPSOを追加する
    PSOItem vignettingItem;
    vignettingItem.name = "VignettingPSO";
    vignettingItem.desc.vsPath = L"./Assets/Shader/PostEffect/Fullscreen.VS.hlsl";
    vignettingItem.desc.psPath = L"./Assets/Shader/PostEffect/Vignetting/Vignetting.PS.hlsl";
    AutoSetupRootParameters(vignettingItem.desc);

    // ルートパラメータのバインディング設定
    for (auto& param : vignettingItem.desc.rootParameters)
    {
        if (param.type == CustomRootParamType::CBV && param.shaderRegister == 0)
        {
            param.binding = RenderBinding::Custom;
        }
        else if (param.type == CustomRootParamType::DescriptorTable && !param.descriptorRanges.empty() && param.descriptorRanges[0].baseShaderRegister == 0)
        {
            param.binding = RenderBinding::PostEffectSource;
        }
    }

    // ポストエフェクト用のパイプライン設定
    vignettingItem.desc.depthEnable = false;
    vignettingItem.desc.depthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;
    vignettingItem.desc.cullMode = D3D12_CULL_MODE_NONE; // フルスクリーン三角形のカリング防止
    vignettingItem.desc.inputLayouts.clear(); // SV_VertexIDのみ使用するため空
    vignettingItem.isDirty = true;

    psoItems_.push_back(vignettingItem);




    // 自動再構築を有効化して、最初のフレームでビルドを走らせる
    isAutoRebuild_ = true;
    selectedIndex_ = 0;

    // 初期化のためのビルド
    BuildDirtyPSOs(device, compiler);
}


/// @brief 更新処理
void Detail::PSOEditor::Update()
{
#ifdef DEVELOPMENT

    // シェーダファイルの保存（更新）を監視
    CheckShaderFileUpdates();

	auto engine = Engine::GetInstance();

	// 安全に破棄できるフレーム数を取得
	uint32_t safeFrameAge = 2;
	if (engine) safeFrameAge = engine->GetMaxBufferCount();

	// 古いPSOやルートシグネチャを破棄するためのキューを更新
	for (auto it = garbageQueue_.begin(); it != garbageQueue_.end(); )
	{
		it->frameAge++;
		if (it->frameAge >= safeFrameAge)
		{
			// イテレータ削除時の ComPtr デストラクタ呼び出しにより、ここで安全に Release される
			it = garbageQueue_.erase(it);
		}
		else
		{
			++it;
		}
	}

#endif
}

/// @brief UIを描画する
/// @param device 
/// @param compiler 
void Detail::PSOEditor::DrawUI(ID3D12Device* device, ShaderCompiler* compiler)
{
#ifdef DEVELOPMENT

	ImGui::Begin("PSO動的エディタ");
	auto engine = Engine::GetInstance();

	// PSOデータファイルのプルダウン描画
	std::string psoFilePreview = (selectedPsoFileIndex_ >= 0 && selectedPsoFileIndex_ < static_cast<int>(psoFileList_.size()))
		? psoFileList_[selectedPsoFileIndex_]
		: "ファイルを選択してください...";

	ImGui::SetNextItemWidth(250.0f);
	bool isComboOpen = ImGui::BeginCombo("PSOデータファイル", psoFilePreview.c_str());

	if (isComboOpen)
	{
		// 開いた最初の1フレーム（瞬間）のみファイルリストをリフレッシュ
		if (!wasComboOpen_)
		{
			RefreshPsoFileList();

			// 現在選択・編集中のファイル名とリスト内のインデックスを再同期
			selectedPsoFileIndex_ = -1;
			for (int i = 0; i < static_cast<int>(psoFileList_.size()); ++i)
			{
				if (std::filesystem::path(psoFileList_[i]).stem().string() == saveFileNameBuffer_)
				{
					selectedPsoFileIndex_ = i;
					break;
				}
			}
		}

		for (int i = 0; i < static_cast<int>(psoFileList_.size()); ++i)
		{
			bool isSelected = (selectedPsoFileIndex_ == i);

			if (ImGui::Selectable(psoFileList_[i].c_str(), isSelected))
			{
				selectedPsoFileIndex_ = i;

				// 選択されたファイル名を保存用バッファにコピー
				saveFileNameBuffer_ = std::filesystem::path(psoFileList_[i]).stem().string();

				// プルダウンで選択されたら自動でファイルを読み込む
				LoadFromFile(saveFileNameBuffer_.c_str());
			}

			if (isSelected)
			{
				ImGui::SetItemDefaultFocus();
			}
		}
		ImGui::EndCombo();
	}

	// 現在の開閉状態を保持（次のフレームで判定に使用）
	wasComboOpen_ = isComboOpen;

	ImGui::SameLine();



	// 保存ファイル名の入力欄を追加
	char fileBuf[256];
	strcpy_s(fileBuf, saveFileNameBuffer_.c_str());
	ImGui::SetNextItemWidth(150.0f);
	if (ImGui::InputText("保存ファイル名", fileBuf, sizeof(fileBuf)))
	{
		saveFileNameBuffer_ = fileBuf;
	}
	ImGui::SameLine();

	// 保存ボタンの有効化条件をチェック
	bool canSave = (saveFileNameBuffer_.size() > 0);
	if (!canSave) ImGui::BeginDisabled();
	if (ImGui::Button("保存"))
	{
		// 入力されたファイル名で保存し、リストを更新する
		SaveToFile(saveFileNameBuffer_.c_str());
		RefreshPsoFileList();

		// 保存したファイルをリストから検索し、選択状態（プルダウン）を更新
		for (int i = 0; i < static_cast<int>(psoFileList_.size()); ++i)
		{
			if (std::filesystem::path(psoFileList_[i]).stem().string() == saveFileNameBuffer_)
			{
				selectedPsoFileIndex_ = i;
				break;
			}
		}
	}
	if (!canSave) ImGui::EndDisabled();

	ImGui::SameLine();


	// PSOの追加ボタンとAuto Rebuildトグル
	if (ImGui::Button("新規作成 PSO"))
	{
		PSOItem newItem;
		newItem.name = "PSO_" + std::to_string(psoItems_.size());

		// 保存ファイル名が空（ファイル未選択状態）の場合のみ、デフォルトの保存名としてセット
		if (saveFileNameBuffer_.empty())
		{
			saveFileNameBuffer_ = newItem.name;
		}

		newItem.isDirty = false; // 新規作成時は自動構築しない
		psoItems_.push_back(newItem);
		selectedIndex_ = static_cast<int>(psoItems_.size()) - 1;
	}

	ImGui::SameLine();
	ImGui::Checkbox("変更時に自動再構築", &isAutoRebuild_);

	ImGui::Separator();

	// UIを2カラムに分割 (左: リスト, 右: プロパティ)
	ImGui::Columns(2, "PSOEditorColumns", true);
	ImGui::SetColumnWidth(0, 160.0f);

	// 左カラム：PSOリスト
	for (int i = 0; i < static_cast<int>(psoItems_.size()); ++i)
	{
		bool isSelected = (selectedIndex_ == i);
		std::string label = psoItems_[i].name;

		// 状態をラベルに付与
		if (psoItems_[i].pso == nullptr)
		{
			label += " [未 ビルド]";
		}
		else if (psoItems_[i].isBuildFailed)
		{
			label += " [エラー]";
		}

		// 選択可能なリストアイテムとして表示
		if (ImGui::Selectable(label.c_str(), isSelected))
		{
			selectedIndex_ = i;
		}
	}

	ImGui::NextColumn();

	// 右カラム：選択されたPSOのプロパティ
	if (selectedIndex_ >= 0 && selectedIndex_ < static_cast<int>(psoItems_.size()))
	{
		auto& currentItem = psoItems_[selectedIndex_];
		auto& currentDesc = currentItem.desc;

		// 識別名の編集
		char nameBuf[256];
		strcpy_s(nameBuf, currentItem.name.c_str());
		if (ImGui::InputText("PSO 名", nameBuf, sizeof(nameBuf)))
		{
			currentItem.name = nameBuf;
		}

		// PSO Type の選択を追加
		const char* psoTypeNames[] = { "グラフィックス", "コンピュート" };
		int currentTypeIdx = static_cast<int>(currentDesc.type);
		if (ImGui::Combo("PSO タイプ", &currentTypeIdx, psoTypeNames, _countof(psoTypeNames)))
		{
			currentDesc.type = static_cast<Detail::PSOType>(currentTypeIdx);
			currentItem.isDirty = true;
		}

		// ステータス表示
		ImGui::Text("ステータス: %s", currentItem.statusMessage.c_str());
		ImGui::Separator();


		// シェーダファイルのパス設定 & ファイル実在チェック
		bool vsExists = !currentDesc.vsPath.empty() && std::filesystem::exists(currentDesc.vsPath);
		bool psExists = !currentDesc.psPath.empty() && std::filesystem::exists(currentDesc.psPath);
		bool csExists = !currentDesc.csPath.empty() && std::filesystem::exists(currentDesc.csPath);

		// シェーダファイルのコンボボックス描画用ラムダ関数
		auto DrawShaderCombo = [&](const char* label, std::wstring& currentPathW, bool& wasOpenFlag)
			{
				std::string currentPathUtf8 = ConvertString(currentPathW);
				std::string previewName = currentPathUtf8.empty() ? "選択してください..." : currentPathUtf8;
				bool changed = false;

				bool isComboOpen = ImGui::BeginCombo(label, previewName.c_str());
				if (isComboOpen)
				{
					// 開いた最初の1フレーム（瞬間）のみファイルリストをリフレッシュ
					if (!wasOpenFlag)
					{
						RefreshShaderFileList();
					}

					for (size_t n = 0; n < shaderFileListUtf8_.size(); n++)
					{
						bool isSelected = (currentPathW == shaderFileList_[n]);

						if (ImGui::Selectable(shaderFileListUtf8_[n].c_str(), isSelected))
						{
							currentPathW = shaderFileList_[n];
							changed = true;
						}

						if (isSelected)
						{
							ImGui::SetItemDefaultFocus();
						}
					}
					ImGui::EndCombo();
				}

				// 現在の開閉状態を保持（次のフレームで判定に使用）
				wasOpenFlag = isComboOpen;

				return changed;
			};


        // Graphics 専用のUI
        if (currentDesc.type == Detail::PSOType::Graphics)
        {
            if (ImGui::CollapsingHeader("グラフィックス シェーダファイル", ImGuiTreeNodeFlags_DefaultOpen))
            {
                // 頂点シェーダ
                if (DrawShaderCombo("頂点シェーダ パス", currentDesc.vsPath, wasVsComboOpen_))
                {
                    currentItem.isDirty = true;
                }

                ImGui::SameLine();
                if (ImGui::Button("VSCodeで開く##VS"))
                {
                    OpenInVSCode(currentDesc.vsPath);
                }

                if (!vsExists)
                {
                    ImGui::TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f), "  ↳ 警告 : 頂点シェーダーファイルが見つかりません！");
                }

                // ピクセルシェーダ
                if (DrawShaderCombo("ピクセルシェーダ パス", currentDesc.psPath, wasPsComboOpen_))
                {
                    currentItem.isDirty = true;
                }

                ImGui::SameLine();
                if (ImGui::Button("VSCodeで開く##PS"))
                {
                    OpenInVSCode(currentDesc.psPath);
                }

                if (!psExists)
                {
                    ImGui::TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f), " ↳ 警告 : ピクセルシェーダーファイルが見つかりません！");
                }

                // 自動設定ボタン
                if (ImGui::Button("シェーダから自動設定"))
                {
                    AutoSetupRootParameters(currentDesc);
                    currentItem.isDirty = true;
                }
            }
        } else if (currentDesc.type == Detail::PSOType::Compute)
        {
            // Compute 専用のUI
            if (ImGui::CollapsingHeader("コンピュート シェーダファイル", ImGuiTreeNodeFlags_DefaultOpen))
            {
                if (DrawShaderCombo("コンピュートシェーダ パス", currentDesc.csPath, wasCsComboOpen_))
                {
                    currentItem.isDirty = true;
                }

                ImGui::SameLine();
                if (ImGui::Button("VSCodeで開く##CS"))
                {
                    OpenInVSCode(currentDesc.csPath);
                }

                if (!csExists)
                {
                    ImGui::TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f), " ↳ 警告 : コンピュートシェーダーファイルが見つかりません！");
                }
            }
        }

		// ルートパラメータの設定 (Graphics / Compute 共通)
		if (ImGui::CollapsingHeader("ルートパラメータ", ImGuiTreeNodeFlags_DefaultOpen))
		{
			// ルートパラメータの追加ボタン
			if (ImGui::Button("パラメータ 追加")) 
			{
				currentDesc.rootParameters.push_back(CustomRootParameter{});
				currentItem.isDirty = true;
			}

			// ルートパラメータのリストを表示
			for (size_t i = 0; i < currentDesc.rootParameters.size(); ++i)
			{
				ImGui::PushID(static_cast<int>(i));
				auto& p = currentDesc.rootParameters[i];

				// パラメータの種類を選択するコンボボックス
				const char* typeItems[] = { "CBV", "SRV", "UAV", "DescriptorTable" };
				int currentType = static_cast<int>(p.type);
				if (ImGui::Combo("タイプ", &currentType, typeItems, _countof(typeItems))) {
					p.type = static_cast<Detail::CustomRootParamType>(currentType);
					currentItem.isDirty = true;
				}

				// Graphics PSO の場合のみ、シェーダの可視性を選択するUIを表示
				if (currentDesc.type == Detail::PSOType::Graphics)
				{
					// シェーダの可視性を選択するコンボボックス
					const char* visibilityItems[] = { "All", "Vertex", "Hull", "Domain", "Geometry", "Pixel" };
					int currentVisibility = static_cast<int>(p.visibility);
					if (ImGui::Combo("可視性", &currentVisibility, visibilityItems, _countof(visibilityItems))) {
						p.visibility = static_cast<Detail::ShaderVisibility>(currentVisibility);
						currentItem.isDirty = true;
					}
				}

				// レンダリングバインディングの種類を選択するコンボボックス
                const char* bindingItems[] = {
                    "Custom", "Transform", "Material", "Camera",
                    "NumLights", "DirectionalLight", "PointLight", "SpotLight",
                    "LightCullingTitle", "Texture", "InstaceData",
                    "PostEffectSource", "OriginalScene"
                };

				int currentBinding = static_cast<int>(p.binding);
				if (ImGui::Combo("バインディング", &currentBinding, bindingItems, _countof(bindingItems))) {
					p.binding = static_cast<Detail::RenderBinding>(currentBinding);
					currentItem.isDirty = true;
				}

				// Descriptor Table 以外は単一のレジスタとして扱う
				if (p.type != Detail::CustomRootParamType::DescriptorTable)
				{
					int reg = static_cast<int>(p.shaderRegister);
					if (ImGui::InputInt("レジスタ", &reg)) {
						p.shaderRegister = static_cast<uint32_t>(std::max(0, reg));
						currentItem.isDirty = true;
					}

                    int space = static_cast<int>(p.registerSpace);
                    if (ImGui::InputInt("スペース", &space)) {
                        p.registerSpace = static_cast<uint32_t>(std::max(0, space));
                        currentItem.isDirty = true;
                    }
				}
				else
				{
					// DescriptorTableの場合、複数のレンジを追加できるUI
					if (ImGui::Button("ディスクリプタレンジ 追加"))
					{
						p.descriptorRanges.push_back(CustomDescriptorRange{});
						currentItem.isDirty = true;
					}

					// Descriptor Range のリストを表示
					for (size_t j = 0; j < p.descriptorRanges.size(); ++j)
					{
						ImGui::PushID(static_cast<int>(j) + 10000); // 階層のID衝突を回避
						auto& range = p.descriptorRanges[j];

						ImGui::Indent();

						// レンジの種類を選択するコンボボックス
						const char* rangeTypeItems[] = { "SRV", "UAV", "CBV", "SAMPLER" };
						int currentRangeType = static_cast<int>(range.rangeType);
						if (ImGui::Combo("レンジタイプ", &currentRangeType, rangeTypeItems, _countof(rangeTypeItems))) 
						{
							range.rangeType = static_cast<D3D12_DESCRIPTOR_RANGE_TYPE>(currentRangeType);
							currentItem.isDirty = true;
						}

						// ディスクリプタ数の編集
						int numDesc = static_cast<int>(range.numDescriptors);
						if (ImGui::InputInt("ディスクリプタ数", &numDesc)) 
						{
							range.numDescriptors = static_cast<uint32_t>(std::max(1, numDesc));
							currentItem.isDirty = true;
						}

						// レジスタ番号の編集
						int baseReg = static_cast<int>(range.baseShaderRegister);
						if (ImGui::InputInt("レジスタ番号", &baseReg))
						{
							range.baseShaderRegister = static_cast<uint32_t>(std::max(0, baseReg));
							currentItem.isDirty = true;
						}

                        // レジスタスペースの編集
                        int space = static_cast<int>(range.registerSpace);
                        if (ImGui::InputInt("スペース", &space))
                        {
                            range.registerSpace = static_cast<uint32_t>(std::max(0, space));
                            currentItem.isDirty = true;
                        }

						// レジスタスペースの編集
						if (ImGui::Button("レンジ 削除"))
						{
							p.descriptorRanges.erase(p.descriptorRanges.begin() + j);
							currentItem.isDirty = true;
							ImGui::Unindent();
							ImGui::PopID();
							break;
						}

						ImGui::Unindent();
						ImGui::PopID();
					}
				}

				// パラメータの削除ボタン
				if (ImGui::Button("パラメータ 削除")) 
				{
					currentDesc.rootParameters.erase(currentDesc.rootParameters.begin() + i);
					currentItem.isDirty = true;
					ImGui::PopID();
					break;
				}

				ImGui::Separator();
				ImGui::PopID();
			}
		}

		// サンプラーの設定 (Graphics / Compute 共通)
		if (ImGui::CollapsingHeader("サンプラー", ImGuiTreeNodeFlags_DefaultOpen))
		{
			// サンプラーの追加ボタン
			if (ImGui::Button("サンプラー 追加"))
			{
				currentDesc.staticSamplers.push_back(CustomStaticSampler{});
				currentItem.isDirty = true;
			}

			// サンプラーのリストを表示
			for (size_t i = 0; i < currentDesc.staticSamplers.size(); ++i)
			{
				ImGui::PushID(static_cast<int>(i) + 20000); // 階層のID衝突を回避
				auto& sampler = currentDesc.staticSamplers[i];

				// レジスタ番号の編集
				int reg = static_cast<int>(sampler.shaderRegister);
				if (ImGui::InputInt("レジスタ番号 (s#)", &reg)) {
					sampler.shaderRegister = static_cast<uint32_t>(std::max(0, reg));
					currentItem.isDirty = true;
				}

                // レジスタスペースの編集
                int space = static_cast<int>(sampler.registerSpace);
                if (ImGui::InputInt("スペース", &space)) {
                    sampler.registerSpace = static_cast<uint32_t>(std::max(0, space));
                    currentItem.isDirty = true;
                }

				// フィルターの編集
				const char* filterItems[] = { "MIN_MAG_MIP_POINT", "MIN_MAG_MIP_LINEAR", "ANISOTROPIC",
					"COMPARISON_MIN_MAG_MIP_POINT", "COMPARISON_MIN_MAG_MIP_LINEAR", "COMPARISON_ANISOTROPIC" };
				D3D12_FILTER filterValues[] = { D3D12_FILTER_MIN_MAG_MIP_POINT, D3D12_FILTER_MIN_MAG_MIP_LINEAR, D3D12_FILTER_ANISOTROPIC, 
					D3D12_FILTER_COMPARISON_MIN_MAG_MIP_POINT, D3D12_FILTER_COMPARISON_MIN_MAG_MIP_LINEAR, D3D12_FILTER_COMPARISON_ANISOTROPIC };
				int currentFilterIdx = 0;
				for (int f = 0; f < _countof(filterValues); ++f) {
					if (sampler.filter == filterValues[f]) { currentFilterIdx = f; break; }
				}
				if (ImGui::Combo("フィルター", &currentFilterIdx, filterItems, _countof(filterItems))) {
					sampler.filter = filterValues[currentFilterIdx];
					currentItem.isDirty = true;
				}

				// 比較関数の編集
				const char* cmpFuncItems[] = {
					"NEVER", "LESS", "EQUAL", "LESS_EQUAL",
					"GREATER", "NOT_EQUAL", "GREATER_EQUAL", "ALWAYS"
				};
				D3D12_COMPARISON_FUNC cmpFuncValues[] = {
					D3D12_COMPARISON_FUNC_NEVER, D3D12_COMPARISON_FUNC_LESS, D3D12_COMPARISON_FUNC_EQUAL, D3D12_COMPARISON_FUNC_LESS_EQUAL,
					D3D12_COMPARISON_FUNC_GREATER, D3D12_COMPARISON_FUNC_NOT_EQUAL, D3D12_COMPARISON_FUNC_GREATER_EQUAL, D3D12_COMPARISON_FUNC_ALWAYS
				};
				int currentCmpIdx = 0;
				for (int c = 0; c < _countof(cmpFuncValues); ++c) {
					if (sampler.comparisonFunc == cmpFuncValues[c]) { currentCmpIdx = c; break; }
				}
				if (ImGui::Combo("比較関数", &currentCmpIdx, cmpFuncItems, _countof(cmpFuncItems))) {
					sampler.comparisonFunc = cmpFuncValues[currentCmpIdx];
					currentItem.isDirty = true;
				}

				// アドレスモードの編集
				const char* addressModeItems[] = { "WRAP", "MIRROR", "CLAMP", "BORDER", "MIRROR_ONCE" };
				D3D12_TEXTURE_ADDRESS_MODE addressModeValues[] = {
					D3D12_TEXTURE_ADDRESS_MODE_WRAP, D3D12_TEXTURE_ADDRESS_MODE_MIRROR,
					D3D12_TEXTURE_ADDRESS_MODE_CLAMP, D3D12_TEXTURE_ADDRESS_MODE_BORDER,
					D3D12_TEXTURE_ADDRESS_MODE_MIRROR_ONCE
				};

				auto DrawAddressCombo = [&](const char* label, D3D12_TEXTURE_ADDRESS_MODE& mode) {
					int currentIdx = 0;
					for (int m = 0; m < _countof(addressModeValues); ++m) {
						if (mode == addressModeValues[m]) { currentIdx = m; break; }
					}
					if (ImGui::Combo(label, &currentIdx, addressModeItems, _countof(addressModeItems))) {
						mode = addressModeValues[currentIdx];
						currentItem.isDirty = true;
					}
					};

				DrawAddressCombo("アドレス U", sampler.addressU);
				DrawAddressCombo("アドレス V", sampler.addressV);
				DrawAddressCombo("アドレス W", sampler.addressW);

				// サンプラーの削除ボタン
				if (ImGui::Button("サンプラー 削除"))
				{
					currentDesc.staticSamplers.erase(currentDesc.staticSamplers.begin() + i);
					currentItem.isDirty = true;
					ImGui::PopID();
					break;
				}

				ImGui::Separator();
				ImGui::PopID();
			}
		}

		// Graphics 専用のUI
		if (currentDesc.type == Detail::PSOType::Graphics)
		{
			// インプットレイアウトの設定
			if (ImGui::CollapsingHeader("入力レイアウト", ImGuiTreeNodeFlags_DefaultOpen))
			{
				// インプットレイアウトの追加ボタン
				if (ImGui::Button("入力レイアウト 追加"))
				{
					currentDesc.inputLayouts.push_back(CustomInputElement{});
					currentItem.isDirty = true;
				}

				for (size_t i = 0; i < currentDesc.inputLayouts.size(); ++i)
				{
					ImGui::PushID(static_cast<int>(i) + 1000); // ID衝突防止のためオフセット
					auto& elem = currentDesc.inputLayouts[i];

					// Semantic Name の編集
					char nameBuf[64];
					strcpy_s(nameBuf, elem.semanticName.c_str());
					ImGui::SetNextItemWidth(120.0f);
					if (ImGui::InputText("セマンティック", nameBuf, sizeof(nameBuf))) {
						elem.semanticName = nameBuf;
						currentItem.isDirty = true;
					}

					ImGui::SameLine();

					// Semantic Index の編集
					int semIndex = static_cast<int>(elem.semanticIndex);
					ImGui::SetNextItemWidth(80.0f);
					if (ImGui::InputInt("インデックス", &semIndex)) 
					{
						elem.semanticIndex = static_cast<uint32_t>(std::max(0, semIndex));
						currentItem.isDirty = true;
					}

					// Format の編集
					const char* formatNames[] = {
						"R32G32B32A32_FLOAT", "R32G32B32_FLOAT", "R32G32_FLOAT", "R32_FLOAT",
						"R8G8B8A8_UNORM", "R8G8B8A8_UINT"
					};
					DXGI_FORMAT formatValues[] = {
						DXGI_FORMAT_R32G32B32A32_FLOAT, DXGI_FORMAT_R32G32B32_FLOAT, DXGI_FORMAT_R32G32_FLOAT, DXGI_FORMAT_R32_FLOAT,
						DXGI_FORMAT_R8G8B8A8_UNORM, DXGI_FORMAT_R8G8B8A8_UINT
					};
					int currentFormatIdx = 0;
					for (int f = 0; f < _countof(formatValues); ++f)
					{
						if (elem.format == formatValues[f]) { currentFormatIdx = f; break; }
					}
					ImGui::SetNextItemWidth(180.0f);
					if (ImGui::Combo("フォーマット", &currentFormatIdx, formatNames, _countof(formatNames)))
					{
						elem.format = formatValues[currentFormatIdx];
						currentItem.isDirty = true;
					}

					// 削除ボタン
					ImGui::SameLine();
					if (ImGui::Button("入力レイアウト 削除"))
					{
						currentDesc.inputLayouts.erase(currentDesc.inputLayouts.begin() + i);
						currentItem.isDirty = true;
						ImGui::PopID();
						break; // 要素を削除したらループを抜ける
					}

					ImGui::Separator();
					ImGui::PopID();
				}
			}

			// ラスタライザステート設定
			if (ImGui::CollapsingHeader("ラスタライザ設定", ImGuiTreeNodeFlags_DefaultOpen))
			{
				const char* cullItems[] = { "なし", "前面", "背面" };
				int currentCull = static_cast<int>(currentDesc.cullMode) - 1;
				if (ImGui::Combo("カリングモード", &currentCull, cullItems, _countof(cullItems)))
				{
					currentDesc.cullMode = static_cast<D3D12_CULL_MODE>(currentCull + 1);
					currentItem.isDirty = true;
				}

				const char* fillItems[] = { "ワイヤーフレーム", "ソリッド" };
				int currentFill = static_cast<int>(currentDesc.fillMode) - 2;
				if (ImGui::Combo("フィルモード", &currentFill, fillItems, _countof(fillItems)))
				{
					currentDesc.fillMode = static_cast<D3D12_FILL_MODE>(currentFill + 2);
					currentItem.isDirty = true;
				}
			}

			// デプスステンシル設定
			if (ImGui::CollapsingHeader("デプスステンシル設定", ImGuiTreeNodeFlags_DefaultOpen))
			{
				if (ImGui::Checkbox("深度 有効", &currentDesc.depthEnable)) currentItem.isDirty = true;

				bool depthWrite = (currentDesc.depthWriteMask == D3D12_DEPTH_WRITE_MASK_ALL);
				if (ImGui::Checkbox("深度 書き込み", &depthWrite)) {
					currentDesc.depthWriteMask = depthWrite ? D3D12_DEPTH_WRITE_MASK_ALL : D3D12_DEPTH_WRITE_MASK_ZERO;
					currentItem.isDirty = true;
				}

				// Depth Func の編集
				const char* depthFuncItems[] = { "LESS", "LESS_EQUAL", "EQUAL", "GREATER", "GREATER_EQUAL", "ALWAYS" };
				D3D12_COMPARISON_FUNC depthFuncValues[] = {
					D3D12_COMPARISON_FUNC_LESS, D3D12_COMPARISON_FUNC_LESS_EQUAL, D3D12_COMPARISON_FUNC_EQUAL,
					D3D12_COMPARISON_FUNC_GREATER, D3D12_COMPARISON_FUNC_GREATER_EQUAL, D3D12_COMPARISON_FUNC_ALWAYS
				};
				int currentDepthFuncIdx = 0;
				for (int d = 0; d < _countof(depthFuncValues); ++d) 
				{
					if (currentDesc.depthFunc == depthFuncValues[d]) { currentDepthFuncIdx = d; break; }
				}
				if (ImGui::Combo("深度テスト関数", &currentDepthFuncIdx, depthFuncItems, _countof(depthFuncItems)))
				{
					currentDesc.depthFunc = depthFuncValues[currentDepthFuncIdx];
					currentItem.isDirty = true;
				}
			}

			// ブレンドステート設定
			if (ImGui::CollapsingHeader("ブレンド設定", ImGuiTreeNodeFlags_DefaultOpen))
			{
				const char* blendItems[] = { "None", "Normal", "Add", "Subtract", "Multiply", "Screen", "Custom" };
				int currentBlend = static_cast<int>(currentDesc.blendMode);

				// プリセット選択
				if (ImGui::Combo("プリセット", &currentBlend, blendItems, _countof(blendItems))) 
				{
					currentDesc.blendMode = static_cast<EditorBlendMode>(currentBlend);

					// Custom 以外が選ばれた場合は、プリセットのデフォルト値を customBlend に同期
					if (currentDesc.blendMode != EditorBlendMode::Custom)
					{
						currentDesc.customBlend = DynamicPSOBuilder::GetPresetBlendDesc(currentDesc.blendMode);
					}

					currentItem.isDirty = true;
				}


				if (currentDesc.blendMode == EditorBlendMode::Custom)
				{
					// 詳細設定
					auto& cb = currentDesc.customBlend;

					// ブレンド有効のチェックボックス
					ImGui::Checkbox("ブレンド 有効", &cb.blendEnable);

					// D3D12_BLEND の定義リスト
					const char* blendOptionNames[] = {
						"ZERO", "ONE", "SRC_COLOR", "INV_SRC_COLOR", "SRC_ALPHA",
						"INV_SRC_ALPHA", "DEST_ALPHA", "INV_DEST_ALPHA", "DEST_COLOR", "INV_DEST_COLOR"
					};
					D3D12_BLEND blendOptionValues[] = {
						D3D12_BLEND_ZERO, D3D12_BLEND_ONE, D3D12_BLEND_SRC_COLOR, D3D12_BLEND_INV_SRC_COLOR, D3D12_BLEND_SRC_ALPHA,
						D3D12_BLEND_INV_SRC_ALPHA, D3D12_BLEND_DEST_ALPHA, D3D12_BLEND_INV_DEST_ALPHA, D3D12_BLEND_DEST_COLOR, D3D12_BLEND_INV_DEST_COLOR
					};

					// D3D12_BLEND_OP の定義リスト
					const char* opNames[] = { "ADD", "SUBTRACT", "REV_SUBTRACT", "MIN", "MAX" };
					D3D12_BLEND_OP opValues[] = {
						D3D12_BLEND_OP_ADD, D3D12_BLEND_OP_SUBTRACT, D3D12_BLEND_OP_REV_SUBTRACT, D3D12_BLEND_OP_MIN, D3D12_BLEND_OP_MAX
					};

					// D3D12_BLEND のコンボボックス描画
					auto DrawBlendCombo = [&](const char* label, D3D12_BLEND& blendVal) 
						{
							int currentIdx = 0;
							for (int i = 0; i < _countof(blendOptionValues); ++i) 
							{
								if (blendVal == blendOptionValues[i]) { currentIdx = i; break; }
							}
							if (ImGui::Combo(label, &currentIdx, blendOptionNames, _countof(blendOptionNames)))
							{
								blendVal = blendOptionValues[currentIdx];
								return true;
							}
							return false;
						};

					// D3D12_BLEND_OP のコンボボックス描画
					auto DrawOpCombo = [&](const char* label, D3D12_BLEND_OP& opVal)
						{
							int currentIdx = 0;
							for (int i = 0; i < _countof(opValues); ++i)
							{
								if (opVal == opValues[i]) { currentIdx = i; break; }
							}
							if (ImGui::Combo(label, &currentIdx, opNames, _countof(opNames))) 
							{
								opVal = opValues[currentIdx];
								return true;
							}
							return false;
						};

					// RGB 設定
					if (ImGui::TreeNode("カラー (RGB) ブレンド"))
					{
						DrawBlendCombo("ソースブレンド RGB", cb.srcBlend);
						DrawBlendCombo("デストブレンド RGB", cb.destBlend);
						DrawOpCombo("ブレンド演算 RGB", cb.blendOp);
						ImGui::TreePop();
					}

					// Alpha 設定
					if (ImGui::TreeNode("Alpha ブレンド"))
					{
						DrawBlendCombo("ソースブレンド Alpha", cb.srcBlendAlpha);
						DrawBlendCombo("デストブレンド Alpha", cb.destBlendAlpha);
						DrawOpCombo("ブレンド演算 Alpha", cb.blendOpAlpha);
						ImGui::TreePop();
					}
				}
			}

			// その他
			if (ImGui::CollapsingHeader("その他", ImGuiTreeNodeFlags_DefaultOpen))
			{
				// トポロジー
				const char* topologyItems[] = { "三角形", "線", "点" };
				D3D12_PRIMITIVE_TOPOLOGY_TYPE topologyValues[] =
				{ D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE, D3D12_PRIMITIVE_TOPOLOGY_TYPE_LINE, D3D12_PRIMITIVE_TOPOLOGY_TYPE_POINT };
				int currentTopologyIdx = 0;
				for (int t = 0; t < _countof(topologyValues); ++t)
				{
					if (currentDesc.primitiveTopology == topologyValues[t]) { currentTopologyIdx = t; break; }
				}
				if (ImGui::Combo("トポロジー", &currentTopologyIdx, topologyItems, _countof(topologyItems)))
				{
					currentDesc.primitiveTopology = topologyValues[currentTopologyIdx];
					currentItem.isDirty = true;
				}
			}
		}

		// 再構築処理
		bool manualBuildPressed = ImGui::Button("PSOビルド / 再構築");
		bool shouldBuild = manualBuildPressed || (isAutoRebuild_ && currentItem.isDirty);

		if (shouldBuild)
		{
			// タイプに応じたファイル存在チェック
			bool canBuild = false;

			// Graphics PSO の場合は VS と PS が必要、Compute PSO の場合は CS が必要
			if (currentDesc.type == Detail::PSOType::Graphics)
			{
				canBuild = vsExists && psExists;
			} 
			else 
			{
				canBuild = csExists;
			}

			// ビルド可能かどうかのチェック
			if (!canBuild)
			{
				currentItem.isBuildFailed = true;
				currentItem.statusMessage = "ビルド失敗 : シェーダファイルが見つかりません";
				if (engine) engine->Log(LogLevel::Error, "PSOビルド失敗. 無効なシェーダパス : " + currentItem.name);
			} 
			else
			{
				DynamicPSOBuilder builder;
				Microsoft::WRL::ComPtr<ID3D12PipelineState> newPSO;
				Microsoft::WRL::ComPtr<ID3D12RootSignature> newRootSig;

				// PSOのビルドを試みる
				if (builder.Build(device, compiler, currentDesc, &newRootSig, &newPSO))
				{
					// 古いPSOやルートシグネチャを破棄するためにガベージキューに追加
					if (currentItem.pso || currentItem.rootSig)
					{
						garbageQueue_.push_back({ currentItem.pso, currentItem.rootSig, 0 });
					}

					// ビルドに成功した場合の処理
					currentItem.pso = newPSO;
					currentItem.rootSig = newRootSig;
					currentItem.isBuildFailed = false;
					currentItem.statusMessage = "ビルド成功";
					if (engine) engine->Log(LogLevel::Info, "PSO ビルド成功 : " + currentItem.name);
				}
				else
				{
					// ビルドに失敗した場合の処理
					currentItem.isBuildFailed = true;
					currentItem.statusMessage = "コンパイルエラー";
					if (engine) engine->Log(LogLevel::Error, "PSO ビルド失敗 : " + currentItem.name);
				}
			}

			currentItem.isDirty = false;
		}
	}

    // 自動再構築がONなら、選択中以外のPSOも含めて変更があったものを全て再コンパイル
    if (isAutoRebuild_)
    {
        BuildDirtyPSOs(device, compiler);
    }

	ImGui::Columns(1);
	ImGui::End();

#endif
}

/// @brief 名前からアクティブなPSOを取得する
/// @param name 
/// @return 
ID3D12PipelineState* Detail::PSOEditor::GetPSO(const std::string& name) const
{
	for (const auto& item : psoItems_) 
	{
		if (item.name == name) return item.pso.Get();
	}

	return nullptr;
}

/// @brief 名前からアクティブなルートシグネチャを取得する
/// @param name 
/// @return 
ID3D12RootSignature* Detail::PSOEditor::GetRootSignature(const std::string& name) const
{
	for (const auto& item : psoItems_)
	{
		if (item.name == name) return item.rootSig.Get();
	}

	return nullptr;
}

/// @brief 名前からPSOItemを取得する
/// @param name 
/// @return 
Detail::PSOItem* Detail::PSOEditor::GetPSOItem(const std::string& name)
{
	for (auto& item : psoItems_)
	{
		if (item.name == name) return &item;
	}

	return nullptr;
}

/// @brief PSO設定をJSONファイルに保存する
/// @param filepath 
void Detail::PSOEditor::SaveToFile(const std::string& filename)
{
	// ディレクトリが存在しない場合は作成 (Cooked側)
	if (!std::filesystem::exists(kCookedDir))
		std::filesystem::create_directories(kCookedDir);

	const std::string filePath = kCookedDir + filename + kExtBin;

	json jArray = json::array();
	for (const auto& item : psoItems_)
	{
		json jItem;
		jItem["name"] = item.name;

		json jDesc;
		ToJson(jDesc, item.desc);
		jItem["desc"] = jDesc;

		jArray.push_back(jItem);
	}

	std::ofstream file(filePath, std::ios::binary);
	if (file.is_open())
	{
		// MessagePackとしてバイナリ書き込み
		std::vector<uint8_t> v = json::to_msgpack(jArray);
		file.write(reinterpret_cast<const char*>(v.data()), v.size());
		file.close();
	}
}

/// @brief JSONファイルからPSO設定を読み込む
/// @param filename 
void Detail::PSOEditor::LoadFromFile(const std::string& filename)
{
	const std::string binPath = kCookedDir + filename + kExtBin;
	std::ifstream binFile(binPath, std::ios::binary);

	json jArray;
	bool isLoaded = false;

	// Cookedディレクトリから .bin ファイルの読み込みを試みる
	if (binFile.is_open())
	{
		try
		{
			binFile.seekg(0, std::ios::end);
			size_t size = binFile.tellg();
			binFile.seekg(0, std::ios::beg);

			std::vector<uint8_t> v(size);
			binFile.read(reinterpret_cast<char*>(v.data()), size);
			binFile.close();

			jArray = json::from_msgpack(v);
			isLoaded = true;
		}
		catch (const std::exception& e)
		{
			auto engine = Engine::GetInstance();
			if (engine) engine->Log(LogLevel::Error, "BINファイルの解析に失敗 : " + std::string(e.what()));
		}
	}
	else
	{
		// .bin が存在しない・読み込めない場合は元の .json からの読み込みを試みる (フォールバック)
		const std::string jsonPath = kDir + filename + kExtJson;
		std::ifstream jsonFile(jsonPath);

		if (jsonFile.is_open())
		{
			try
			{
				jsonFile >> jArray;
				jsonFile.close();
				isLoaded = true;
			}
			catch (const std::exception& e)
			{
				auto engine = Engine::GetInstance();
				if (engine) engine->Log(LogLevel::Error, "JSONファイルのフォールバック読み込みに失敗 : " + std::string(e.what()));
			}
		}
	}

	// データの展開処理
	if (isLoaded)
	{
		psoItems_.clear();
		for (const auto& jItem : jArray)
		{
			PSOItem newItem;
			newItem.name = jItem.value("name", "Loaded PSO");

			if (jItem.contains("desc"))
			{
				FromJson(jItem["desc"], newItem.desc);
			}

			newItem.isDirty = true;
			newItem.isBuildFailed = false;
			newItem.statusMessage = "Not Built";
			psoItems_.push_back(newItem);
		}

		selectedIndex_ = !psoItems_.empty() ? 0 : -1;

		// JSONから読み込んだ場合、次回以降のためにCookedにBINとして保存し直す
		if (!binFile.is_open())
		{
			SaveToFile(filename);
		}
	}
}

/// @brief ルートパラメータを自動設定する
/// @param desc 
void Detail::PSOEditor::AutoSetupRootParameters(PSODescription& desc)
{
	// 既存の設定をクリア
	desc.rootParameters.clear();
	desc.staticSamplers.clear();

	// 重複チェック用のセット
    using RegisterKey = std::tuple<char, uint32_t, uint32_t, ShaderVisibility>;
    std::set<RegisterKey> registeredKeys;

	// ファイルを読み込んでレジスタを抽出するラムダ関数
	auto ExtractRegisters = [&](const std::wstring& path, ShaderVisibility visibility)
		{
			if (path.empty() || !std::filesystem::exists(path)) return;
			std::ifstream file(path);
			if (!file.is_open()) return;

			std::ostringstream ss;
			ss << file.rdbuf();
			std::string content = ss.str();

            // HLSLのregister指定を正規表現で抽出
            std::regex reg(R"(register\(\s*([tbsu])(\d+)(?:\s*,\s*space(\d+))?\s*\))");
            auto words_begin = std::sregex_iterator(content.begin(), content.end(), reg);
            auto words_end = std::sregex_iterator();

            for (std::sregex_iterator i = words_begin; i != words_end; ++i)
            {
                std::smatch match = *i;
                char type = match[1].str()[0]; // 't', 'b', 's', 'u'
                uint32_t regNum = static_cast<uint32_t>(std::stoul(match[2].str()));

                // space番号が指定されていない場合は0とする
                uint32_t spaceNum = match[3].matched ? static_cast<uint32_t>(std::stoul(match[3].str())) : 0;

                RegisterKey key = { type, regNum, spaceNum, visibility };

                // 同一シェーダステージ内での重複指定でなければ追加
                if (registeredKeys.find(key) == registeredKeys.end())
                {
                    registeredKeys.insert(key);

                    if (type == 's')
                    {
                        // サンプラーの追加
                        CustomStaticSampler sampler{};
                        sampler.shaderRegister = regNum;
                        sampler.registerSpace = spaceNum;
                        sampler.visibility = visibility;
                        desc.staticSamplers.push_back(sampler);
                    }
                    else
                    {
                        // ルートパラメータの追加
                        CustomRootParameter param{};
                        param.shaderRegister = regNum;
                        param.registerSpace = spaceNum;
                        param.visibility = visibility;

                        if (type == 'b') param.type = CustomRootParamType::CBV;
                        else if (type == 't' || type == 'u')
                        {
                            param.type = CustomRootParamType::DescriptorTable;

                            CustomDescriptorRange range{};
                            range.rangeType = (type == 't') ? D3D12_DESCRIPTOR_RANGE_TYPE_SRV : D3D12_DESCRIPTOR_RANGE_TYPE_UAV;
                            range.numDescriptors = 1;
                            range.baseShaderRegister = regNum;
                            range.registerSpace = spaceNum;
                            range.offsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

                            param.descriptorRanges.push_back(range);
                        }

                        desc.rootParameters.push_back(param);
                    }
                }
            }
		};

	// ファイルを読み込んでインプットレイアウトを抽出するラムダ関数
	auto ExtractInputLayouts = [&](const std::wstring& path)
		{
			if (path.empty() || !std::filesystem::exists(path)) return;
			std::ifstream file(path);
			if (!file.is_open()) return;

			std::ostringstream ss;
			ss << file.rdbuf();
			std::string content = ss.str();

			// HLSLの入力レイアウトを正規表現で抽出
			std::regex reg(R"((float[1-4]?|uint[1-4]?|int[1-4]?)\s+\w+\s*:\s*([A-Za-z_]+)(\d*)\s*;)");
			auto words_begin = std::sregex_iterator(content.begin(), content.end(), reg);
			auto words_end = std::sregex_iterator();

			for (std::sregex_iterator i = words_begin; i != words_end; ++i)
			{
				std::smatch match = *i;
				std::string typeStr = match[1].str();
				std::string semanticName = match[2].str();
				std::string semanticIndexStr = match[3].str();

				// SV_ で始まるセマンティックはスキップ
				if (semanticName.find("SV_") == 0) continue;

				// semanticIndex が空の場合は 0 とする
				uint32_t semanticIndex = semanticIndexStr.empty() ? 0 : std::stoul(semanticIndexStr);

				// 重複チェック
				bool alreadyExists = false;
				for (const auto& elem : desc.inputLayouts)
				{
					if (elem.semanticName == semanticName && elem.semanticIndex == semanticIndex)
					{
						alreadyExists = true;
						break;
					}
				}
				if (alreadyExists) continue;

				CustomInputElement elem{};
				elem.semanticName = semanticName;
				elem.semanticIndex = semanticIndex;

				// 型文字列から DXGI_FORMAT を推論
				if (typeStr == "float" || typeStr == "float1") elem.format = DXGI_FORMAT_R32_FLOAT;
				else if (typeStr == "float2") elem.format = DXGI_FORMAT_R32G32_FLOAT;
				else if (typeStr == "float3") elem.format = DXGI_FORMAT_R32G32B32_FLOAT;
				else if (typeStr == "float4") elem.format = DXGI_FORMAT_R32G32B32A32_FLOAT;
				else if (typeStr == "uint" || typeStr == "uint1") elem.format = DXGI_FORMAT_R32_UINT;
				else if (typeStr == "uint2") elem.format = DXGI_FORMAT_R32G32_UINT;
				else if (typeStr == "uint3") elem.format = DXGI_FORMAT_R32G32B32_UINT;
				else if (typeStr == "uint4") elem.format = DXGI_FORMAT_R32G32B32A32_UINT;
				else if (typeStr == "int" || typeStr == "int1") elem.format = DXGI_FORMAT_R32_SINT;
				else if (typeStr == "int2") elem.format = DXGI_FORMAT_R32G32_SINT;
				else if (typeStr == "int3") elem.format = DXGI_FORMAT_R32G32B32_SINT;
				else if (typeStr == "int4") elem.format = DXGI_FORMAT_R32G32B32A32_SINT;
				else elem.format = DXGI_FORMAT_R32G32B32A32_FLOAT; // 未知の型はデフォルトで設定

				desc.inputLayouts.push_back(elem);
			}
		};

	// PSOのタイプに応じて解析するシェーダを切り替え
	if (desc.type == PSOType::Graphics)
	{
		// VSとPSの両方からレジスタを抽出
		ExtractRegisters(desc.vsPath, ShaderVisibility::Vertex);
		ExtractRegisters(desc.psPath, ShaderVisibility::Pixel);

		// インプットレイアウトはVSから抽出
		ExtractInputLayouts(desc.vsPath);
	}
	else if (desc.type == PSOType::Compute)
	{
		ExtractRegisters(desc.csPath, ShaderVisibility::All);
	}
}

/// @brief ルートパラメータを自動設定する
/// @param filePath 
void Detail::PSOEditor::OpenInVSCode(const std::wstring& filePath)
{
    if (filePath.empty() || !std::filesystem::exists(filePath)) return;

    // 絶対パスに変換して引数として渡す
    std::error_code ec;
    std::wstring absPath = std::filesystem::absolute(filePath, ec).wstring();
    if (ec) absPath = filePath;

    // "code" コマンドでVSCodeを起動（コンソールウィンドウは非表示）
    std::wstring args = L"/c code \"" + absPath + L"\"";
    ShellExecuteW(nullptr, L"open", L"cmd.exe", args.c_str(), nullptr, SW_HIDE);
}

/// @brief 変更されたPSOをビルドする
/// @param device 
/// @param compiler 
/// @param engine 
void Detail::PSOEditor::BuildDirtyPSOs(ID3D12Device* device, ShaderCompiler* compiler)
{
    // エンジンのインスタンスを取得する
    auto engine = Engine::GetInstance();

    for (size_t i = 0; i < psoItems_.size(); ++i)
    {
        //  現在のPSOアイテムを取得
        auto& currentItem = psoItems_[i];
        auto& currentDesc = currentItem.desc;

        // シェーダファイルの存在チェック
        bool vsExists = !currentDesc.vsPath.empty() && std::filesystem::exists(currentDesc.vsPath);
        bool psExists = !currentDesc.psPath.empty() && std::filesystem::exists(currentDesc.psPath);
        bool csExists = !currentDesc.csPath.empty() && std::filesystem::exists(currentDesc.csPath);

        // isDirtyがtrueのものだけビルド
        if (currentItem.isDirty)
        {
            // タイプに応じたファイル存在チェック
            bool canBuild = false;

            // Graphics PSO の場合は VS と PS が必要、Compute PSO の場合は CS が必要
            if (currentDesc.type == Detail::PSOType::Graphics)
            {
                canBuild = vsExists && psExists;
            }
            else
            {
                canBuild = csExists;
            }

            // ビルド可能かどうかのチェック
            if (!canBuild)
            {
                currentItem.isBuildFailed = true;
                currentItem.statusMessage = "ビルド失敗 : シェーダファイルが見つかりません";
                if (engine) engine->Log(LogLevel::Error, "PSOビルド失敗. 無効なシェーダパス : " + currentItem.name);
            }
            else
            {
                DynamicPSOBuilder builder;
                Microsoft::WRL::ComPtr<ID3D12PipelineState> newPSO;
                Microsoft::WRL::ComPtr<ID3D12RootSignature> newRootSig;

                // PSOのビルドを試みる
                if (builder.Build(device, compiler, currentDesc, &newRootSig, &newPSO))
                {
                    // 古いPSOやルートシグネチャを破棄するためにガベージキューに追加
                    if (currentItem.pso || currentItem.rootSig)
                    {
                        garbageQueue_.push_back({ currentItem.pso, currentItem.rootSig, 0 });
                    }

                    // ビルドに成功した場合の処理
                    currentItem.pso = newPSO;
                    currentItem.rootSig = newRootSig;
                    currentItem.isBuildFailed = false;
                    currentItem.statusMessage = "ビルド成功";
                    if (engine) engine->Log(LogLevel::Info, "PSO ビルド成功 : " + currentItem.name);
                }
                else
                {
                    // ビルドに失敗した場合の処理
                    currentItem.isBuildFailed = true;
                    currentItem.statusMessage = "コンパイルエラー";
                    if (engine) engine->Log(LogLevel::Error, "PSO ビルド失敗 : " + currentItem.name);
                }
            }

            // 処理が終わったらフラグを倒す
            currentItem.isDirty = false;
        }
    }
}

/// @brief JSONファイルをバイナリに変換する
void Detail::PSOEditor::ConvertJsonToBin()
{
	std::filesystem::path srcDir(kDir);
	std::filesystem::path dstDir(kCookedDir);

	// Cooked用ディレクトリが存在しない場合は作成
	if (!std::filesystem::exists(dstDir))
	{
		std::filesystem::create_directories(dstDir);
	}

	if (!std::filesystem::exists(srcDir)) return;

	for (const auto& entry : std::filesystem::directory_iterator(srcDir))
	{
		if (entry.is_regular_file() && entry.path().extension() == kExtJson)
		{
			std::string filePath = entry.path().string();
			std::ifstream file(filePath);
			if (file.is_open())
			{
				try
				{
					json jArray;
					file >> jArray;
					file.close();

					// Cookedディレクトリに .bin として書き出し
					std::string filename = entry.path().stem().string();
					std::string binPath = kCookedDir + filename + kExtBin;

					std::ofstream binFile(binPath, std::ios::binary);
					if (binFile.is_open())
					{
						std::vector<uint8_t> v = json::to_msgpack(jArray);
						binFile.write(reinterpret_cast<const char*>(v.data()), v.size());
						binFile.close();
					}
					// ※ 元の .json ファイルは削除せず維持する
				}
				catch (const std::exception& e)
				{
					auto engine = Engine::GetInstance();
					if (engine) engine->Log(LogLevel::Error, "JSON から BIN への変換に失敗: " + std::string(e.what()));
				}
			}
		}
	}
}

/// @brief 選択されているPSOファイルの名前を取得する
/// @return 
std::string Detail::PSOEditor::GetSelectedPsoFileName() const
{
	if (selectedPsoFileIndex_ >= 0 && selectedPsoFileIndex_ < static_cast<int>(psoFileList_.size()))
	{
		return std::filesystem::path(psoFileList_[selectedPsoFileIndex_]).filename().string();
	}

	return "";
}

/// @brief 選択されているPSOファイルのパスを取得する
/// @return 
std::string Detail::PSOEditor::GetSelectedPsoFilePath() const
{
	if (selectedPsoFileIndex_ >= 0 && selectedPsoFileIndex_ < static_cast<int>(psoFileList_.size()))
	{
		return psoFileList_[selectedPsoFileIndex_];
	}
	return "";
}

/// @brief PSOファイルリストを更新する
void Detail::PSOEditor::RefreshPsoFileList()
{
	psoFileList_.clear();

	// Cookedディレクトリを対象にする
	std::filesystem::path dirPath(kCookedDir);
	if (!std::filesystem::exists(dirPath))
	{
		std::filesystem::create_directories(dirPath);
		return;
	}

	// PSO保存用ディレクトリ配下の.binファイルを再帰走査
	for (const auto& entry : std::filesystem::recursive_directory_iterator(dirPath))
	{
		if (entry.is_regular_file() && entry.path().extension() == kExtBin)
		{
			psoFileList_.push_back(entry.path().string());
		}
	}
}

/// @brief シェーダファイルリストを更新する
void Detail::PSOEditor::RefreshShaderFileList()
{
	shaderFileList_.clear();
	shaderFileListUtf8_.clear();

	std::filesystem::path dirPath(kShaderDir);
	if (!std::filesystem::exists(dirPath)) return;

	// サブフォルダ含めてシェーダーファイルを再帰的に検索
	for (const auto& entry : std::filesystem::recursive_directory_iterator(dirPath))
	{
		if (entry.is_regular_file())
		{
			std::wstring pathW = entry.path().wstring();
			std::string pathUtf8 = ConvertString(pathW);

			shaderFileList_.push_back(pathW);
			shaderFileListUtf8_.push_back(pathUtf8);
		}
	}
}

/// @brief シェーダファイルの更新（保存）を監視し、変更があればisDirtyを立てる
void Detail::PSOEditor::CheckShaderFileUpdates()
{
    // 毎フレームのディスクI/Oを避けるため、30フレームごと（約0.5秒間隔）にチェック
    if (++watchFrameCounter_ < 30) return;
    watchFrameCounter_ = 0;

    // 対象のシェーダパスが更新されているか確認するラムダ関数
    auto CheckPath = [&](const std::wstring& path) -> bool
        {
            if (path.empty()) return false;

            std::error_code ec;
            if (!std::filesystem::exists(path, ec)) return false;

            auto currentWriteTime = std::filesystem::last_write_time(path, ec);
            if (ec) return false; // 保存直後のロック等で取得失敗した場合は次フレームに回す

            auto it = shaderWriteTimes_.find(path);
            if (it == shaderWriteTimes_.end())
            {
                // 初回登録時はタイムスタンプを記録するだけ
                shaderWriteTimes_[path] = currentWriteTime;
                return false;
            }

            if (it->second != currentWriteTime)
            {
                // 更新日時が変わっていればキャッシュを更新し、リビルド対象とする
                it->second = currentWriteTime;
                return true;
            }

            return false;
        };

    // 全PSOアイテムが参照しているシェーダをチェック
    for (auto& item : psoItems_)
    {
        bool updated = false;
        if (item.desc.type == Detail::PSOType::Graphics)
        {
            if (CheckPath(item.desc.vsPath)) updated = true;
            if (CheckPath(item.desc.psPath)) updated = true;
        } else if (item.desc.type == Detail::PSOType::Compute)
        {
            if (CheckPath(item.desc.csPath)) updated = true;
        }

        if (updated)
        {
            item.isDirty = true;
        }
    }
}
