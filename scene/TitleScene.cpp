#include "TitleScene.h"

#include "../system/ISceneChanger.h"
#include "SceneType.h"
#include "../system/Inputmanager.h"
#include "../system/DebugUI.h"
#include "../system/MenuUI.h"
#include "../system/StageCollider.h"
#include "../system/SoundManager.h"
#include "../system/EffectView.h"
#include "../gameobject/Bullet.h"
#include "../gameobject/BulletTracer.h"
#include "../gameobject/BulletModel.h"
#include "../gameobject/BulletAirSpiral.h"
#include "../gameobject/MuzzleBurst.h"
#include "../gameobject/MuzzleBarrel.h"
#include "../gameobject/TitleSmoke.h"
#include "../gameobject/TargetBoard.h"
#include "../gameobject/EnemyBot.h"
#include "../Application.h"

#include <algorithm>
#include <cmath>	// sinf使用のため

namespace
{
	// ---- 射撃の演出（12/9。課題 GY31 No.08「就職作品タイトル画面学内コンテスト」用）----
	// 広場の中心を通る線の上に、射手（弾の出発点）と的を向かい合わせに置く。
	// 起動してしばらくは、的を遠くに見せ、そのあと弾を1発撃つ。カメラは、その弾を少し遅れて追い、的に当たったところで止まる。
	// 当たった点から、ロゴが広がる。値は、仮の値（見て直す）
	// 撃つ相手。true: Bot（Y Bot。動かない。頭に当たる）／false: 的（TargetBoard）。12/9 に Bot 版を追加（見比べて決める）
	constexpr bool USE_BOT_TARGET = true;

	constexpr float SHOOTER_Z = -10.0f;			// 射手（弾の出発点）の位置（Z）。X は 0
	constexpr float TARGET_Z = 10.0f;			// 的の位置（Z）。射手との距離は 20m
	constexpr float EYE_HEIGHT = 1.6f;			// 弾の高さ（m）。ゲーム中の、立った時の目の高さと同じ。的の面の中心の高さも 1.6m
	constexpr float FIRE_TIME = 1.0f;			// 発砲する時刻（秒）。それまでは、最初の遠景（12/9 に 2.0 から早めた）
	constexpr float BULLET_START_SPEED = 5.0f;	// 発砲してから、最初だけの、弾の速さ（m/秒。12/11 追加）。カメラが前へ進む速さ（PASS_CAMERA_SPEED）と同じで、弾が、カメラの後ろで止まって見える
	constexpr float BULLET_SLOW_DISTANCE = 3.0f;	// この距離（m）を進んだ瞬間に、BULLET_SPEED へ、急に速くなる（「溜めて、放つ」）
	constexpr float SLOW_MOTION_SCALE = 0.5f;		// スローモーションの時間の倍率（12/11 追加。0.4 から 0.5 へ、少し速くした）。最初の遅い間（BULLET_SLOW_DISTANCE まで）と、着弾から Bot が消えるまで。弾・カメラ・らせん・弾の回転・銃口の反動・Bot の動き・火花など、まとめて遅くなる。
													// 遅い間の実際の速さは、BULLET_START_SPEED × これ（0.5 なら 2.5m/秒）。遅い間の長さは、約 0.6 ÷ これ（0.5 なら 1.2 秒）
	constexpr float BULLET_SPEED = 20.0f;		// 弾の速さ（m/秒）。ゲームの弾（ピストル 250）より、ずっとゆっくり。20m を 1.0 秒で飛ぶ（12/11 に 10 から倍にした。最初は 20m を 2.0 秒）
	constexpr float BULLET_MODEL_SCALE = 8.0f;	// 弾の3Dモデルを、実物の何倍で描くか（12/11 追加）。実物（長さ約2.2cm）では、画面で数ピクセルにしかならないので、拡大する。8倍で、長さ約17cm・太さ約5cm
	// 弾の3Dモデルの回転（1秒に何回転か。12/11）。
	// 実弾と同じ割合のスロー（弾の速さ ÷ ねじれの長さ ＝ 10m/s で約 56 回転/秒）にすると、60fps の画面では、回転が読めない
	// （連続フレームの見かけの回転角が、バラバラになる）。底面の六角形は 60°ごとに同じ形なので、1フレームで 30°（＝毎秒5回転）を
	// 超えると、向きが分からなくなる。そのため、読み取れる範囲にしている。4 回転/秒（1フレームで 24°）から、「もう少し遅く」で 3 回転/秒（1フレームで 18°）にした
	constexpr float BULLET_MODEL_SPIN_TURNS = 3.0f;
	constexpr float BULLET_LIFETIME = 6.0f;		// 弾の寿命（秒）。念のため、飛ぶ時間より長く
	constexpr int   BULLET_DAMAGE = USE_BOT_TARGET ? 1000 : 50;	// 弾のダメージ。Bot は、HP（200）より大きくして、1発で倒す（12/9）。的は、色が赤くなるだけ（数字や記録には出さない）
	constexpr float BULLET_HEADSHOT_MULTIPLIER = 1.5f;
	constexpr float BULLET_LEGS_MULTIPLIER = 0.9f;

