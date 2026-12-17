#include	"EnemyBot.h"
#include	"Player.h"
#include	"../system/CShader.h"
#include	"../system/CTexture.h"
#include	"../system/meshmanager.h"
#include	"../system/renderer.h"
#include	"../system/SoundManager.h"
#include	"EnemyBotTuning.h"
#include	"EnemyHealthBar.h"
#include	"../system/RandomEngine.h"
#include	<cassert>
#include	<cmath>
#include	<algorithm>
#ifdef ENABLE_DEBUG_UI
#include	"../system/C3DShape.h"
#endif

// staticメンバ変数の定義
CAnimationMeshBlender EnemyBot::s_Mesh;
CAnimationData EnemyBot::s_IdleData;
aiAnimation* EnemyBot::s_IdleAnim = nullptr;
CAnimationData EnemyBot::s_LeftStrafeData;
CAnimationData EnemyBot::s_RightStrafeData;
aiAnimation* EnemyBot::s_LeftStrafeAnim = nullptr;
aiAnimation* EnemyBot::s_RightStrafeAnim = nullptr;
CAnimationData EnemyBot::s_HitData;
aiAnimation* EnemyBot::s_HitAnim = nullptr;
CAnimationData EnemyBot::s_DeathData;
aiAnimation* EnemyBot::s_DeathAnim = nullptr;
std::vector<EnemyBot*> EnemyBot::s_enemies;

std::vector<EnemyBot*> EnemyBot::TakeEnemies()
{
	std::vector<EnemyBot*> taken = std::move(s_enemies);
	s_enemies.clear();
	return taken;
}

void EnemyBot::PutEnemies(std::vector<EnemyBot*> enemies)
{
	s_enemies = std::move(enemies);
}

void EnemyBot::LoadModel()
{
	// 1度だけ読み込むようにするためのフラグ
	static bool loaded = false;
	if (loaded)
	{
		return;
	}

	// ---- モデル（メッシュ＋ボーン構造）を読み込む ----
	// 11/24：Akai（Mixamo の Erika Archer）から、Mixamo の Y Bot（訓練用のダミー人形）に替えた。
	//   Y Bot は、材質が、色だけ（画像なし）なので、Akai の時のように、画像を手動で貼る処理は、要らない（FBX の材質の色が、そのまま出る）
	//   骨組みは、Akai と同じ Mixamo のもの（mixamorig:Hips〜）。高さは約180cm（cm単位）なので、拡大率 0.01 のまま、m（約1.8m）になる
	s_Mesh.Load(
		"assets/model/dummy/YBot.fbx",
		"assets/model/dummy");

	// ---- 待機モーションを読み込む ----
	// ※ Warrior Idle.fbx（Mixamo の「Warrior Idle」）には、体のモデルも入っている（With Skin で保存したため）が、ここでは、動き（骨の動き）だけを使う
	//   前に使っていた Idle.fbx は、足が前後に開いた構えた姿勢で、判定（足元の真上に立てた形）と、合わなかったので、やめた（ファイルは残してある）
	//   Warrior Idle は、足を左右に揃えて立ち、左右対称。最初のコマで、止めて使う
	s_IdleData.LoadAnimation(
		"assets/model/dummy/Warrior Idle.fbx",
		"Idle");
	s_IdleAnim = s_IdleData.GetAnimation("Idle", 0);
	assert(s_IdleAnim != nullptr);

	// ---- 横歩きを読み込む（11/30）----
	// Mixamo の「Left Strafe Walking」「Right Strafe Walking」（In Place）。Warrior Idle と同じく、体のモデルも入っているが、動きだけを使う
	// 長さは約1.03秒（31コマ）で、1回の再生で2歩。左と右は、ちょうど左右反転した動き
	s_LeftStrafeData.LoadAnimation(
		"assets/model/dummy/Left Strafe Walking.fbx",
		"LeftStrafe");
	s_LeftStrafeAnim = s_LeftStrafeData.GetAnimation("LeftStrafe", 0);
	assert(s_LeftStrafeAnim != nullptr);

	s_RightStrafeData.LoadAnimation(
		"assets/model/dummy/Right Strafe Walking.fbx",
		"RightStrafe");
	s_RightStrafeAnim = s_RightStrafeData.GetAnimation("RightStrafe", 0);
	assert(s_RightStrafeAnim != nullptr);

	// ---- 被弾の動きを読み込む（11/30）----
	// Mixamo の「Getting Hit」（約4.6秒）。始まりと終わりは、待機に近い立ち姿勢。一部分（調整パネルの範囲）だけを使う
	s_HitData.LoadAnimation(
		"assets/model/dummy/Getting Hit.fbx",
		"Hit");
	s_HitAnim = s_HitData.GetAnimation("Hit", 0);
	assert(s_HitAnim != nullptr);

	// ---- 倒れる動きを読み込む（12/1）----
	// Mixamo の「Dying Backwards」（約4.6秒）。後ろへ倒れる。一部分（調整パネルの範囲）だけを使う
	s_DeathData.LoadAnimation(
		"assets/model/dummy/Dying Backwards.fbx",
		"Death");
	s_DeathAnim = s_DeathData.GetAnimation("Death", 0);
	assert(s_DeathAnim != nullptr);

	// このメッシュで再生するモーションを、待機にしておく
	s_Mesh.SetCurentAnimation(s_IdleAnim);

	loaded = true;
}

