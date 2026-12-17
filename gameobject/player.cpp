#include	"Player.h"
#include "../system/GlobalTuning.h"
#include "EnemyBotTuning.h"	// 調整パネルの対象「Bot」（11/30）
#include "ChallengeTuning.h"	// 調整パネルの対象「チャレンジ」
#include	"../system/Inputmanager.h"
#include "../system/DebugUI.h"
#include "../system/collision.h"
#include "Bullet.h"
#include "TargetBoard.h"
#include "EnemyBot.h"
#include "EnemyHealthBar.h"
#include "ImpactEffect.h"
#include "BulletDecal.h"
#include "BloodSplatter.h"
#include "BulletTracer.h"
#include <cstdlib>
#include <cassert>
#include <algorithm>
#include <cmath>	// asinf / atan2f / cosf / fabsf（E-6：ギズモ行列からP/Y/Rへの分解に使う）
#include "../system/SoundManager.h"
#include "../system/LoadingScreen.h"
#include "../system/WeaponTuningPanel.h"
#include "../system/imGui/ImGuizmo.h"
#include "../Application.h"

Player* Player::s_Instance = nullptr;

void Player::Initialize()
{
	s_Instance = this;

	// 武器は、シーン側がAddWeapon()（またはSetWeapon()）で渡してくれている前提
	// ※万一呼び忘れていた場合、原因不明のクラッシュではなくここで気づけるようにする
	assert(m_Weapon != nullptr && "Player::Initialize()の前にAddWeapon()かSetWeapon()を呼んでください");
	for (auto& weapon : m_Weapons)
	{
		weapon->LoadModel();	// 銃モデル（メッシュ・テクスチャ）を、持っている全武器ぶん読み込む
		LoadingScreen::Advance(LoadingScreen::WEIGHT_WEAPON_MODEL);	// 起動時のロード画面のバーを、1丁ぶん進める
	}
	// ※ CSpriteの既定UVだと、ワールド空間のY(上下)と画像のUV(上下)が食い違って上下反転して貼られるため、
	//   V座標を反転させたUVを明示的に渡す
	// ※ 画像は、Kenney の Particle Pack の smoke_04 の形に、色を付けた3枚（muzzle_flash_1.png：オレンジ、_2：中間、_3：白）
	static const char* const MUZZLE_FLASH_TEXTURES[MUZZLE_FLASH_STAGE_COUNT] =
	{
		"assets/texture/muzzle_flash_1.png",
		"assets/texture/muzzle_flash_2.png",
		"assets/texture/muzzle_flash_3.png",
	};
	for (int i = 0; i < MUZZLE_FLASH_STAGE_COUNT; ++i)
	{
		m_MuzzleFlashSprites[i] = std::make_unique<CSprite>(1, 1, MUZZLE_FLASH_TEXTURES[i],
			std::array<Vector2, 4>{ Vector2(0, 1), Vector2(1, 1), Vector2(0, 0), Vector2(1, 0) });
	}

	// 着弾の演出（火花・煙、弾痕、血しぶき）のスプライトを、先に作っておく
	// ※ 最初の着弾の瞬間に作ると、シェーダーのコンパイルと画像の読み込みで、画面が一瞬止まるため
	ImpactEffect::Preload();
	BulletDecal::Preload();
	BloodSplatter::Preload();
	BulletTracer::Preload();	// 弾道の光の筋の画像

	// 3D図形（円柱・球・箱など）の描画の準備を、先に済ませておく
	// ※ 図形の描画の準備（6種類のシェーダーのコンパイルと、メッシュの生成）は、最初に図形を作った時に、
	//   まとめて行われる（C3DShapeのコンストラクタ）。Release構成（デバッグ表示が無い）では、最初の図形が、
	//   最初の1発の弾道の光の筋（BulletTracerの円柱）になり、そこで画面が一瞬止まっていた。
	//   ここで1つ作っておけば、準備はここで済む（図形そのものは、作るだけで、描かない）
	Cylinder shapeWarmUp(1.0f, 1.0f);
	(void)shapeWarmUp;

	// 起動時のロード画面のバーを、プレイヤーの残りの読み込みぶん進める
	LoadingScreen::Advance(LoadingScreen::WEIGHT_PLAYER_REST);

	SetPosition(m_SpawnPosition);

	Vector3 eyePosition = GetSRT().pos + Vector3(0.0f, GetCurrentEyeHeight(), 0.0f);
	m_Camera.Init(eyePosition);

	// 前のシーンのダメージ数字が、残らないようにする
	EnemyHealthBar::Clear();

	// ---- HUD描画も同じ仕組みで登録する（これは独立した別の登録）----
	DebugUI::RedistDebugFunction([this]()
		{
			// _22 = 1/tan(縦FOV/2)。diffusion(tan)を実際の画面ピクセルへ正確に変換するために渡す
			m_Hud.Draw(*m_Weapon, m_Weapons, m_WeaponIndex, GetEffectiveDiffusion(), m_IsAiming, m_Camera.GetProjMatrix()._22);
			// 視点の真正面に Bot がいる間だけ、その頭の上に、体力バーを出す（項目6）
			EnemyHealthBar::Draw(m_Camera);
		});

	// ---- 動作確認用：腕・武器のオフセット調整パネルを登録する ----
	// ※良い値が見つかったら、ここに表示される数値をArms/Pistolの初期値に書き写すこと
	// ※ Submission構成（ENABLE_DEBUG_UI未定義）では、この登録自体を丸ごと行わない。
	//   調整パネル・ADSの黄色マーカー・ギズモ操作は全部この1つの登録の中に入っているため、
	//   ここを外すだけで提出用ビルドから完全に取り除ける
#ifdef ENABLE_DEBUG_UI
	DebugUI::RedistDebugFunction([this]()
		{
			ImGui::Begin("武器・腕の調整");

			// ---- 装備する武器の切り替え ----
			// ※ ここでは番号を控えるだけ。実際の切り替えは、次の Update の頭で行う
			//   （このパネルは、描画の途中で呼ばれるので、描画に使っている武器を、その場で替えないため）
			// 「全体設定」も、武器と同じ選択欄に並べる。選ぶと、武器の調整の代わりに、全体設定（移動・プレイヤー）を出す
			// ※ 全体設定を選んでも、持っている武器は、替わらない
			{
				const char* GLOBAL_NAME = "全体設定（移動・プレイヤー）";
				const char* EFFECTS_NAME = "射撃の演出（マズルフラッシュ・弾道）";
				const char* BOT_NAME = "Bot（体力・動き・体力バー）";
				const char* CHALLENGE_NAME = "チャレンジ（時間・的の数）";
				const char* currentName = m_PanelShowsChallenge ? CHALLENGE_NAME : m_PanelShowsBot ? BOT_NAME : m_PanelShowsEffects ? EFFECTS_NAME : m_PanelShowsGlobal ? GLOBAL_NAME
					: ((m_Weapon->GetTuningDesc() != nullptr) ? m_Weapon->GetTuningDesc()->name.c_str() : "Weapon");
				if (ImGui::BeginCombo("調整の対象##Equip", currentName))
				{
					for (int i = 0; i < static_cast<int>(m_Weapons.size()); ++i)
					{
						WeaponTuningDesc* desc = m_Weapons[i]->GetTuningDesc();
						const std::string label = (desc != nullptr ? desc->name : std::string("Weapon")) + "##Equip" + std::to_string(i);
						if (ImGui::Selectable(label.c_str(), !m_PanelShowsGlobal && !m_PanelShowsEffects && !m_PanelShowsBot && !m_PanelShowsChallenge && i == m_WeaponIndex))
						{
							m_PanelShowsGlobal = false;
							m_PanelShowsEffects = false;
							m_PanelShowsBot = false;
							m_PanelShowsChallenge = false;
							m_PendingEquipIndex = i;
						}
					}
					ImGui::Separator();
					if (ImGui::Selectable((std::string(EFFECTS_NAME) + "##EquipEffects").c_str(), m_PanelShowsEffects))
					{
						m_PanelShowsEffects = true;
						m_PanelShowsChallenge = false;
						m_PanelShowsGlobal = false;
						m_PanelShowsBot = false;
					}
					if (ImGui::Selectable((std::string(GLOBAL_NAME) + "##EquipGlobal").c_str(), m_PanelShowsGlobal))
					{
						m_PanelShowsGlobal = true;
						m_PanelShowsChallenge = false;
						m_PanelShowsEffects = false;
						m_PanelShowsBot = false;
					}
					// Bot（体力・動き・体力バー）。選んでも、持っている武器は、替わらない（11/30）
					if (ImGui::Selectable((std::string(BOT_NAME) + "##EquipBot").c_str(), m_PanelShowsBot))
					{
						m_PanelShowsBot = true;
						m_PanelShowsGlobal = false;
						m_PanelShowsEffects = false;
						m_PanelShowsChallenge = false;
					}
					// チャレンジ（制限時間・的の数など）
					if (ImGui::Selectable((std::string(CHALLENGE_NAME) + "##EquipChallenge").c_str(), m_PanelShowsChallenge))
					{
						m_PanelShowsChallenge = true;
						m_PanelShowsBot = false;
						m_PanelShowsGlobal = false;
						m_PanelShowsEffects = false;
					}
					ImGui::EndCombo();
				}
				ImGui::Separator();
			}

			if (m_PanelShowsChallenge)
			{
				WeaponTuningPanel::DrawGlobal(ChallengeTuning::GetDesc());
			}
			else if (m_PanelShowsBot)
			{
				// Bot（体力・動き・体力バー）。全体設定と同じ形のページ（保存・リセット・ソースへの書き込みは、この表の分だけ）
				WeaponTuningPanel::DrawGlobal(EnemyBotTuning::GetDesc());
			}
			else if (m_PanelShowsEffects)
			{
				// 射撃の演出（マズルフラッシュ・弾道）。各武器と、全体設定の表から、演出の見出しだけを集めて出す。持っている武器は、替わらない
				std::vector<WeaponTuningDesc*> effectDescs;
				effectDescs.push_back(&GlobalTuning::GetDesc());
				for (const auto& weapon : m_Weapons)
				{
					effectDescs.push_back(weapon->GetTuningDesc());
				}
				WeaponTuningPanel::DrawEffects(effectDescs);
			}
			else if (m_PanelShowsGlobal)
			{
				// 全体設定（移動・プレイヤー）。武器に属さない値
				WeaponTuningPanel::DrawGlobal(GlobalTuning::GetDesc());
			}
			else
			{
				// 武器の調整パネル（グリップ・スコープ・スライド・マズルなど）。値の表は、武器が持つ
				WeaponTuningDesc* tuningDesc = m_Weapon->GetTuningDesc();
				if (tuningDesc != nullptr)
				{
					WeaponTuningPanel::DrawOffsets(*tuningDesc);
				}
				ImGui::Separator();
				// 反動プロファイルの調整＋2Dパターン図（今スプレーの何発目かを渡してハイライトさせる）
				if (tuningDesc != nullptr)
				{
					WeaponTuningPanel::DrawRecoil(*tuningDesc, m_RecoilShotIndex);
				}
				ImGui::Separator();
				// 位置合わせ（ボタンと、数値の表示）は、折りたためる見出しの中へ（起動時は閉じている）
				if (ImGui::CollapsingHeader("ADSの位置合わせ"))
				{
					ImGui::Text("ADS中: %s", m_IsAiming ? "はい（ADS）" : "いいえ（腰撃ち）");
					// 押すと次の描画で1回だけ、覗き穴が画面中央に来る左右・上下を計算して
					// 武器の ADS Arm Offset へ書き込む（前後はそのまま）。銃の向き（Arm Rot / ADS Gun Rot）は変えない。
					// 以降は Pistol パネルで微調整
					if (ImGui::Button("照準を画面中央に合わせる"))
					{
						m_RequestAdsAlign = true;
					}
					// 押すと次の描画で1回だけ、スコープの筒が視線と平行になるよう ADS Gun Rot を自動で合わせてから、位置も合わせる。
					// ※ スコープの取り付け（Scope Rot）が銃身とずれていると、そのずれが銃の傾きになって出る。
					//   その時は、このボタンは使わずに、Arm Rot / ADS Gun Rot で銃を真っ直ぐにして、Scope Axis Tilt が 0 になるよう Scope Rot を直す
					ImGui::SameLine();
					if (ImGui::Button("筒の向きも合わせる（傾きを自動補正）"))
					{
						m_RequestAdsAlign = true;
						m_RequestAdsAlignTilt = true;
					}
					ImGui::Checkbox("ADS中は腕を隠す", &m_HideArmInAds);
					ImGui::Text("照準点の、目からのずれ: (%.3f, %.3f, %.3f)",
						m_DebugReticleDeltaFromEye.x, m_DebugReticleDeltaFromEye.y, m_DebugReticleDeltaFromEye.z);
					ImGui::Text("今のADS腕の位置: (%.3f, %.3f, %.3f)",
						m_DebugAutoAdsOffset.x, m_DebugAutoAdsOffset.y, m_DebugAutoAdsOffset.z);
					if (m_DebugScopeTiltValid)
					{
						// スコープの筒の向きが、視線からどれだけ傾いているか（0 が平行）。
						// 銃を真っ直ぐに構えた状態で 0 に近づくよう、Scope Rot で調整する（Align axis で自動調整もできる）
						ImGui::Text("スコープの筒の傾き（右／上・度）: (%.2f, %.2f)", m_DebugScopeTiltDeg.x, m_DebugScopeTiltDeg.y);
					}

					ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.2f, 1.0f),
						"黄色のマーカー＝「照準点の位置」（位置合わせの目標）");
					ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.35f, 1.0f),
						"赤い十字線＝画面の中央＝弾が飛んでいく所");
				}

				// ---- E-6：銃・スコープのオフセットをビューポートギズモで調整する ----
				// ※ ゲーム中のキーとは衝突させたくないので、操作は全部このパネルに集約する。
				//   実際のハンドル描画は ImGui::End() の後（画面全体の描画リスト）で行う。
				ImGui::Separator();
				// ※ 見出しを閉じても、ギズモの ON/OFF の状態は、そのまま（ハンドルは、画面に出続ける）
				if (ImGui::CollapsingHeader("ギズモ"))
				{
					ImGui::Checkbox("ギズモで位置を編集", &m_ShowOffsetGizmo);
					if (m_ShowOffsetGizmo)
					{
						ImGui::TextDisabled("（ALTを押している間、カーソルが出て、ハンドルをドラッグできる）");
						// 編集対象：Gun = GunOffsetPos/Rot / Scope = ScopeOffsetPos/Rot / Arm = Hipfire(or ADS Arm) Offset + Arm Rot(ADS中は ADS Arm Rot)
						//           Reticle = 覗き穴のローカル位置（黄色マーカー。Align の基準点）。Move のみ
						//           Muzzle = 銃口のローカル位置（実弾トレーサーの基準点）。Move のみ
						//           MuzzleFlash = マズルフラッシュ画像専用の位置（Muzzleとは別）。Move のみ
						ImGui::RadioButton("銃##GizmoTarget", &m_GizmoTarget, 0);
						ImGui::SameLine();
						ImGui::RadioButton("スコープ##GizmoTarget", &m_GizmoTarget, 1);
						ImGui::SameLine();
						ImGui::RadioButton("腕##GizmoTarget", &m_GizmoTarget, 2);
						ImGui::SameLine();
						ImGui::RadioButton("照準点##GizmoTarget", &m_GizmoTarget, 3);
						ImGui::SameLine();
						ImGui::RadioButton("銃口##GizmoTarget", &m_GizmoTarget, 4);
						ImGui::SameLine();
						ImGui::RadioButton("マズルフラッシュ##GizmoTarget", &m_GizmoTarget, 5);
						// ハンドルの種類：Move = 平行移動 / Rotate = 回転 / Scale = 拡大縮小
						ImGui::RadioButton("移動##GizmoOp", &m_GizmoOp, 0);
						ImGui::SameLine();
						ImGui::RadioButton("回転##GizmoOp", &m_GizmoOp, 1);
						ImGui::SameLine();
						ImGui::RadioButton("拡大縮小##GizmoOp", &m_GizmoOp, 2);
						if (m_GizmoOp == 2 && (m_GizmoTarget == 2 || m_GizmoTarget == 3 || m_GizmoTarget == 4 || m_GizmoTarget == 5))
						{
							// Scale を書き戻せるのは Gun / Scope（Arm・Reticle・Muzzle・MuzzleFlash は縮尺を持たない）
							ImGui::TextColored(ImVec4(1.0f, 0.7f, 0.3f, 1.0f), "拡大縮小は、銃とスコープだけ");
						}
						if (m_GizmoTarget == 3 && m_GizmoOp != 0)
						{
							// Reticle は点なので Move だけ
							ImGui::TextColored(ImVec4(1.0f, 0.7f, 0.3f, 1.0f), "照準点は、移動のみ。そのあと「照準を画面中央に合わせる」を押す");
						}
						if (m_GizmoTarget == 4 && m_GizmoOp != 0)
						{
							// Muzzleも点なので Move だけ
							ImGui::TextColored(ImVec4(1.0f, 0.7f, 0.3f, 1.0f), "銃口は、移動のみ");
						}
						if (m_GizmoTarget == 5 && m_GizmoOp != 0)
						{
							// MuzzleFlashも点なので Move だけ
							ImGui::TextColored(ImVec4(1.0f, 0.7f, 0.3f, 1.0f), "マズルフラッシュは、移動のみ");
						}
						ImGui::TextDisabled("値は、上の行に書き込まれる。行を右クリックして、保存する");
					}
				}
			}

			ImGui::End();

			// ---- 画面オーバーレイ（ADS中、またはギズモで Reticle を編集中）----
			// ※ 黄色マーカー（Scope Reticle Local が指す点。Align の調整目安）は調整用のデバッグ表示なので
			//   ここに残している。実際にゲーム中に見える赤いホロレティクルはHUD::Draw()に一本化したので、
			//   ここでは描かない（以前はここでも描いていて、HUD側のクロスヘアと画面中央で二重に重なっていた）。
			//   Reticle編集時は、周回カメラで腰撃ちのままスコープを見ながら黄色マーカーを置けるように
			//   ADS でなくても描く。
			if (m_IsAiming || (m_ShowOffsetGizmo && m_GizmoTarget == 3))
			{
				ImDrawList* fg = ImGui::GetForegroundDrawList();
				const float screenW = static_cast<float>(Application::GetWidth());
				const float screenH = static_cast<float>(Application::GetHeight());

				// 黄色マーカー：Scope Reticle Local が指す点（Align の調整目安、デバッグ用）
				Matrix4x4 viewProj = m_Camera.GetViewMatrix() * m_Camera.GetProjMatrix();
				Vector4 clip = Vector4::Transform(
					Vector4(m_DebugReticleWorldPos.x, m_DebugReticleWorldPos.y, m_DebugReticleWorldPos.z, 1.0f),
					viewProj);

				if (clip.w > 0.0001f)	// カメラの前方にある時だけ描く
				{
					float ndcX = clip.x / clip.w;
					float ndcY = clip.y / clip.w;
					float sx = (ndcX * 0.5f + 0.5f) * screenW;
					float sy = (1.0f - (ndcY * 0.5f + 0.5f)) * screenH;

					const ImU32 yellow = IM_COL32(255, 215, 40, 200);
					fg->AddCircle(ImVec2(sx, sy), 7.0f, yellow, 12, 1.5f);
					fg->AddLine(ImVec2(sx - 10.0f, sy), ImVec2(sx + 10.0f, sy), yellow, 1.0f);
					fg->AddLine(ImVec2(sx, sy - 10.0f), ImVec2(sx, sy + 10.0f), yellow, 1.0f);
				}
			}

			// ---- E-6：銃・スコープ・腕のオフセット調整ギズモ（ウィンドウ外＝画面全体に描く）----
			// ※ パネルで「Edit offset with gizmo」がON、かつ ALT長押しでカーソル表示中の時だけ動かせる。
			//   対象の「ローカルオフセット行列」をワールドに直してギズモに渡し、動かした分を
			//   オフセット値（Pos / P・Y・R）へ書き戻す。値はパネルの各行と共有なので、数値が
			//   リアルタイムで動き、保存は今まで通り各行の右クリック → Save to file（または Save all）で行う。
			if (m_ShowOffsetGizmo && Application::IsDebugCursorVisible())
			{
				const int target = m_GizmoTarget;	// 0 = Gun / 1 = Scope / 2 = Arm / 3 = Reticle / 4 = Muzzle

				// --- 対象ごとに「現在のローカルオフセット(回転×移動)」と「親行列」を用意する ---
				//   Gun / Scope : ローカル = CreateFromYawPitchRoll(Rot) * CreateTranslation(Pos)
				//   Arm         : ローカル = 腕の向き補正(回転のみ)。位置は視点空間成分なので Move だけ別扱い
				//   Reticle     : ローカル = 覗き穴の点(移動のみ)。親はスコープのワールド行列(メッシュ縮尺なし)
				Vector3 curPos;	// Gun/Scope/Reticle のローカル移動（Arm では未使用）
				Vector3 curRot;	// ラジアン (x=Pitch, y=Yaw, z=Roll)
				Matrix4x4 parentMtx;
				if (target == 1)
				{
					curPos    = m_Weapon->GetScopeOffsetPos();
					curRot    = m_Weapon->GetScopeOffsetRot();
					parentMtx = m_ScopeGizmoParent;
				}
				else if (target == 2)
				{
					curPos    = Vector3(0.0f, 0.0f, 0.0f);	// 腕の向き補正には移動成分が無い
					// ADS中は、ADS専用の Arm Rot を、腰撃ち中は、腰撃ちの Arm Rot を、ギズモで編集する
					curRot    = m_IsAiming ? m_Weapon->GetAdsArmRotationOffset() : m_Weapon->GetArmRotationOffset();
					parentMtx = m_ArmGizmoParent;
				}
				else if (target == 3)
				{
					// 覗き穴のローカル位置。回転は持たない点なので Move のみ。
					// 親＝スコープのワールド行列（メッシュ縮尺は掛けない ＝ MeasureReticleDelta と揃える）
					curPos = m_Weapon->GetScopeReticleLocalOffset();
					curRot = Vector3(0.0f, 0.0f, 0.0f);
					Vector3 sOffPos = m_Weapon->GetScopeOffsetPos();
					Vector3 sOffRot = m_Weapon->GetScopeOffsetRot();
					Matrix4x4 scopeLocalOffsetMtx =
						Matrix4x4::CreateFromYawPitchRoll(sOffRot.y, sOffRot.x, sOffRot.z) *
						Matrix4x4::CreateTranslation(sOffPos);
					parentMtx = scopeLocalOffsetMtx * m_ScopeGizmoParent;
				}
				else if (target == 4)
				{
					// 銃口のローカル位置。回転は持たない点なのでMoveのみ。
					// 親＝m_MuzzleGizmoParent（gunWorldMtxから反動だけ除いたもの）
					curPos    = m_Weapon->GetMuzzleLocalOffset();
					curRot    = Vector3(0.0f, 0.0f, 0.0f);
					parentMtx = m_MuzzleGizmoParent;
				}
				else if (target == 5)
				{
					// マズルフラッシュ画像専用の位置。Muzzleと同じ親（m_MuzzleGizmoParent）を使うが、
					// オフセット値はMuzzleLocalOffsetとは別（GetMuzzleFlashLocalOffset）
					// ADS中は、ADS用の位置を、腰撃ち中は、腰撃ち用の位置を、ギズモで編集する
					curPos    = m_IsAiming ? m_Weapon->GetMuzzleFlashLocalOffsetAds() : m_Weapon->GetMuzzleFlashLocalOffset();
					curRot    = Vector3(0.0f, 0.0f, 0.0f);
					parentMtx = m_MuzzleGizmoParent;
				}
				else
				{
					curPos    = m_Weapon->GetGunOffsetPos();
					curRot    = m_Weapon->GetGunOffsetRot();
					parentMtx = m_GunGizmoParent;
				}

				ImGuizmo::OPERATION op =
					(m_GizmoOp == 2) ? ImGuizmo::SCALE :
					(m_GizmoOp == 1) ? ImGuizmo::ROTATE : ImGuizmo::TRANSLATE;

				Matrix4x4 localOffsetMtx =
					Matrix4x4::CreateFromYawPitchRoll(curRot.y, curRot.x, curRot.z) *
					Matrix4x4::CreateTranslation(curPos);

				// ギズモに渡すワールド行列。
				// ※ Gun / Scope は Scale ハンドルを効かせるため、メッシュ縮尺(X/Y/Z)を先頭に畳み込む。
				//   Scale は左端に掛かるので平行移動成分(4行目)は動かさず、回転行は正規化して分解するので
				//   Move / Rotate の書き戻しには影響しない。Arm はメッシュ縮尺を持たないので畳み込まない。
				Matrix4x4 gizmoMtx;
				if (target == 0)
				{
					gizmoMtx = Matrix4x4::CreateScale(m_Weapon->GetGunScale()) * localOffsetMtx * parentMtx;
				}
				else if (target == 1)
				{
					gizmoMtx = Matrix4x4::CreateScale(m_Weapon->GetScopeScale()) * localOffsetMtx * parentMtx;
				}
				else if (target == 2 && op == ImGuizmo::TRANSLATE)
				{
					// ---- ArmのMoveだけ特別扱い：parentMtxを使わず、カメラのforward/right/upから直接組み立てる ----
					// ※ 書き戻し側（下のIsUsing()内）は、動かした結果をカメラのforward/right/upへの
					//   射影で解釈している。以前はここで gizmoMtx = parentMtx としていたが、
					//   parentMtx（＝銃の見た目の位置。ADS中は反動やスウェイでフレームごとに
					//   微妙に動く）と、書き戻し側の基準（カメラの生のforward/right/up）が
					//   別物だったため、parentMtx側のわずかな揺れがそのまま「触っていないのに
					//   値が動く」ドリフトとして出てしまっていた。
					//   組み立て側も書き戻し側と同じ基準（カメラのforward/right/up）で作れば、
					//   両者が完全に対応するので揺れが打ち消し合い、ドリフトしなくなる。
					Vector3 eyePos = m_Camera.GetEyePosition();
					Vector3 fwd = m_Camera.GetForward();
					Vector3 rgt = m_Camera.GetRight();
					Vector3 upv = fwd.Cross(rgt);
					upv.Normalize();

					// 今の腰撃ち／ADSオフセットの位置にハンドルを出す
					Vector3 stance = m_IsAiming ? m_Weapon->GetAdsArmOffset() : m_Weapon->GetHipfireOffset();
					Vector3 worldPos = eyePos + fwd * stance.x + rgt * stance.y + upv * stance.z;

					gizmoMtx = Matrix4x4::Identity;
					gizmoMtx._11 = rgt.x; gizmoMtx._12 = rgt.y; gizmoMtx._13 = rgt.z;
					gizmoMtx._21 = upv.x; gizmoMtx._22 = upv.y; gizmoMtx._23 = upv.z;
					gizmoMtx._31 = fwd.x; gizmoMtx._32 = fwd.y; gizmoMtx._33 = fwd.z;
					gizmoMtx._41 = worldPos.x; gizmoMtx._42 = worldPos.y; gizmoMtx._43 = worldPos.z;
				}
				else
				{
					gizmoMtx = localOffsetMtx * parentMtx;
				}

				// 描画に使っている view / proj（周回カメラ使用中は override 後の行列が返る）
				Matrix4x4 view = m_Camera.GetViewMatrix();
				Matrix4x4 proj = m_Camera.GetProjMatrix();

				ImGuizmo::SetOrthographic(false);
				ImGuizmo::SetDrawlist(ImGui::GetForegroundDrawList());
				ImGuizmo::SetRect(0.0f, 0.0f,
					static_cast<float>(Application::GetWidth()),
					static_cast<float>(Application::GetHeight()));

				// MODE::LOCAL：ハンドルを対象自身の軸向きで出す（その場で傾ける感覚になる）
				ImGuizmo::Manipulate(
					reinterpret_cast<const float*>(&view),
					reinterpret_cast<const float*>(&proj),
					op, ImGuizmo::LOCAL,
					reinterpret_cast<float*>(&gizmoMtx));

				// 回転行列(3x3) → P/Y/R 分解（CreateFromYawPitchRoll と整合）。往復チェック付き。
				//   CreateFromYawPitchRoll(yaw,pitch,roll) = XMMatrixRotationRollPitchYaw(pitch,yaw,roll)
				//                                          = Rz(roll)*Rx(pitch)*Ry(yaw)   （行ベクトル規約）
				//   展開すると： m32 = -sin(pitch)
				//              m31 =  cos(pitch)*sin(yaw) , m33 = cos(pitch)*cos(yaw)
				//              m12 =  sin(roll)*cos(pitch), m22 = cos(roll)*cos(pitch)
				//   分解に失敗した（式が合わない／回転になっていない／ジンバルロック付近）時は fallback を返す。
				auto decomposeYPR = [](const Matrix4x4& m, const Vector3& fallback) -> Vector3
				{
					Vector3 rowX(m._11, m._12, m._13);
					Vector3 rowY(m._21, m._22, m._23);
					Vector3 rowZ(m._31, m._32, m._33);
					rowX.Normalize();
					rowY.Normalize();
					rowZ.Normalize();

					auto clamp1 = [](float v) -> float
					{
						if (v < -1.0f) { return -1.0f; }
						if (v >  1.0f) { return  1.0f; }
						return v;
					};

					Vector3 result = fallback;
					float pitch = asinf(clamp1(-rowZ.y));	// rowZ.y = m32
					float cosPitch = cosf(pitch);
					if (fabsf(cosPitch) > 1.0e-4f)
					{
						float yaw  = atan2f(rowZ.x, rowZ.z);	// m31, m33
						float roll = atan2f(rowX.y, rowY.y);	// m12, m22
						result = Vector3(pitch, yaw, roll);
					}

					// 往復チェック：組み直して正規化後の元とズレていたら分解失敗とみなす（約0.5°まで許容）
					Matrix4x4 rebuilt = Matrix4x4::CreateFromYawPitchRoll(result.y, result.x, result.z);
					float err =
						fabsf(rebuilt._11 - rowX.x) + fabsf(rebuilt._12 - rowX.y) + fabsf(rebuilt._13 - rowX.z) +
						fabsf(rebuilt._21 - rowY.x) + fabsf(rebuilt._22 - rowY.y) + fabsf(rebuilt._23 - rowY.z) +
						fabsf(rebuilt._31 - rowZ.x) + fabsf(rebuilt._32 - rowZ.y) + fabsf(rebuilt._33 - rowZ.z);
					return (err < 0.02f) ? result : fallback;
				};

				// ドラッグ中だけ、いま握っているハンドルに対応する値を書き戻す
				if (ImGuizmo::IsUsing())
				{
					if (op == ImGuizmo::SCALE)
					{
						// ---- Scale ハンドル：Gun / Scope のメッシュ縮尺(X/Y/Z)へ書き戻す ----
						// ※ Arm は縮尺を持たないので対象外（パネルに注意書きを出している）。
						//   gizmoMtx には縮尺を畳み込んであるので、親を割り戻した後の各行の長さがそのまま
						//   新しい縮尺になる（親の回転は正規直交なので長さは保存される）。
						if (target == 0 || target == 1)
						{
							Matrix4x4 newLocal = gizmoMtx * parentMtx.Invert();
							Vector3 sx(newLocal._11, newLocal._12, newLocal._13);
							Vector3 sy(newLocal._21, newLocal._22, newLocal._23);
							Vector3 sz(newLocal._31, newLocal._32, newLocal._33);
							Vector3 newScale(sx.Length(), sy.Length(), sz.Length());
							if (target == 0) { m_Weapon->SetGunScale(newScale); }
							else             { m_Weapon->SetScopeScale(newScale); }
						}
					}
					else if (target == 3)
					{
						// ---- Reticle：Move のみ。ワールド行列 → スコープローカルの点へ割り戻す ----
						if (op == ImGuizmo::TRANSLATE)
						{
							Matrix4x4 newLocal = gizmoMtx * parentMtx.Invert();
							m_Weapon->SetScopeReticleLocalOffset(Vector3(newLocal._41, newLocal._42, newLocal._43));
						}
					}
					else if (target == 4)
					{
						// ---- Muzzle：Move のみ。ワールド行列 → 銃口ローカルの点へ割り戻す ----
						if (op == ImGuizmo::TRANSLATE)
						{
							Matrix4x4 newLocal = gizmoMtx * parentMtx.Invert();
							m_Weapon->SetMuzzleLocalOffset(Vector3(newLocal._41, newLocal._42, newLocal._43));
						}
					}
					else if (target == 5)
					{
						// ---- MuzzleFlash：Move のみ。ワールド行列 → 銃口ローカルの点へ割り戻す ----
						if (op == ImGuizmo::TRANSLATE)
						{
							Matrix4x4 newLocal = gizmoMtx * parentMtx.Invert();
							const Vector3 newFlashPos(newLocal._41, newLocal._42, newLocal._43);
							if (m_IsAiming) { m_Weapon->SetMuzzleFlashLocalOffsetAds(newFlashPos); }
							else            { m_Weapon->SetMuzzleFlashLocalOffset(newFlashPos); }
						}
					}
					else if (target == 2)
					{
						// ---- 腕：Move は視点空間へ分解して Hipfire/ADS Arm へ、Rotate は Arm Rot へ ----
						if (op == ImGuizmo::TRANSLATE)
						{
							Vector3 worldPos(gizmoMtx._41, gizmoMtx._42, gizmoMtx._43);
							Vector3 d = worldPos - m_Camera.GetEyePosition();

							// Draw() と同じ軸の取り方（up = forward × right）
							Vector3 fwd = m_Camera.GetForward();
							Vector3 rgt = m_Camera.GetRight();
							Vector3 upv = fwd.Cross(rgt);
							upv.Normalize();

							// ※ ビューモデル反動は vmRecoilMtx として別行列で掛かる（stanceOffset には
							//   混ざらない）ので、ここで反動ぶんを引く必要はない。
							Vector3 newStance(d.Dot(fwd), d.Dot(rgt), d.Dot(upv));

							// 腰撃ち中は Hipfire、ADS中は ADS Arm
							if (m_IsAiming) { m_Weapon->SetAdsArmOffset(newStance); }
							else            { m_Weapon->SetHipfireOffset(newStance); }
						}
						else
						{
							Matrix4x4 newLocal = gizmoMtx * parentMtx.Invert();
							// 腰撃ち中は Arm Rot、ADS中は ADS Arm Rot へ書き込む（位置の Move と同じ分け方）
							const Vector3 newRot = decomposeYPR(newLocal, curRot);
							if (m_IsAiming) { m_Weapon->SetAdsArmRotationOffset(newRot); }
							else            { m_Weapon->SetArmRotationOffset(newRot); }
						}
					}
					else
					{
						// ---- 銃・スコープ：ワールド行列 → ローカルオフセットへ割り戻す ----
						Matrix4x4 newLocal = gizmoMtx * parentMtx.Invert();

						if (op == ImGuizmo::TRANSLATE)
						{
							Vector3 newPos(newLocal._41, newLocal._42, newLocal._43);
							if (target == 1) { m_Weapon->SetScopeOffsetPos(newPos); }
							else             { m_Weapon->SetGunOffsetPos(newPos); }
						}
						else
						{
							Vector3 newRot = decomposeYPR(newLocal, curRot);
							if (target == 1) { m_Weapon->SetScopeOffsetRot(newRot); }
							else             { m_Weapon->SetGunOffsetRot(newRot); }
						}
					}
				}
			}
		});