	// ---- カメラ（12/11 に、弾を後ろから追う作りから、横から、弾に追い越される作りへ変えた）----
	// 最初の一人称の画面（発砲から、弾が BULLET_SLOW_DISTANCE 進むまで）：画面の左下に、銃口が見える。そこから弾が出て、前の的へ飛ぶ（12/11）。
	// 銃口の先端（弾が出る点）を基準に、カメラを、後ろ・右・上へ置く。銃口が、画面の左下に見え、後ろの切り口は、画面の外へ出る
	constexpr float FIRST_PERSON_BACK = 2.5f;		// カメラは、銃口の何 m 後ろか
	constexpr float FIRST_PERSON_RIGHT = 0.9f;		// カメラは、銃口の何 m 右か（右にいるので、銃口は、画面の左に見える）
	constexpr float FIRST_PERSON_UP = 0.55f;		// カメラは、銃口の何 m 上か（上にいるので、銃口は、画面の下に見える）
	// 一人称の画面で、発砲のあとの、カメラの動き（12/11 追加。固定ではなく、少し弾を追う）。動きの量は、弾が BULLET_SLOW_DISTANCE 進む間の進み具合（0〜1）に合わせる
	constexpr float FIRST_PERSON_ADVANCE = 0.5f;	// 弾が BULLET_SLOW_DISTANCE 進む間に、カメラが前へ進む量（m）。出だしと終わりは、ゆっくり
	constexpr float FIRST_PERSON_FOLLOW = 0.3f;		// 向きを、的の方から、弾の方へ、寄せる割合の、最大（0 なら、的を向いたまま。1 なら、弾を、画面の中心に捉える。発砲の瞬間は 0 で、弾が BULLET_SLOW_DISTANCE 進むまでに、ここまで増える）
	// 発砲のあと：カメラは、弾の道筋の横にいて、弾と同じ向きへ、遅く進む。弾が、横を追い越していく。カメラの向きは、弾を追う（首を振る）
	constexpr float PASS_SIDE_OFFSET = 1.5f;		// カメラは、弾の道筋から、横（+X）へ何 m 離れるか（近い描画の限界 1.0m より、遠く）
	constexpr float PASS_CAMERA_AHEAD = 4.0f;		// 発砲の瞬間、カメラは、銃口の何 m 前にいるか（弾は、カメラの後ろから来る）
	constexpr float PASS_CAMERA_SPEED = 5.0f;		// カメラが、前へ進む速さ（m/秒）。弾との相対速度は、BULLET_SPEED − これ
	// 当たったあと：的の手前の正面へ回り込み、Bot の全身が入る位置まで引いて、止まる
	constexpr float SETTLE_DISTANCE = 4.0f;			// 止まった時の、的との距離（m）
	constexpr float SETTLE_SECONDS = 0.5f;			// 当たったあと、カメラが、止まる位置へ寄るまでの時間（秒）。Bot は、当たってから約 0.9 秒で倒れ終わって消えるので、止まった位置からも、倒れる後半が見えるよう、短めにした（0.8 だと、着くのと消えるのが同時）