void EnemyBot::Initialize()
{
	// 最大 HP は、調整パネルの値（11/30）
	m_MaxHP = GetTunedMaxHp();
	m_CurrentHP = m_MaxHP;

	// ストレイフの基準位置として、配置された初期位置を記憶する
	m_centerPos = GetSRT().pos;

	// 最初は、中心から右へ動き出す。最初に切り返す位置を、右側（0〜動ける範囲）から選ぶ
	m_strafeOffset = 0.0f;
	m_strafeSpeed = 0.0f;
	m_strafeMoveDirection = 1;
	m_strafeTarget = static_cast<float>(RandomEngine::tls().uniformReal(0.0, static_cast<double>((std::max)(EnemyBotTuning::Get().botStrafeRange, 0.0f))));

	// モデルとモーションを読み込む（初回のみ）
	LoadModel();

	// このインスタンス専用のボーン行列と、共有メッシュを結び付ける
	m_AnimObject.SetAnimationMesh(&s_Mesh);
	m_AnimObject.Init();

	// 最初の Update より前に弾が来ても当たるよう、待機の姿勢を一度計算して、当たり判定の骨の位置を決めておく（12/1）
	m_AnimObject.Update(0.0f);
	CaptureHitBones();

	// 弾が当たる敵を探せるよう、一覧に登録する
	s_enemies.push_back(this);
}

void EnemyBot::Update(uint64_t delta)
{
	float deltaSeconds = static_cast<float>(delta) / 1000000.0f;

	// ---- 倒れる動きの途中：動かず、向きも変えず、倒れる動きだけを進める（12/1）----
	if (m_isDying)
	{
		UpdateDeath(deltaSeconds);
		return;
	}

	// ---- 最大 HP が、調整パネルで変わったら、新しい最大 HP の満タンに戻す（11/30、ユーザーの選択）----
	const int tunedMaxHp = GetTunedMaxHp();
	if (tunedMaxHp != m_MaxHP && IsAlive())
	{
		m_MaxHP = tunedMaxHp;
		m_CurrentHP = m_MaxHP;
	}

	// ---- 累計のダメージ（ダメージ数字）：最後に当ててから、一定の時間がたったら、0 に戻す ----
	if (m_damageComboTotal > 0)
	{
		m_damageComboTimer += deltaSeconds;
		if (m_damageComboTimer >= EnemyBotTuning::Get().damageNumberResetSeconds)
		{
			m_damageComboTotal = 0;
			m_damageComboTimer = 0.0f;
		}
	}

	// 向く先：指定があれば、その位置（タイトル画面。12/9）。無ければ、プレイヤー
	Player* player = m_hasLookTarget ? nullptr : Player::GetInstance();
	if (player == nullptr && !m_hasLookTarget)
	{
		// 動かないので、待機の姿勢
		UpdateAnimation(deltaSeconds, 0.0f);
		return;
	}

	// ---- プレイヤーの方向を求める（XZ平面のみ）----
	Vector3 toPlayer = (m_hasLookTarget ? m_lookTarget : player->GetSRT().pos) - m_centerPos;
	toPlayer.y = 0.0f;

	// 真上・真下などプレイヤー方向が定まらない場合は何もしない（動かないので、待機の姿勢）
	if (toPlayer.LengthSquared() < 1e-6f)
	{
		UpdateAnimation(deltaSeconds, 0.0f);
		return;
	}
	toPlayer.Normalize();

	// ---- ストレイフ移動 ----
	// プレイヤー方向に対して垂直な軸（左右方向）に、台形の動き（加速→一定の速さ→減速）で行き来する（11/30。前はサイン波）
	// ※追いかけない＝m_centerPosは動かさず、ここからの左右オフセットだけで表現する
	Vector3 rightAxis(toPlayer.z, 0.0f, -toPlayer.x);
	// ※ 動かない設定（m_stationary）の時は、動きを進めず、基準位置のままにする
	const float lateralVelocity = m_stationary ? 0.0f : UpdateStrafeMovement(deltaSeconds);
	const float offset = m_stationary ? 0.0f : m_strafeOffset;
	Vector3 newPos = m_centerPos + rightAxis * offset;
	SetPosition(newPos);

	// ---- 横歩きの動き（11/30）----
	// 横に動く速さ（m/秒）の＋は、rightAxis の向き（Bot から見て右）
	// ※ 素材の確認：rightAxis の向きに動いている時に、Right Strafe Walking の足の動き（地面についた足が、反対へ下がる）と合う
	UpdateAnimation(deltaSeconds, lateralVelocity);

	// ---- プレイヤーの方を向く（Y軸回転のみ）----
	float yaw = atan2f(toPlayer.x, toPlayer.z);
	SRT srt = GetSRT();
	srt.rot.y = yaw;
	SetSRT(srt);
}