#endif

	// ※ 腕モデルは、武器ごとに持つ（IWeapon::GetArms）。初期化は、上の m_Weapon->LoadModel() の中で行う


	// ゲーム開始時も、取り出しの動きから始める
	StartDraw();
}

void Player::AddWeapon(std::unique_ptr<IWeapon> weapon)
{
	assert(weapon != nullptr);

	// 最初に足した武器が、装備中になる
	if (m_Weapon == nullptr)
	{
		m_Weapon = weapon.get();
		m_WeaponIndex = 0;
	}
	m_Weapons.push_back(std::move(weapon));
	m_UnequippedTimes.push_back(0.0f);
}

void Player::OnEnemyKilled()
{
	// 残り時間を、最初の長さに戻す（すでにボーナス中でも、重ねずに、延ばすだけ）
	m_KillBonusTimer = GlobalTuning::Get().killBonusDuration;
}

void Player::UpdateAutoReload(uint64_t delta, float deltaSeconds)
{
	const float delay = GlobalTuning::Get().autoReloadDelay;

	for (int i = 0; i < static_cast<int>(m_Weapons.size()); ++i)
	{
		// 手に持っている武器は、対象外
		if (i == m_WeaponIndex)
		{
			continue;
		}

		IWeapon& weapon = *m_Weapons[i];

		// 自動リロードの最中：武器の Update で進める（満タンになれば、完了）
		if (weapon.IsReloading())
		{
			weapon.Update(delta);
			continue;
		}

		// 満タンなら、数えない
		if (weapon.GetCurrentAmmo() >= weapon.GetMagazineCapacity())
		{
			m_UnequippedTimes[i] = 0.0f;
			continue;
		}

		// 弾が減っている：手放してからの時間を進め、決めた時間がたったら、リロードを始める
		m_UnequippedTimes[i] += deltaSeconds;
		if (m_UnequippedTimes[i] >= delay)
		{
			weapon.Reload();
			m_UnequippedTimes[i] = 0.0f;
		}
	}
}

