#pragma once

#include "imGui/imgui.h"
#include "CommonTypes.h"

/**
 * @file TuningWidgets.h
 * @brief 動作確認用の調整パネルを「Unityのインスペクター」感覚にする小さなImGuiヘルパー
 * @details
 *   共通の WeaponTuningPanel から呼ぶ。操作感を共通化する目的：
 *     ・Sliderではなく Drag（ラベル上をドラッグしてスクラブ／クリックで直接数値入力）
 *     ・回転は度数で表示・編集し、内部のラジアン値へ書き戻す
 *     ・行を右クリックすると "Reset" / "Save to file" / "Remove from file" メニューが出る
 *   Reset はこの中で即適用する。Save / Remove の要求は戻り値で呼び出し側へ返し、
 *   実際のファイル書き込みは呼び出し側（武器クラス）が行う（ここはファイルを知らない）。
 *   inline関数のみ。実装(.cpp)は持たない。
 */
namespace TuningWidgets
{
	// 行の右クリックメニューで選ばれた「ファイルに対する操作」
	enum class TuneAction
	{
		None,			// 何も選ばれていない
		SaveToFile,		// この行の現在値をファイルへ保存／更新する
		RemoveFromFile,	// この行をファイルから削除する
		ResetToSaved,	// この行を、最後にセーブした値へ戻す（セーブ済みでなければ、ソースの初期値へ）
	};

	// 行の状態（メニューの項目の有効・無効と、行の右側の目印に使う）
	struct RowMark
	{
		bool inFile = false;	// この行が、今 ini にあるか
		bool changed = false;	// 今の値が、ベース（セーブ済みならセーブした値、無ければソースの初期値）と違うか
		const char* tip = nullptr;	// カーソルを乗せた時に出す説明（無ければ nullptr）
	};

	// 直前に描いたウィジェットの右クリックメニュー。
	//   mark     : この行の状態（inFile を、"Remove from file" の有効/無効に使う）
	//   outReset : "Reset to source default" が選ばれたら true をセット（戻し先は、呼び出し側が渡す初期値）
	// 戻り値 : Save / Remove / Reset to saved の要求
	// ※ id を明示指定しても、メニューが開く条件は「直前アイテムがホバーされている」ことなので、
	//   各行のラベル文字列をそのまま id にすれば行ごとに個別のメニューになる
	inline TuneAction ContextMenu(const char* id, const RowMark& mark, bool& outReset)
	{
		TuneAction action = TuneAction::None;

		if (ImGui::BeginPopupContextItem(id))
		{
			// 2つの戻し先：最後にセーブした値（ini の値。セーブ済みでなければ、ソースの初期値）／ソースの初期値（コードに書いてある値）
			if (ImGui::MenuItem("セーブした値へ戻す"))
			{
				action = TuneAction::ResetToSaved;
			}
			if (ImGui::MenuItem("ソースの初期値へ戻す"))
			{
				outReset = true;
			}

			ImGui::Separator();

			if (ImGui::MenuItem("ファイルへ保存"))
			{
				action = TuneAction::SaveToFile;
			}
			// ファイルに無い行の "Remove" は無効表示にする
			if (ImGui::MenuItem("ファイルから削除", nullptr, false, mark.inFile))
			{
				action = TuneAction::RemoveFromFile;
			}

			ImGui::EndPopup();
		}

		return action;
	}