int EnemyBot::GetTunedMaxHp()
{
	return (std::max)(static_cast<int>(lroundf(EnemyBotTuning::Get().botMaxHp)), 1);
}

float EnemyBot::UpdateStrafeMovement(float deltaSeconds)
{
	// 時間が進んでいない時（止まっている時）は、動かさない
	if (deltaSeconds <= 0.0f)
	{
		return static_cast<float>(m_strafeMoveDirection) * m_strafeSpeed;
	}

	const EnemyBotTuningValues& tuning = EnemyBotTuning::Get();
	const float cruiseSpeed = (std::max)(tuning.enemyStrafeSpeed, 0.01f);
	const float accelSeconds = (std::max)(tuning.enemyStrafeAccelSeconds, 0.001f);
	const float accel = cruiseSpeed / accelSeconds;	// 加速度（m/秒²）。減速も同じ

	// 進む向きに、切り返す位置まで、あとどれだけあるか
	const float remaining = (std::max)((m_strafeTarget - m_strafeOffset) * static_cast<float>(m_strafeMoveDirection), 0.0f);

	// ---- 速さ：加速して、一定の速さで止める。ただし、残りの距離で止まれる速さ（√(2×加速度×残り)）を超えない ----
	// → 切り返す位置の手前で、加速と同じ時間をかけて減速し、ちょうどその位置で止まる。
	//   片道が短くて、一定の速さに届かない時は、届く前に減速を始める
	float speed = (std::min)(m_strafeSpeed + accel * deltaSeconds, cruiseSpeed);
	speed = (std::min)(speed, sqrtf(2.0f * accel * remaining));
	const float step = speed * deltaSeconds;

	// ---- 切り返す位置に着いた：止まって、向きを変え、次に切り返す位置を、中心の反対側から選ぶ ----
	if (step >= remaining)
	{
		const float velocity = static_cast<float>(m_strafeMoveDirection) * (remaining / deltaSeconds);
		m_strafeOffset = m_strafeTarget;
		m_strafeSpeed = 0.0f;
		m_strafeMoveDirection = -m_strafeMoveDirection;
		// 次の位置：これから進む向きの側（中心から 0〜動ける範囲）。最短の距離は決めない（11/30、ユーザーの選択）
		const float distance = static_cast<float>(RandomEngine::tls().uniformReal(0.0, static_cast<double>((std::max)(tuning.botStrafeRange, 0.0f))));
		m_strafeTarget = static_cast<float>(m_strafeMoveDirection) * distance;
		return velocity;
	}

	m_strafeOffset += static_cast<float>(m_strafeMoveDirection) * step;
	m_strafeSpeed = speed;
	return static_cast<float>(m_strafeMoveDirection) * speed;
}

void EnemyBot::UpdateDeath(float deltaSeconds)
{
	const EnemyBotTuningValues& tuning = EnemyBotTuning::Get();

	// ---- 倒された瞬間の姿勢を、保存する（最初の1回だけ）----
	// 直前のフレームと同じ作り方（待機・横歩き・被弾の割合と再生位置）で、骨ごとの姿勢を作る
	if (!m_deathPoseCaptured)
	{
		const aiAnimation* strafeAnim = (m_strafeAnimDirection > 0) ? s_RightStrafeAnim : s_LeftStrafeAnim;
		s_Mesh.SetFromAnimation(s_IdleAnim, false);
		s_Mesh.SetToAnimation(m_lastPoseMoving ? strafeAnim : s_IdleAnim, true);
		s_Mesh.SetBlendrate(m_lastStrafeRate);
		s_Mesh.SetOverlayAnimation(s_HitAnim);
		s_Mesh.SetOverlayRate(m_lastHitRate);
		s_Mesh.BuildBlendedPose(0.0f, m_lastStrafeFrame, m_lastHitFrame, m_deathStartPose);
		m_deathPoseCaptured = true;
	}

	// ---- 倒れる長さ・切り替えの割合・倒れる動きの再生位置 ----
	const float speed = (std::max)(tuning.botDeathPlaybackSpeed, 0.01f);
	const float length = (std::max)(tuning.botDeathRangeEnd - tuning.botDeathRangeStart, 0.0f) / speed;	// 倒れる長さ（秒）
	const float rate = (tuning.botDeathBlendSeconds > 0.0f) ? (std::min)(m_deathTime / tuning.botDeathBlendSeconds, 1.0f) : 1.0f;
	const float ticksPerSecond = (s_DeathAnim->mTicksPerSecond > 0.0) ? static_cast<float>(s_DeathAnim->mTicksPerSecond) : 30.0f;
	const float frame = (tuning.botDeathRangeStart + (std::min)(m_deathTime, length) * speed) * ticksPerSecond;

	// 保存した姿勢 ×（1 − 割合）＋ 倒れる動きの姿勢 × 割合（体全体）
	m_AnimObject.UpdateFromPoseAndAnimation(m_deathStartPose, s_DeathAnim, frame, rate);
	CaptureHitBones();	// 倒れている間は弾が当たらないが、判定の表示を、倒れる姿勢に合わせるため

	// ---- 倒れ終わったら、すぐ消える ----
	m_deathTime += deltaSeconds;
	if (m_deathTime >= length)
	{
		Destroy();
	}
}

