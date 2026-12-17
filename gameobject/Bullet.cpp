#include "Bullet.h"

#include "TargetBoard.h"
#include "EnemyBot.h"
#include "Player.h"
#include "../system/SoundManager.h"
#include "../system/meshmanager.h"
#include "../system/CShader.h"
#include "../system/CTexture.h"
#include "../system/renderer.h"
#include "../system/collision.h"
#include "../system/StageCollider.h"	// 弾とステージ（床・壁・天井）の当たり判定
#include "../system/IObjectSpawner.h"	// 着弾エフェクトを生成するための窓口
#include "ImpactEffect.h"				// 壁・床に当たった時に出す着弾エフェクト
#include "BloodSplatter.h"				// 敵に当たった時に飛び散る血
#include "BulletDecal.h"				// 壁・床に当たった時に残す弾痕

// staticメンバ変数の定義
Vector3 Bullet::s_debugStartPos{};
Vector3 Bullet::s_debugLastPos{};
bool Bullet::s_debugRecording = false;
const Bullet* Bullet::s_debugTrackedBullet = nullptr;
Vector3 Bullet::s_debugVelocity{};

void Bullet::Setup(
	const Vector3& origin,
	const Vector3& direction,
	float speed,
	int normaldamage,
	float headshotMultiplier,
	float legsMultiplier,
	float lifetimeSeconds,
	IObjectSpawner* spawner)
{
	SetPosition(origin);
	m_Spawner = spawner;	// 壁・床に当たった時に、着弾エフェクトを生成するために使う
	m_velocity = direction * speed;
	m_NormalDamage = normaldamage;
	m_HeadshotMultiplier = headshotMultiplier;
	m_LegsMultiplier = legsMultiplier;
	m_remainingLifetime = lifetimeSeconds;

	s_debugStartPos = origin;
	s_debugTrackedBullet = this;	// 今回発射したこの弾だけを追跡対象にする
	s_debugRecording = true;
	s_debugVelocity = m_velocity;	// 実際に格納された値をそのままデバッグ表示用に控えておく
}

void Bullet::SetSpeed(float speed)
{
	const float length = m_velocity.Length();
	if (length <= 0.0001f)
	{
		return;	// 向きが決まっていない（止まっている）ので、何もしない
	}
	m_velocity = m_velocity * (speed / length);
}

void Bullet::SetTrack(std::shared_ptr<BulletTrack> track)
{
	m_Track = std::move(track);
	if (m_Track)
	{
		m_Track->headPos = GetSRT().pos;
		m_Track->ended = false;
	}
}

void Bullet::Initialize()
{
	// Setup()で必要な初期化は完了しているため、ここでは特に処理は無い
}

