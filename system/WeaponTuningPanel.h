#pragma once

#include "WeaponTuningDesc.h"

/**
 * @file WeaponTuningPanel.h
 * @brief 武器の調整パネル（ImGui）の描画・ini からの読み込み・ソースへの書き戻しを、表（WeaponTuningDesc）を見て行う共通部品
 * @details
 *   以前は Pistol が、自分のパネル・保存・読み込みのコードを全部持っていた。
 *   武器ごとに写さなくて済むよう、武器は「調整したい値の表」を作って渡すだけにして、
 *   ここが表の通りに処理する。操作感（ドラッグ入力・右クリックの Reset／Save／Remove・
 *   ソースへの書き込み（Apply All To Source Code）・反動の2D図）は、以前のピストルのパネルと同じ。
 */
namespace WeaponTuningPanel
{
	// 全武器で共有する ini の入出力。
	// ※ 武器ごとに持つと、各自が「起動時の内容」を丸ごと書き直すため、一方の保存で、もう一方の
	//   最新の値が消えてしまう。1つを共有して、全武器のキーを、同じ表で持つ
	WeaponTuningIO& SharedIO();

	// weapon_tuning.ini を読み込み、保存されている項目だけを、表が指す値へ反映する。
	// ※ 表の「Resetの戻し先」は、この呼び出しの前（ソースの初期値）のまま変わらない
	void LoadFromFile(WeaponTuningDesc& desc);

	// オフセット系の全行（反動は含まない）を、ini へ保存する（パネルの「Save all to file」ボタンと同じ）。成功で true
	// ※ Align の結果が、他の行の値に依存するため、Align の後に、まとめて保存するのに使う
	bool SaveAllOffsets(WeaponTuningDesc& desc);

	// ini に無い行のうち、起動時に、武器側が決めた値（例：ADS 用の値を、腰撃ちの値からコピーする）が、
	// ソースの初期値と違う行を、「最後にセーブした値」として覚える。
	// ※ 触っていない行に、"変更あり" の目印が出てしまうのを防ぐ。武器の LoadTuningFromFile の最後に呼ぶこと
	void RememberDerivedValues(WeaponTuningDesc& desc);

	// オフセット・スライド・マズル・スコープなどのパネルを描く（ImGui::Begin の内側で呼ぶ）
	void DrawOffsets(WeaponTuningDesc& desc);

	// 全体設定（武器に属さない値。GlobalTuning）のパネルを描く：見出し・行と、保存・リセット・ソースへの書き込みのボタン
	// ※ 反動の設定は無い。"全部をソースコードへ書き込む" は、desc.headerName のヘッダーだけを書き換える
	void DrawGlobal(WeaponTuningDesc& desc);

	// 「射撃の演出」のページ（マズルフラッシュ・弾道など、撃った時の見た目）を描く。
	//   descs : 値を持つ表（各武器と、全体設定）。それぞれの、effectsPage の見出しだけを、並べて出す
	//   ※ 保存・リセット・ソースへの書き込みは、この演出の見出しの行だけが対象（武器の他の値は、触らない）
	void DrawEffects(const std::vector<WeaponTuningDesc*>& descs);

	// 反動プロファイルのパネル（閉じた見出し）と、2Dのスプレー軌道図を描く
	//   liveShotIndex : 「次に何発目のキックを適用するか」を指す添字（図で、直近の点をハイライトするために使う）
	void DrawRecoil(WeaponTuningDesc& desc, int liveShotIndex);
}