bool EnemyBot::GetHitReaction(float& outRate, float& outFrame) const
{
	outRate = 0.0f;
	outFrame = 0.0f;
	if (m_hitReactTime < 0.0f || s_HitAnim == nullptr)
	{
		return false;
	}

	const EnemyBotTuningValues& tuning = EnemyBotTuning::Get();
	const float speed = (std::max)(tuning.botHitPlaybackSpeed, 0.01f);
	const float length = (tuning.botHitRangeEnd - tuning.botHitRangeStart) / speed;	// 反応の長さ（秒）
	if (length <= 0.0f || m_hitReactTime >= length)
	{
		return false;
	}

	// 割合：混ぜ始めの時間で一番強くなり、最後の戻りの時間で 0 へ戻る（両方が重なる時は、小さい方）
	float rate = 1.0f;
	if (tuning.botHitFadeInSeconds > 0.0f)
	{
		rate = (std::min)(rate, m_hitReactTime / tuning.botHitFadeInSeconds);
	}
	if (tuning.botHitFadeOutSeconds > 0.0f)
	{
		rate = (std::min)(rate, (length - m_hitReactTime) / tuning.botHitFadeOutSeconds);
	}
	outRate = (std::max)(rate, 0.0f) * (std::min)((std::max)(tuning.botHitBlendMax, 0.0f), 1.0f);

	// 被弾の動きの再生位置：範囲の始め ＋ 経過時間 × 速さ（秒）を、tick に直す
	const float ticksPerSecond = (s_HitAnim->mTicksPerSecond > 0.0) ? static_cast<float>(s_HitAnim->mTicksPerSecond) : 30.0f;
	outFrame = (tuning.botHitRangeStart + m_hitReactTime * speed) * ticksPerSecond;
	return true;
}

void EnemyBot::UpdateAnimation(float deltaSeconds, float lateralVelocity)
{
	const float speed = fabsf(lateralVelocity);

	// ---- 待機と混ぜる割合：速さに比例（一定の速さで進む間は 1 ＝ 横歩き 100%、切り返す瞬間は 0 ＝ 待機 100%）----
	const EnemyBotTuningValues& tuning = EnemyBotTuning::Get();
	const float maxSpeed = tuning.enemyStrafeSpeed;
	const float blendRate = (maxSpeed > 0.0f) ? (std::min)(speed / maxSpeed, 1.0f) : 0.0f;

	// ---- 向き：変わったら、横歩きを、最初のコマから始める ----
	// 向きが変わるのは、速さが 0 になる瞬間（切り返す位置）なので、その時の姿勢は、ほぼ待機 100%。入れ替えは、見えない
	const int direction = (lateralVelocity > 0.0f) ? 1 : ((lateralVelocity < 0.0f) ? -1 : 0);
	if (direction != 0 && direction != m_strafeAnimDirection)
	{
		m_strafeAnimDirection = direction;
		m_strafeAnimFrame = 0.0f;
	}

	// ---- 被弾の反応：今の割合と再生位置。その後、時間を進め、戻り切ったら終わる（次の反応を受け付ける）----
	float hitRate = 0.0f;
	float hitFrame = 0.0f;
	const bool hitActive = GetHitReaction(hitRate, hitFrame);
	if (m_hitReactTime >= 0.0f)
	{
		m_hitReactTime = hitActive ? (m_hitReactTime + deltaSeconds) : -1.0f;
	}

	// ---- 動いていなくて、反応もしていない時：今まで通り、待機の最初のコマの姿勢（混ぜる計算をしない分、軽い）----
	const bool moving = (blendRate > 0.0f && m_strafeAnimDirection != 0);
	if (!moving && hitRate <= 0.0f)
	{
		m_AnimObject.Update(0.0f);
		CaptureHitBones();
		// 倒された時に、この姿勢（待機の最初のコマ）を作り直せるよう、覚える（12/1）
		m_lastPoseMoving = false;
		m_lastStrafeRate = 0.0f;
		m_lastStrafeFrame = 0.0f;
		m_lastHitRate = 0.0f;
		m_lastHitFrame = 0.0f;
		return;
	}

	// ---- 待機（最初のコマで止めたまま）と、今の向きの横歩きを、割合で混ぜ、さらに被弾の反応を、割合で混ぜる（体全体）----
	// メッシュは全ての Bot で共有しているので、この Bot の状態（動き・割合）を、計算の直前に、全部設定し直す。
	// 計算した姿勢（ボーン行列）は、この Bot の m_AnimObject に写されるので、次の Bot が設定を変えても、影響しない
	// ※ 動いていない時は、横歩きの代わりに待機を、割合 0 で入れる（待機の姿勢に、被弾の反応だけを混ぜる）
	const aiAnimation* strafeAnim = (m_strafeAnimDirection > 0) ? s_RightStrafeAnim : s_LeftStrafeAnim;
	s_Mesh.SetFromAnimation(s_IdleAnim, false);
	s_Mesh.SetToAnimation(moving ? strafeAnim : s_IdleAnim, true);
	s_Mesh.SetBlendrate(moving ? blendRate : 0.0f);
	s_Mesh.SetOverlayAnimation(s_HitAnim);
	s_Mesh.SetOverlayRate(hitRate);
	m_AnimObject.BlendUpdateAt(0.0f, moving ? m_strafeAnimFrame : 0.0f, hitFrame);
	CaptureHitBones();

	// 倒された時に、この姿勢を作り直せるよう、作り方を覚える（12/1）
	m_lastPoseMoving = moving;
	m_lastStrafeRate = moving ? blendRate : 0.0f;
	m_lastStrafeFrame = moving ? m_strafeAnimFrame : 0.0f;
	m_lastHitRate = hitRate;
	m_lastHitFrame = hitFrame;

	if (!moving)
	{
		return;
	}

	// ---- 横歩きの再生位置を進める：再生の速さ ＝ 横に動く速さ ÷ 動きに合う速さ（上限なし）----
	const float ticksPerSecond = (strafeAnim->mTicksPerSecond > 0.0) ? static_cast<float>(strafeAnim->mTicksPerSecond) : 30.0f;
	m_strafeAnimFrame += deltaSeconds * ticksPerSecond * (speed / (std::max)(tuning.botStrafeAnimMatchSpeed, 0.01f));

	// 長さを超えたら、先頭へ戻す（ループ。値が大きくなり続けないように）
	const float duration = static_cast<float>(strafeAnim->mDuration);
	if (duration > 0.0f && m_strafeAnimFrame >= duration)
	{
		m_strafeAnimFrame = fmodf(m_strafeAnimFrame, duration);
	}
}