	// ---- ロゴ・案内の演出のタイミング（秒）----
	constexpr float LOGO_DELAY = 0.3f;			// Bot が倒れて消えてから、ロゴが現れ始めるまでの待ち時間（秒）。一拍おく（12/9 追加。12/11 に、「着弾から 1.0 秒」から、「倒れて消えてから 0.3 秒」へ変更。Bot を使わない時は、着弾から数える）
	constexpr float LOGO_APPEAR_TIME = 1.2f;	// ロゴが現れ切るまでの時間（現れ始めから数える）
	constexpr float PROMPT_DELAY = 0.1f;		// ロゴが現れ切ってから、「クリックでスタート」が出始めるまでの時間
	constexpr float LOGO_START_SCALE = 0.25f;	// ロゴが現れ始める時の、大きさの割合（当たった点から、この大きさで始まって、広がる）

	// ---- 配置（画面の高さに対する比率）----
	constexpr float PROMPT_CENTER_Y_RATIO = 0.70f;

	// 1フレームで進める時間の上限（秒）。シーンの初期化が長いと、最初のフレームだけ時間が大きくなり、
	// 演出が、飛ばされてしまうため
	constexpr float MAX_FRAME_SECONDS = 0.05f;

	// ワールドの点を、画面の位置（ピクセル）に直す。カメラの後ろにある時は false
	bool ProjectToScreen(const Camera& camera, const Vector3& point, const ImVec2& screen, ImVec2& out)
	{
		const Vector3 inView = Vector3::Transform(point, camera.GetViewMatrix());
		if (inView.z < 0.1f)
		{
			return false;
		}

		const Matrix4x4 viewProj = camera.GetViewMatrix() * camera.GetProjMatrix();
		const Vector3 ndc = Vector3::Transform(point, viewProj);
		out.x = (ndc.x * 0.5f + 0.5f) * screen.x;
		out.y = (0.5f - ndc.y * 0.5f) * screen.y;
		return true;
	}
}

void TitleScene::OnInitialize()
{
	m_ElapsedTime = 0.0f;

	// ---- 背景（砂漠の広場）----
	// 背景色も、ここで設定される
	m_Stage.Initialize(MenuUI::BACKDROP_STAGE_HALF_SIZE, MenuUI::BACKDROP_STAGE_HALF_SIZE, MenuUI::BACKDROP_WALL_HEIGHT);
	m_Stage.SetWallTexture("assets/stage/range_wall.png");	// 壁は、コンクリート（施設。ゲーム中と共通）
	m_Stage.SetEnclosed(true);								// 天井を張って、完全に囲う（11/24）
	m_Facility.Initialize(MenuUI::BACKDROP_STAGE_HALF_SIZE, MenuUI::BACKDROP_STAGE_HALF_SIZE, MenuUI::BACKDROP_WALL_HEIGHT, false, -11.5f, true);

	// ---- 射撃の演出 ----
	// 弾の3Dモデルを、先に読み込んでおく（発砲の瞬間に、画面が止まらないように）
	BulletModel::Preload();
	BulletAirSpiral::Preload();
	MuzzleBurst::Preload();
	MuzzleBarrel::Preload();
	TitleSmoke::Preload();

	m_ShooterPos = Vector3(0.0f, EYE_HEIGHT, SHOOTER_Z);

	if (USE_BOT_TARGET)
	{
		// Bot：動かず、射手の方を向いて立つ（プレイヤーは使えないので、向く先を教える）。1発で倒れる（弾のダメージが HP より大きい）。倒れ終わったら、消える
		auto bot = std::make_unique<EnemyBot>();
		bot->SetPosition(Vector3(0.0f, 0.0f, TARGET_Z));
		bot->SetStationary(true);
		bot->SetLookTarget(m_ShooterPos);
		bot->SetDamageNumberEnabled(false);	// ダメージ数字は、出さない（全シーン共通の一覧に残り、訓練場で出てしまうため）
		m_Bot = bot.get();
		AddObject(std::move(bot));
	}
	else
	{
		// 的（向きが 0 なら、面は -Z＝射手の方を向く）
		auto target = std::make_unique<TargetBoard>();
		target->SetPosition(Vector3(0.0f, 0.0f, TARGET_Z));
		target->SetDamageNumberEnabled(false);	// ダメージ数字は、出さない（訓練場の数字の仕組みに、混ざらないように）
		AddObject(std::move(target));
	}

	m_FireDir = Vector3(0.0f, 0.0f, 1.0f);	// 射手から的へ向かう向き（広場の中心線）
	m_Phase = ShotPhase::Waiting;
	m_Track.reset();
	m_SettleTimer = 0.0f;
	m_FlyTime = 0.0f;
	m_Bullet = nullptr;
	m_BotPresent = false;
	m_Barrel = nullptr;
	m_FirstPerson = true;
	m_RevealTime = -1.0f;

	// 画面全体に漂う硝煙（ロゴが出る頃から流れ始めて、止まらない）
	{
		auto smoke = std::make_unique<TitleSmoke>();
		m_Smoke = smoke.get();
		AddObject(std::move(smoke));
	}
	m_HitPos = Vector3(0.0f, EYE_HEIGHT, TARGET_Z);

	// 最初の一人称の画面：銃口（弾の出発点）の、後ろ・右・上から、的を見る。画面の左下に、銃口が見える
	m_FirstPersonBasePos = m_ShooterPos - m_FireDir * FIRST_PERSON_BACK + Vector3(1.0f, 0.0f, 0.0f) * FIRST_PERSON_RIGHT + Vector3(0.0f, 1.0f, 0.0f) * FIRST_PERSON_UP;
	m_CameraPos = m_FirstPersonBasePos;
	m_CameraLookat = Vector3(0.0f, EYE_HEIGHT, TARGET_Z);

	// 画面の左下に見える銃口（ライフルの先だけ。銃全体は出さない。弾が、何も無い空中から現れて見えないように。12/11 追加）
	{
		auto barrel = std::make_unique<MuzzleBarrel>();
		m_Barrel = barrel.get();
		AddObject(std::move(barrel));
		m_Barrel->Setup(m_ShooterPos, m_FireDir, BULLET_MODEL_SCALE);
	}

	// ---- ロゴと案内 ----
	// ImGui の描画は、DebugUI::Render() の中でしか行えないため、ここに登録する
	DebugUI::RedistDebugFunction([this]()
		{
			DrawTitleUI();
		});

	// 終了の確認の描画（ImGui の描画の枠の中でしか描けないため、ここに登録する）
	DebugUI::RedistOverlayFunction([this]()
		{
			m_QuitConfirm.Draw();
		});
}

