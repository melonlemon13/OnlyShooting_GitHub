#include    "main.h"
#include    "Application.h"

// エントリーポイント
int main(void)
{
    // DPI非対応と判断されると解像度が仮想化（縮小）されて見えることがあるため、
    // 明示的にDPI対応を宣言し、常に実解像度を取得できるようにする
    SetProcessDPIAware();

    // コンソールのウィンドウ（Debug・Submission で出る）の名前も、ゲームのタイトルに合わせる。
    // ※ そのままだと、exe のパスが、コンソールの名前になる（タスクバー・Alt+Tab に出る）。
    //   Release は、コンソールを持たない（SubSystem が Windows）ので、何も起きない
    SetConsoleTitle(TEXT("ONLY SHOOTING"));

#if defined(DEBUG) || defined(_DEBUG)
    _CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);
#else
    HWND consoleWindow = GetConsoleWindow(); // コンソールウィンドウのハンドルを取得
    ShowWindow(consoleWindow, SW_HIDE);     // コンソールウィンドウを非表示にする
#endif//defined(DEBUG) || defined(_DEBUG)

    // アプリケーション実行
    Application app(SCREEN_WIDTH,SCREEN_HEIGHT);
    app.Run();

    return 0;
}