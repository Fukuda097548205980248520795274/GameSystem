#include "AssetsWindow.hpp"
#include "Engine.hpp"
#include "BehaviorTree/BehaviorTreeEditor/BehaviorTreeEditor.hpp"
#include "ComboTree/ComboTreeEditor/ComboTreeEditor.hpp"
#include <algorithm>
#include <cstdlib>

/// @brief UI描画
/// @param renderContext 
/// @param textureStore 
/// @param modelStore 
/// @param audioStore 
/// @param scriptManager 
void Detail::AssetsWindow::DrawUI(RenderContext* renderContext, TextureStore* textureStore, ModelStore* modelStore, AudioStore* audioStore, ScriptManager* scriptManager)
{
#ifdef DEVELOPMENT
    auto engine = Engine::GetInstance();

    if (!ImGui::Begin("アセット", nullptr, ImGuiWindowFlags_MenuBar))
    {
        ImGui::End();
        return;
    }

    // ドロップされたファイルの処理（ウィンドウ上にドロップされた場合のみ）
    if (ImGui::IsWindowHovered(ImGuiHoveredFlags_RootAndChildWindows))
    {
        ProcessDroppedFiles(renderContext, scriptManager, audioStore);
    }
    else
    {
        std::lock_guard<std::mutex> lock(dropMutex_);
        droppedFilesQueue_.clear();
    }

	// タブバーによるカテゴリの切り替え
	if (ImGui::BeginTabBar("AssetsTabBar"))
	{
		if (ImGui::BeginTabItem("テクスチャ"))
		{
			currentCategory_ = AssetCategory::Texture;
			DrawTextureTab(renderContext, textureStore);
			ImGui::EndTabItem();
		}

		if (ImGui::BeginTabItem("モデル"))
		{
			currentCategory_ = AssetCategory::Model;
			DrawModelTab(renderContext, modelStore);
			ImGui::EndTabItem();
		}

        if (audioStore && ImGui::BeginTabItem("サウンド"))
        {
            currentCategory_ = AssetCategory::Audio;
            DrawAudioTab(audioStore);
            ImGui::EndTabItem();
        }

		if (ImGui::BeginTabItem("スクリプト"))
		{
			currentCategory_ = AssetCategory::Script;
			DrawScriptTab(scriptManager);
			ImGui::EndTabItem();
		}

        if (behaviorTreeEditor_ && ImGui::BeginTabItem("ビヘイビアツリー"))
        {
            currentCategory_ = AssetCategory::BehaviorTree;
            DrawBehaviorTreeTab();
            ImGui::EndTabItem();
        }

        if (comboTreeEditor_ && ImGui::BeginTabItem("コンボツリー"))
        {
            currentCategory_ = AssetCategory::ComboTree;
            DrawComboTreeTab();
            ImGui::EndTabItem();
        }

		ImGui::EndTabBar();
	}

	ImGui::End();
#endif
}

/// @brief ファイルがドロップされたときの処理
/// @param filePath 
void Detail::AssetsWindow::OnFileDropped(const std::string& filePath)
{
	std::lock_guard<std::mutex> lock(dropMutex_);
	droppedFilesQueue_.push_back(filePath);
}