void Player::StartDraw()
{
	m_DrawTotalTime = m_Weapon->GetDrawDuration();
	m_DrawTimer = m_DrawTotalTime;
}

void Player::EquipWeapon(int index)
{
	// 範囲外か、今と同じ武器か、持ち替えを固定している間は、何もしない
	if (m_WeaponLocked || index < 0 || index >= static_cast<int>(m_Weapons.size()) || index == m_WeaponIndex)
	{
		return;
	}
	SwitchWeapon(index);
}

void Player::Teleport(const Vector3& position, float yaw, float pitch)
{
	SetPosition(position);
	m_Camera.SetLook(yaw, pitch);
	m_MoveController.ResetVerticalVelocity();
	m_IsAiming = false;
	m_AdsQueued = false;
	m_SuppressFireOnce = true;
}

void Player::LockToWeapon(int index)
{
	if (index < 0 || index >= static_cast<int>(m_Weapons.size()))
	{
		return;
	}
	if (!m_WeaponLocked)
	{
		m_WeaponIndexBeforeLock = m_WeaponIndex;
	}
	SwitchWeapon(index);	// 同じ銃を持っていても、取り出しから始める
	m_Weapon->RefillAmmo();
	m_WeaponLocked = true;
}

void Player::UnlockWeapon()
{
	if (!m_WeaponLocked)
	{
		return;
	}
	m_WeaponLocked = false;
	EquipWeapon(m_WeaponIndexBeforeLock);
}