void Bullet::Update(uint64_t delta)
{
	float deltaSeconds = static_cast<float>(delta) / 1000000.0f;

	// ---- 直進移動 ----
	// 移動前の位置を控えておく。弾は高速なので、移動後の1点だけで
	// Botとの当たり判定を取ると、1フレームの移動量がBotの当たり判定半径より
	// 大きい場合にすり抜けてしまう(トンネリング)。
	// 「移動前→移動後」の線分全体で判定することで、これを防ぐ。
	Vector3 prevPos = GetSRT().pos;
	SetPosition(prevPos + m_velocity * deltaSeconds);

	// ---- ステージ（床・壁・天井）との当たり判定 ----
	// 「移動前→移動後」の線分がステージに当たったら、弾の位置を当たった位置まで戻す。
	// こうすると、以降の的・Botの判定は「壁までの短い線分」で行われるため、
	// 壁の手前にいるBotには当たり、壁の向こうにいるBotには当たらない。
	// 弾を消すのは、的・Botの判定が済んだ後（下の方）で行う
	bool hitStage = false;
	StageHit stageHit;
	if (StageCollider::Raycast(prevPos, GetSRT().pos, stageHit))
	{
		hitStage = true;
		SetPosition(stageHit.position);
	}

	// 弾の今の位置を、光の筋へ伝える（壁に当たった時は、上で、当たった位置へ戻してある）
	if (m_Track)
	{
		m_Track->headPos = GetSRT().pos;
	}

	// 生存時間を減らし、尽きたら破棄する
	m_remainingLifetime -= deltaSeconds;
	if (m_remainingLifetime <= 0.0f)
	{
		Destroy();
	}

	if (s_debugRecording && s_debugTrackedBullet == this)
	{
		s_debugLastPos = GetSRT().pos;
	}

	// ---- 的（TargetBoard）との当たり判定 ----
	// 「移動前→移動後」の線分が、的（面・枠・脚）に当たったかを調べる（すり抜け防止）。
	// 上で壁に当たっていれば、線分は壁までに縮んでいるので、壁の向こうの的には当たらない。
	// 複数の的がある場合は、一番手前に当たったものにダメージを与える
	TargetBoard* hitTarget = nullptr;
	TargetBoardHit targetHit;
	if (TargetBoard::RaycastAll(prevPos, GetSRT().pos, targetHit, &hitTarget))
	{
		if (targetHit.zone != TargetZone::Stand && hitTarget->IsHittable())
		{
			// 面：中心はヘッドショット扱い、中は通常、端は敵の足と同じダメージ。
			// ヒットマーカーを出し、的用のエフェクト（火花・煙・弾痕）を出す
			const bool isCenter = (targetHit.zone == TargetZone::Center);
			int damage = GetDamage(isCenter);
			if (targetHit.zone == TargetZone::Edge)
			{
				damage = GetLegsDamage();
			}
			hitTarget->TakeDamage(damage, isCenter);
			NotifyHit(isCenter);
			SpawnImpactEffects(targetHit.position, targetHit.normal, ImpactSurface::Wood);
		}
		else
		{
			// 枠・脚と、チャレンジ中の無効（赤）の面：ダメージ・ヒットマーカー・命中音は無し。エフェクトだけ出す
			SpawnImpactEffects(targetHit.position, targetHit.normal,
				(targetHit.zone == TargetZone::Stand) ? ImpactSurface::Stage : ImpactSurface::Wood);
		}
		if (m_Track)
		{
			m_Track->headPos = targetHit.position;	// 光の筋は、当たった位置で、終わる
		}
		Destroy();
	}

	// ---- 敵（EnemyBot）との当たり判定（頭・胴・足の部位ごと）----
	// 「移動前→移動後」の線分が、敵の頭（球）・胴・足（カプセル）に当たったかを調べる（すり抜け防止）。
	// 頭に当たればヘッドショットダメージ、足に当たればダメージを減らす
	EnemyBot* hitEnemy = nullptr;
	EnemyBotHit enemyHit;
	if (!IsDestroyed() && EnemyBot::RaycastAll(prevPos, GetSRT().pos, enemyHit, &hitEnemy))
	{
		const bool isHeadshot = (enemyHit.part == EnemyHitPart::Head);
		int damage = GetDamage(isHeadshot);
		if (enemyHit.part == EnemyHitPart::Legs)
		{
			damage = GetLegsDamage();
		}

		hitEnemy->TakeDamage(damage, isHeadshot);
		NotifyHit(isHeadshot);

		// 当たった部位の表面に、火花と煙を出す
		SpawnImpactEffects(enemyHit.position, enemyHit.normal, ImpactSurface::Body);
		if (m_Track)
		{
			m_Track->headPos = enemyHit.position;	// 光の筋は、当たった位置で、終わる
		}
		Destroy();
	}

	// 的・Botに当たらないまま壁に当たっていたら、着弾エフェクト（弾痕・火花・煙）を出して、ここで弾を消す
	// ※ 的に当たって消えた場合は、ここには来ない（的に当たった時のエフェクトは、上の的の判定の中で出している）
	// ※ 空（SkyDome の球）に当たった時は、弾痕・火花・煙は出さず、弾だけ消す（光の筋は、空の位置で終わる）
	if (hitStage && !IsDestroyed())
	{
		if (!stageHit.isSky)
		{
			SpawnImpactEffects(stageHit.position, stageHit.normal, ImpactSurface::Stage);
		}
		Destroy();
	}

	// 消える（当たった・空に当たった・寿命）時は、光の筋へ伝える。筋は、尾が先端に追いついて、消える
	if (m_Track && IsDestroyed())
	{
		m_Track->ended = true;
	}
}

void Bullet::NotifyHit(bool isHeadshot)
{
	// HUDに命中を記録する（ヒットマーカーが出る）
	if (m_RecordHit && Player::GetInstance() != nullptr)
	{
		Player::GetInstance()->GetHUD().RecordHit(isHeadshot);
	}

	// 命中音を鳴らす（ヘッドショットは、専用の音）。音量は、SoundManagerの設定表で決めている
	SoundManager::PlaySE(isHeadshot ? SoundManager::SEType::HeadshotHit : SoundManager::SEType::Hit);
}

void Bullet::SpawnImpactEffects(const Vector3& position, const Vector3& normal, ImpactSurface surface)
{
	if (m_Spawner == nullptr)
	{
		return;
	}

	// 面に貼り付いて残る弾痕。火花・煙より先に生成して、先に描かれるようにする（弾痕の上に火花・煙が重なる）
	// ※ 体（Bot）には焦げ跡は残らないので、弾痕は出さない
	if (surface != ImpactSurface::Body)
	{
		auto decal = std::make_unique<BulletDecal>();
		BulletDecal* decalPtr = decal.get();
		m_Spawner->AddObject(std::move(decal));
		decalPtr->Setup(position, normal);
	}

	// 一瞬の火花と、漂う煙
	auto effect = std::make_unique<ImpactEffect>();
	ImpactEffect* effectPtr = effect.get();
	m_Spawner->AddObject(std::move(effect));
	effectPtr->Setup(position, normal, surface);

	// 敵（体）に当たった時は、血の粒が飛び散る
	if (surface == ImpactSurface::Body)
	{
		auto blood = std::make_unique<BloodSplatter>();
		BloodSplatter* bloodPtr = blood.get();
		m_Spawner->AddObject(std::move(blood));
		bloodPtr->Setup(position, normal);
	}
}

void Bullet::Draw(uint64_t delta)
{
	// 実弾は、3Dモデルを描かない。見える弾は、光の筋（BulletTracer）が、この弾の位置（BulletTrack）を追って描く（11/20）。
	// ※ 3Dモデル（拡大率0.01で、長さ6.4cm）は、1フレームに4〜9m進むので、目で追えず、砂の上では暗い塊にしか見えなかった
	(void)delta;
}

void Bullet::Finalize()
{
	// 現時点では解放するリソースは無い
}