/// @brief ドロップされたファイルの処理
/// @param renderContext 
/// @param scriptManager 
/// @param audioStore 
void Detail::AssetsWindow::ProcessDroppedFiles(RenderContext* renderContext, ScriptManager* scriptManager, AudioStore* audioStore)
{
	std::lock_guard<std::mutex> lock(dropMutex_);
	if (droppedFilesQueue_.empty()) return;

	auto engine = Engine::GetInstance();

	for (const auto& originalPath : droppedFilesQueue_)
	{
		std::filesystem::path srcPath(originalPath);

		try
		{
			// ディレクトリがドロップされた場合は、ディレクトリごとコピーしてモデルファイルを探す
			if (std::filesystem::is_directory(srcPath))
			{
				std::filesystem::path destPath = kModelDir + srcPath.filename().string();
				if (!std::filesystem::exists(kModelDir)) std::filesystem::create_directories(kModelDir);

				std::filesystem::copy(srcPath, destPath, std::filesystem::copy_options::overwrite_existing | std::filesystem::copy_options::recursive);

				// フォルダ内からモデルファイルを探してロード
				for (const auto& entry : std::filesystem::recursive_directory_iterator(destPath))
				{
					if (entry.is_regular_file())
					{
						std::string ext = entry.path().extension().string();
						std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
						if (ext == ".obj" || ext == ".gltf" || ext == ".glb" || ext == ".fbx")
						{
							ModelHandle handle = renderContext->LoadModel(entry.path().string());
							if (handle.IsValid()) selectedModelHandle_ = handle;
						}
					}
				}
				continue;
			}

			// 単一ファイルの場合の拡張子判別
			std::string ext = srcPath.extension().string();
			std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);

			// テクスチャの処理
			if (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".tga" || ext == ".dds")
			{
				if (!std::filesystem::exists(kTextureDir)) std::filesystem::create_directories(kTextureDir);
				std::filesystem::path destPath = kTextureDir + srcPath.filename().string();
				std::filesystem::copy_file(srcPath, destPath, std::filesystem::copy_options::overwrite_existing);

				TextureHandle handle = renderContext->LoadTexture(destPath.string());
				if (handle.IsValid())
				{
					selectedTextureHandle_ = handle;
					currentCategory_ = AssetCategory::Texture; // 自動的にタブを切り替える
				}
			}
			else if (ext == ".obj" || ext == ".gltf" || ext == ".glb" || ext == ".fbx")
			{
				// モデルの処理

				if (!std::filesystem::exists(kModelDir)) std::filesystem::create_directories(kModelDir);
				std::filesystem::path destPath = kModelDir + srcPath.filename().string();
				std::filesystem::copy_file(srcPath, destPath, std::filesystem::copy_options::overwrite_existing);

				ModelHandle handle = renderContext->LoadModel(destPath.string());
				if (handle.IsValid())
				{
					selectedModelHandle_ = handle;
					currentCategory_ = AssetCategory::Model;
				}
			}
            else if (ext == ".wav" || ext == ".mp3" || ext == ".m4a" || ext == ".wma")
            {
                if (audioStore)
                {
                    if (!std::filesystem::exists(kAudioDir)) std::filesystem::create_directories(kAudioDir);
                    std::filesystem::path destPath = kAudioDir + srcPath.filename().string();
                    std::filesystem::copy_file(srcPath, destPath, std::filesystem::copy_options::overwrite_existing);

                    AudioHandle handle = audioStore->Load(destPath.string());
                    if (handle.IsValid())
                    {
                        selectedAudioHandle_ = handle;
                        currentCategory_ = AssetCategory::Audio;
                    }
                }
            }
			else if (ext == ".as")
			{
				if (!std::filesystem::exists(kScriptDir)) std::filesystem::create_directories(kScriptDir);
				std::filesystem::path destPath = kScriptDir + srcPath.filename().string();
				std::filesystem::copy_file(srcPath, destPath, std::filesystem::copy_options::overwrite_existing);

				// ファイル名（拡張子なし）をモジュール名としてビルド
				std::string moduleName = srcPath.stem().string();
				std::string scriptClass = moduleName;
				ScriptHandle handle = scriptManager->BuildScriptModule(moduleName, scriptClass, destPath.string());
				if (handle.IsValid())
				{
					selectedScriptHandle_ = handle;
					currentCategory_ = AssetCategory::Script; // 自動的にタブを切り替える
				}
			}
		}
		catch (const std::filesystem::filesystem_error& e)
		{
			if (engine) engine->Log(LogLevel::Error, "ファイルコピー失敗: " + std::string(e.what()));
		}
	}
	droppedFilesQueue_.clear();
}