void Player::SwitchWeapon(int index)
{
	// ---- 今の武器の後始末：リロード・連射間隔などを止め、腕を静止ポーズへ戻す（弾数はそのまま）----
	m_Weapon->CancelActions();
	m_Weapon->GetArms().ResetAnimation();

	// ---- 自動リロード：手放した武器は、ここから時間を数え始める。持つ武器は、自動リロードの途中なら中断する（弾数は、リロード前のまま）----
	m_UnequippedTimes[m_WeaponIndex] = 0.0f;
	m_Weapons[index]->CancelActions();
	m_UnequippedTimes[index] = 0.0f;

	// ---- 装備を付け替える ----
	m_WeaponIndex = index;
	m_Weapon = m_Weapons[index].get();

	// ---- 前の武器の状態を、持ち越さないようにリセットする ----
	m_IsAiming = false;
	m_AdsQueued = false;
	m_WasReloading = false;
	m_RequestAdsAlign = false;
	m_RequestAdsAlignTilt = false;

	// 銃の見た目の反動（バネ）
	m_VmRecoilPos = Vector3(0.0f, 0.0f, 0.0f);
	m_VmRecoilVel = Vector3(0.0f, 0.0f, 0.0f);
	m_VmRecoilPitch = 0.0f;
	m_VmRecoilPitchVel = 0.0f;

	// 視点の反動（パターンの番号・タイマー・蓄積）。視点の向きそのものは動かさない
	m_RecoilShotIndex = 0;
	m_RecoilStepBackTimer = 0.0f;
	m_CameraRecoilRecoveryTimer = 0.0f;
	m_Camera.ClearRecoil();

	// 拡散は、新しい武器の基礎の値にそろえる
	m_CcurrentDiffusion = m_Weapon->GetRecoilProfile().diffusionBase;
	m_DiffusionRecoveryTimer = 0.0f;

	// 腕の動きと、取り出しの動きを、新しい武器で始める
	m_Weapon->GetArms().ResetAnimation();
	StartDraw();
}

Vector2 Player::UpdateBreath(float deltaSeconds, bool conditionsMet)
{
	const WeaponBobProfile& bob = m_Weapon->GetBobProfile();

	// 条件が外れたら、すぐ止めて、カウントも0に戻す（再び満たされたら、0から数え直す）
	if (!conditionsMet)
	{
		m_BreathTimer = 0.0f;
		m_BreathSwayTime = -1.0f;
		return Vector2(0.0f, 0.0f);
	}

	// 揺れていない間は、カウントを進める。間隔に達したら、向きをランダムに決めて、揺れを始める
	if (m_BreathSwayTime < 0.0f)
	{
		m_BreathTimer += deltaSeconds;
		if (m_BreathTimer >= bob.breathInterval)
		{
			m_BreathTimer -= bob.breathInterval;
			m_BreathSwayTime = 0.0f;

			// 上下・左右の平面の中で、毎回ランダムな向きにする
			const float angle = (static_cast<float>(rand() % 10000) / 10000.0f) * (PI * 2.0f);
			m_BreathDir = Vector2(cosf(angle), sinf(angle));
		}
		return Vector2(0.0f, 0.0f);
	}

	// 揺れている間：0 → 最大 → 0 と動く（行って戻る）。終わったら、揺れていない状態に戻る
	m_BreathSwayTime += deltaSeconds;
	if (m_BreathSwayTime >= bob.breathDuration)
	{
		m_BreathSwayTime = -1.0f;
		return Vector2(0.0f, 0.0f);
	}

	const float t = m_BreathSwayTime / bob.breathDuration;	// 0〜1
	const float angle = bob.breathAngle * (PI / 180.0f);		// 度 → ラジアン
	const float amount = sinf(PI * t) * angle;
	return m_BreathDir * amount;	// x=横(yaw)、y=縦(pitch)
}

float Player::GetCurrentEyeHeight() const
{
	// 立っている高さと、しゃがみ切った高さの間を、しゃがみの度合い（0〜1）で動く
	return GlobalTuning::Get().eyeHeightStand + (GlobalTuning::Get().eyeHeightCrouch - GlobalTuning::Get().eyeHeightStand) * m_MoveController.GetCrouchAmount();
}

float Player::GetEffectiveDiffusion() const
{
	// 撃ち続けて溜まった拡散（上限で丸め済み）は、腰撃ちだけで使う。ADS中は、使わない（地上のADSは、拡散なし）
	const float accumulated = m_IsAiming ? 0.0f : m_CcurrentDiffusion;

	// 空中にいる間は、丸めたあとに、武器ごとの量を足す（腰撃ちでも、ADSでも）。内部の拡散には溜めない
	// ※ 跳ぶ・着地する瞬間に、急に変わらないよう、空中の度合い（0〜1）を、smoothstep でなめらかにした値を掛ける（十字線がカクつかない）
	const float airEased = m_AirAmount * m_AirAmount * (3.0f - 2.0f * m_AirAmount);
	const float airAdd = m_Weapon->GetRecoilProfile().diffusionAir * airEased;

	// 1.0（立っている）と、crouchSpreadMultiplier（しゃがみ切った）の間を、しゃがみの度合いで動く倍率を、掛ける
	const float multiplier = 1.0f + (GlobalTuning::Get().crouchSpreadMultiplier - 1.0f) * m_MoveController.GetCrouchAmount();
	return (accumulated + airAdd) * multiplier;
}

Vector3 Player::UpdateHeadBob(float deltaSeconds, float horizontalSpeed, bool grounded, bool fireHeld)
{
	const WeaponBobProfile& bob = m_Weapon->GetBobProfile();

	// 基準の速さに対する、今の速さの比率（走ると1より大きくなる）
	const float speedRatio = std::min(horizontalSpeed / GlobalTuning::Get().bobReferenceSpeed, GlobalTuning::Get().bobMaxSpeedRatio);

	// 揺れの強さの目標：地面にいて動いている時だけ。ただし、ADS中と、発射ボタンを押している間は、出さない
	float targetAmount = (grounded && !m_IsAiming && !fireHeld) ? speedRatio : 0.0f;

	// 目標へ、なめらかに近づける（急に揺れ始めたり、急に止まったりしないように）
	const float follow = std::min(1.0f, GlobalTuning::Get().bobFadeSpeed * deltaSeconds);
	m_BobAmount += (targetAmount - m_BobAmount) * follow;

	// 位相は、動いている間だけ進める。速いほど速く進む
	if (grounded && speedRatio > 0.05f)
	{
		m_BobPhase += PI * 2.0f * bob.frequency * speedRatio * deltaSeconds;
		if (m_BobPhase > PI * 2.0f)
		{
			m_BobPhase -= PI * 2.0f;
		}
	}

	// 上下は、左右の2倍の速さで揺らす（左右1往復の間に、左右の足で2回沈む）
	const float vertical = sinf(m_BobPhase * 2.0f) * m_BobAmount;
	const float horizontal = sinf(m_BobPhase) * m_BobAmount;

	// 銃の揺れ（Draw()で使う）
	m_GunBobOffset = Vector2(horizontal * bob.gunHorizontal, vertical * bob.gunVertical);

	// カメラの揺れ（目の位置に足す）
	return m_Camera.GetRight() * (horizontal * bob.cameraHorizontal) + Vector3(0.0f, vertical * bob.cameraVertical, 0.0f);
}