void EnemyBot::Draw(uint64_t delta)
{
	(void)delta;

	// 描画用のワールド行列を、位置・向き・拡大率から作る
	// ※ モデルの正面の向きを合わせる回転(MODEL_YAW_OFFSET)を加える
	SRT srt{};
	srt.pos = GetSRT().pos;
	srt.rot.y = GetSRT().rot.y + MODEL_YAW_OFFSET;
	srt.scale = Vector3(MODEL_SCALE, MODEL_SCALE, MODEL_SCALE);

	Matrix4x4 worldmtx = srt.GetMatrix();
	Renderer::SetWorldMatrix(&worldmtx);

	// ボーンによる変形（スキニング）に対応したシェーダーを使う（腕と同じ）
	// ※ 腕（Arms::Init）と同じシェーダーを使うため、登録名も同じ「ShaderViewModelAnim」にして共有する。
	//   別名で作ると、同じHLSLをもう一度コンパイルすることになり（約0.7秒）、
	//   しかも最初の描画の時に作るため、ゲーム開始直後に画面が止まっていた
	if (ShaderManager::Get<CShader>("ShaderViewModelAnim") == nullptr)
	{
		std::unique_ptr<CShader> shader = std::make_unique<CShader>();
		shader->Create(
			"shader/vertexLightingOneSkinVS.hlsl",
			"shader/vertexLightingPS.hlsl"
		);
		ShaderManager::Register<CShader>("ShaderViewModelAnim", std::move(shader));
	}
	ShaderManager::Get<CShader>("ShaderViewModelAnim")->SetGPU();

	// ボーン行列をGPUへ反映して、メッシュを描画する
	m_AnimObject.Draw();
}

void EnemyBot::DrawLate(uint64_t delta)
{
	(void)delta;

#ifdef ENABLE_DEBUG_UI
	// ---- 当たり判定の形を、半透明の塗りつぶしで表示する（見た目と判定が合っているか確認するため）----
	// ステージを描いた後（DrawLate）に、奥行きの判定はするが書き込みはしない形で描く
	// （先に描くと、奥にあるステージに隠れたり、モデルを隠したりしてしまう）
	Renderer::SetDepthWriteEnable(false);
	Renderer::SetBlendState(BS_ALPHABLEND);

	// 弾の判定（Raycast）と同じ形を、骨に合わせた位置・傾きで描く（12/1）
	HitShapes shapes;
	BuildHitShapes(shapes);

	// 頭：球
	Sphere headShape(shapes.headRadius);
	SRT headSrt{};
	headSrt.pos = shapes.headCenter;
	headShape.Draw(headSrt, Color(1.0f, 0.2f, 0.2f, 0.35f));

	// 胴・腕・足：カプセル。形は、原点から上（+Y）へ、長さぶん伸びるので、+Y を軸の向き（a→b）へ回し、a へ動かす
	const Color bodyColor(1.0f, 1.0f, 0.2f, 0.35f);
	const Color legsColor(0.2f, 1.0f, 0.2f, 0.35f);
	for (const HitCapsule& cap : shapes.capsules)
	{
		Vector3 axisY = cap.b - cap.a;
		const float length = axisY.Length();
		if (length < 1e-4f)
		{
			continue;
		}
		axisY /= length;
		// axisY と平行でない向きを1つ選び、それと直交する X・Z を作る（行が X・Y・Z・位置の、回転＋移動の行列）
		const Vector3 ref = (fabsf(axisY.x) < 0.9f) ? Vector3(1.0f, 0.0f, 0.0f) : Vector3(0.0f, 0.0f, 1.0f);
		Vector3 axisX = axisY.Cross(ref);
		axisX.Normalize();
		const Vector3 axisZ = axisX.Cross(axisY);
		const Matrix4x4 mtx(
			axisX.x, axisX.y, axisX.z, 0.0f,
			axisY.x, axisY.y, axisY.z, 0.0f,
			axisZ.x, axisZ.y, axisZ.z, 0.0f,
			cap.a.x, cap.a.y, cap.a.z, 1.0f);
		Capsule shape(cap.radius, length);
		shape.Draw(mtx, (cap.part == EnemyHitPart::Legs) ? legsColor : bodyColor);
	}

	Renderer::SetDepthWriteEnable(true);
#endif
}