/// @brief テクスチャタブの描画
/// @param renderContext 
/// @param textureStore 
void Detail::AssetsWindow::DrawTextureTab(RenderContext* renderContext, TextureStore* textureStore)
{
	ImGui::BeginChild("TextureList", ImVec2(0, -ImGui::GetFrameHeightWithSpacing() - 5.0f), true);

	size_t texCount = textureStore->GetTextureCount();
	for (uint32_t i = 0; i < texCount; ++i)
	{
		TextureHandle handle = textureStore->GetHandleByIndex(i);
		if (!handle.IsValid()) continue;

		std::string filePath = textureStore->GetFilePath(handle);
		if (filePath.empty()) continue;

		size_t slashPos = filePath.find_last_of("/\\");
		std::string fileName = (slashPos != std::string::npos) ? filePath.substr(slashPos + 1) : filePath;

		bool isSelected = (selectedTextureHandle_ == handle);
		if (ImGui::Selectable((fileName + "##" + std::to_string(i)).c_str(), isSelected))
		{
			selectedTextureHandle_ = handle;
		}

		// ドラッグアンドドロップのソースとして設定
		if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_None))
		{
			// ドラッグ中のペイロードとしてテクスチャハンドルを設定
			ImGui::SetDragDropPayload("TEXTURE_HANDLE", &handle, sizeof(TextureHandle));

			ImGui::Text("テクスチャ: %s", fileName.c_str());
			ImGui::EndDragDropSource();
		}

        // ツールチップ表示
        if (ImGui::IsItemHovered())
        {
            ImGui::BeginTooltip();

            std::string path = textureStore->GetFilePath(handle);
            ImGui::Text("ファイルパス : %s", path.c_str());

            if (textureStore->IsLoaded(handle))
            {
                size_t width = textureStore->GetTextureWidth(handle);
                size_t height = textureStore->GetTextureHeight(handle);
                TextureType type = textureStore->GetType(handle);

                ImGui::Text("解像度 : %zu x %zu", width, height);
                ImGui::Text("種類 : %s", type == TextureType::Cubemap ? "Cubemap" : "Texture2D");

                ImGui::Separator();

                if (type == TextureType::Texture2D && width > 0 && height > 0)
                {
                    SRVDescriptorHandle srvHandle = textureStore->GetSrvHandle(handle);
                    float previewWidth = std::min(256.0f, static_cast<float>(width));
                    float previewHeight = previewWidth * (static_cast<float>(height) / static_cast<float>(width));
                    ImGui::Image(static_cast<ImTextureID>(srvHandle.gpuHandle.ptr), ImVec2(previewWidth, previewHeight));
                }
                else if (type == TextureType::Cubemap)
                {
                    ImGui::TextDisabled("キューブマップのプレビューは非対応です");
                }
            }
            else
            {
                ImGui::TextDisabled("状態 : 未ロード（使用時に自動読み込み）");
            }

            ImGui::EndTooltip();
        }
	}
	ImGui::EndChild();


	// 選択されたテクスチャが有効な場合に削除ボタンを表示
	if (selectedTextureHandle_.IsValid())
	{
		if (ImGui::Button("選択したテクスチャを削除", ImVec2(ImGui::GetContentRegionAvail().x, 0)))
		{
			auto engine = Engine::GetInstance();

			try
			{
				std::string path = textureStore->GetFilePath(selectedTextureHandle_);
				if (std::filesystem::exists(path))
					std::filesystem::remove(path);

				// テクスチャストアから削除
				textureStore->Remove(selectedTextureHandle_, renderContext->GetHeap(), engine->GetFrameIndex());

				// 選択状態をリセット
				selectedTextureHandle_ = TextureHandle::Invalid();
			}
			catch (const std::filesystem::filesystem_error& e)
			{
				if (engine) engine->Log(LogLevel::Error, "テクスチャファイルの削除に失敗しました : " + std::string(e.what()));
			}
		}
	}
	else
	{
		// 未選択時のプレースホルダー
		ImGui::TextDisabled("テクスチャを選択すると削除ボタンが表示されます");
	}
}