void Player::Update(uint64_t delta)
{
	float deltaSeconds = static_cast<float>(delta) / 1000000.0f;
	CInputManager& input = CInputManager::GetInstance();

	// ---- 撃破ボーナス：残り時間を減らし、リロードの速さの倍率を、全部の武器へ渡す ----
	// ※ 持っていない武器にも渡す（自動リロードにも効かせるため）。武器は、リロードを始める時に、この倍率を使う
	if (m_KillBonusTimer > 0.0f)
	{
		m_KillBonusTimer = (std::max)(0.0f, m_KillBonusTimer - deltaSeconds);
	}
	const bool killBonusActive = m_KillBonusTimer > 0.0f;
	{
		const float reloadScale = killBonusActive ? 1.0f + GlobalTuning::Get().killBonusReloadSpeedPercent / 100.0f : 1.0f;
		for (const std::unique_ptr<IWeapon>& weapon : m_Weapons)
		{
			weapon->SetReloadSpeedScale(reloadScale);
		}
	}

	// 調整パネルで選ばれた武器へ、ここで切り替える（描画の途中では替えない）
	if (m_PendingEquipIndex >= 0)
	{
		EquipWeapon(m_PendingEquipIndex);
		m_PendingEquipIndex = -1;
	}

	// 数字キーで、武器を切り替える（1 = 1丁目、2 = 2丁目。AddWeapon した順）
	// ※ 持っていない番号は、EquipWeapon が何もしない。今と同じ武器なら、取り出しをやり直さない
	if (input.IsKeyTriggered(DIK_1))
	{
		EquipWeapon(0);
	}
	if (input.IsKeyTriggered(DIK_2))
	{
		EquipWeapon(1);
	}

	// 取り出しの残り時間を進める（0 になったら、取り出し終わり）
	if (m_DrawTimer > 0.0f)
	{
		m_DrawTimer -= deltaSeconds;
		if (m_DrawTimer < 0.0f)
		{
			m_DrawTimer = 0.0f;
		}
	}
	// 取り出し中は、発射・リロード・ADS をしない
	const bool isDrawing = m_DrawTimer > 0.0f;

	// ALT長押しでカーソル表示中（＝ImGuiパネル操作中）は、視点操作・射撃入力を無視する。
	// ※移動(WASD)やリロード(R)はそのまま効く
	const bool uiMode = Application::IsDebugCursorVisible();

	// マウスルックを止める条件：UI操作中、または WeaponTestScene の検証カメラ使用中
	const bool lookFrozen = uiMode || m_InspectMode;

	// マウスルック（止めている間はクランプ・正規化だけ走らせるため0を渡す）
	// ADS中は、ズームで視野が狭まった分（視野角の比＝1÷ズーム倍率）だけ、感度を下げる。
	// ※ 下げないと、拡大した画面上では、通常時より、速く動いて見える（3倍ズームなら3倍）
	const float sensitivity = m_IsAiming ? (GlobalTuning::Get().MouseSensitivity() / m_Weapon->GetAdsZoomMultiplier()) : GlobalTuning::Get().MouseSensitivity();
	float deltaYaw   = lookFrozen ? 0.0f : static_cast<float>(input.GetMouseDeltaX()) * sensitivity;
	float deltaPitch = lookFrozen ? 0.0f : static_cast<float>(input.GetMouseDeltaY()) * -sensitivity;
	m_Camera.Update(deltaYaw, deltaPitch);
	m_Camera.UpdateRecoil(deltaSeconds, GlobalTuning::Get().cameraRecoilKickSeconds);	// 撃った反動を、少しずつ視点へ足す（マウスの入力の後）

	// 実際に動いた距離を測るため、移動前の位置を控えておく（壁での押し戻しなども含めた、結果の移動量で揺れの強さを決める）
	const Vector3 posBeforeMove = GetSRT().pos;

	// 持っている武器による、移動の速さの倍率。ADS中は、ADS用の低下（%）だけを使う（腰撃ちの値には、重ねない）
	// ※ 揺れ（ヘッドボブ）は、下で、実際に動いた速さから決めるので、遅くなれば、揺れも、小さく・ゆっくりになる
	const float speedReductionPercent = m_IsAiming ? m_Weapon->GetAdsMoveSpeedReductionPercent() : m_Weapon->GetMoveSpeedReductionPercent();
	// 撃破ボーナス中は、さらに、速くなる（掛け算）
	const float killBonusMoveMultiplier = killBonusActive ? 1.0f + GlobalTuning::Get().killBonusMoveSpeedPercent / 100.0f : 1.0f;
	const float weaponSpeedMultiplier = (1.0f - std::clamp(speedReductionPercent, 0.0f, 100.0f) / 100.0f) * killBonusMoveMultiplier;
	Vector3 moveDelta = m_MoveController.CalcMoveDelta(delta, m_Camera, weaponSpeedMultiplier);
	SetPosition(GetSRT().pos + moveDelta);

	// ---- 通り抜けられない物（台・的・敵）から、押し戻す ----
	// ※ 1つ押し戻すと、位置が変わるので、箱ごとに、カプセルを作り直して調べる
	auto pushOutFrom = [this](const GM31::GE::Collision::BoundingBoxAABB& box)
	{
		GM31::GE::Collision::BoundingCapsule playerCapsule =
			GM31::GE::Collision::SetBoundingCapsule(GetSRT(), GlobalTuning::Get().playerRadius, GlobalTuning::Get().playerHeight);
		Vector3 push = GM31::GE::Collision::ResolveCapsuleAABB(playerCapsule, box);
		SetPosition(GetSRT().pos + push);
	};

	// 動かない物：シーンが渡した、台などの箱
	for (const GM31::GE::Collision::BoundingBoxAABB& obstacle : m_Obstacles)
	{
		pushOutFrom(obstacle);
	}

	// 的と敵：増えたり、倒されて消えたり、動いたりするので、毎フレーム、今いる全員の箱を集め直す
	m_DynamicSolids.clear();
	TargetBoard::AppendSolidBoxes(m_DynamicSolids);
	EnemyBot::AppendSolidBoxes(m_DynamicSolids);
	for (const GM31::GE::Collision::BoundingBoxAABB& solid : m_DynamicSolids)
	{
		pushOutFrom(solid);
	}

	// ---- ステージの壁を貫通しないようにするための簡易クランプ ----
	// 本格的な当たり判定ではなく、範囲外に出そうになったら座標を丸めるだけの簡易処理
	{
		Vector3 clampedPos = GetSRT().pos;
		const float boundsLimitX = m_MovementBoundsHalfWidth - GlobalTuning::Get().playerRadius;
		const float boundsLimitZ = m_MovementBoundsHalfDepth - GlobalTuning::Get().playerRadius;

		if (clampedPos.x > boundsLimitX) { clampedPos.x = boundsLimitX; }
		if (clampedPos.x < -boundsLimitX) { clampedPos.x = -boundsLimitX; }
		if (clampedPos.z > boundsLimitZ) { clampedPos.z = boundsLimitZ; }
		if (clampedPos.z < -boundsLimitZ) { clampedPos.z = -boundsLimitZ; }

		SetPosition(clampedPos);
	}

	// プレイエリア（チャレンジ中）の外へ、体を出さない
	if (m_HasPlayArea)
	{
		const float radius = GlobalTuning::Get().playerRadius;
		Vector3 areaPos = GetSRT().pos;
		areaPos.x = std::clamp(areaPos.x, m_PlayAreaMinX + radius, m_PlayAreaMaxX - radius);
		areaPos.z = std::clamp(areaPos.z, m_PlayAreaMinZ + radius, m_PlayAreaMaxZ - radius);
		SetPosition(areaPos);
	}

	// 床とのめり込みを解消する
	// ...(既存のGROUND_Y判定はこのまま)

	bool grounded = false;
	Vector3 posAfterWall = GetSRT().pos;
	if (posAfterWall.y <= GlobalTuning::Get().groundY)
	{
		SetPosition(Vector3(posAfterWall.x, GlobalTuning::Get().groundY, posAfterWall.z));
		grounded = true;
	}
	m_MoveController.SetGrounded(grounded);

	// 空中の度合いを、目標（空中＝1、地上＝0）へ、一定の速さで近づける（空中の拡散を、なめらかに足す・戻すため）
	{
		const float airTarget = grounded ? 0.0f : 1.0f;
		const float airStep = deltaSeconds / GlobalTuning::Get().airDiffusionTransitionSeconds;
		if (m_AirAmount < airTarget)
		{
			m_AirAmount = (std::min)(airTarget, m_AirAmount + airStep);
		}
		else
		{
			m_AirAmount = (std::max)(airTarget, m_AirAmount - airStep);
		}
	}

	// 移動時の視点の揺れ（ヘッドボブ）と、ADS中の呼吸の揺れを、目の位置に足す
	// ※ 弾の発射位置（下のTryFireに渡すeyePosition）も、揺れを足した位置にする。レティクルの位置と、弾の出る位置がずれないようにするため
	Vector3 actualMove = GetSRT().pos - posBeforeMove;
	actualMove.y = 0.0f;
	const float horizontalSpeed = (deltaSeconds > 0.0f) ? (actualMove.Length() / deltaSeconds) : 0.0f;

	// 発射ボタンを押している間は、ヘッドボブを止める（離したら、すぐ戻る）
	const bool fireHeld = !uiMode && input.IsMousePressed(CInputManager::MOUSE_LEFT);
	Vector3 eyePosition = GetSRT().pos + Vector3(0.0f, GetCurrentEyeHeight(), 0.0f)
		+ UpdateHeadBob(deltaSeconds, horizontalSpeed, grounded, fireHeld);

	// 呼吸の揺れが出る条件：移動なし・マウス入力なし・反動なし（カメラの反動も、銃の反動も）。ADS中・腰撃ち中とも出る
	const bool mouseMoved = (deltaYaw != 0.0f || deltaPitch != 0.0f);
	const bool vmRecoilSettled =
		fabsf(m_VmRecoilPos.y) <= GlobalTuning::Get().breathRecoilPosLimit && fabsf(m_VmRecoilPos.z) <= GlobalTuning::Get().breathRecoilPosLimit &&
		fabsf(m_VmRecoilVel.y) <= GlobalTuning::Get().breathRecoilVelLimit && fabsf(m_VmRecoilVel.z) <= GlobalTuning::Get().breathRecoilVelLimit &&
		fabsf(m_VmRecoilPitch) <= GlobalTuning::Get().breathRecoilAngleLimit && fabsf(m_VmRecoilPitchVel) <= GlobalTuning::Get().breathRecoilVelLimit;
	const bool breathConditionsMet =
		horizontalSpeed <= GlobalTuning::Get().breathMoveSpeedLimit &&
		!mouseMoved &&
		!m_Camera.HasRecoil() &&
		vmRecoilSettled;

	// 呼吸の揺れは、視点の向きをずらす。腕と銃は、カメラに付いてくるので、銃だけのずれは足さない
	// ※ 弾の発射方向（下のfireDirection）も、ずれた向きから求まる（レティクルの指す先へ飛ぶ）
	const Vector2 breath = UpdateBreath(deltaSeconds, breathConditionsMet);
	m_Camera.SetSway(breath.y, breath.x);
	m_Camera.SetEyePosition(eyePosition);

	// ADS切り替え（UI操作中は無視）
	// ※ リロード中は覗けない（APEXと同じ）。リロード開始時に一度 m_IsAiming を false にしている。
	//   リロード中の右クリックは、ADSの「予約」を切り替える（1回目で予約、もう一度押すと解除）。
	//   予約は、リロードが終わった瞬間に実行する（下の、リロード終了の判定）
	// ※ 取り出し中の右クリックは、無視する（予約もしない）
	if (!uiMode && !isDrawing && input.IsMouseTriggered(CInputManager::MOUSE_RIGHT))
	{
		if (m_Weapon->IsReloading())
		{
			m_AdsQueued = !m_AdsQueued;
		}
		else
		{
			m_IsAiming = !m_IsAiming;
		}
	}

	m_Weapon->Update(delta);

	// 持っていない武器の自動リロード
	UpdateAutoReload(delta, deltaSeconds);

	// 射撃入力（UI操作中は無視。既存のm_SuppressFireOnceと同じく、falseに潰すことで発砲を止める）
	// ※ 取り出し中は、撃てない
	bool isPressed = !uiMode && !isDrawing && input.IsMousePressed(CInputManager::MOUSE_LEFT);
	bool isTriggered = !uiMode && !isDrawing && input.IsMouseTriggered(CInputManager::MOUSE_LEFT);
	if (m_SuppressFireOnce)
	{
		isPressed = false;
		isTriggered = false;
		m_SuppressFireOnce = false;
	}

	Vector3 fireDirection = m_Camera.GetForward();
	// しゃがんでいる間は、拡散が小さくなる（倍率を掛けた値を使う）。空中にいる間は、空中の分が足される
	// ※ ADS中は、溜まっている拡散を使わない（地上のADSは、拡散なし）。空中のADSだけは、空中の分で散る
	const float effectiveDiffusion = GetEffectiveDiffusion();
	if (effectiveDiffusion > 0.0f)
	{
		// 進行方向に垂直な平面(right, up)内で円盤状に点を選び、そちらへずらす（円錐状の拡散）
		// ※ 角度・半径をそれぞれ単純な一様乱数にすると中心付近に点が集まってしまうため、
		//   半径はsqrtを掛けて円の面積が均等になるよう補正する
		Vector3 right = m_Camera.GetRight();
		Vector3 up = fireDirection.Cross(right);
		up.Normalize();

		float angle = (static_cast<float>(rand() % 10000) / 10000.0f) * (PI * 2.0f);
		float radius = effectiveDiffusion * sqrtf(static_cast<float>(rand() % 10000) / 10000.0f);

		fireDirection += right * (radius * cosf(angle)) + up * (radius * sinf(angle));
		fireDirection.Normalize();
	}

	// ADS中は視点位置を始点にし、かつカメラを渡して毎フレーム追従させる（＝画面中心＝レティクルと常に一致）。
	// 腰撃ち中は今まで通り銃口の見た目の位置から、発射時の固定方向のまま出す
	Vector3 tracerOrigin = m_IsAiming ? eyePosition : m_MuzzleWorldPos;
	// ※ 空中のADSで、弾がずれる時は、光の筋が、画面の中心へ向かうと、弾と食い違う。その時は、カメラを追わせず、発射時の向きで描く
	const FPSCamera* tracerTrackedCamera = (m_IsAiming && effectiveDiffusion <= 0.0f) ? &m_Camera : nullptr;
	if (m_Weapon->TryFire(eyePosition, tracerOrigin, fireDirection, m_Spawner, isPressed, isTriggered, tracerTrackedCamera))
	{
		m_debugFireDirection = fireDirection;
		m_Hud.RecordShotFired();
		const WeaponRecoilProfile& recoilProfile = m_Weapon->GetRecoilProfile();

		// 腕の発砲アニメーション：ADS中は、武器が許す時だけ再生する（ARは、視点の反動だけで表現するため切る）
		if (!m_IsAiming || recoilProfile.fireAnimInAds)
		{
			m_Weapon->GetArms().PlayFire();
		}
		SoundManager::PlaySE(SoundManager::SEType::Gunshot);	// 発砲音

		// ---- ビューモデル（腕・銃・スコープ）側の反動：1発ぶんのインパルスを即加算する ----
		// ※ この後 Update 内の減衰バネで 0 へ戻る。連射で溜まりすぎないよう1発ぶんの
		//   vmRecoilStackMax 倍でクランプ。位置に直接足す＝即ジャンプ（一番パンチが出る）。
		//   腰撃ち／ADS で形が違うので、撃った瞬間のスタンスに応じたキック値を使う。
		{
			const float kUp    = m_IsAiming ? recoilProfile.vmKickUpAds    : recoilProfile.vmKickUpHip;
			const float kBack  = m_IsAiming ? recoilProfile.vmKickBackAds  : recoilProfile.vmKickBackHip;
			const float kPitch = m_IsAiming ? recoilProfile.vmKickPitchAds : recoilProfile.vmKickPitchHip;

			m_VmRecoilPos.y += kUp;
			m_VmRecoilPos.z += kBack;
			m_VmRecoilPitch += kPitch;

			const float upMax    = kUp    * GlobalTuning::Get().vmRecoilStackMax;
			const float backMax  = kBack  * GlobalTuning::Get().vmRecoilStackMax;
			const float pitchMax = kPitch * GlobalTuning::Get().vmRecoilStackMax;
			if (m_VmRecoilPos.y > upMax)    { m_VmRecoilPos.y = upMax; }
			if (m_VmRecoilPos.z > backMax)  { m_VmRecoilPos.z = backMax; }
			if (m_VmRecoilPitch > pitchMax) { m_VmRecoilPitch = pitchMax; }
		}

		// ---- カメラ側の反動（装備中の武器のスプレーパターンを1発ずつ辿る）----
		if (recoilProfile.patternCount > 0)
		{
			// indexがパターン長を超えたら、最後の点を使い続ける
			int patternIdx = (m_RecoilShotIndex < recoilProfile.patternCount)
				? m_RecoilShotIndex : recoilProfile.patternCount - 1;

			RecoilPatternPoint kick = recoilProfile.pattern[patternIdx];
			// パターン全体の倍率（腰撃ち・ADS共通）
			kick.pitch *= recoilProfile.cameraRecoilScale;
			kick.yaw   *= recoilProfile.cameraRecoilScale;
			if (m_IsAiming)
			{
				// ADS中だけ、カメラ反動の大きさをプロファイルの倍率ぶん変える
				// （pattern配列自体は腰撃ちと共通なので、ここで大きさだけ調整する）
				kick.pitch *= recoilProfile.cameraRecoilScaleAds;
				kick.yaw   *= recoilProfile.cameraRecoilScaleAds;
			}
			m_Camera.AddRecoil(kick.pitch, kick.yaw);
			m_RecoilShotIndex++;
		}

		// 撃つたびに、カメラ反動の回復タイマーをリセットする（ビューモデルはバネなのでタイマー不要）
		m_CameraRecoilRecoveryTimer = GlobalTuning::Get().cameraRecoilRecoveryDelay;	// カメラ反動用
		m_RecoilStepBackTimer       = GlobalTuning::Get().recoilStepBackInterval;		// パターンindexの戻し用

		if (!m_IsAiming)
		{
			// 腰撃ち拡散の増加量・上限は装備中の武器のプロファイルから取る（回復速度・遅延は全武器共通なのでPlayer定数）
			m_CcurrentDiffusion += recoilProfile.diffusionKick;
			// 上限は、基礎の拡散 ＋ 増加分の上限
			const float diffusionCap = recoilProfile.diffusionBase + recoilProfile.diffusionMax;
			if (m_CcurrentDiffusion > diffusionCap)
			{
				m_CcurrentDiffusion = diffusionCap;
			}
			m_DiffusionRecoveryTimer = GlobalTuning::Get().diffusionRecoveryDelay;
		}
	}

	// ※ 取り出し中は、リロードできない
	if (!isDrawing && input.IsKeyTriggered(DIK_R))
	{
		m_Weapon->Reload();
	}

	bool isReloadingNow = m_Weapon->IsReloading();
	if (isReloadingNow && !m_WasReloading)
	{
		m_Weapon->GetArms().PlayReload(m_Weapon->GetReloadDuration());	// 武器のリロード時間にぴったり合わせて再生する
		SoundManager::PlaySE(SoundManager::SEType::Reload);	// リロード音
		m_CcurrentDiffusion = m_Weapon->GetRecoilProfile().diffusionBase;
		m_DiffusionRecoveryTimer = 0.0f;

		// リロード開始でADSを解除する（APEXと同じ）。
		// ※ リロード終了後に勝手にADSへ戻すことはしない。覗き直すには右クリックし直す
		m_IsAiming = false;
		m_AdsQueued = false;	// 前のリロードの予約が、残らないようにする
	}
	else if (!isReloadingNow && m_WasReloading && m_AdsQueued)
	{
		// リロードが終わった瞬間に、リロード中に予約したADSを実行する
		m_IsAiming = true;
		m_AdsQueued = false;
	}
	m_WasReloading = isReloadingNow;

	m_Weapon->GetArms().Update(delta);

	// ---- ビューモデル反動：減衰バネで位置・回転を 0 へ戻す ----
	// ※ 遅延なし・常時実行（静止時は x≈0, v≈0 で止まる）。カクついた時にバネが暴れないよう
	//   バネ計算に使う dt だけ上限を掛ける（セミインプリシット・オイラー）
	{
		const float springDt = (deltaSeconds < 1.0f / 30.0f) ? deltaSeconds : (1.0f / 30.0f);
		const float k = GlobalTuning::Get().vmRecoilStiffness;
		const float c = GlobalTuning::Get().vmRecoilDamping;

		auto stepSpring = [&](float& x, float& v)
		{
			v += (-k * x - c * v) * springDt;
			x += v * springDt;
		};
		stepSpring(m_VmRecoilPos.y, m_VmRecoilVel.y);
		stepSpring(m_VmRecoilPos.z, m_VmRecoilVel.z);
		stepSpring(m_VmRecoilPitch, m_VmRecoilPitchVel);
	}

	// ---- カメラ反動の回復（ビューモデルの回復タイマーとは独立して管理する）----
	if (m_CameraRecoilRecoveryTimer > 0.0f)
	{
		m_CameraRecoilRecoveryTimer -= deltaSeconds;
	}
	else
	{
		// 視点を元の位置へ戻す（APEXのaim recovery相当）。戻る時間は反動の量で決まり、始めと終わりをゆっくりにする
		const GlobalTuningValues& tuning = GlobalTuning::Get();
		m_Camera.RecoverRecoil(tuning.cameraRecoilRecoveryMinSeconds, tuning.cameraRecoilRecoveryMaxSeconds,
			tuning.cameraRecoilRecoveryFullAngleDeg * (PI / 180.0f), deltaSeconds);

		// スプレーパターンのindexを、n秒ごとに1つずつ戻す
		// → 少し撃ち止めてから撃ち直すと、途中まで戻ったパターン位置から再開できる
		if (m_RecoilShotIndex > 0)
		{
			m_RecoilStepBackTimer -= deltaSeconds;
			if (m_RecoilStepBackTimer <= 0.0f)
			{
				m_RecoilShotIndex--;
				m_RecoilStepBackTimer = GlobalTuning::Get().recoilStepBackInterval;
			}
		}
	}

	// 拡散は、基礎の拡散（武器ごと）より小さくならない。起動直後や、武器を替えた直後に、基礎まで引き上げる
	if (m_CcurrentDiffusion < m_Weapon->GetRecoilProfile().diffusionBase)
	{
		m_CcurrentDiffusion = m_Weapon->GetRecoilProfile().diffusionBase;
	}

	if (m_DiffusionRecoveryTimer > 0.0f)
	{
		m_DiffusionRecoveryTimer -= deltaSeconds;
	}
	else if (m_CcurrentDiffusion > m_Weapon->GetRecoilProfile().diffusionBase)
	{
		m_CcurrentDiffusion -= GlobalTuning::Get().diffusionRecoverySpeed * deltaSeconds;
		if (m_CcurrentDiffusion < m_Weapon->GetRecoilProfile().diffusionBase)
		{
			m_CcurrentDiffusion = m_Weapon->GetRecoilProfile().diffusionBase;
		}
	}
}

