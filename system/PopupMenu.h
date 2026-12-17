#pragma once

#include "imgui/imgui.h"

/**
 * @file PopupMenu.h
 * @brief ポーズ画面・「ゲームを終了しますか？」の確認など、画面全体を薄暗くして、灰色のボタンを並べるメニュー
 * @details
 *   ・操作は、マウスだけ。カーソルが乗った行が明るくなり、クリック（ボタンを離した時）で、その行が選ばれる
 *     （ボタンを押した時ではなく、離した時に決めるのは、押しっぱなしのクリックが、そのまま、ゲームの射撃や、
 *      タイトルの「クリックでスタート」として、受け取られるのを防ぐため）
 *   ・ESC などのキーの扱いは、このクラスでは、しない（使う側のシーンが、決める）
 *   ・描画は、ImGui の描画リストに、直接描く。ImGui の描画の枠（DebugUI::RedistDebugFunction に登録した関数）の中で、Draw() を呼ぶこと
 *   ・文字列は、フォントに登録された文字だけが、表示される（MenuUI.cpp の MENU_STRINGS に足すこと）。
 *     Open に渡す文字列は、プログラムの終わりまで残るもの（文字列リテラルなど）にすること
 */
class PopupMenu
{
public:
	enum class Layout
	{
		Column,			// 画面の中央に、縦のリスト（ポーズ画面）
		CenterDialog,	// 画面の中央に、灰色の箱と、横に並んだボタン（終了の確認）
	};

	static constexpr int MAX_ITEMS = 4;

	// メニューを開く。heading：見出し、items：項目の文字（itemCount 個）、hint：画面に出す案内（見出しや案内が要らなければ nullptr）
	void Open(Layout layout, const char* heading, const char* const* items, int itemCount, const char* hint);

	// メニューを閉じる
	void Close();

	bool IsOpen() const { return m_IsOpen; }

	// 描画と、マウスの判定（ImGui の描画の枠の中で、毎フレーム呼ぶ）
	void Draw();

	// 選ばれた項目の番号を返して、控えを消す。選ばれていなければ -1（シーンの OnUpdate で、毎フレーム呼ぶ）
	int TakeChoice();

private:
	bool m_IsOpen = false;
	Layout m_Layout = Layout::Column;
	const char* m_Heading = nullptr;
	const char* m_Items[MAX_ITEMS] = {};
	int m_ItemCount = 0;
	const char* m_Hint = nullptr;

	int m_Pressed = -1;		// ボタンを押した時に、カーソルが乗っていた項目（押していなければ -1）
	int m_Choice = -1;		// 選ばれた項目（まだ、TakeChoice で受け取られていないもの）
};