/// @brief モデルタブの描画
/// @param renderContext 
/// @param modelStore 
void Detail::AssetsWindow::DrawModelTab(RenderContext* renderContext, ModelStore* modelStore)
{
	ImGui::BeginChild("ModelList", ImVec2(0, -ImGui::GetFrameHeightWithSpacing() - 5.0f), true);

    size_t modelCount = modelStore->GetModelCount();
    for (uint32_t i = 0; i < modelCount; ++i)
    {
        ModelHandle handle = modelStore->GetHandleByIndex(i);
        if (!handle.IsValid()) continue;

        // 未ロードでもパスを取得して一覧に表示
        std::string filePath = modelStore->GetFilePath(handle);
        if (filePath.empty()) continue;

        std::filesystem::path fsPath(filePath);
        std::string folderName = fsPath.parent_path().filename().string();
        std::string fileName = fsPath.filename().string();
        std::string displayLabel = folderName.empty() ? fileName : (folderName + "/" + fileName);

        bool isSelected = (selectedModelHandle_ == handle);
        if (ImGui::Selectable((displayLabel + "##" + std::to_string(i)).c_str(), isSelected))
        {
            selectedModelHandle_ = handle;
        }

        // ドラッグアンドドロップのソースとして設定
        if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_None))
        {
            ImGui::SetDragDropPayload("MODEL_HANDLE", &handle, sizeof(ModelHandle));
            ImGui::Text("モデル: %s", displayLabel.c_str());
            ImGui::EndDragDropSource();
        }

        // ツールチップ表示
        if (ImGui::IsItemHovered())
        {
            ImGui::BeginTooltip();
            ImGui::Text("ファイルパス : %s", filePath.c_str());

            if (ModelData* modelData = modelStore->GetModelData(handle))
            {
                ImGui::Text("メッシュ数 : %zu", modelData->meshes.size());
                ImGui::Text("ノード数 : %zu", modelData->nodes.size());
            }
            else
            {
                ImGui::TextDisabled("状態 : 未ロード（配置時に自動読み込み）");
            }

            ImGui::EndTooltip();
        }
    }
	ImGui::EndChild();

	// 選択されたモデルが有効な場合に削除ボタンを表示
	if (selectedModelHandle_.IsValid())
	{
		if (ImGui::Button("選択したモデルを削除", ImVec2(ImGui::GetContentRegionAvail().x, 0)))
		{
			auto engine = Engine::GetInstance();

			try
			{
				ModelData* data = modelStore->GetModelData(selectedModelHandle_);
				if (data)
				{
					std::string path = data->filePath;
					if (std::filesystem::exists(path))
						std::filesystem::remove(path);
				}

				// モデルストアから削除
				modelStore->Unload(selectedModelHandle_, engine->GetFrameIndex());

				// 選択状態をリセット
				selectedModelHandle_ = ModelHandle::Invalid();
			}
			catch (const std::filesystem::filesystem_error& e)
			{
				if (engine) engine->Log(LogLevel::Error, "モデルファイルの削除に失敗しました : " + std::string(e.what()));
			}
		}
	}
	else
	{
		// 未選択時のプレースホルダー
		ImGui::TextDisabled("モデルを選択すると削除ボタンが表示されます");
	}
}

