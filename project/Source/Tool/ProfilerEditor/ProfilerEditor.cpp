#include "ProfilerEditor.hpp"
#include "Engine.hpp"

//// @brief UIを描画する
void Detail::ProfilerEditor::DrawUI()
{
#ifdef DEVELOPMENT

	// ImGuiのウィンドウを作成
	if (ImGui::Begin("プロファイルエディタ"))
	{
		// 基本フレームレート表示
		float fps = ImGui::GetIO().Framerate;
		float frameTime = 1000.0f / (fps > 0.0f ? fps : 60.0f);
		ImGui::Text("FPS : %.1f (Total: %.3f ms)", fps, frameTime);
		ImGui::Separator();

		auto renderContext = Engine::GetInstance()->GetRenderContext();
		float cpuTimeMs = renderContext->GetCpuTimeMs();
		float gpuTimeMs = renderContext->GetGpuTimeMs();

		// CPU / GPU 時間のテキスト表示
		ImGui::Text("CPU Time : %.3f ms", cpuTimeMs);
		ImGui::Text("GPU Time : %.3f ms", gpuTimeMs);

		// 履歴リングバッファの更新
		static float sCpuHistory[120] = { 0 };
		static float sGpuHistory[120] = { 0 };
		static int sOffset = 0;

        // 現在のCPU/GPU時間を履歴に追加
		sCpuHistory[sOffset] = cpuTimeMs;
		sGpuHistory[sOffset] = gpuTimeMs;
		sOffset = (sOffset + 1) % 120;

		// グラフ表示
		ImGui::PlotLines("CPU (ms)", sCpuHistory, 120, sOffset, nullptr, 0.0f, 33.3f, ImVec2(0, 50));
		ImGui::PlotLines("GPU (ms)", sGpuHistory, 120, sOffset, nullptr, 0.0f, 33.3f, ImVec2(0, 50));
	}

	ImGui::End();

#endif
}
