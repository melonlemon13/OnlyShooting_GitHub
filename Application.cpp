//-----------------------------------------------------------------------------
// Includes
//-----------------------------------------------------------------------------
#include <Windows.h>
#include <cstdint>
#include "Application.h"
#include "game.h"
#include "system/imgui/imgui.h"

//-----------------------------------------------------------------------------
// Constant Values.
//-----------------------------------------------------------------------------
constexpr auto ClassName = TEXT("ONLY SHOOTING");        //!< ウィンドウクラス名.
constexpr auto WindowName = TEXT("ONLY SHOOTING");        //!< ウィンドウ名（ゲームのタイトルと同じ。タスクバー・Alt+Tab に出る）.

//-----------------------------------------------------------------------------
// Class Static
//-----------------------------------------------------------------------------
HINSTANCE  Application::m_hInst;        //!< インスタンスハンドルです.
HWND       Application::m_hWnd;         //!< ウィンドウハンドルです.
uint32_t   Application::m_Width;        //!< ウィンドウの横幅です.
uint32_t   Application::m_Height;       //!< ウィンドウの縦幅です.
bool       Application::m_DebugCursorVisible = false;   //!< デバッグ用カーソルを表示中か.

// ImGuiのWin32プロシージャハンドラ(マウス対応)
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

///////////////////////////////////////////////////////////////////////////////
// Application class
///////////////////////////////////////////////////////////////////////////////

/**
 * @brief コンストラクタです.
 * @param width ウィンドウの横幅です.
 * @param height ウィンドウの縦幅です.
 * @details ウィンドウのサイズを初期化し、タイマー精度を設定します。
 */
Application::Application(uint32_t width, uint32_t height)
{
    m_Height = height;
    m_Width = width;

    timeBeginPeriod(1);
}

/**
 * @brief デストラクタです.
 * @details タイマー精度を元に戻します。
 */
Application::~Application()
{
    timeEndPeriod(1);
}

/**
 * @brief アプリケーションを実行します.
 * @details 初期化に成功した場合、メインループを開始します。
 */
void Application::Run()
{
    if (InitApp())
    {
        MainLoop();
    }

    TermApp();
}

/**
 * @brief アプリケーションの初期化を行います.
 * @return 初期化が成功した場合にtrueを返します。
 * @details ウィンドウの初期化が含まれます。
 */
bool Application::InitApp()
{
    // ウィンドウの初期化.
    if (!InitWnd())
    {
        return false;
    }

    // 正常終了.
    return true;
}

/**
 * @brief アプリケーションの終了処理を行います.
 * @details ウィンドウの終了処理が含まれます。
 */
void Application::TermApp()
{
    // ウィンドウの終了処理.
    TermWnd();
}


// マウスカーソルを非表示にし、ウィンドウのクライアント領域内に閉じ込める
static void ApplyMouseCapture(HWND hWnd)
{
    ShowCursor(FALSE);

    RECT clipRect;
    GetClientRect(hWnd, &clipRect);
    ClientToScreen(hWnd, reinterpret_cast<POINT*>(&clipRect.left));
    ClientToScreen(hWnd, reinterpret_cast<POINT*>(&clipRect.right));
    ClipCursor(&clipRect);
}

// マウスカーソルの表示・閉じ込めを解除する（フォーカスを失った時用）
static void ReleaseMouseCapture()
{
    ClipCursor(nullptr);
    ShowCursor(TRUE);
}

// デバッグ用のカーソル表示切り替え（ALT長押し中の ImGui 操作用）
void Application::RequestQuit()
{
    if (m_hWnd != nullptr)
    {
        PostMessage(m_hWnd, WM_CLOSE, 0, 0);
    }
}

void Application::PumpMessages()
{
    MSG msg = {};
    while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE) == TRUE)
    {
        if (msg.message == WM_QUIT)
        {
            // メインループの側でも、終了に気づけるよう、積み直して、ここは抜ける
            PostQuitMessage(static_cast<int>(msg.wParam));
            return;
        }
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
}

void Application::SetDebugCursorVisible(bool visible)
{
    // 状態が変わらない呼び出しは無視する（毎フレーム呼ばれる前提）
    if (visible == m_DebugCursorVisible)
    {
        return;
    }
    m_DebugCursorVisible = visible;

    // ShowCursor() は内部カウンタを増減する方式なので、
    // 目的の状態（visible: カウンタ>=0 / 非表示: カウンタ<0）になるまで回して確実に合わせる
    if (visible)
    {
        while (ShowCursor(TRUE) < 0) {}
    }
    else
    {
        while (ShowCursor(FALSE) >= 0) {}
    }
}