void EnemyBot::Finalize()
{
	// ダメージ数字が、この Bot を指したままにならないよう、知らせる
	EnemyHealthBar::NotifyRemoved(this);

	// 敵の一覧から外す
	s_enemies.erase(std::remove(s_enemies.begin(), s_enemies.end(), this), s_enemies.end());
}

// ---- 当たり判定の計算（このファイル内だけで使う）----

// 線分（p→q）と球（中心center、半径radius）の交差。当たれば、線分上の位置t（0〜1）を返す
// ※ 始点がすでに球の内側にある時は、t=0（始点）で当たりとする
static bool SegmentSphere(const Vector3& p, const Vector3& q, const Vector3& center, float radius, float& outT)
{
	const Vector3 d = q - p;
	const Vector3 m = p - center;
	const float a = d.Dot(d);
	const float b = m.Dot(d);
	const float c = m.Dot(m) - radius * radius;

	// 始点が球の内側
	if (c <= 0.0f)
	{
		outT = 0.0f;
		return true;
	}
	// 球から遠ざかる向きに進んでいる、または動いていない
	if (a < 1e-12f || b >= 0.0f)
	{
		return false;
	}

	const float discr = b * b - a * c;
	if (discr < 0.0f)
	{
		return false;
	}

	const float t = (-b - sqrtf(discr)) / a;
	if (t < 0.0f || t > 1.0f)
	{
		return false;
	}
	outT = t;
	return true;
}

// 線分（sa→sb）とカプセル（軸の両端p→q、半径r）の交差。当たれば、線分上の位置t（0〜1）を返す
// カプセル ＝「軸の両端の間の、円柱の側面」＋「両端の球」。3つを調べ、一番手前を選ぶ
// ※ 12/1：前は、円柱の側面と、端の平らな面だけを調べていた（端の丸みの、端の面より外側に、当たらなかった）。
//   判定を骨に合わせ、上腕と前腕などを関節でつないだので、肘や膝を曲げた時に、外側の角に隙間ができないよう、正しいカプセルにした
// ※ 始点が、円柱の部分の内側にある時は、側面では当てない（前と同じ。弾は敵の外から飛んでくるため）。
//   端の球の内側にある時は、SegmentSphere と同じく、始点（t=0）で当たる
static bool SegmentCapsule(const Vector3& sa, const Vector3& sb, const Vector3& p, const Vector3& q, float r, float& outT)
{
	bool hit = false;
	float bestT = 0.0f;

	// ---- 円柱の側面（軸の両端の間だけ）----
	// 軸からの距離が r になる、線分上の位置を求める（Ericson「Real-Time Collision Detection」の線分と円柱の式）
	const Vector3 d = q - p;
	const Vector3 m = sa - p;
	const Vector3 n = sb - sa;
	const float md = m.Dot(d);
	const float nd = n.Dot(d);
	const float dd = d.Dot(d);
	const float nn = n.Dot(n);
	const float mn = m.Dot(n);
	const float a = dd * nn - nd * nd;	// 0 に近い ＝ 線分が軸と平行（側面には当たらない。端の球で調べる）
	if (dd > 1e-12f && a > 1e-8f)
	{
		const float k = m.Dot(m) - r * r;
		const float c = dd * k - md * md;	// 負 ＝ 始点が、無限に長い円柱の内側
		const float b = dd * mn - nd * md;
		const float discr = b * b - a * c;
		if (c > 0.0f && discr >= 0.0f)
		{
			const float t = (-b - sqrtf(discr)) / a;
			const float along = md + t * nd;	// 当たった点の、軸方向の位置（0〜dd の間なら、両端の間）
			if (t >= 0.0f && t <= 1.0f && along >= 0.0f && along <= dd)
			{
				hit = true;
				bestT = t;
			}
		}
	}

	// ---- 両端の球 ----
	const Vector3 ends[2] = { p, q };
	for (const Vector3& center : ends)
	{
		float t = 0.0f;
		if (SegmentSphere(sa, sb, center, r, t) && (!hit || t < bestT))
		{
			hit = true;
			bestT = t;
		}
	}

	if (hit)
	{
		outT = bestT;
	}
	return hit;
}

