#pragma once

#pragma comment(lib, "winmm.lib")

#include <Windows.h>
#include <cstdint>

/**
 * @brief アプリケーションクラスです.
 * @details このクラスはアプリケーションの初期化、終了処理、メインループを担当します。
 * 非コピーアブルなクラスとして設計 ウィンドウハンドルやインスタンスハンドルを管理します。
 */
class Application
{
public:
    /**
     * @brief デフォルトコンストラクタ。
     */
    Application() = default;

    /**
     * @brief コピーコンストラクタを削除。
     * @details このクラスのオブジェクトのコピーは許可されていないため、コピーコンストラクタは削除されています。
     */
    Application(const Application&) = delete;

    /**
     * @brief コピー代入演算子を削除。
     * @details このクラスのオブジェクトの代入は許可されていないため、コピー代入演算子は削除されています。
     */
    Application& operator=(const Application&) = delete;
    /**
     * @brief コンストラクタです.
     * @param width ウィンドウの横幅です.
     * @param height ウィンドウの縦幅です.
     * @details ウィンドウのサイズを設定し、アプリケーションを初期化します。
     */
    Application(uint32_t width, uint32_t height);

    /**
     * @brief デストラクタです.
     * @details アプリケーションの終了処理を行います。
     */
    ~Application();

    /**
     * @brief アプリケーションを実行します.
     * @details メインループを開始し、アプリケーションのメイン処理を実行します。
     */
    void Run();

    /**
     * @brief ウィンドウの横幅を取得します.
     * @return ウィンドウの横幅を返します.
     */
    static uint32_t GetWidth() {
        return m_Width;
    }
    
    /**
     * @brief ウィンドウの縦幅を取得します.
     * @return ウィンドウの縦幅を返します.
     */
    static uint32_t GetHeight() {
        return m_Height;
    }

    /**
     * @brief ウィンドウハンドルを取得します.
     * @return ウィンドウハンドルを返します.
     */
    static HWND GetWindow() {
        return m_hWnd;
    }

    /**
     * @brief インスタンスハンドルを取得します.
     * @return インスタンスハンドルを返します.
     */
    static HINSTANCE GetHInstance() {
        return m_hInst;
    }

    /**
     * @brief デバッグ用のマウスカーソル表示を切り替えます.
     * @param visible true で表示、false で非表示.
     * @details ALT長押し中に ImGui パネルを操作したい時などにゲーム側から呼ぶ。
     *   ShowCursor() は内部カウンタ方式のため、目的の状態になるまで回して確実に合わせる。
     *   状態が変わらない呼び出しは無視するので、毎フレーム呼んでよい。
     */
    static void SetDebugCursorVisible(bool visible);

    /**
     * @brief デバッグ用カーソルが現在表示中かを返します.
     * @details Player 側で「表示中は視点操作・射撃入力を無視する」判定に使う.
     */
    static bool IsDebugCursorVisible() {
        return m_DebugCursorVisible;
    }

    /**
     * @brief ゲームを終了します.
     * @details ウィンドウを閉じるメッセージを送る（枠なしの全画面で、閉じるボタンが無いため、ゲームの中から終了できるようにする）。
     *   実際の終了は、メッセージ処理の中で行われるので、呼んだ直後に、終わるわけではない。
     */
    static void RequestQuit();

    /**
     * @brief ウィンドウのメッセージを、たまっている分だけ処理します.
     * @details メインループが回る前の、長い読み込み（ロード画面）の間に、ウィンドウが「応答なし」にならないよう、読み込みの途中で呼ぶ。
     *   終了のメッセージ（WM_QUIT）を受け取った時は、メインループが気づけるよう、もう一度、積み直す。
     */
    static void PumpMessages();

private:
    static HINSTANCE   m_hInst;    ///< インスタンスハンドルです.
    static HWND        m_hWnd;     ///< ウィンドウハンドルです.
    static uint32_t    m_Width;    ///< ウィンドウの横幅です.
    static uint32_t    m_Height;   ///< ウィンドウの縦幅です.
    static bool        m_DebugCursorVisible;   ///< デバッグ用カーソルを表示中か.

    static bool InitApp();
    static void TermApp();
    static bool InitWnd();
    static void TermWnd();
    static void MainLoop();

    /**
     * @brief ウィンドウプロシージャ関数です.
     * @param hWnd ウィンドウハンドルです.
     * @param msg メッセージです.
     * @param wp WPARAM パラメータです.
     * @param lp LPARAM パラメータです.
     * @return 処理結果を返します.
     * @details ウィンドウに送られたメッセージを処理します。
     */
    static LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp);
};