void TitleScene::FireShot()
{
	// 弾の位置を、実弾と光の筋で共有する
	m_Track = std::make_shared<BulletTrack>();
	m_Track->headPos = m_ShooterPos;

	// 実弾（ゲームの弾と同じもの。壁・的に、線分で当たる。着弾の火花・煙・弾痕も、自分で出す）
	{
		auto bullet = std::make_unique<Bullet>();
		Bullet* bulletPtr = bullet.get();
		AddObject(std::move(bullet));
		bulletPtr->Setup(m_ShooterPos, m_FireDir, BULLET_START_SPEED, BULLET_DAMAGE,
			BULLET_HEADSHOT_MULTIPLIER, BULLET_LEGS_MULTIPLIER, BULLET_LIFETIME, GetObjectSpawner());
		bulletPtr->SetTrack(m_Track);
		bulletPtr->SetRecordHit(false);	// 起動時に先に作った訓練場の Player の、命中数に混ざらないように
		m_Bullet = bulletPtr;			// 最初の BULLET_SLOW_DISTANCE だけ遅く飛ばすため、速くする瞬間まで覚えておく
	}

	// 弾の3Dモデル（実弾らしく見せる。位置は、実弾と共有する BulletTrack から決める）
	{
		auto model = std::make_unique<BulletModel>();
		BulletModel* modelPtr = model.get();
		AddObject(std::move(model));
		modelPtr->Setup(m_Track, m_FireDir, BULLET_MODEL_SCALE, BULLET_MODEL_SPIN_TURNS);
	}

	// 弾が出る点の、発砲の閃光と煙（銃は出さないので、弾が、何も無い空中から現れて見えないように。12/11 追加）
	{
		auto burst = std::make_unique<MuzzleBurst>();
		MuzzleBurst* burstPtr = burst.get();
		AddObject(std::move(burst));
		burstPtr->Setup(m_ShooterPos, m_FireDir);
	}

	// 弾がまとう空気（らせんの筋。弾の3Dモデルと同じ速さで回る。12/11 追加）
	{
		auto spiral = std::make_unique<BulletAirSpiral>();
		BulletAirSpiral* spiralPtr = spiral.get();
		AddObject(std::move(spiral));
		spiralPtr->Setup(m_Track, m_FireDir, BULLET_MODEL_SPIN_TURNS);
	}

	// 弾に付いて飛ぶ光の筋
	{
		auto tracer = std::make_unique<BulletTracer>();
		BulletTracer* tracerPtr = tracer.get();
		AddObject(std::move(tracer));
		tracerPtr->Setup(m_ShooterPos, nullptr, BULLET_SPEED, m_Track);
	}

	// 銃口の反動（弾が出る瞬間に、後ろへ引かれ、先が上へはね上がり、戻る）
	if (m_Barrel)
	{
		m_Barrel->Fire();
	}

	SoundManager::PlaySE(SoundManager::SEType::Gunshot);
	m_FlyTime = 0.0f;
	m_Phase = ShotPhase::Flying;
}