	// 行の右側に目印を出す（Unityのオーバーライド表示風）
	//   changed : 橙の "changed"（今の値が、セーブした値＝セーブ済みでなければソースの初期値、と違う）
	//   inFile  : 緑の "saved"（ini から復元されている行で、今の値も、その値と同じ）
	inline void DrawSavedMarker(const RowMark& mark)
	{
		if (mark.changed)
		{
			ImGui::SameLine();
			ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.2f, 1.0f), "変更あり");
		}
		else if (mark.inFile)
		{
			ImGui::SameLine();
			ImGui::TextColored(ImVec4(0.45f, 0.85f, 0.45f, 1.0f), "保存済み");
		}
	}

	// 直前に描いた入力欄に、カーソルが乗っている間、説明（吹き出し）を出す
	inline void DrawTip(const RowMark& mark)
	{
		if (mark.tip != nullptr && ImGui::IsItemHovered())
		{
			ImGui::SetTooltip("%s", mark.tip);
		}
	}

	// 位置・オフセット用の Vector3 をドラッグ編集する。
	//   v            : 編集対象（結果はここへ書き戻される）
	//   defaultValue : 右クリック "Reset to source default" 時の戻し先
	//   mark         : この行の状態（ini にあるか／changed か）
	//   speed        : 1pxドラッグあたりの変化量
	// 戻り値 : ファイルへの Save / Remove 要求（呼び出し側で処理する）
	inline TuneAction DragVec3(const char* label, Vector3& v, const Vector3& defaultValue,
	                           const RowMark& mark, float speed = 0.001f, const char* fmt = "%.3f")
	{
		// v_min >= v_max を渡すとクランプ無し（自由にドラッグできる）
		ImGui::DragFloat3(label, &v.x, speed, 0.0f, 0.0f, fmt);

		DrawTip(mark);

		bool reset = false;
		TuneAction action = ContextMenu(label, mark, reset);
		if (reset)
		{
			v = defaultValue;
		}

		DrawSavedMarker(mark);
		return action;
	}

	// ラジアンで保持している回転値を、度数で表示・編集する。
	//   radians        : 実際に保持している値（ラジアン）。編集結果はここへ書き戻す
	//   defaultRadians : 右クリック "Reset to source default" 時の戻し先（ラジアン）
	//   mark           : この行の状態（ini にあるか／changed か）
	//   speedDeg       : 1pxドラッグあたりの変化量（度）
	inline TuneAction DragVec3Degrees(const char* label, Vector3& radians,
	                                  const Vector3& defaultRadians, const RowMark& mark,
	                                  float speedDeg = 0.5f)
	{
		constexpr float RAD2DEG = 180.0f / PI;
		constexpr float DEG2RAD = PI / 180.0f;

		// 保持値（ラジアン）を度へ変換して表示用の一時変数に入れる
		Vector3 deg = radians * RAD2DEG;

		if (ImGui::DragFloat3(label, &deg.x, speedDeg, -360.0f, 360.0f, "%.1f"))
		{
			// 編集された度数を、保持しているラジアン値へ戻す
			radians = deg * DEG2RAD;
		}

		DrawTip(mark);

		bool reset = false;
		TuneAction action = ContextMenu(label, mark, reset);
		if (reset)
		{
			radians = defaultRadians;
		}

		DrawSavedMarker(mark);
		return action;
	}

	// ラジアンで保持している単一の回転値を、度で表示・編集する（DragVec3Degrees の float 版）
	//   radians        : 実際に保持している値（ラジアン）。編集結果はここへ書き戻す
	//   defaultRadians : 右クリック Reset の戻し先（ラジアン）
	//   speedDeg       : 1pxドラッグあたりの変化量（度）
	inline TuneAction DragScalarDegrees(const char* label, float& radians, float defaultRadians,
	                                    const RowMark& mark, float speedDeg = 0.5f)
	{
		constexpr float RAD2DEG = 180.0f / PI;
		constexpr float DEG2RAD = PI / 180.0f;

		float deg = radians * RAD2DEG;
		if (ImGui::DragFloat(label, &deg, speedDeg, -360.0f, 360.0f, "%.2f"))
		{
			radians = deg * DEG2RAD;
		}

		DrawTip(mark);

		bool reset = false;
		TuneAction action = ContextMenu(label, mark, reset);
		if (reset)
		{
			radians = defaultRadians;
		}

		DrawSavedMarker(mark);
		return action;
	}

	// 単一 float 用（Scope Scale など）
	inline TuneAction DragScalar(const char* label, float& v, float defaultValue,
	                             const RowMark& mark, float speed, float vMin, float vMax,
	                             const char* fmt = "%.3f")
	{
		ImGui::DragFloat(label, &v, speed, vMin, vMax, fmt);

		DrawTip(mark);

		bool reset = false;
		TuneAction action = ContextMenu(label, mark, reset);
		if (reset)
		{
			v = defaultValue;
		}

		DrawSavedMarker(mark);
		return action;
	}

	// int 1つ用（スライドやスコープのサブセット番号など）。ドラッグで増減し、クリックで直接入力できる（Unityの整数欄と同じ操作）
	//   v          : 編集対象（結果はここへ書き戻される）
	//   vMin, vMax : 範囲（vMin >= vMax なら、範囲の制限なし）
	//   speed      : 1pxドラッグあたりの変化量（小さくして、1ずつ動かしやすくしてある）
	// 戻り値 : 値が変わったら true
	// ※ 右クリックのメニュー（Reset / Save）は付けない。保存が要る値は、呼び出し側が、変わった時に保存する
	inline bool DragInt(const char* label, int& v, int vMin, int vMax, float speed = 0.1f)
	{
		return ImGui::DragInt(label, &v, speed, vMin, vMax);
	}
}
