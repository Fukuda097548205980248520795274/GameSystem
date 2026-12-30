#include "../ScriptRegisterAPI.hpp"
#include "Engine.hpp"

namespace
{
    // メモリ上に保持するセーブデータ用JSON
    nlohmann::json g_saveJson = nlohmann::json::object();

    /// @brief "/a/b/0/c" のようなパスを nlohmann::json::json_pointer に変換するヘルパー
    /// @param keyPath 
    /// @return 
    nlohmann::json::json_pointer ToPointer(const std::string& keyPath)
    {
        if (keyPath.empty()) return nlohmann::json::json_pointer("");
        return nlohmann::json::json_pointer(keyPath[0] == '/' ? keyPath : "/" + keyPath);
    }

    /// @brief 親ディレクトリがなければ作成する
    /// @param path 
    void EnsureParentDirectory(const std::filesystem::path& path)
    {
        if (path.has_parent_path())
        {
            std::error_code ec;
            std::filesystem::create_directories(path.parent_path(), ec);
        }
    }

    /// @brief 単一パスから .json と .bin のペアを解決する
    /// @param filePath 
    /// @param outJsonPath 
    /// @param outBinPath 
    void ResolveSavePaths(const std::string& filePath, std::filesystem::path& outJsonPath, std::filesystem::path& outBinPath)
    {
        std::filesystem::path basePath(filePath);
        auto ext = basePath.extension();
        if (ext == ".json" || ext == ".bin")
        {
            outJsonPath = basePath;
            outJsonPath.replace_extension(".json");
            outBinPath = basePath;
            outBinPath.replace_extension(".bin");
        }
        else
        {
            // 拡張子がない（または別用途のドットを含む）場合は末尾に付与
            outJsonPath = basePath.string() + ".json";
            outBinPath = basePath.string() + ".bin";
        }
    }

    /// @brief JSONファイル書き出し
    /// @param path 
    /// @param json 
    /// @return 
    bool WriteJsonFile(const std::filesystem::path& path, const nlohmann::json& json)
    {
        EnsureParentDirectory(path);
        std::ofstream jsonFile(path);
        if (!jsonFile.is_open()) return false;

        jsonFile << json.dump(4);
        return jsonFile.good();
    }

    /// @brief BIN(MessagePack)ファイル書き出し
    /// @param path 
    /// @param json 
    /// @return 
    bool WriteBinFile(const std::filesystem::path& path, const nlohmann::json& json)
    {
        EnsureParentDirectory(path);
        std::ofstream binFile(path, std::ios::binary);
        if (!binFile.is_open()) return false;

        try
        {
            std::vector<uint8_t> binaryData = nlohmann::json::to_msgpack(json);
            binFile.write(
                reinterpret_cast<const char*>(binaryData.data()),
                static_cast<std::streamsize>(binaryData.size()));
            return binFile.good();
        }
        catch (const std::exception&)
        {
            return false;
        }
    }

    /// @brief BIN(MessagePack)ファイル読み込み（失敗・空・破損時は false）
    /// @param path 
    /// @param outJson 
    /// @return 
    bool TryReadBinFile(const std::filesystem::path& path, nlohmann::json& outJson)
    {
        // ファイルが存在しない場合は失敗
        if (!std::filesystem::exists(path)) return false;

        // ファイルを開く
        std::ifstream binFile(path, std::ios::binary);
        if (!binFile.is_open()) return false;

        try
        {
            // ファイルの内容をバイナリとして読み込む
            std::vector<uint8_t> binaryData((std::istreambuf_iterator<char>(binFile)), std::istreambuf_iterator<char>());
            if (binaryData.empty()) return false;

            // MessagePack を JSON に変換
            nlohmann::json parsed = nlohmann::json::from_msgpack(binaryData);
            if (!parsed.is_object()) return false;

            // JSON のルートがオブジェクトであることを確認
            outJson = std::move(parsed);
            return true;
        }
        catch (const std::exception&)
        {
            return false;
        }
    }

    /// @brief JSONファイル読み込み
    /// @param path 
    /// @param outJson 
    /// @return 
    bool TryReadJsonFile(const std::filesystem::path& path, nlohmann::json& outJson)
    {
        // ファイルが存在しない場合は失敗
        if (!std::filesystem::exists(path)) return false;

        // ファイルを開く
        std::ifstream jsonFile(path);
        if (!jsonFile.is_open()) return false;

        try
        {
            // JSON を読み込む
            nlohmann::json parsed;
            jsonFile >> parsed;
            if (!parsed.is_object()) return false;

            // JSON のルートがオブジェクトであることを確認
            outJson = std::move(parsed);
            return true;
        }
        catch (const std::exception&)
        {
            return false;
        }
    }