float TitleScene::GetTimeScale() const
{
	// 弾が飛んでいて、まだ「速くなる瞬間」（BULLET_SLOW_DISTANCE）に届いていない間だけ、スローモーション
	// （m_Bullet は、速くした時・当たって消えた時に nullptr になる）
	if (m_Phase == ShotPhase::Flying && m_Bullet != nullptr)
	{
		return SLOW_MOTION_SCALE;
	}

	// 当たってから、Bot が倒れて消えるまでも、スローモーション（Bot の被弾・倒れる動きと、着弾の火花・煙が、ゆっくりになる。12/11 追加）
	// ※ カメラが寄る時間・ロゴの時間は、実時間のまま（OnUpdate / OnPreDraw は、倍率が掛からない delta を受け取る）
	if (m_Phase == ShotPhase::Settling && m_BotPresent)
	{
		return SLOW_MOTION_SCALE;
	}
	return 1.0f;
}

void TitleScene::UpdateCamera(float deltaSeconds)
{
	switch (m_Phase)
	{
	case ShotPhase::Waiting:
		// 最初の一人称の画面：動かない
		break;

	case ShotPhase::Flying:
	{
		if (m_FirstPerson)
		{
			// 一人称の画面のまま、少しだけ、弾を追う：位置は、前へ少し進み、向きは、的の方から、弾の方へ少し寄る
			// （弾が BULLET_SLOW_DISTANCE 進む間の、進み具合 progress（0〜1）に合わせる。時間ではなく、弾の位置で決めるので、スローモーションの倍率が変わっても、同じ動きになる）
			const Vector3 bulletPos = m_Track ? m_Track->headPos : m_ShooterPos;
			const float travel = (bulletPos - m_ShooterPos).Dot(m_FireDir);
			const float progress = (std::max)(0.0f, (std::min)(1.0f, travel / BULLET_SLOW_DISTANCE));
			const float smooth = progress * progress * (3.0f - 2.0f * progress);	// 出だしと終わりが、ゆっくり

			m_CameraPos = m_FirstPersonBasePos + m_FireDir * (FIRST_PERSON_ADVANCE * smooth);

			Vector3 toTarget = Vector3(0.0f, EYE_HEIGHT, TARGET_Z) - m_CameraPos;
			Vector3 toBullet = bulletPos - m_CameraPos;
			toTarget.Normalize();
			toBullet.Normalize();
			// 寄せる割合も、進み具合に合わせて 0 から増やす（発砲の瞬間に、向きが一度にずれないように）
			Vector3 look = toTarget + (toBullet - toTarget) * (FIRST_PERSON_FOLLOW * smooth);	// 向きの、的から弾への補間
			look.Normalize();
			m_CameraLookat = m_CameraPos + look;
			break;
		}

		// 横から、弾に追い越される：カメラは、道筋の横にいて、前へ、一定の速さで進む。向きは、弾を追う
		// （弾は、最初は、カメラの後ろにいて、横を通り過ぎ、前へ遠ざかる。通り過ぎる時が、一番、首が速く振れる）
		m_FlyTime += deltaSeconds * GetTimeScale();	// スローモーションの間は、カメラも、同じ割合で遅く進む
		const Vector3 bulletPos = m_Track ? m_Track->headPos : m_ShooterPos;
		const Vector3 side(1.0f, 0.0f, 0.0f);	// 道筋（+Z）に対する、横（+X）
		m_CameraPos = m_ShooterPos + m_FireDir * (PASS_CAMERA_AHEAD + PASS_CAMERA_SPEED * m_FlyTime) + side * PASS_SIDE_OFFSET;
		m_CameraLookat = bulletPos;
		break;
	}

	case ShotPhase::Settling:
	{
		// 当たったあと：的の手前 SETTLE_DISTANCE の正面へ、滑らかに回り込んで、止まる（出だしが速く、終わりがゆっくり）
		m_SettleTimer += deltaSeconds;
		const float t = (std::min)(1.0f, m_SettleTimer / SETTLE_SECONDS);
		const float ease = 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
		const Vector3 finalPos = m_HitPos - m_FireDir * SETTLE_DISTANCE;
		m_CameraPos = m_SettleStartPos + (finalPos - m_SettleStartPos) * ease;
		m_CameraLookat = m_HitPos;
		break;
	}
	}
}

