#include "GlobalTuning.h"
#include "WeaponTuningPanel.h"
#include "imGui/imgui.h"	// マウス感度の計算値の表示に使う

#include <utility>	// std::move

namespace
{
	constexpr const char* TUNING_FILE = "weapon_tuning.ini";

	// 1行を足す（普通の数値）。「Resetの戻し先」は、足した時点の値（＝ソースの初期値）
	void AddRow(TuningGroup& g, const char* label, const char* key, float& value, const char* member,
	            float step, float vmin, float vmax, const char* format, int decimals, const char* tip)
	{
		g.items.push_back(TuningItem::MakeScalar(label, key, value, value, step, vmin, vmax, format,
			TuningItem::Source::Header, member, decimals).Tip(tip));
	}

	// 1行を足す（内部はラジアン。度で表示・編集する値）
	void AddRowDegrees(TuningGroup& g, const char* label, const char* key, float& value, const char* member,
	                   float stepDeg, int decimals, const char* tip)
	{
		g.items.push_back(TuningItem::MakeScalarDegrees(label, key, value, value, stepDeg,
			TuningItem::Source::Header, member, decimals).Tip(tip));
	}

	// 値と表を、1組だけ持つ（最初に Get / GetDesc が呼ばれた時に作り、ini を読み込む）
	struct State
	{
		GlobalTuningValues values;
		WeaponTuningDesc desc;