void Player::ApplyCamera()
{
	// ADS中は装備中の武器のズーム倍率を、腰撃ち中は等倍(1.0)をカメラに反映する
	m_Camera.SetZoomMultiplier((m_IsAiming && m_Weapon != nullptr) ? m_Weapon->GetAdsZoomMultiplier() : 1.0f);

	m_Camera.Draw();
}

void Player::Draw(uint64_t delta)
{
	(void)delta;

	// 視点を設定する（シーンが、描画の前に済ませていても、ここでもう一度。同じ結果になる）
	ApplyCamera();
	Vector3 forward = m_Camera.GetForward();
	Vector3 right = m_Camera.GetRight();

	// ---- 腕・銃の配置専用の「上」ベクトル ----
	// m_Camera.GetUp()はワールド固定の(0,1,0)を返すため、forward（大きく回転する）と
	// up（常に固定）の組み合わせが噛み合わず、見下ろした時に配置が大きく破綻していた。
	// forwardとrightの外積は、ビュー行列(LookAtLH)が内部で使っているのと同じ
	// 「カメラに完全追従する上方向」になるため、これを使えばどの角度を見ても
	// カメラに剛体として貼り付いたように、画面上の見え方が一定になる。
	Vector3 up = forward.Cross(right);
	up.Normalize();

	Vector3 eyePos = m_Camera.GetEyePosition();

	// ---- 腕の回転オフセット ----
	// 腕モデル自身の向き補正値は、Armsから直接取得する
	// ※FBXに焼き込まれた向きのズレを補正する値のため、腕のアニメーションが武器ごとに別であることに合わせて、武器が持つ
	// ※ ADS中は、ADS専用の値（ADS Arm Rot）を使う。腰撃ちの値（Arm Rot）は使わない
	Vector3 armRotOffset = m_IsAiming ? m_Weapon->GetAdsArmRotationOffset() : m_Weapon->GetArmRotationOffset();
	Matrix4x4 localOffset = Matrix4x4::CreateFromYawPitchRoll(
		armRotOffset.y, armRotOffset.x, armRotOffset.z);

	// ---- 銃モデルを、腕のボーンに追従させるための行列 ----
	// ※ スタンス(腰撃ち／ADS)には依存しないため、stanceOffsetを決める前にまとめて計算しておく
	Matrix4x4 gunBoneMtx = m_Weapon->GetArms().GetGunAttachBoneMatrix();

	// ---- 単位スケール補正（銃モデル側）----
	constexpr float UNIT_SCALE_FIX = 0.01f;
	gunBoneMtx._41 *= UNIT_SCALE_FIX;
	gunBoneMtx._42 *= UNIT_SCALE_FIX;
	gunBoneMtx._43 *= UNIT_SCALE_FIX;

	// 銃モデルのグリップ補正値は、装備中の武器（m_Weapon）から取得する
	// ※銃モデルごとにグリップの形状が異なるため、Player側では持たず武器側に持たせている
	Vector3 gunOffsetPos = m_Weapon->GetGunOffsetPos();
	Vector3 gunOffsetRot = m_Weapon->GetGunOffsetRot();

	Matrix4x4 gunLocalOffset =
		Matrix4x4::CreateFromYawPitchRoll(gunOffsetRot.y, gunOffsetRot.x, gunOffsetRot.z) *
		Matrix4x4::CreateTranslation(gunOffsetPos);

	// ADS中は、覗き込む向き・位置に直すための追加変換を「視点空間」で乗せる。
	// 銃・スコープのワールド行列の「後ろ」に掛けるので、下の描画箇所で adsGunViewMtx を使う。
	//  ・位置(adsGunPos) … X=右, Y=上, Z=前(＝顔から離れる)
	//  ・回転(adsGunRot) … Pitch=見た目の上下傾き(right軸), Yaw=左右振り(up軸), Roll=バンク(forward軸)
	//                      銃の手前あたりを軸に回すので、その場で傾く感じになる
	// ※ 回転（adsGunRot）は、Align で筒の向きを合わせる時に、値を変えて測り直すので、関数にしている
	auto BuildAdsGunViewMtx = [&](const Vector3& adsGunRot) -> Matrix4x4	// adsGunRot はラジアン
	{
		Vector3 adsGunPos = m_Weapon->GetAdsGunOffsetPos();

		Vector3 viewOffset = right * adsGunPos.x + up * adsGunPos.y + forward * adsGunPos.z;

		// 回転の中心：だいたい銃がある位置（目の少し前方）
		Vector3 gunPivot = eyePos + forward * 0.25f;	// だいたい銃がある距離。ここを軸に回すとその場で傾く

		Matrix4x4 rotView =
			Matrix4x4::CreateFromAxisAngle(right,   adsGunRot.x) *
			Matrix4x4::CreateFromAxisAngle(up,      adsGunRot.y) *
			Matrix4x4::CreateFromAxisAngle(forward, adsGunRot.z);

		// gunPivot を原点へ → 視点軸で回転 → 元へ戻しつつ viewOffset だけずらす
		return
			Matrix4x4::CreateTranslation(-gunPivot) *
			rotView *
			Matrix4x4::CreateTranslation(gunPivot + viewOffset);
	};

	Vector3 adsGunRot = m_Weapon->GetAdsGunOffsetRot();	// ラジアン
	Matrix4x4 adsGunViewMtx = m_IsAiming ? BuildAdsGunViewMtx(adsGunRot) : Matrix4x4::Identity;	// ADSでない時は単位行列（＝影響なし）

	// スコープの取り付け位置・回転・縮尺補正値も、装備中の武器から取得する
	Vector3 scopeOffsetPos = m_Weapon->GetScopeOffsetPos();
	Vector3 scopeOffsetRot = m_Weapon->GetScopeOffsetRot();

	Matrix4x4 scopeLocalOffset =
		Matrix4x4::CreateFromYawPitchRoll(scopeOffsetRot.y, scopeOffsetRot.x, scopeOffsetRot.z) *
		Matrix4x4::CreateTranslation(scopeOffsetPos);

	Matrix4x4 scopeMeshScaleFix = Matrix4x4::CreateScale(m_Weapon->GetScopeScale());

	// ---- ADS時の腕全体の位置オフセット ----
	// ※ 手動値（装備中の武器が持つ m_AdsArmOffset）を使う。
	//   左右・上下は「Align sight to center」ボタンで自動で合わせ、そこから Pistol パネルで
	//   手動微調整する運用（前後は覗き込み距離なので手動のまま）。
	Vector3 adsArmOffset = m_Weapon->GetAdsArmOffset();

	// 指定した腕オフセット・ADS銃回転で腕を置いた場合の、スコープのワールド行列を求める
	auto BuildScopeWorld = [&](const Vector3& armOffset, const Vector3& gunRot) -> Matrix4x4
	{
		Vector3 vmPos = eyePos
			+ forward * armOffset.x
			+ right   * armOffset.y
			+ up      * armOffset.z;

		Matrix4x4 w = localOffset * Matrix4x4::CreateWorld(vmPos, forward, up);
		Matrix4x4 gunAttach = gunLocalOffset * gunBoneMtx * w;
		// ※ 実際の描画と同じく、ADSの視点空間オフセットをワールドの後ろに足す。
		//   ただしメッシュ縮尺(scopeMeshScaleFix ≒ 0.0007)は掛けない。掛けると Scope Reticle Local の
		//   値が極小スケールで潰れて、ドラッグしてもマーカーがほぼ動かなくなるため。
		//   これで Scope Reticle Local は「スコープ取り付け点から見て前後左右上下に何メートル」の
		//   ワールド単位オフセットになる。
		const Matrix4x4 adsView = m_IsAiming ? BuildAdsGunViewMtx(gunRot) : Matrix4x4::Identity;
		return scopeLocalOffset * gunAttach * adsView;
	};

	// 指定した腕オフセット・ADS銃回転で腕を置いた場合の、覗き穴の画面中央からのズレ(ワールド)を測る
	auto MeasureReticleDelta = [&](const Vector3& armOffset, const Vector3& gunRot) -> Vector3
	{
		// ※ スコープのモデル原点(0,0,0)は取り付け根本にあることが多く、覗き穴そのものとは
		//   ズレているため、武器が持つ「覗き穴のローカル位置」を変換した点をレティクル位置とする
		Vector3 reticleWorld = Vector3::Transform(m_Weapon->GetScopeReticleLocalOffset(), BuildScopeWorld(armOffset, gunRot));
		return reticleWorld - eyePos;
	};

	// スコープの光軸（筒の向き）が、視線(forward)からどれだけ傾いているかを測る。
	// outTilt に、傾きの tan を (右成分, 上成分) で返す。光軸を持たない武器や、真横を向いて測れない時は false
	auto MeasureScopeTilt = [&](const Vector3& armOffset, const Vector3& gunRot, Vector2& outTilt) -> bool
	{
		const Vector3 axisLocal = m_Weapon->GetScopeOpticalAxisLocal();
		if (axisLocal.LengthSquared() <= 0.0f)
		{
			return false;
		}

		Vector3 axis = Vector3::TransformNormal(axisLocal, BuildScopeWorld(armOffset, gunRot));
		axis.Normalize();
		if (axis.Dot(forward) < 0.0f)
		{
			axis = -axis;	// 筒の向きの符号は、どちらでもよいので、前向きになるほうを使う
		}

		const float f = axis.Dot(forward);
		if (f < 0.1f)
		{
			return false;
		}
		outTilt = Vector2(axis.Dot(right) / f, axis.Dot(up) / f);
		return true;
	};

	// 「Align sight to center」が押されたフレームだけ、左右・上下を自動で合わせる。
	// 「Align axis (auto tilt)」の時は、その前に、筒の向きも自動で合わせる
	// ※ 向きまで毎回自動で合わせると、Arm Rot で銃を回しても、スコープの筒を基準に回し直されて、元に戻ってしまう
	if (m_RequestAdsAlign)
	{
		// 前後が浅すぎる（腕の原点がカメラを突き抜ける）場合は安全な距離へ戻す
		if (adsArmOffset.x > -0.15f)
		{
			adsArmOffset.x = -0.324f;
		}

		// ---- 筒の向きを、視線に平行にする（ADS Gun Rot の Pitch・Yaw を合わせる）----
		// ※ 回転の符号の取り決めに依存しないよう、Pitch・Yaw を少し動かして傾きの変化を測り（数値微分）、
		//   2×2 の連立方程式で、傾きが 0 になる量を求める。数回繰り返して収束させる。Roll は筒の向きに関係しない
		if (m_IsAiming && m_RequestAdsAlignTilt)
		{
			constexpr float TILT_STEP = 0.01f;	// 数値微分の刻み（ラジアン）
			Vector2 tilt;
			for (int i = 0; i < 8 && MeasureScopeTilt(adsArmOffset, adsGunRot, tilt); ++i)
			{
				if (tilt.LengthSquared() < 1e-8f)
				{
					break;	// ほぼ平行（約0.006°以下）
				}

				Vector3 rotPitch = adsGunRot;
				rotPitch.x += TILT_STEP;
				Vector3 rotYaw = adsGunRot;
				rotYaw.y += TILT_STEP;
				Vector2 tiltPitch;
				Vector2 tiltYaw;
				if (!MeasureScopeTilt(adsArmOffset, rotPitch, tiltPitch) || !MeasureScopeTilt(adsArmOffset, rotYaw, tiltYaw))
				{
					break;
				}

				const Vector2 dTiltByPitch = (tiltPitch - tilt) / TILT_STEP;
				const Vector2 dTiltByYaw   = (tiltYaw   - tilt) / TILT_STEP;
				const float det = dTiltByPitch.x * dTiltByYaw.y - dTiltByYaw.x * dTiltByPitch.y;
				if (fabsf(det) < 1e-6f)
				{
					break;
				}

				// dTiltByPitch * dPitch + dTiltByYaw * dYaw = tilt を解く
				const float dPitch = (tilt.x * dTiltByYaw.y - dTiltByYaw.x * tilt.y) / det;
				const float dYaw   = (dTiltByPitch.x * tilt.y - dTiltByPitch.y * tilt.x) / det;
				adsGunRot.x -= dPitch;
				adsGunRot.y -= dYaw;
			}
			m_Weapon->SetAdsGunOffsetRot(adsGunRot);

			// 描画用の変換も、合わせた回転で作り直す（このフレームから反映）
			adsGunViewMtx = BuildAdsGunViewMtx(adsGunRot);
		}

		// 腕の平行移動＝レティクルの平行移動なので、ズレを引くだけで収束する（通常1回、念のため複数回）
		for (int i = 0; i < 6; ++i)
		{
			Vector3 d = MeasureReticleDelta(adsArmOffset, adsGunRot);
			adsArmOffset.y -= d.Dot(right);
			adsArmOffset.z -= d.Dot(up);
		}

		m_Weapon->SetAdsArmOffset(adsArmOffset);
		m_Weapon->SaveAdsArmOffsetToFile();	// Alignは1回きりの操作なので、ここで明示的に保存する（パネルの全行。Arm Rot / ADS Gun Rot も）
		m_RequestAdsAlign = false;
		m_RequestAdsAlignTilt = false;
	}

	// 動作確認用：現在の腕オフセットでの覗き穴のズレ（Align後はほぼ0になるはず）と、そのワールド座標。
	// ※ ギズモで Reticle を編集中は、腰撃ち中（周回カメラでスコープを見ながら置く時）も更新する。
	if (m_IsAiming || (m_ShowOffsetGizmo && m_GizmoTarget == 3))
	{
		m_DebugReticleDeltaFromEye = MeasureReticleDelta(adsArmOffset, adsGunRot);
		m_DebugReticleWorldPos = eyePos + m_DebugReticleDeltaFromEye;
	}

	// 動作確認用：スコープの筒の向きの傾き（度）。Align 後はほぼ 0 になるはず（右成分＝左右、上成分＝上下）
	{
		Vector2 tilt;
		m_DebugScopeTiltValid = m_IsAiming && MeasureScopeTilt(adsArmOffset, adsGunRot, tilt);
		m_DebugScopeTiltDeg = m_DebugScopeTiltValid
			? Vector2(atanf(tilt.x), atanf(tilt.y)) * (180.0f / PI)
			: Vector2(0.0f, 0.0f);
	}
	m_DebugAutoAdsOffset = adsArmOffset;	// 動作確認用（現在のADS腕オフセット）

	// 腕全体の位置オフセット：ADS中はADS用、腰撃ち中は腰撃ち用を装備中の武器から取る
	Vector3 stanceOffset = m_IsAiming ? adsArmOffset : m_Weapon->GetHipfireOffset();
	float forwardOffset = stanceOffset.x;
	float rightOffset = stanceOffset.y;
	float upOffset = stanceOffset.z;
	// ※ ビューモデル反動は下の vmRecoilMtx で別に掛ける（stanceOffset には混ぜない）

	Vector3 viewModelPos = eyePos + forward * forwardOffset + right * rightOffset + up * upOffset;

	Matrix4x4 cameraTrackMtx = Matrix4x4::CreateWorld(viewModelPos, forward, up);
	Matrix4x4 worldmtx = localOffset * cameraTrackMtx;

	// ---- E-6：腕ギズモ用に、腕の向き補正(localOffset)の親を控える ----
	// ※ 腕の実際のワールド = localOffset * cameraTrackMtx * adsGunViewMtx。回転の書き戻しは
	//   この親の逆行列で割り戻す。位置(Move)は視点空間成分なので親の逆行列は使わず、
	//   パネル側で forward/right/up へ分解する。腰撃ち時 adsGunViewMtx は単位行列。
	m_ArmGizmoParent = cameraTrackMtx * adsGunViewMtx;

	// ---- D-4：ビューモデル反動の変換（腕・銃・スコープに丸ごと同じものを掛ける）----
	// ※ adsGunViewMtx のさらに後ろ（ワールド空間）で、銃口あたりを軸に pitch 回転＋Y/Z 平行移動。
	//   3つとも同一行列なのでグリップ・スコープの乗りは崩れない。撃っていない間は単位行列。
	Matrix4x4 vmRecoilMtx = Matrix4x4::Identity;
	{
		// スタンス差は撃った瞬間のキック値で付けている（Update側）。ここは m_VmRecoil* をそのまま使う
		// ---- 取り出しのずれ：下へずらし、銃口を下げた状態から、0 へ戻す（最初は速く、最後はゆっくり）----
		// ※ 残りの割合 r（1 → 0）の3乗が、「ずれの残り」。進み方が ease-out（1－(1－t)^3）と同じになる
		float drawRemain = 0.0f;
		if (m_DrawTimer > 0.0f && m_DrawTotalTime > 0.0f)
		{
			const float r = m_DrawTimer / m_DrawTotalTime;
			drawRemain = r * r * r;
		}

		const Vector3 recoilPivot = eyePos + forward * GlobalTuning::Get().vmRecoilPivotDist;	// 手首あたり
		const Vector3 recoilPosOffset =
			up * (m_VmRecoilPos.y - GlobalTuning::Get().drawDrop * drawRemain) - forward * m_VmRecoilPos.z;	// 上 ＋ 後ろ(=カメラへ) ＋ 取り出しの下げ
		const float recoilPitch = m_VmRecoilPitch + GlobalTuning::Get().drawPitch * drawRemain;	// + でノーズアップ

		vmRecoilMtx =
			Matrix4x4::CreateTranslation(-recoilPivot) *
			Matrix4x4::CreateFromAxisAngle(right, recoilPitch) *
			Matrix4x4::CreateTranslation(recoilPivot + recoilPosOffset);
	}

	// ---- 移動時の揺れ（ヘッドボブ）のうち、銃（腕・銃・スコープ）の分 ----
	// ※ 反動と同じく、3つとも同一の行列を掛ける（グリップ・スコープの乗りが崩れないように）。
	//   カメラの揺れは、すでに目の位置(eyePos)に入っているので、これは、その上に足す分
	const Matrix4x4 vmBobMtx = Matrix4x4::CreateTranslation(right * m_GunBobOffset.x + up * m_GunBobOffset.y);

	// ※ 深度クリア・ビューモデル専用の投影行列への差し替え・腕/銃/スコープの実描画は、
	//   ステージ（床・壁）を描き終わった後のDrawLate()で行う。ここでは行列を計算して控えるだけ

	// ---- 単位スケール補正（腕メッシュ側）----
	// ※ 末尾の adsGunViewMtx は銃・スコープと同じものを掛ける。ADS時に「銃だけ」動いて
	//   手（グリップ）がズレないよう、腕+銃+スコープを丸ごと同じワールド変換に通す。
	//   腰撃ち時 adsGunViewMtx は単位行列なので影響なし。
	Matrix4x4 armWorldMtx = Matrix4x4::CreateScale(UNIT_SCALE_FIX) * worldmtx * adsGunViewMtx * vmRecoilMtx * vmBobMtx;

	// 腕の描画は、DrawLate()でViewModelに「今のArms」を渡して行ってもらう。
	// ※ APEX と同じく ADS中も腕を描く。ADS用にニアクリップは 0.01 まで縮めてある(VIEWMODEL_NEAR_PLANE)ので、
	//   カメラ突き抜けは ADS Arm Offset(腕を後ろ・下へ引く量)の詰めで対処する。
	//   調整中、スコープの位置合わせで腕が邪魔な時だけ m_HideArmInAds をONにして一時的に隠せる。
	m_VmArmWorldMtx = armWorldMtx;
	m_VmDrawArms = (!m_IsAiming || !m_HideArmInAds);

	// 銃メッシュの縮尺補正は装備中の武器から取る（既定は UNIT_SCALE_FIX と同じ 0.01。X/Y/Z 個別）。
	// ※ UNIT_SCALE_FIX（腕メッシュ・ボーン移動量の換算）は腕モデル側の単位換算で銃のサイズとは
	//   無関係なので、ここだけ武器側の値に差し替える。
	Matrix4x4 gunMeshScaleFix = Matrix4x4::CreateScale(m_Weapon->GetGunScale());

	// ※ 末尾の adsGunViewMtx で ADS時のずらし、その後ろの vmRecoilMtx でビューモデル反動（腕と同一）
	Matrix4x4 gunWorldMtx = gunMeshScaleFix * gunLocalOffset * gunBoneMtx * worldmtx * adsGunViewMtx * vmRecoilMtx * vmBobMtx;

	// 銃モデル自体は装備中のWeaponが持っているので、DrawLate()で借りてきて描画する
	// ViewModelに「今のWeaponのレンダラー」を渡して描いてもらう
	m_VmGunWorldMtx = gunWorldMtx;

	// ---- スコープモデルを、銃本体に追従させて描画する ----
	// ※ 銃のグリップ補正(gunOffsetPos/Rot)が変わっても、スコープが銃と一緒に追従するように、
	//   gunLocalOffset・gunBoneMtxは引き継ぐ。ただしgunMeshScaleFix(UNIT_SCALE_FIX)は
	//   銃モデル自身の縮尺補正なのでスコープには不要(そのまま親にするとスコープ側の
	//   縮尺補正(GetScopeScale())と二重に掛かってしまう)ため、gunWorldMtxではなく
	//   ここだけ別の行列を組む
	Matrix4x4 gunAttachMtx = gunLocalOffset * gunBoneMtx * worldmtx;

	Matrix4x4 scopeWorldMtx = scopeMeshScaleFix * scopeLocalOffset * gunAttachMtx * adsGunViewMtx * vmRecoilMtx * vmBobMtx;

	// ---- スライドに追従してスコープも前後させる（腰撃ち時のみ。ADS中は固定＝照準の基準がブレない）----
	// ※ スライドのローカル後退量を、銃のワールド行列の回転・縮尺で「ワールドの移動ベクトル」へ変換し、
	//   スコープの最終行列に後ろから足す。スコープと銃メッシュは別フレーム・別単位だが、ワールドの
	//   移動ベクトルとして足すので銃メッシュと完全に一致して動く。
	{
		Vector3 slideLocal = m_Weapon->GetSlideLocalOffset();	// 今フレームの後退量（銃メッシュのローカル単位）
		if (slideLocal.LengthSquared() > 0.0f)
		{
			Vector3 slideWorldDelta = Vector3::TransformNormal(slideLocal, gunWorldMtx);
			float follow = m_IsAiming ? GlobalTuning::Get().slideScopeFollowAds : GlobalTuning::Get().slideScopeFollowHip;
			scopeWorldMtx = scopeWorldMtx * Matrix4x4::CreateTranslation(slideWorldDelta * follow);
		}
	}

	// ---- E-6：ギズモ用に、銃・スコープの「ローカルオフセットの親」を控える ----
	// ※ メッシュ縮尺補正（gunMeshScaleFix / scopeMeshScaleFix）はローカルオフセットの前(左)に
	//   掛かるだけで、ギズモを置く原点（＝行列の平行移動成分）は動かさないので親には含めない。
	//   パネル側で G = ローカルオフセット * この親 を組み、動かした後に親の逆行列でローカルへ戻す。
	m_GunGizmoParent    = gunBoneMtx * worldmtx * adsGunViewMtx;
	m_ScopeGizmoParent  = gunAttachMtx * adsGunViewMtx;
	// 銃口の親＝gunWorldMtxから反動(vmRecoilMtx)だけ除いたもの（反動でギズモがガタつかないように）
	m_MuzzleGizmoParent = gunMeshScaleFix * gunLocalOffset * gunBoneMtx * worldmtx * adsGunViewMtx;

	m_VmScopeWorldMtx = scopeWorldMtx;

	// マズルフラッシュを描く位置（ワールド座標）をここで計算する
	// ※ 実際の描画は、ステージ（床・壁）を描き終わった後のDrawLate()で行う
	m_MuzzleWorldPos = Vector3::Transform(m_Weapon->GetMuzzleLocalOffset(), gunWorldMtx);
	// ※ ADS中は、ADS用の位置を使う（腰撃ちでは銃が斜め、ADSでは真っ直ぐに見えるため、位置を別に持つ）
	const Vector3 flashLocal = m_IsAiming ? m_Weapon->GetMuzzleFlashLocalOffsetAds() : m_Weapon->GetMuzzleFlashLocalOffset();
	m_MuzzleFlashWorldPos = Vector3::Transform(flashLocal, gunWorldMtx);
}