void TitleScene::DrawTitleUI()
{
	ImDrawList* drawList = ImGui::GetBackgroundDrawList();
	const ImVec2 screen = ImGui::GetIO().DisplaySize;
	const float s = MenuUI::GetScale();

	// 背景を少し暗くし、上下の縁をさらに暗くして、文字を読みやすくする
	MenuUI::DrawVignette(drawList, 0.10f, 0.70f);

	// ---- ロゴ ----
	// 現れ方：弾が当たった点から、小さい状態で始まり、大きくなりながら、だんだん濃くなる（最初は急に、終わりはゆっくり）
	// ※ 当たる前（m_RevealTime が 0 未満）と、当たってから LOGO_DELAY の間は、出さない
	float t = (m_RevealTime >= 0.0f) ? ((m_RevealTime - LOGO_DELAY) / LOGO_APPEAR_TIME) : 0.0f;
	t = (std::max)(0.0f, (std::min)(1.0f, t));
	const float ease = 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
	const float scale = LOGO_START_SCALE + (1.0f - LOGO_START_SCALE) * ease;

	if (ease > 0.0f)
	{
		const float logoSize = 104.0f * s * scale;
		const float tracking = 14.0f * s * scale;

		// ロゴの中心＝当たった点の、画面の位置（カメラは、当たった点を見ているので、画面の中心の近く）
		ImVec2 logoCenter(screen.x * 0.5f, screen.y * 0.5f);
		ProjectToScreen(m_Camera, m_HitPos, screen, logoCenter);

		// 文字の後ろの、オレンジのにじみ（ゆっくり明るさが変わる）
		const float pulse = 0.5f + 0.5f * std::sin(m_ElapsedTime * 1.6f);
		const float glowAlpha = ease * (0.10f + 0.10f * pulse);
		const float glowOffset = 4.0f * s * scale;
		const ImVec2 glowOffsets[4] =
		{
			ImVec2(-glowOffset, 0.0f), ImVec2(glowOffset, 0.0f), ImVec2(0.0f, -glowOffset), ImVec2(0.0f, glowOffset),
		};
		for (const ImVec2& offset : glowOffsets)
		{
			MenuUI::DrawTextSpacedCentered(drawList, MenuUI::FontKind::Logo, logoSize,
				ImVec2(logoCenter.x + offset.x, logoCenter.y + offset.y), MenuUI::Accent(glowAlpha), MenuUI::TEXT_LOGO, tracking, 0.0f);
		}

		// 文字の本体
		MenuUI::DrawTextSpacedCentered(drawList, MenuUI::FontKind::Logo, logoSize, logoCenter,
			MenuUI::White(ease), MenuUI::TEXT_LOGO, tracking, 4.0f * s * scale);

		// ロゴの下の線（左右へ伸びる）
		const float lineHalfWidth = 300.0f * s * scale * ease;
		const float lineY = logoCenter.y + logoSize * 0.72f;
		drawList->AddRectFilled(ImVec2(logoCenter.x - lineHalfWidth, lineY), ImVec2(logoCenter.x + lineHalfWidth, lineY + 4.0f * s * scale), MenuUI::Accent(ease));
	}

	// ---- 「クリックでスタート」 ----
	// ロゴが現れたあとで、ゆっくり出てきて、そのあと点滅する
	float promptAppear = 0.0f;
	if (m_RevealTime >= 0.0f)
	{
		promptAppear = (std::max)(0.0f, (std::min)(1.0f, (m_RevealTime - (LOGO_DELAY + LOGO_APPEAR_TIME + PROMPT_DELAY)) / 0.8f));
	}
	const float blink = 0.35f + 0.65f * (0.5f + 0.5f * std::sin(m_ElapsedTime * 3.0f));
	MenuUI::DrawTextCentered(drawList, MenuUI::FontKind::Heading, 32.0f * s,
		ImVec2(screen.x * 0.5f, screen.y * PROMPT_CENTER_Y_RATIO), MenuUI::White(promptAppear * blink), MenuUI::TEXT_TITLE_PROMPT, 2.0f * s);

	// ---- 開発用の行き来（調整用の構成 ENABLE_DEBUG_UI だけに出す）----
#ifdef ENABLE_DEBUG_UI
	ImGui::SetNextWindowPos(ImVec2(16.0f, screen.y - 16.0f), ImGuiCond_Always, ImVec2(0.0f, 1.0f));
	ImGui::Begin("Debug", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse);
	if (ImGui::Button("Weapon Test", ImVec2(200.0f, 28.0f)))
	{
		GetISceneChanger()->ChangeScene(SceneType::WeaponTest);
	}
	ImGui::End();
#endif
}