void EnemyBot::CaptureHitBones()
{
	// 並びは、HitBone と同じ（Mixamo の骨の名前）
	static const std::string names[HB_Count] =
	{
		"mixamorig:Hips", "mixamorig:Spine2", "mixamorig:Neck", "mixamorig:Head",
		"mixamorig:LeftArm", "mixamorig:LeftForeArm", "mixamorig:LeftHand",
		"mixamorig:RightArm", "mixamorig:RightForeArm", "mixamorig:RightHand",
		"mixamorig:LeftUpLeg", "mixamorig:LeftLeg", "mixamorig:LeftFoot",
		"mixamorig:RightUpLeg", "mixamorig:RightLeg", "mixamorig:RightFoot",
	};
	// 共有メッシュには、直前に姿勢を計算した Bot（＝自分）の骨が入っている。骨の行列の位置の成分を写す
	for (int i = 0; i < HB_Count; ++i)
	{
		const Matrix4x4 m = s_Mesh.GetBoneWorldMatrix(names[i]);
		m_hitBoneLocal[i] = Vector3(m._41, m._42, m._43);
	}
}

void EnemyBot::BuildHitShapes(HitShapes& out) const
{
	// モデルの空間から、ワールドへ直す行列（描画と同じ：拡大率・向き（＋正面を合わせる回転）・位置）
	SRT srt{};
	srt.pos = GetSRT().pos;
	srt.rot.y = GetSRT().rot.y + MODEL_YAW_OFFSET;
	srt.scale = Vector3(MODEL_SCALE, MODEL_SCALE, MODEL_SCALE);
	const Matrix4x4 toWorld = srt.GetMatrix();

	Vector3 w[HB_Count];
	for (int i = 0; i < HB_Count; ++i)
	{
		w[i] = Vector3::Transform(m_hitBoneLocal[i], toWorld);
	}

	const EnemyBotTuningValues& tuning = EnemyBotTuning::Get();

	// 頭：頭の骨から、首→頭の向きへ、HEAD_CENTER_OFFSET 先が中心（向きが求まらない時は、真上）
	Vector3 headDir = w[HB_Head] - w[HB_Neck];
	if (headDir.LengthSquared() < 1e-8f)
	{
		headDir = Vector3(0.0f, 1.0f, 0.0f);
	}
	headDir.Normalize();
	out.headCenter = w[HB_Head] + headDir * HEAD_CENTER_OFFSET;
	out.headRadius = tuning.botHitboxHeadRadius;

	// 胴・腕（胴の扱い）・足（足の扱い）
	const HitCapsule capsules[HIT_CAPSULE_COUNT] =
	{
		{ w[HB_Hips],           w[HB_Spine2],         tuning.botHitboxBodyRadius,     EnemyHitPart::Body },
		{ w[HB_LeftArm],        w[HB_LeftForeArm],    tuning.botHitboxUpperArmRadius, EnemyHitPart::Body },
		{ w[HB_LeftForeArm],    w[HB_LeftHand],       tuning.botHitboxForeArmRadius,  EnemyHitPart::Body },
		{ w[HB_RightArm],       w[HB_RightForeArm],   tuning.botHitboxUpperArmRadius, EnemyHitPart::Body },
		{ w[HB_RightForeArm],   w[HB_RightHand],      tuning.botHitboxForeArmRadius,  EnemyHitPart::Body },
		{ w[HB_LeftUpLeg],      w[HB_LeftLeg],        tuning.botHitboxThighRadius,    EnemyHitPart::Legs },
		{ w[HB_LeftLeg],        w[HB_LeftFoot],       tuning.botHitboxShinRadius,     EnemyHitPart::Legs },
		{ w[HB_RightUpLeg],     w[HB_RightLeg],       tuning.botHitboxThighRadius,    EnemyHitPart::Legs },
		{ w[HB_RightLeg],       w[HB_RightFoot],      tuning.botHitboxShinRadius,     EnemyHitPart::Legs },
	};
	for (int i = 0; i < HIT_CAPSULE_COUNT; ++i)
	{
		out.capsules[i] = capsules[i];
	}
}

