#include "DebugUI.h"
#include "imGui/ImGuizmo.h"	// ※ imgui.h の後にインクルードすること（DebugUI.h 経由で済み）
#include "MenuUI.h"

std::vector<std::function<void(void)>> DebugUI::m_debugfunction;
std::vector<std::function<void(void)>> DebugUI::m_overlayfunction;
float DebugUI::m_fadeAlpha = 0.0f;
float DebugUI::m_loadingProgress = -1.0f;

void DebugUI::Init(ID3D11Device* device, ID3D11DeviceContext* context) 
{

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;     // Enable Keyboard Controls
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;      // Enable Gamepad Controls

    // Setup Dear ImGui style
    ImGui::StyleColorsDark();
    //ImGui::StyleColorsLight();

    io.Fonts->Clear();

    ImFontConfig cfg;
    cfg.OversampleH = 2;
    cfg.OversampleV = 1;
    cfg.MergeMode = false;

    // メイリオ or Yu Gothic を推奨（Windows 11 標準搭載）
    io.Fonts->AddFontFromFileTTF(
        "C:\\Windows\\Fonts\\meiryo.ttc",
        18.0f,
        &cfg,
        io.Fonts->GetGlyphRangesJapanese()   // ← ここが重要
    );
    // メニュー（タイトル・ポーズ・結果）用の、大きな文字のフォントを足す
    // ※ 最初に足した、メイリオが、標準のフォントのまま。デバッグ用のパネルの文字は、変わらない
    MenuUI::AddFonts(io);

    io.Fonts->Build();

    // Setup Platform/Renderer backends
    ImGui_ImplWin32_Init(Application::GetWindow());
    ImGui_ImplDX11_Init(device, context);
}

void DebugUI::DisposeUI() {
    // Cleanup
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
}

// デバッグ表示関数の登録
void DebugUI::RedistDebugFunction(std::function<void(void)> f) {
    m_debugfunction.push_back(std::move(f));
}

// 最前面の表示関数の登録
void DebugUI::RedistOverlayFunction(std::function<void(void)> f) {
    m_overlayfunction.push_back(std::move(f));
}

// 登録済みのデバッグ表示関数（最前面のものも含む）をすべて解除する
void DebugUI::ClearDebugFunctions() {
    m_debugfunction.clear();
    m_overlayfunction.clear();
}

// 登録済みの表示関数を、全部取り出して、空にする
DebugUI::FunctionSet DebugUI::TakeFunctions() {
    FunctionSet functions;
    functions.debug = std::move(m_debugfunction);
    functions.overlay = std::move(m_overlayfunction);
    m_debugfunction.clear();
    m_overlayfunction.clear();
    return functions;
}

// 取り出した一式を、戻す
void DebugUI::PutFunctions(FunctionSet&& functions) {
    m_debugfunction = std::move(functions.debug);
    m_overlayfunction = std::move(functions.overlay);
}

// ロード画面の進み（負の値で、消す）
void DebugUI::SetLoadingProgress(float progress) {
    m_loadingProgress = (progress < 0.0f) ? -1.0f : ((progress > 1.0f) ? 1.0f : progress);
}

// 画面全体を覆う黒い幕の濃さを決める（0：なし、1：真っ暗）
void DebugUI::SetFadeAlpha(float alpha) {
    m_fadeAlpha = (alpha < 0.0f) ? 0.0f : ((alpha > 1.0f) ? 1.0f : alpha);
}

void DebugUI::Render() {
    // ImGuiの新しいフレームを開始
    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();

    // ImGuizmo（3D操作ハンドル）のフレーム開始。NewFrame の直後・Manipulate より前に呼ぶ
    ImGuizmo::BeginFrame();

    //// ウィンドウとデバッグ情報の描画
    //ImGui::Begin("Debug Information");
    //ImGuiIO& io = ImGui::GetIO();
    //ImGui::Text("Application average %.3f ms/frame (%.1f FPS)", 1000.0f / io.Framerate, io.Framerate);

    //ImGui::End();

    // ロード画面を出している間は、シーンの表示関数は実行しない（まだ、どのシーンも、動かしていない）
    const bool loading = (m_loadingProgress >= 0.0f);

    // デバッグ関数の実行
    if (!loading)
    {
        for (auto& f : m_debugfunction)
        {
            f();
        }

        // 最前面の表示関数の実行（通常の表示関数が、すべて描かれたあと）
        for (auto& f : m_overlayfunction)
        {
            f();
        }
    }

    // 暗転の幕：全ての UI より手前（最前面）に、画面全体を覆う黒い四角を描く
    if (m_fadeAlpha > 0.0f)
    {
        ImGui::GetForegroundDrawList()->AddRectFilled(
            ImVec2(0.0f, 0.0f), ImGui::GetIO().DisplaySize,
            IM_COL32(0, 0, 0, static_cast<int>(m_fadeAlpha * 255.0f)));
    }

    // ロード画面：幕よりも手前（最前面）に描く
    if (loading)
    {
        MenuUI::DrawLoadingScreen(ImGui::GetForegroundDrawList(), m_loadingProgress);
    }

    // フレームのレンダリングを完了
    ImGui::Render();
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
}