void Player::DrawViewModel(uint64_t delta)
{
	(void)delta;

	// ---- ビューモデル（腕・銃・スコープ）と、マズルフラッシュ ----
	// ※ ステージ（床・壁）と、他のエフェクトのDrawLate()まで描き終わったここ（SceneBase::Draw の最後）で、
	//   深度をクリアしてから、腕・銃・スコープ・マズルフラッシュを同じ投影行列のまま連続で描く。
	//   銃とフラッシュで奥行きの尺度が揃うので、ADS中でも銃の奥に正しく隠れる。
	//   （以前は銃だけビューモデル専用の投影行列で描いていたため、通常の投影行列で描く
	//    フラッシュとは奥行きの尺度が違い、ADS中に銃より手前に出てしまっていた）
	Renderer::ClearDepthOnly();

	// ---- ADS中だけ、ビューモデル専用のニアクリップを縮めたプロジェクション行列に差し替える ----
	// ※ ADSで思い切りカメラに近づけると、通常のニアクリップ(0.1)に腕モデルが
	//   突き刺さって描画が破綻するため、腕・銃・スコープ・フラッシュを描画する間だけ差し替える。
	//   腰撃ちは今まで通り近づけないため、差し替える必要が無い(触らない)
	constexpr float VIEWMODEL_NEAR_PLANE = 0.01f;
	if (m_IsAiming)
	{
		m_Camera.ApplyViewmodelProjection(VIEWMODEL_NEAR_PLANE);
	}

	if (m_VmDrawArms)
	{
		ViewModel::DrawArms(m_VmArmWorldMtx, m_Weapon->GetArms());
	}
	ViewModel::DrawGun(m_VmGunWorldMtx, m_Weapon->GetGunMeshRenderer());
	// リロードで動くマガジン（銃本体と同じワールド行列で描く。動きは、武器の Update で更新済み）
	if (CStaticMeshRenderer* magazineRenderer = m_Weapon->GetMagazineMeshRenderer())
	{
		ViewModel::DrawGun(m_VmGunWorldMtx, *magazineRenderer);
	}
	ViewModel::DrawGun(m_VmScopeWorldMtx, m_Weapon->GetScopeMeshRenderer());

	DrawMuzzleFlash();

	// ---- プロジェクション行列を通常のものに戻す ----
	// ※ 他のオブジェクトの描画に影響しないよう、ビューモデル描画専用の差し替えを元に戻す
	m_Camera.RestoreProjection();
}