/// @brief オーディオタブの描画
/// @param audioStore 
void Detail::AssetsWindow::DrawAudioTab(AudioStore* audioStore)
{
    if (!audioStore) return;

    // 下部に試聴ボタンと削除ボタンの2行分を確保
    const float footerHeight = (ImGui::GetFrameHeightWithSpacing() * 2.0f) + 5.0f;
    ImGui::BeginChild("AudioList", ImVec2(0, -footerHeight), true);

    size_t audioCount = audioStore->GetAudioCount();
    for (uint32_t i = 0; i < audioCount; ++i)
    {
        AudioHandle handle = audioStore->GetHandleByIndex(i);
        if (!handle.IsValid()) continue;

        std::string filePath = audioStore->GetFilePath(handle);
        if (filePath.empty()) continue;

        size_t slashPos = filePath.find_last_of("/\\");
        std::string fileName = (slashPos != std::string::npos) ? filePath.substr(slashPos + 1) : filePath;

        bool isSelected = (selectedAudioHandle_ == handle);
        if (ImGui::Selectable((fileName + "##" + std::to_string(i)).c_str(), isSelected))
        {
            selectedAudioHandle_ = handle;
        }

        // ドラッグアンドドロップのソースとして設定
        if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_None))
        {
            ImGui::SetDragDropPayload("AUDIO_HANDLE", &handle, sizeof(AudioHandle));
            ImGui::Text("サウンド: %s", fileName.c_str());
            ImGui::EndDragDropSource();
        }

        // DrawAudioTab 内のツールチップ表示部分
        if (ImGui::IsItemHovered())
        {
            ImGui::BeginTooltip();
            ImGui::Text("ファイルパス : %s", filePath.c_str());

            if (const AudioData* data = audioStore->GetAudioData(handle))
            {
                if (data->waveFormat)
                {
                    ImGui::Text("チャンネル数 : %u", data->waveFormat->nChannels);
                    ImGui::Text("サンプリングレート : %u Hz", data->waveFormat->nSamplesPerSec);
                    if (data->waveFormat->nAvgBytesPerSec > 0)
                    {
                        float durationSec = static_cast<float>(data->mediaData.size()) / static_cast<float>(data->waveFormat->nAvgBytesPerSec);
                        ImGui::Text("再生時間 : %.2f 秒", durationSec);
                    }
                }
            }
            else
            {
                ImGui::TextDisabled("状態 : 未ロード（再生時に自動読み込み）");
            }

            ImGui::EndTooltip();
        }
    }
    ImGui::EndChild();

    // 選択されたサウンドが有効な場合に試聴・削除ボタンを表示
    if (selectedAudioHandle_.IsValid())
    {
        bool isPlaying = previewPlayHandle_.IsValid() && audioStore->IsAudioPlay(previewPlayHandle_);
        float halfWidth = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;

        if (ImGui::Button("再生", ImVec2(halfWidth, 0)))
        {
            if (isPlaying)
            {
                audioStore->StopAudio(previewPlayHandle_);
            }
            previewPlayHandle_ = audioStore->PlayAudio(selectedAudioHandle_, 0.5f, false);
        }

        ImGui::SameLine();

        if (!isPlaying) ImGui::BeginDisabled();
        if (ImGui::Button("停止", ImVec2(halfWidth, 0)))
        {
            audioStore->StopAudio(previewPlayHandle_);
            previewPlayHandle_ = PlayHandle::Invalid();
        }
        if (!isPlaying) ImGui::EndDisabled();

        if (ImGui::Button("選択したサウンドを削除", ImVec2(ImGui::GetContentRegionAvail().x, 0)))
        {
            auto engine = Engine::GetInstance();
            try
            {
                std::string path = audioStore->GetFilePath(selectedAudioHandle_);
                if (std::filesystem::exists(path))
                {
                    std::filesystem::remove(path);
                }

                audioStore->Remove(selectedAudioHandle_);
                selectedAudioHandle_ = AudioHandle::Invalid();
                previewPlayHandle_ = PlayHandle::Invalid();
            }
            catch (const std::filesystem::filesystem_error& e)
            {
                if (engine) engine->Log(LogLevel::Error, "サウンドファイルの削除に失敗しました : " + std::string(e.what()));
            }
        }
    }
    else
    {
        ImGui::TextDisabled("サウンドを選択すると再生・削除ボタンが表示されます");
    }
}