		State()
		{
			GlobalTuningValues& v = values;

			desc.name = "全体設定";
			desc.className = "GlobalTuning";
			desc.cppPath = __FILE__;		// コンパイル時の絶対パス。ヘッダーの場所も、ここから決まる
			desc.headerName = "GlobalTuning.h";
			desc.iniPath = TUNING_FILE;
			desc.io = &WeaponTuningPanel::SharedIO();

			{
				TuningGroup g;
				g.title = "全体 - 移動";
				AddRow(g, "重力（m/秒²）##Global", "global.move.gravity", v.moveGravity, "moveGravity",
					0.1f, -60.0f, 0.0f, "%.2f", 2,
					"落ちる時の加速度。マイナスが大きいほど、すぐ落ちる。ジャンプの高さと、浮いている時間に、関わる");
				AddRow(g, "ジャンプの初速（m/秒）##Global", "global.move.jumpSpeed", v.moveJumpSpeed, "moveJumpSpeed",
					0.05f, 0.0f, 20.0f, "%.2f", 2,
					"ジャンプした瞬間の、上向きの速さ。大きいほど、高く跳ぶ");
				AddRow(g, "歩く速さ（m/秒）##Global", "global.move.walkSpeed", v.moveWalkSpeed, "moveWalkSpeed",
					0.05f, 0.0f, 20.0f, "%.2f", 2,
					"歩く速さ。ダッシュとしゃがみは、この値に倍率を掛ける");
				AddRow(g, "ダッシュの倍率##Global", "global.move.sprintMultiplier", v.moveSprintMultiplier, "moveSprintMultiplier",
					0.01f, 1.0f, 5.0f, "%.2f", 2,
					"Shift＋前進の時に、歩く速さに掛ける倍率");
				AddRow(g, "しゃがみ中の速さの倍率##Global", "global.move.crouchSpeedMultiplier", v.moveCrouchSpeedMultiplier, "moveCrouchSpeedMultiplier",
					0.01f, 0.1f, 1.5f, "%.2f", 2,
					"しゃがんでいる間に、歩く速さに掛ける倍率");
				AddRow(g, "しゃがみの切り替え時間（秒）##Global", "global.move.crouchTransitionSeconds", v.moveCrouchTransitionSeconds, "moveCrouchTransitionSeconds",
					0.005f, 0.01f, 2.0f, "%.3f", 3,
					"立つ・しゃがむ動きにかかる時間。視点の高さなどが、この時間で、なめらかに変わる");
				desc.groups.push_back(std::move(g));
			}
			{
				TuningGroup g;
				g.title = "全体 - 視点の高さ・しゃがみ";
				AddRow(g, "立った時の目の高さ（m）##Global", "global.eye.heightStand", v.eyeHeightStand, "eyeHeightStand",
					0.01f, 0.5f, 3.0f, "%.2f", 2,
					"立っている時の、視点（カメラ）の高さ");
				AddRow(g, "しゃがんだ時の目の高さ（m）##Global", "global.eye.heightCrouch", v.eyeHeightCrouch, "eyeHeightCrouch",
					0.01f, 0.3f, 3.0f, "%.2f", 2,
					"しゃがみ切った時の、視点（カメラ）の高さ");
				AddRow(g, "しゃがみ時の拡散の倍率##Global", "global.eye.crouchSpreadMultiplier", v.crouchSpreadMultiplier, "crouchSpreadMultiplier",
					0.01f, 0.0f, 2.0f, "%.2f", 2,
					"しゃがむと、弾のばらつき（拡散）に掛ける倍率。小さいほど、ばらつかない");
				desc.groups.push_back(std::move(g));
			}
			{
				TuningGroup g;
				g.title = "全体 - 移動の揺れ";
				AddRow(g, "揺れの基準にする速さ（m/秒）##Global", "global.bob.referenceSpeed", v.bobReferenceSpeed, "bobReferenceSpeed",
					0.05f, 0.1f, 20.0f, "%.2f", 2,
					"この速さで動いた時を、標準の揺れの大きさとする。歩く速さと同じ値にしてある（別々に変えられる）");
				AddRow(g, "揺れの最大倍率##Global", "global.bob.maxSpeedRatio", v.bobMaxSpeedRatio, "bobMaxSpeedRatio",
					0.01f, 1.0f, 5.0f, "%.2f", 2,
					"基準の速さに対する、速さの比率の上限。ダッシュの倍率と同じ値にしてある（別々に変えられる）");
				AddRow(g, "揺れの変わる速さ（1/秒）##Global", "global.bob.fadeSpeed", v.bobFadeSpeed, "bobFadeSpeed",
					0.5f, 1.0f, 100.0f, "%.1f", 1,
					"揺れの強さが、目標の値へ近づく速さ。大きいほど、すぐ揺れ始めて、すぐ止まる");
				desc.groups.push_back(std::move(g));
			}
			{
				TuningGroup g;
				g.title = "全体 - 呼吸の揺れの判定";
				AddRow(g, "「止まっている」とみなす速さ（m/秒）##Global", "global.breath.moveSpeedLimit", v.breathMoveSpeedLimit, "breathMoveSpeedLimit",
					0.01f, 0.0f, 2.0f, "%.2f", 2,
					"この速さ以下なら、移動していないとみなして、呼吸の揺れを出す");
				AddRow(g, "反動が収まったとみなす位置（m）##Global", "global.breath.recoilPosLimit", v.breathRecoilPosLimit, "breathRecoilPosLimit",
					0.0001f, 0.0f, 0.05f, "%.4f", 4,
					"銃の反動の位置が、この値以下になったら、反動が収まったとみなす（呼吸の揺れを始める条件の1つ）");
				AddRow(g, "反動が収まったとみなす角度（ラジアン）##Global", "global.breath.recoilAngleLimit", v.breathRecoilAngleLimit, "breathRecoilAngleLimit",
					0.0001f, 0.0f, 0.05f, "%.4f", 4,
					"銃の反動の角度が、この値以下になったら、反動が収まったとみなす（呼吸の揺れを始める条件の1つ）");
				AddRow(g, "反動が収まったとみなす速さ##Global", "global.breath.recoilVelLimit", v.breathRecoilVelLimit, "breathRecoilVelLimit",
					0.001f, 0.0f, 1.0f, "%.3f", 3,
					"銃の反動の速さが、この値以下になったら、反動が収まったとみなす（呼吸の揺れを始める条件の1つ）");
				desc.groups.push_back(std::move(g));
			}
			{
				TuningGroup g;
				g.title = "全体 - マウス";
				AddRow(g, "1カウントの回転量（度）##Global", "global.mouse.degPerCount", v.mouseDegPerCount, "mouseDegPerCount",
					0.001f, 0.001f, 1.0f, "%.4f", 4,
					"マウスが1カウント動いた時の、視点の回転量（感度が1.0の時）");
				AddRow(g, "ゲーム内感度##Global", "global.mouse.gameSensitivity", v.mouseGameSensitivity, "mouseGameSensitivity",
					0.01f, 0.1f, 20.0f, "%.2f", 2,
					"マウス感度の倍率。ADS中は、ズームの倍率で割って、下げる");
				// 計算で決まる値は、行ではなく、表示だけ
				g.post = [this]()
				{
					ImGui::TextDisabled("計算値: %.5f（回転量 × 感度 ÷ 57.2958。ラジアン）", values.MouseSensitivity());
				};
				desc.groups.push_back(std::move(g));
			}
			{
				TuningGroup g;
				g.title = "全体 - 当たり判定・地面";
				AddRow(g, "プレイヤーの半径（m）##Global", "global.collision.playerRadius", v.playerRadius, "playerRadius",
					0.01f, 0.1f, 2.0f, "%.2f", 2,
					"壁や敵との当たり判定に使う、カプセルの太さ");
				AddRow(g, "プレイヤーの高さ（m）##Global", "global.collision.playerHeight", v.playerHeight, "playerHeight",
					0.01f, 0.5f, 4.0f, "%.2f", 2,
					"当たり判定のカプセルの高さ（しゃがんでも、変わらない）");
				AddRow(g, "地面の高さ（m）##Global", "global.collision.groundY", v.groundY, "groundY",
					0.05f, -50.0f, 50.0f, "%.2f", 2,
					"足元の、地面の高さ。これより下には、落ちない");
				desc.groups.push_back(std::move(g));
			}
			{
				TuningGroup g;
				g.title = "全体 - 取り出し";
				AddRow(g, "取り出しの下げる量（m）##Global", "global.draw.drop", v.drawDrop, "drawDrop",
					0.01f, 0.0f, 2.0f, "%.2f", 2,
					"武器を取り出す時に、最初に、下へずらす量。時間とともに、0へ戻る");
				AddRowDegrees(g, "取り出しの銃口の傾き（度）##Global", "global.draw.pitch", v.drawPitch, "drawPitch", 0.5f, 4,
					"武器を取り出す時の、最初の銃口の傾き。マイナスで、銃口が下がる。時間とともに、0へ戻る");
				desc.groups.push_back(std::move(g));
			}
			{
				TuningGroup g;
				g.title = "全体 - 自動リロード";
				AddRow(g, "自動リロードまでの時間（秒）##Global", "global.autoReload.delay", v.autoReloadDelay, "autoReloadDelay",
					0.1f, 0.5f, 30.0f, "%.1f", 1,
					"持っていない武器の弾が減っている時、手放してから、この時間がたつと、自動でリロードされる。持ち替えると、中断する");
				desc.groups.push_back(std::move(g));
			}
			{
				TuningGroup g;
				g.title = "全体 - 撃破ボーナス";
				AddRow(g, "続く時間（秒）##Global", "global.killBonus.duration", v.killBonusDuration, "killBonusDuration",
					0.1f, 0.5f, 30.0f, "%.1f", 1,
					"Bot を倒してから、ボーナスが続く時間。倒すたびに、この長さに戻る（効果は、重ならない）");
				AddRow(g, "リロードの速さの上がり幅（%）##Global", "global.killBonus.reloadSpeedPercent", v.killBonusReloadSpeedPercent, "killBonusReloadSpeedPercent",
					1.0f, 0.0f, 300.0f, "%.0f", 1,
					"ボーナス中の、リロードの速さの上がり幅。30 なら、30%速い（リロード時間は 1÷1.3）。リロードを始める時に決まる");
				AddRow(g, "移動の速さの上がり幅（%）##Global", "global.killBonus.moveSpeedPercent", v.killBonusMoveSpeedPercent, "killBonusMoveSpeedPercent",
					1.0f, 0.0f, 100.0f, "%.0f", 1,
					"ボーナス中の、移動の速さの上がり幅。武器による低下（ADS 中も含む）に、掛け算で効く");
				desc.groups.push_back(std::move(g));
			}
			{
				TuningGroup g;
				g.title = "全体 - 弾道（光の筋）";
				g.effectsPage = true;	// 「射撃の演出」のページに出す
				AddRow(g, "筋の長さ（m）##Global", "global.tracer.length", v.tracerLength, "tracerLength",
					0.1f, 0.2f, 30.0f, "%.1f", 1,
					"弾が飛ぶ時の、光の筋の長さ。先端から、尾までの長さ。弾が速くて、1フレームの移動が、これより長い時は、すき間が出ないよう、自動で延ばす");
				AddRow(g, "筋の太さ（m）##Global", "global.tracer.width", v.tracerWidth, "tracerWidth",
					0.001f, 0.002f, 0.3f, "%.3f", 3,
					"光の筋の太さ。ぼかした板の幅なので、はっきり見える芯は、この6割ほど。小さいほど、細く、シャープ");
				AddRow(g, "遠くでの最小の太さ（距離に対する割合）##Global", "global.tracer.minWidthRatio", v.tracerMinWidthRatio, "tracerMinWidthRatio",
					0.0005f, 0.0f, 0.02f, "%.4f", 4,
					"遠くの光の筋は、細すぎて、暗く・見えなくなる。カメラからの距離に、この割合を掛けた太さを、最小にする（0.0035 なら、40m先で 14cm。画面では約2ピクセル）。0 で、なし");
				AddRow(g, "先端の光の点の大きさ（m）##Global", "global.tracer.headSize", v.tracerHeadSize, "tracerHeadSize",
					0.005f, 0.0f, 1.0f, "%.3f", 3,
					"筋の先端（実弾の位置）に付く、丸い光の点の大きさ。遠くでは、最小の大きさ（最小の太さの2倍）になる。0 で、光の点なし");
				AddRow(g, "薄くなり始める距離（m）##Global", "global.tracer.fadeStart", v.tracerFadeStart, "tracerFadeStart",
					1.0f, 0.0f, 1000.0f, "%.0f", 1,
					"光の筋が、カメラから、この距離を超えると、薄くなり始める。実弾は、そのまま飛んでいる（筋が見えなくなるだけ）");
				AddRow(g, "見えなくなる距離（m）##Global", "global.tracer.fadeEnd", v.tracerFadeEnd, "tracerFadeEnd",
					1.0f, 0.0f, 1000.0f, "%.0f", 1,
					"光の筋が、カメラから、この距離で、完全に見えなくなる。空に撃った時に、筋が、遠くまでずっと残るのを防ぐ。「薄くなり始める距離」以下にすると、この距離で、急に消える");
				AddRow(g, "明るさ##Global", "global.tracer.brightness", v.tracerBrightness, "tracerBrightness",
					0.01f, 0.05f, 1.5f, "%.2f", 2,
					"光の筋の明るさ。1.0 が最大。下げると、目立たなくなる（実銃の曳光弾のように、控えめにする）。上げると、はっきり見える");
				AddRow(g, "色（赤）##Global", "global.tracer.colorR", v.tracerColorR, "tracerColorR",
					0.01f, 0.0f, 1.0f, "%.2f", 2,
					"光の筋の色の、赤い成分（0〜1）。先端寄りは、白へ近づけて描く");
				AddRow(g, "色（緑）##Global", "global.tracer.colorG", v.tracerColorG, "tracerColorG",
					0.01f, 0.0f, 1.0f, "%.2f", 2,
					"光の筋の色の、緑の成分（0〜1）");
				AddRow(g, "色（青）##Global", "global.tracer.colorB", v.tracerColorB, "tracerColorB",
					0.01f, 0.0f, 1.0f, "%.2f", 2,
					"光の筋の色の、青の成分（0〜1）");
				desc.groups.push_back(std::move(g));
			}
			// ※ 「全体 - 敵の体力バー」「全体 - 敵の動き」は、11/30 に、調整パネルの対象「Bot」（EnemyBotTuning）へ移した（ini のキーは、そのまま）
			{
				TuningGroup g;
				g.title = "全体 - 銃の反動のバネ";
				AddRow(g, "バネの硬さ（1/秒²）##Global", "global.vmRecoil.stiffness", v.vmRecoilStiffness, "vmRecoilStiffness",
					10.0f, 10.0f, 10000.0f, "%.0f", 1,
					"銃の反動が、元へ戻る力。大きいほど、速く戻る");
				AddRow(g, "バネの減衰##Global", "global.vmRecoil.damping", v.vmRecoilDamping, "vmRecoilDamping",
					0.5f, 0.0f, 400.0f, "%.1f", 1,
					"揺れを止める力。大きいほど、振動が早く収まる。小さいと、行き過ぎて、揺れる");
				AddRow(g, "反動の回転軸の位置（m）##Global", "global.vmRecoil.pivotDist", v.vmRecoilPivotDist, "vmRecoilPivotDist",
					0.01f, 0.0f, 2.0f, "%.2f", 2,
					"銃が跳ね上がる時の、回転の中心を、目からどれだけ前に置くか");
				AddRow(g, "連射でたまる反動の上限（倍）##Global", "global.vmRecoil.stackMax", v.vmRecoilStackMax, "vmRecoilStackMax",
					0.05f, 1.0f, 20.0f, "%.2f", 2,
					"連射で、反動が重なっていく上限。1発分の、何倍までか");
				desc.groups.push_back(std::move(g));
			}
			{
				TuningGroup g;
				g.title = "全体 - スライドへのスコープの追従";
				AddRow(g, "腰撃ち時の追従##Global", "global.slideScope.followHip", v.slideScopeFollowHip, "slideScopeFollowHip",
					0.01f, 0.0f, 1.0f, "%.2f", 2,
					"スライドが動く時に、スコープが付いていく割合（1で、完全に付いていく）。腰撃ちの時");
				AddRow(g, "ADS時の追従##Global", "global.slideScope.followAds", v.slideScopeFollowAds, "slideScopeFollowAds",
					0.01f, 0.0f, 1.0f, "%.2f", 2,
					"ADS中に、スコープが付いていく割合。照準がぶれないよう、0 にしてある");
				desc.groups.push_back(std::move(g));
			}
			{
				TuningGroup g;
				g.title = "全体 - 視点の反動と戻り";
				AddRow(g, "パターンを戻す間隔（秒）##Global", "global.recoil.stepBackInterval", v.recoilStepBackInterval, "recoilStepBackInterval",
					0.005f, 0.005f, 1.0f, "%.3f", 3,
					"撃つのをやめている間、反動パターンの位置を、この間隔で、1つずつ戻す");
				AddRow(g, "視点が跳ねる動きの長さ（秒）##Global", "global.recoil.cameraKickSeconds", v.cameraRecoilKickSeconds, "cameraRecoilKickSeconds",
					0.005f, 0.01f, 0.5f, "%.3f", 3,
					"撃った時に、視点が跳ねる動きにかける時間の目安。短いほど鋭く、長いほどやわらかい");
				AddRow(g, "視点の反動が戻り始めるまで（秒）##Global", "global.recoil.cameraRecoveryDelay", v.cameraRecoilRecoveryDelay, "cameraRecoilRecoveryDelay",
					0.01f, 0.0f, 3.0f, "%.2f", 2,
					"撃つのをやめてから、視点の反動が、戻り始めるまでの時間");
				AddRow(g, "戻る時間・最短（秒）##Global", "global.recoil.cameraRecoveryMinSeconds", v.cameraRecoilRecoveryMinSeconds, "cameraRecoilRecoveryMinSeconds",
					0.01f, 0.01f, 3.0f, "%.2f", 2,
					"反動が小さい時に、戻りきるまでにかける時間");
				AddRow(g, "戻る時間・最長（秒）##Global", "global.recoil.cameraRecoveryMaxSeconds", v.cameraRecoilRecoveryMaxSeconds, "cameraRecoilRecoveryMaxSeconds",
					0.01f, 0.01f, 3.0f, "%.2f", 2,
					"反動が大きい時に、戻りきるまでにかける時間");
				AddRow(g, "最長になる反動の角度（度）##Global", "global.recoil.cameraRecoveryFullAngleDeg", v.cameraRecoilRecoveryFullAngleDeg, "cameraRecoilRecoveryFullAngleDeg",
					0.5f, 0.0f, 90.0f, "%.1f", 1,
					"跳ねた量がこの角度以上なら、戻る時間を最長にする。それより小さければ、量に応じて短くする");
				desc.groups.push_back(std::move(g));
			}
			{
				TuningGroup g;
				g.title = "全体 - 拡散の戻り";
				AddRow(g, "拡散が戻り始めるまで（秒）##Global", "global.diffusion.recoveryDelay", v.diffusionRecoveryDelay, "diffusionRecoveryDelay",
					0.01f, 0.0f, 3.0f, "%.2f", 2,
					"撃つのをやめてから、拡散が、小さくなり始めるまでの時間");
				AddRow(g, "拡散の戻る速さ##Global", "global.diffusion.recoverySpeed", v.diffusionRecoverySpeed, "diffusionRecoverySpeed",
					0.01f, 0.0f, 10.0f, "%.2f", 2,
					"拡散が、小さくなる速さ");
				AddRow(g, "空中の拡散の切り替え時間（秒）##Global", "global.diffusion.airTransitionSeconds", v.airDiffusionTransitionSeconds, "airDiffusionTransitionSeconds",
					0.01f, 0.01f, 2.0f, "%.2f", 2,
					"跳んだ時・着地した時に、空中の拡散が、足され切る（戻り切る）までの時間。短いほど、すぐ変わる。レティクルがカクつく時は、長くする");
				desc.groups.push_back(std::move(g));
			}

			// ini に保存されている値があれば、読み込む（ソースの初期値は、Resetの戻し先として、上で控えてある）
			WeaponTuningPanel::LoadFromFile(desc);
		}
	};

	State& GetState()
	{
		static State s_state;
		return s_state;
	}
}

GlobalTuningValues& GlobalTuning::Get()
{
	return GetState().values;
}

WeaponTuningDesc& GlobalTuning::GetDesc()
{
	return GetState().desc;
}