void TitleScene::OnUpdate(uint64_t delta)
{
	const float deltaSeconds = (std::min)(static_cast<float>(delta) / 1000000.0f, MAX_FRAME_SECONDS);
	m_ElapsedTime += deltaSeconds;

	// ---- 射撃の演出を進める ----
	if (m_Phase == ShotPhase::Waiting && m_ElapsedTime >= FIRE_TIME)
	{
		FireShot();
	}
	else if (m_Phase == ShotPhase::Flying && m_Track)
	{
		if (m_Track->ended)
		{
			// 弾が、的に当たって消えた（当たった位置は、光の筋と共有する情報に入っている）。カメラが寄って止まり、ロゴが広がり始める
			m_Bullet = nullptr;	// 消えた弾を、指さないように
			m_BotPresent = (m_Bot != nullptr);	// Bot が倒れて消えるまで、スローモーション
			m_FirstPerson = false;
			if (m_Barrel)
			{
				m_Barrel->Destroy();
				m_Barrel = nullptr;
			}
			m_HitPos = m_Track->headPos;
			m_SettleStartPos = m_CameraPos;
			m_SettleTimer = 0.0f;
			// ロゴの時間を数え始めるのは、Bot が倒れて消えてから（Bot を使わない時は、着弾から）
			m_RevealTime = (m_Bot != nullptr) ? -1.0f : 0.0f;
			m_Phase = ShotPhase::Settling;
		}
		else if (m_Bullet != nullptr && (m_Track->headPos - m_ShooterPos).Dot(m_FireDir) >= BULLET_SLOW_DISTANCE)
		{
			// 最初の数メートルだけ遅く飛び、BULLET_SLOW_DISTANCE を過ぎた瞬間に、急に速くなる
			m_Bullet->SetSpeed(BULLET_SPEED);
			m_Bullet = nullptr;

			// 同時に、一人称の画面から、横のカメラへ切り替える（銃口は消す）。横のカメラは、弾と同じ速さで進んでいた形から始める
			m_FirstPerson = false;
			m_FlyTime = BULLET_SLOW_DISTANCE / BULLET_START_SPEED;
			if (m_Barrel)
			{
				m_Barrel->Destroy();
				m_Barrel = nullptr;
			}
		}
	}

	// 着弾のあと、Bot がまだ残っているか（倒れ終わって消えたら、普通の速さに戻る）
	// ※ 消えたあとの Bot は、読まない。一覧の中に、同じ住所の、消えていない物が、まだあるかだけを調べる
	if (m_Phase == ShotPhase::Settling && m_BotPresent)
	{
		bool found = false;
		const GameObject* bot = m_Bot;
		DestroyObjectsIf([&found, bot](const GameObject& object)
			{
				if (&object == bot && !object.IsDestroyed())
				{
					found = true;
				}
				return false;	// 何も消さない（一覧を調べるだけ）
			});
		m_BotPresent = found;
		if (!found && m_RevealTime < 0.0f)
		{
			m_RevealTime = 0.0f;	// Bot が倒れて消えた。ここから、LOGO_DELAY 後に、ロゴが広がり始める
		}
	}

	if (m_RevealTime >= 0.0f)
	{
		if (m_Smoke)
		{
			m_Smoke->Start();	// ロゴの時間を数え始めたら、硝煙も流し始める
		}
		m_RevealTime += deltaSeconds;
	}

	CInputManager& input = CInputManager::GetInstance();

	// ※ Shift+ESC は、どのシーンからでもタイトルへ戻る開発用の操作（SceneManager）なので、Shift を押している間の ESC は、使わない
	const bool isShiftHeld = input.IsKeyPressed(DIK_LSHIFT) || input.IsKeyPressed(DIK_RSHIFT);
	const bool escTriggered = input.IsKeyTriggered(DIK_ESCAPE) && !isShiftHeld;

	// ---- 終了の確認 ----
	// ※ 確認を出している間は、クリックで「スタート」しない（メニューを、押しただけで、ゲームが始まらないように）
	if (m_QuitConfirm.IsOpen())
	{
		const int choice = m_QuitConfirm.TakeChoice();
		if (choice == 1)	// はい
		{
			Application::RequestQuit();
		}
		else if (choice == 0 || escTriggered)	// いいえ、または ESC：確認を閉じる
		{
			m_QuitConfirm.Close();
		}
		return;
	}

	// ESC で、終了の確認を出す
	if (escTriggered)
	{
		const char* items[2] = { MenuUI::TEXT_QUIT_NO, MenuUI::TEXT_QUIT_YES };
		m_QuitConfirm.Open(PopupMenu::Layout::CenterDialog, MenuUI::TEXT_QUIT_CONFIRM, items, 2, MenuUI::TEXT_QUIT_HINT);
		return;
	}

	// クリックか、Enter・スペースで、射撃訓練場へ進む（演出の途中でも、進める）
	bool clicked = input.IsMousePressed(CInputManager::MOUSE_LEFT);
#ifdef ENABLE_DEBUG_UI
	// 開発用のウィンドウ（Weapon Test のボタンなど）の上のクリックは、スタートにしない
	if (ImGui::GetIO().WantCaptureMouse)
	{
		clicked = false;
	}
#endif
	if (clicked
		|| input.IsKeyTriggered(DIK_RETURN)
		|| input.IsKeyTriggered(DIK_NUMPADENTER)
		|| input.IsKeyTriggered(DIK_SPACE))
	{
		GetISceneChanger()->ChangeScene(SceneType::Training);
	}
}