bool EnemyBot::Raycast(const Vector3& from, const Vector3& to, EnemyBotHit& outHit) const
{
	const Vector3 seg = to - from;

	bool found = false;
	float bestT = 0.0f;
	EnemyHitPart bestPart = EnemyHitPart::Body;
	Vector3 bestNormal(0.0f, 1.0f, 0.0f);

	// 判定の形（骨に合わせた、今の位置。12/1）
	HitShapes shapes;
	BuildHitShapes(shapes);

	// 頭（球）
	{
		float t = 0.0f;
		if (SegmentSphere(from, to, shapes.headCenter, shapes.headRadius, t))
		{
			found = true;
			bestT = t;
			bestPart = EnemyHitPart::Head;
			Vector3 n = (from + seg * t) - shapes.headCenter;
			n.Normalize();
			bestNormal = n;
		}
	}

	// 胴・腕・足（カプセル）：同じ手順で調べ、一番手前を選ぶ
	for (const HitCapsule& cap : shapes.capsules)
	{
		float t = 0.0f;
		if (SegmentCapsule(from, to, cap.a, cap.b, cap.radius, t) && (!found || t < bestT))
		{
			found = true;
			bestT = t;
			bestPart = cap.part;

			// 当たった点から、軸上の一番近い点へ向かう向きの逆が、面の外向きの法線
			const Vector3 hitPos = from + seg * t;
			const Vector3 axis = cap.b - cap.a;
			const float axisLenSq = axis.Dot(axis);
			float s = (axisLenSq > 1e-8f) ? (hitPos - cap.a).Dot(axis) / axisLenSq : 0.0f;
			s = std::max(0.0f, std::min(1.0f, s));
			Vector3 n = hitPos - (cap.a + axis * s);
			n.Normalize();
			bestNormal = n;
		}
	}

	if (!found)
	{
		return false;
	}

	outHit.part = bestPart;
	outHit.position = from + seg * bestT;
	outHit.normal = bestNormal;
	outHit.t = bestT;
	return true;
}

GM31::GE::Collision::BoundingBoxAABB EnemyBot::GetSolidAABB() const
{
	// 足元の中心（GetSRT().pos）から、上へ SOLID_HEIGHT、前後左右へ SOLID_HALF_WIDTH の箱
	const Vector3 base = GetSRT().pos;

	GM31::GE::Collision::BoundingBoxAABB box;
	box.min = Vector3(base.x - SOLID_HALF_WIDTH, base.y, base.z - SOLID_HALF_WIDTH);
	box.max = Vector3(base.x + SOLID_HALF_WIDTH, base.y + SOLID_HEIGHT, base.z + SOLID_HALF_WIDTH);
	return box;
}

void EnemyBot::AppendSolidBoxes(std::vector<GM31::GE::Collision::BoundingBoxAABB>& out)
{
	for (const EnemyBot* enemy : s_enemies)
	{
		// 倒れる動きの途中の敵は、プレイヤーを押し戻さない（12/1）
		if (!enemy->IsAlive())
		{
			continue;
		}
		out.push_back(enemy->GetSolidAABB());
	}
}

bool EnemyBot::RaycastAll(const Vector3& from, const Vector3& to, EnemyBotHit& outHit, EnemyBot** outEnemy)
{
	bool found = false;
	for (EnemyBot* enemy : s_enemies)
	{
		// 倒れる動きの途中の敵には、弾は当たらない（すり抜ける）（12/1）
		if (!enemy->IsAlive())
		{
			continue;
		}
		EnemyBotHit hit;
		if (enemy->Raycast(from, to, hit) && (!found || hit.t < outHit.t))
		{
			outHit = hit;
			*outEnemy = enemy;
			found = true;
		}
	}
	return found;
}

void EnemyBot::TakeDamage(int amount, bool isHeadshot)
{
	// 倒れる動きの途中（もう HP が 0）は、何もしない（12/1）
	if (!IsAlive())
	{
		return;
	}

	// 累計のダメージ（ダメージ数字）に足す。実際に減った HP の分だけ（残りの HP を超えた分は、足さない）
	const int applied = (std::min)(amount, (std::max)(m_CurrentHP, 0));
	if (m_showDamageNumber)
	{
		m_damageComboTotal += applied;
	}
	m_damageComboTimer = 0.0f;
	// ダメージ数字の色は、一番新しい命中に合わせる（倒した時の NotifyKilled より前に、覚えておく）
	m_lastHitHeadshot = isHeadshot;

	m_CurrentHP -= amount;
	m_hitCount++;
	if (isHeadshot)
	{
		m_headshotCount++;
	}

	// ---- 被弾の反応を始める（11/30）。反応の途中（戻り切るまで）は、始め直さない ----
	if (m_hitReactTime < 0.0f)
	{
		m_hitReactTime = 0.0f;
	}

	// HPが0以下になったら消滅する
	if (m_CurrentHP <= MIN_HP)
	{
		m_CurrentHP = MIN_HP;
		SoundManager::PlaySE(SoundManager::SEType::Kill);	// キル音
		EnemyHealthBar::NotifyKilled(this);	// ダメージ数字は、Bot が消えても、その場に少し残してから消す
		if (m_killCounter != nullptr)
		{
			m_killCounter->AddKillCount();
		}
		// すぐには消さず、倒れる動きを始める。倒れ終わったら、UpdateDeath で消える（12/1）
		m_isDying = true;
		m_deathTime = 0.0f;
		m_deathPoseCaptured = false;
	}
}