void Player::DrawMuzzleFlash()
{
	// ---- マズルフラッシュ（3Dビルボード）----
	// ※ 半透明なので奥行きは書き込まない。位置はDraw()で計算済みのm_MuzzleFlashWorldPosを使う
	float flashAlpha = m_Weapon->GetMuzzleFlashAlpha();
	if (flashAlpha <= 0.0f)
	{
		return;
	}

	// ---- 使う画像を、時間で切り替える（オレンジ → 中間 → 白）----
	// ※ flashAlpha は、発砲の直後が1で、0へ減っていく。経過の割合（0〜1）を、段階の数で区切って、画像を選ぶ
	const float progress = 1.0f - (std::min)(flashAlpha, 1.0f);
	const int stage = (std::min)(static_cast<int>(progress * MUZZLE_FLASH_STAGE_COUNT), MUZZLE_FLASH_STAGE_COUNT - 1);
	const std::unique_ptr<CSprite>& flashSprite = m_MuzzleFlashSprites[stage];
	if (!flashSprite)
	{
		return;
	}

	// 板がカメラに正対する向き（ビルボード）を、カメラの右・上・前ベクトルから直接組む。
	// ※ 以前はyaw/pitchの角度から回転を作っていたが、符号や回転順がずれていると、
	//   水平を見ている時だけ合って、上下を向くほど板が傾いて真横向き（見えない）になっていた。
	//   軸ベクトルから行列を作れば、どの向きを見ていても必ずカメラに正対する。
	Vector3 fwd = m_Camera.GetForward();
	Vector3 rgt = m_Camera.GetRight();
	Vector3 upv = fwd.Cross(rgt);	// Draw()・Arm移動のギズモと同じ求め方
	upv.Normalize();

	// 板のX軸=−右、Y軸=上、Z軸（正面）=−前。各軸にsizeを掛けて大きさも決める
	// ※ 以前のyaw+πの回転を水平時に展開した並びと同じなので、水平時の見た目は変わらない
	// ワールド単位。発砲直後（flashAlpha=1）が最大サイズ、減衰するにつれて半分まで縮む。
	// 最大サイズは武器ごとの調整値（パネルの Muzzle Flash Size）から取る
	// ※ ADS中は、ADS用の最大サイズ（パネルの Muzzle Flash Size (ADS)）を使う。ズームや、銃がカメラに近いことで、
	//   腰撃ちと同じ値だと、大きく見えすぎるため
	const float maxSize = m_IsAiming ? m_Weapon->GetMuzzleFlashSizeAds() : m_Weapon->GetMuzzleFlashSize();
	const float size = maxSize * (0.5f + 0.5f * flashAlpha);
	const Vector3 xAxis = -rgt * size;
	const Vector3 yAxis = upv * size;
	const Vector3 zAxis = -fwd * size;

	// 行ベクトル規約：行0=X軸、行1=Y軸、行2=Z軸、行3=位置
	Matrix4x4 mtx = Matrix4x4::Identity;
	mtx._11 = xAxis.x; mtx._12 = xAxis.y; mtx._13 = xAxis.z;
	mtx._21 = yAxis.x; mtx._22 = yAxis.y; mtx._23 = yAxis.z;
	mtx._31 = zAxis.x; mtx._32 = zAxis.y; mtx._33 = zAxis.z;
	mtx._41 = m_MuzzleFlashWorldPos.x;
	mtx._42 = m_MuzzleFlashWorldPos.y;
	mtx._43 = m_MuzzleFlashWorldPos.z;

	Renderer::SetBlendState(BS_ALPHABLEND);
	// 奥行きの判定はするが書き込みはしない
	Renderer::SetDepthWriteEnable(false);
	flashSprite->DrawWorld(mtx);
	Renderer::SetDepthWriteEnable(true);
}

void Player::Finalize()
{
	if (s_Instance == this)
	{
		s_Instance = nullptr;
	}
}