/// @brief スクリプトタブの描画
/// @param scriptManager 
void Detail::AssetsWindow::DrawScriptTab(ScriptManager* scriptManager)
{
	// 新規スクリプト作成ボタン
	if (ImGui::Button("新規スクリプト作成"))
	{
		ImGui::OpenPopup("Create New Script");
        isOpenCreateScriptModal_ = false;
	}

    if (ImGui::BeginPopupModal("Create New Script", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::Text("スクリプト名（クラス名）を入力してください : ");
        ImGui::InputText("##ScriptName", newScriptNameBuffer_, sizeof(newScriptNameBuffer_));

        ImGui::Separator();
        ImGui::Text("スクリプトの用途:");

        int useTypeInt = static_cast<int>(selectedScriptUseType_);
        ImGui::RadioButton("キャラクター / オブジェクトの挙動 (Initialize / Update)", &useTypeInt, static_cast<int>(ScriptUseType::Component));
        ImGui::RadioButton("ビヘイビアツリー AI (Condition / Action / Utility)", &useTypeInt, static_cast<int>(ScriptUseType::BehaviorTree));
        ImGui::RadioButton("コンボツリー (CanStartCombo / NextInput / Combo)", &useTypeInt, static_cast<int>(ScriptUseType::ComboTree));
        ImGui::RadioButton("空のクラス (共通処理・データ定義など)", &useTypeInt, static_cast<int>(ScriptUseType::Empty));
        selectedScriptUseType_ = static_cast<ScriptUseType>(useTypeInt);

        ImGui::Separator();

        std::string className(newScriptNameBuffer_);
        bool isValidName = !className.empty();

        if (!isValidName)
        {
            ImGui::BeginDisabled();
        }

        if (ImGui::Button("作成", ImVec2(120, 0)))
        {
            if (!std::filesystem::exists(kScriptDir))
            {
                std::filesystem::create_directories(kScriptDir);
            }

            std::string filePath = kScriptDir + className + ".as";

            // 同名ファイルが存在しない場合のみ作成
            if (!std::filesystem::exists(filePath))
            {
                std::ofstream ofs(filePath);
                if (ofs.is_open())
                {
                    ofs << GenerateInitialScriptCode(className, selectedScriptUseType_);
                    ofs.close();

                    // ScriptManager に即座にメタデータを登録して一覧に反映
                    if (scriptManager)
                    {
                        scriptManager->RegisterScriptMetadata(className, className, filePath);
                    }
                }
            }

            newScriptNameBuffer_[0] = '\0';
            ImGui::CloseCurrentPopup();
        }

        if (!isValidName)
        {
            ImGui::EndDisabled();
        }

        ImGui::SameLine();
        if (ImGui::Button("キャンセル", ImVec2(120, 0)))
        {
            newScriptNameBuffer_[0] = '\0';
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }



	ImGui::BeginChild("ScriptList", ImVec2(0, -ImGui::GetFrameHeightWithSpacing() - 5.0f), true);

	size_t scriptCount = scriptManager->GetScriptCount();
	for (uint32_t i = 0; i < scriptCount; ++i)
	{
		ScriptHandle handle = scriptManager->GetHandleByIndex(i);
		if (!handle.IsValid()) continue;

		std::string filePath = scriptManager->GetFilePath(handle);
		if (filePath.empty()) continue;

		size_t slashPos = filePath.find_last_of("/\\");
		std::string fileName = (slashPos != std::string::npos) ? filePath.substr(slashPos + 1) : filePath;

		bool isSelected = (selectedScriptHandle_ == handle);
		if (ImGui::Selectable((fileName + "##" + std::to_string(i)).c_str(), isSelected))
		{
			selectedScriptHandle_ = handle;
		}

		// ダブルクリックでVSCodeを開く処理
        if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
        {
            // VSCodeを開く (SW_HIDE を SW_SHOW に変更)
            ShellExecuteA(nullptr, "open", "code", ("\"" + filePath + "\"").c_str(), nullptr, SW_SHOW);
        }

		// ドラッグアンドドロップのソースとして設定
		if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_None))
		{
			ImGui::SetDragDropPayload("SCRIPT_HANDLE", &handle, sizeof(ScriptHandle));
			ImGui::Text("スクリプト: %s", fileName.c_str());
			ImGui::EndDragDropSource();
		}

		// ツールチップ表示
		if (ImGui::IsItemHovered())
		{
			ImGui::BeginTooltip();
			ImGui::Text("ファイルパス : %s", filePath.c_str());
			ImGui::TextDisabled("ダブルクリックでVSCodeを開きます");
			ImGui::EndTooltip();
		}
	}

	ImGui::EndChild();

	// 選択されたスクリプトが有効な場合に削除ボタンを表示
	if (selectedScriptHandle_.IsValid())
	{
		if (ImGui::Button("選択したスクリプトを削除", ImVec2(ImGui::GetContentRegionAvail().x, 0)))
		{
			auto engine = Engine::GetInstance();
			try
			{
				std::string path = scriptManager->GetFilePath(selectedScriptHandle_);
				if (std::filesystem::exists(path))
				{
					std::filesystem::remove(path);
				}

				scriptManager->Remove(selectedScriptHandle_);
				selectedScriptHandle_ = ScriptHandle::Invalid();
			}
			catch (const std::filesystem::filesystem_error& e)
			{
				if (engine) engine->Log(LogLevel::Error, "スクリプトファイルの削除に失敗しました : " + std::string(e.what()));
			}
		}
	}
	else
	{
		ImGui::TextDisabled("スクリプトを選択すると削除ボタンが表示されます");
	}
}