    /// @brief JSON と BIN の両方へ保存する
    /// @param jsonPath 
    /// @param binPath 
    /// @return 
    bool SaveToJsonAndBin(const std::filesystem::path& jsonPath, const std::filesystem::path& binPath)
    {
        bool jsonOk = WriteJsonFile(jsonPath, g_saveJson);
        bool binOk = WriteBinFile(binPath, g_saveJson);

        if (auto* engine = Engine::GetInstance())
        {
            // JSON の保存に失敗した場合はログ出力
            if (!jsonOk)
            {
                engine->Log(LogLevel::Warning, "SaveData: JSON の保存に失敗しました: " + jsonPath.generic_string());
            }

            // BIN の保存に失敗した場合もログ出力
            if (!binOk)
            {
                engine->Log(LogLevel::Warning, "SaveData: BIN の保存に失敗しました: " + binPath.generic_string());
            }
        }

        return jsonOk && binOk;
    }

    /// @brief BIN → 失敗時に JSON の順で読み込む
    /// @param jsonPath 
    /// @param binPath 
    /// @return 
    bool LoadFromBinOrJson(const std::filesystem::path& jsonPath, const std::filesystem::path& binPath)
    {
        nlohmann::json loadedJson;

        // BIN ファイルからの読み込みを試行
        if (TryReadBinFile(binPath, loadedJson))
        {
            g_saveJson = std::move(loadedJson);
            return true;
        }

        // 読み込めなかった場合は JSON ファイルから読み込み
        if (TryReadJsonFile(jsonPath, loadedJson))
        {
            g_saveJson = std::move(loadedJson);

            // SceneSerializer と同様に次回以降のため BIN を自動再生成（不要ならこの行は削除）
            WriteBinFile(binPath, g_saveJson);

            if (auto* engine = Engine::GetInstance())
            {
                engine->Log(LogLevel::Info, "SaveData: JSON からフォールバック読込しました: " + jsonPath.generic_string());
            }
            return true;
        }

        g_saveJson = nlohmann::json::object();
        return false;
    }

    /// @brief 指定されたパスの JSON データを削除する
    /// @param root 
    /// @param keyPath 
    /// @return 
    bool EraseByPointer(nlohmann::json& root, const std::string& keyPath)
    {
        try
        {
            // 指定されたパスが存在するか確認
            auto ptr = ToPointer(keyPath);
            if (!root.contains(ptr)) return false;

            // 親ポインタと最後のキーを取得
            auto parentPtr = ptr.parent_pointer();
            std::string lastKey = ptr.back();

            // 親オブジェクトまたは配列から削除
            nlohmann::json& parent = parentPtr.empty() ? root : root[parentPtr];
            if (parent.is_object())
            {
                return parent.erase(lastKey) > 0;
            }
            if (parent.is_array())
            {
                // 配列の場合はインデックスを整数に変換して削除
                size_t index = std::stoul(lastKey);
                if (index < parent.size())
                {
                    parent.erase(parent.begin() + static_cast<std::ptrdiff_t>(index));
                    return true;
                }
            }
        }
        catch (...) {}
        return false;
    }
}