void TitleScene::OnPreDraw(uint64_t delta)
{
	// カメラを、弾の位置から決める。※ 弾は、このフレームの更新で動いたあとなので、描画の直前に、今の位置を見る
	// （更新の中で決めると、1フレーム前の弾を見ることになり、弾が、カメラより先に進んで見える）
	const float deltaSeconds = (std::min)(static_cast<float>(delta) / 1000000.0f, MAX_FRAME_SECONDS);
	UpdateCamera(deltaSeconds);

	m_Camera.SetPosition(m_CameraPos);
	m_Camera.SetLookat(m_CameraLookat);
	m_Camera.Draw();	// ビュー行列とプロジェクション行列を、描画に設定する

	// 光の筋・着弾の火花は、カメラの方を向く板。Player がいないので、ここのカメラを教える
	EffectViewSource::SetOverride(m_CameraPos, m_CameraLookat);
}

void TitleScene::OnDraw(uint64_t delta)
{
	(void)delta;

	m_Stage.Draw();
	m_Facility.Draw();
}

void TitleScene::OnFinalize()
{
	// 広場が登録した当たり判定を消す
	StageCollider::Clear();

	// 光の筋・火花のための、カメラの上書きをやめる（このあとは、Player のカメラを使う）
	EffectViewSource::ClearOverride();
	m_Track.reset();
}