/// @brief 新規スクリプト作成時の初期コードを生成
/// @param className 
/// @param useType 
/// @return 
std::string Detail::AssetsWindow::GenerateInitialScriptCode(const std::string& className, ScriptUseType useType) const
{
    std::string code;

    switch (useType)
    {
    case ScriptUseType::Component:
        code += "class " + className + "\n";
        code += "{\n";
        code += "    // public 変数はインスペクターから編集・保存できます\n";
        code += "    // float speed = 5.0f;\n\n";
        code += "    " + className + "()\n";
        code += "    {\n";
        code += "    }\n\n";
        code += "    void Initialize()\n";
        code += "    {\n";
        code += "    }\n\n";
        code += "    void Update()\n";
        code += "    {\n";
        code += "    }\n";
        code += "}\n";
        break;

    case ScriptUseType::BehaviorTree:
        code += "class " + className + "\n";
        code += "{\n";
        code += "    // public 変数はインスペクターから編集・保存できます\n";
        code += "    // float detectRange = 10.0f;\n\n";
        code += "    " + className + "()\n";
        code += "    {\n";
        code += "    }\n\n";
        code += "    void Initialize()\n";
        code += "    {\n";
        code += "    }\n\n";
        code += "    // ==========================================\n";
        code += "    // Condition ノード用 (戻り値: bool)\n";
        code += "    // ==========================================\n";
        code += "    bool IsTargetFound()\n";
        code += "    {\n";
        code += "        return false;\n";
        code += "    }\n\n";
        code += "    // ==========================================\n";
        code += "    // UtilitySelector ノード用 (戻り値: float スコア)\n";
        code += "    // ==========================================\n";
        code += "    float CalcAttackUtility()\n";
        code += "    {\n";
        code += "        return 0.0f;\n";
        code += "    }\n\n";
        code += "    // ==========================================\n";
        code += "    // Action ノード用 (<ActionName>_Exec / _Update / _Exit)\n";
        code += "    // _Update 戻り値 -> 0: Success, 1: Failure, 2: Running\n";
        code += "    // ==========================================\n";
        code += "    void SampleAction_Exec()\n";
        code += "    {\n";
        code += "    }\n\n";
        code += "    int SampleAction_Update()\n";
        code += "    {\n";
        code += "        return 0;\n";
        code += "    }\n\n";
        code += "    void SampleAction_Exit()\n";
        code += "    {\n";
        code += "    }\n";
        code += "}\n";
        break;

    case  ScriptUseType::ComboTree:
        code += "class " + className + "\n";
        code += "{\n";
        code += "    // public 変数はインスペクターから編集・保存できます\n";
        code += "    // float timer = 0.0f;\n\n";
        code += "    " + className + "()\n";
        code += "    {\n";
        code += "    }\n\n";
        code += "    void Initialize()\n";
        code += "    {\n";
        code += "    }\n\n";
        code += "    // ==========================================\n";
        code += "    // コンボ開始判定用 (戻り値: bool)\n";
        code += "    // ==========================================\n";
        code += "    bool CanStartCombo()\n";
        code += "    {\n";
        code += "        return false;\n";
        code += "    }\n\n";
        code += "    // ==========================================\n";
        code += "    // NextInput ノード用 (戻り値: bool)\n";
        code += "    // ==========================================\n";
        code += "    bool IsNextInputTriggered()\n";
        code += "    {\n";
        code += "        return false;\n";
        code += "    }\n\n";
        code += "    // ==========================================\n";
        code += "    // Combo ノード用 (<ComboName>_Enter / _Combo / _Exit)\n";
        code += "    // _Combo 戻り値 -> ComboState::Running / Cancelable / Success\n";
        code += "    // ==========================================\n";
        code += "    void SampleCombo_Enter()\n";
        code += "    {\n";
        code += "    }\n\n";
        code += "    int SampleCombo_Combo()\n";
        code += "    {\n";
        code += "        return ComboState::Success;\n";
        code += "    }\n\n";
        code += "    void SampleCombo_Exit()\n";
        code += "    {\n";
        code += "    }\n";
        code += "}\n";
        break;

    case ScriptUseType::Empty:
        code += "class " + className + "\n";
        code += "{\n";
        code += "    " + className + "()\n";
        code += "    {\n";
        code += "    }\n";
        code += "}\n";
        break;
    }

    return code;
}

/// @brief ビヘイビアツリータブの描画
/// @param btEditor 
void Detail::AssetsWindow::DrawBehaviorTreeTab()
{
    if (!behaviorTreeEditor_) return;
    behaviorTreeEditor_->DrawAssetTab();
}

/// @brief コンボツリータブの描画
void Detail::AssetsWindow::DrawComboTreeTab()
{
    if (!comboTreeEditor_) return;
    comboTreeEditor_->DrawAssetTab();
}