/// @brief セーブデータ関連のAPIをスクリプトエンジンに登録する
/// @param scriptEngine 
void Detail::ScriptRegisterAPI::RegisterSaveDataAPI(asIScriptEngine* scriptEngine)
{
    scriptEngine->SetDefaultNamespace("SaveData");

    // データをクリア
    scriptEngine->RegisterGlobalFunction("void Clear()",
        asFUNCTIONPR([]() {
            g_saveJson = nlohmann::json::object();
            }, (), void), asCALL_CDECL);


    // JSON + BIN 両方へ保存（単一パス指定：同名で .json / .bin を出力）
    scriptEngine->RegisterGlobalFunction("bool Save(const string &in filePath)",
        asFUNCTIONPR([](const std::string& filePath) -> bool {
            std::filesystem::path jsonPath;
            std::filesystem::path binPath;
            ResolveSavePaths(filePath, jsonPath, binPath);
            return SaveToJsonAndBin(jsonPath, binPath);
            }, (const std::string&), bool), asCALL_CDECL);

    // JSON + BIN 両方へ保存（別ディレクトリ指定）
    scriptEngine->RegisterGlobalFunction("bool Save(const string &in jsonPath, const string &in binPath)",
        asFUNCTIONPR([](const std::string& jsonPath, const std::string& binPath) -> bool {
            return SaveToJsonAndBin(jsonPath, binPath);
            }, (const std::string&, const std::string&), bool), asCALL_CDECL);

    // BIN 優先 → 失敗時 JSON から読み込み（単一パス指定）
    scriptEngine->RegisterGlobalFunction("bool Load(const string &in filePath)",
        asFUNCTIONPR([](const std::string& filePath) -> bool {
            std::filesystem::path jsonPath;
            std::filesystem::path binPath;
            ResolveSavePaths(filePath, jsonPath, binPath);
            return LoadFromBinOrJson(jsonPath, binPath);
            }, (const std::string&), bool), asCALL_CDECL);

    // BIN 優先 → 失敗時 JSON から読み込み（別ディレクトリ指定）
    scriptEngine->RegisterGlobalFunction("bool Load(const string &in jsonPath, const string &in binPath)",
        asFUNCTIONPR([](const std::string& jsonPath, const std::string& binPath) -> bool {
            return LoadFromBinOrJson(jsonPath, binPath);
            }, (const std::string&, const std::string&), bool), asCALL_CDECL);


    // キーが存在するか
    scriptEngine->RegisterGlobalFunction("bool HasKey(const string &in keyPath)",
        asFUNCTIONPR([](const std::string& keyPath) -> bool {
            try { return g_saveJson.contains(ToPointer(keyPath)); }
            catch (...) { return false; }
            }, (const std::string&), bool), asCALL_CDECL);

    // 配列の要素数を取得
    scriptEngine->RegisterGlobalFunction("int GetArraySize(const string &in keyPath)",
        asFUNCTIONPR([](const std::string& keyPath) -> int {
            try
            {
                auto ptr = ToPointer(keyPath);
                if (g_saveJson.contains(ptr) && g_saveJson[ptr].is_array())
                {
                    return static_cast<int>(g_saveJson[ptr].size());
                }
            }
            catch (...) {}
            return 0;
            }, (const std::string&), int), asCALL_CDECL);

    // int の設定・取得
    scriptEngine->RegisterGlobalFunction("void SetInt(const string &in keyPath, int value)",
        asFUNCTIONPR([](const std::string& keyPath, int value) {
            g_saveJson[ToPointer(keyPath)] = value;
            }, (const std::string&, int), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("int GetInt(const string &in keyPath, int defaultValue = 0)",
        asFUNCTIONPR([](const std::string& keyPath, int defaultValue) -> int {
            try
            {
                auto ptr = ToPointer(keyPath);
                if (g_saveJson.contains(ptr) && g_saveJson[ptr].is_number_integer())
                    return g_saveJson[ptr].get<int>();
            }
            catch (...) {}
            return defaultValue;
            }, (const std::string&, int), int), asCALL_CDECL);

    // string の設定・取得
    scriptEngine->RegisterGlobalFunction("void SetString(const string &in keyPath, const string &in value)",
        asFUNCTIONPR([](const std::string& keyPath, const std::string& value) {
            g_saveJson[ToPointer(keyPath)] = value;
            }, (const std::string&, const std::string&), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("string GetString(const string &in keyPath, const string &in defaultValue = \"\")",
        asFUNCTIONPR([](const std::string& keyPath, const std::string& defaultValue) -> std::string {
            try
            {
                auto ptr = ToPointer(keyPath);
                if (g_saveJson.contains(ptr) && g_saveJson[ptr].is_string())
                    return g_saveJson[ptr].get<std::string>();
            }
            catch (...) {}
            return defaultValue;
            }, (const std::string&, const std::string&), std::string), asCALL_CDECL);

    // 指定パス以下だけを削除（他セクションのデータは維持）
    scriptEngine->RegisterGlobalFunction("bool RemoveKey(const string &in keyPath)",
        asFUNCTIONPR([](const std::string& keyPath) -> bool {
            return EraseByPointer(g_saveJson, keyPath);
            }, (const std::string&), bool), asCALL_CDECL);

    // float の設定・取得
    scriptEngine->RegisterGlobalFunction("void SetFloat(const string &in keyPath, float value)",
        asFUNCTIONPR([](const std::string& keyPath, float value) {
            g_saveJson[ToPointer(keyPath)] = value;
            }, (const std::string&, float), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("float GetFloat(const string &in keyPath, float defaultValue = 0.0f)",
        asFUNCTIONPR([](const std::string& keyPath, float defaultValue) -> float {
            try
            {
                auto ptr = ToPointer(keyPath);
                if (g_saveJson.contains(ptr) && g_saveJson[ptr].is_number())
                    return g_saveJson[ptr].get<float>();
            }
            catch (...) {}
            return defaultValue;
            }, (const std::string&, float), float), asCALL_CDECL);

    // bool の設定・取得
    scriptEngine->RegisterGlobalFunction("void SetBool(const string &in keyPath, bool value)",
        asFUNCTIONPR([](const std::string& keyPath, bool value) {
            g_saveJson[ToPointer(keyPath)] = value;
            }, (const std::string&, bool), void), asCALL_CDECL);

    scriptEngine->RegisterGlobalFunction("bool GetBool(const string &in keyPath, bool defaultValue = false)",
        asFUNCTIONPR([](const std::string& keyPath, bool defaultValue) -> bool {
            try
            {
                auto ptr = ToPointer(keyPath);
                if (g_saveJson.contains(ptr) && g_saveJson[ptr].is_boolean())
                    return g_saveJson[ptr].get<bool>();
            }
            catch (...) {}
            return defaultValue;
            }, (const std::string&, bool), bool), asCALL_CDECL);

    scriptEngine->SetDefaultNamespace("");
}