/**
 * @brief ウィンドウを初期化します.
 * @return 初期化に成功した場合にtrueを返します。
 * @details ウィンドウクラスの登録とウィンドウの生成を行います。
 */
bool Application::InitWnd()
{
    // インスタンスハンドルを取得.
    auto hInst = GetModuleHandle(nullptr);
    if (hInst == nullptr)
    {
        return false;
    }

    // ウィンドウの設定.
    WNDCLASSEX wc = {};
    wc.cbSize = sizeof(WNDCLASSEX);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hIcon = LoadIcon(hInst, IDI_APPLICATION);
    wc.hCursor = LoadCursor(hInst, IDC_ARROW);
    wc.hbrBackground = GetSysColorBrush(COLOR_BACKGROUND);
    wc.lpszMenuName = nullptr;
    wc.lpszClassName = ClassName;
    wc.hIconSm = LoadIcon(hInst, IDI_APPLICATION);

    // ウィンドウの登録.
    if (!RegisterClassEx(&wc))
    {
        return false;
    }

    // インスタンスハンドル設定.
    m_hInst = hInst;

    // フルスクリーン（ボーダーレス）用に、モニターの解像度をウィンドウサイズとして使う
    m_Width = static_cast<uint32_t>(GetSystemMetrics(SM_CXSCREEN));
    m_Height = static_cast<uint32_t>(GetSystemMetrics(SM_CYSCREEN));

    // 枠・タイトルバー無しのスタイル（ボーダーレスフルスクリーン）
    // ※WS_POPUPはクライアント領域＝ウィンドウサイズになるのでAdjustWindowRectは不要
    auto style = WS_POPUP;

    // ウィンドウを生成.
    m_hWnd = CreateWindowEx(
        0,
        ClassName,
        WindowName,
        style,
        0,
        0,
        static_cast<int>(m_Width),
        static_cast<int>(m_Height),
        nullptr,
        nullptr,
        m_hInst,
        nullptr);

    //// ウィンドウのサイズを設定.
    //RECT rc = {};
    //rc.right = static_cast<LONG>(m_Width);
    //rc.bottom = static_cast<LONG>(m_Height);

    //// ウィンドウサイズを調整.
    //auto style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU;
    //AdjustWindowRect(&rc, style, FALSE);

    //// ウィンドウを生成.
    //m_hWnd = CreateWindowEx(
    //    0,
    //    ClassName,
    //    WindowName,
    //    style,
    //    CW_USEDEFAULT,
    //    CW_USEDEFAULT,
    //    rc.right - rc.left,
    //    rc.bottom - rc.top,
    //    nullptr,
    //    nullptr,
    //    m_hInst,
    //    nullptr);

    if (m_hWnd == nullptr)
    {
        return false;
    }

    // ウィンドウを表示.
    ShowWindow(m_hWnd, SW_SHOWNORMAL);

    // ウィンドウを更新.
    UpdateWindow(m_hWnd);

    // ウィンドウにフォーカスを設定.
    SetFocus(m_hWnd);

    // マウスカーソルを非表示にし、ウィンドウ内に閉じ込める
    ApplyMouseCapture(m_hWnd);

    // 正常終了.
    return true;
}

/**
 * @brief ウィンドウの終了処理を行います.
 * @details ウィンドウクラスの登録解除を行います。
 */
void Application::TermWnd()
{
    // ウィンドウの登録を解除.
    if (m_hInst != nullptr)
    {
        UnregisterClass(ClassName, m_hInst);
    }

    m_hInst = nullptr;
    m_hWnd = nullptr;
}

/**
 * @brief メインループを実行します.
 * @details メッセージを処理します。WM_QUITメッセージを受け取るまで続きます。
 */
void Application::MainLoop()
{
    MSG msg = {};

    gameinit();

    while (WM_QUIT != msg.message)
    {
        if (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE) == TRUE)
        {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        else {
            // ゲームループ
            gameloop();
        }
    }

    gamedispose();

}

/**
 * @brief ウィンドウプロシージャです.
 * @param hWnd ウィンドウハンドルです.
 * @param msg メッセージです.
 * @param wp WPARAM パラメータです.
 * @param lp LPARAM パラメータです.
 * @return 処理結果を返します.
 * @details ウィンドウのメッセージを処理します。
 */
LRESULT CALLBACK Application::WndProc(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wp, lp))
        return true;

    switch (msg)
    {
    case WM_DESTROY:
    {
        PostQuitMessage(0);
    }
    break;

    case WM_SETFOCUS:
    {
        ApplyMouseCapture(hWnd);
    }
    break;

    case WM_KILLFOCUS:
    {
        ReleaseMouseCapture();
    }
    break;

    default:
    { /* DO_NOTHING */ }
    break;
    }

    return DefWindowProc(hWnd, msg, wp, lp);
}
