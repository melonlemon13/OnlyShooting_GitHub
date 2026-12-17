#pragma once

/**
 * @file ResultPanel.h
 * @brief 結果の画面（画面の中央に大きく出す、点数・命中率・ヘッドショット率の箱）
 * @details
 *   もとはスコアアタック（VsAIScene）の中にあった描画を、モードの整理（12/5）で、取り出したもの。
 *   射撃訓練場のチャレンジの結果で使う。いつ出すか・世界を止めるか・入力を受け付けるかは、呼ぶ側が決める。
 *   ImGui の描画の枠の中（DebugUI の最前面の表示関数など）で呼ぶこと。
 *   日本語の文字列を足す時は、MenuUI.cpp に置く（フォントに登録するため）
 */
namespace ResultPanel
{
	// 画面に出す内容
	struct Content
	{
		const char* scoreLabel = "";	// 大きな数字の上に出す名前
		int score = 0;					// 大きな数字
		float accuracy = 0.0f;			// 命中率（%）
		float headshotRate = 0.0f;		// ヘッドショット率（%）
		const char* leftHint = "";		// 下の左の案内
		const char* rightHint = "";		// 下の右の案内
		bool acceptsInput = true;		// false の間は、案内を薄く出す
	};

	// 画面全体を薄暗くして、中央に結果の箱を描く
	void Draw(const Content& content);
}
