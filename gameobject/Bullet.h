#pragma once

#include	<cstdint>
#include	<cmath>
#include	<memory>

#include	"GameObject.h"
#include	"../system/CStaticMesh.h"
#include	"../system/CStaticMeshRenderer.h"
#include	"BulletTrack.h"

class IObjectSpawner;
enum class ImpactSurface;	// 当たった物の種類（ImpactEffect.hで定義）

/**
 * @class Bullet
 * @brief Weaponから発射される実弾（プロジェクタイル）本体
 * @details
 *   ・直進移動し、壁・的・Botに当たる（線分で判定。すり抜けない）か、生存時間が過ぎるか、空（SkyDome の球の当たり判定）に当たったら、Destroy()する
 *   ・3Dモデルは描かない（11/20）。見える弾は、光の筋（BulletTracer）が、この弾の位置（BulletTrack）を追って描く
 */
class Bullet : public GameObject
{
public:
	Bullet() = default;
	~Bullet() override = default;

	// 発射時に呼ぶ設定処理
	// ※GameObjectのInitialize()は引数を取れないため、
	//   ObjectManagerがInitialize()を呼ぶ前（AddObject直後）にこちらを呼んで設定する
	// ※ origin … 実弾の当たり判定・移動の基準点（視点位置）
	//   弾道の光の筋（トレーサー）は、このBulletではなく独立したBulletTracerが担当する
	//   spawner … 着弾エフェクト（ImpactEffect）を生成するための窓口（シーン側が所有するものを指すだけ）
	void Setup(
		const Vector3& origin,
		const Vector3& direction,	// 正規化済みであること
		float speed,
		int normaldamage,
		float headshotMultiplier,	// ヘッドショット時に、通常ダメージへ掛ける倍率
		float legsMultiplier,		// 敵の足に当たった時に、通常ダメージへ掛ける倍率
		float lifetimeSeconds,
		IObjectSpawner* spawner);

	void Initialize() override;
	void Update(uint64_t delta) override;
	void Draw(uint64_t delta) override;
	void Finalize() override;

	int GetDamage(bool isHeadshot) const
	{
		if (isHeadshot)
		{
			// ヘッドショットは、通常ダメージに倍率を掛けて求める（小数は四捨五入）
			return static_cast<int>(lroundf(m_NormalDamage * m_HeadshotMultiplier));
		}
		else
		{
			return m_NormalDamage;
		}
	}

	// 敵の足に当たった時のダメージ（通常ダメージに倍率を掛けて求める。小数は四捨五入）
	int GetLegsDamage() const
	{
		return static_cast<int>(lroundf(m_NormalDamage * m_LegsMultiplier));
	}

	// 光の筋（BulletTracer）と共有する、弾の位置の情報を設定する（Setup() の後に呼ぶ）
	// ※ 弾の位置・当たった位置・消えたことを、ここへ書く。光の筋は、これを読んで、弾を追う
	void SetTrack(std::shared_ptr<BulletTrack> track);

	// 的・敵に当たった時に、HUD（Player の命中数・ヒットマーカー）へ記録するか（標準は true）
	// ※ タイトル画面の演出の弾は、false にする（起動時に先に作った訓練場の Player が、まだ出番を待っていて、その命中数に混ざらないように）
	void SetRecordHit(bool record) { m_RecordHit = record; }

	// 飛んでいる途中で、速さだけを変える（向きは、そのまま。12/11 追加）
	// ※ タイトル画面の演出が、最初だけ遅く飛ばして、途中で速くするために使う。ゲーム本編の弾は、呼ばない
	void SetSpeed(float speed);

	// 動作確認用：直近に発射された弾の、発射直後の位置と、少し後の位置を記録する
	static Vector3 s_debugStartPos;
	static Vector3 s_debugLastPos;
	static bool s_debugRecording;

	// Start/Lastが必ず同じ弾のものになるよう、追跡対象の弾自身のアドレスを保持する
	// （ポインタ値の比較にしか使わないので、対象が破棄済みでも安全）
	static const Bullet* s_debugTrackedBullet;

	// 発射直後に実際にm_velocityへ格納された値そのものを記録する
	// （direction×speedの計算結果がここに正しく反映されているかを直接確認するため）
	static Vector3 s_debugVelocity;

private:
	// 的・敵に命中した時の通知をまとめて行う（HUDに命中を記録してヒットマーカーを出す／命中音を鳴らす）
	// ※ ヘッドショットの時は、ヘッドショット用の命中音を鳴らす
	void NotifyHit(bool isHeadshot);

	// 着弾位置と面の向き（法線）、当たった物の種類を受け取り、弾痕・火花・煙を生成する（壁・床・的・Botに当たった時の共通処理）
	// ※ Body（Bot）の時は、体に焦げ跡は残らないので、弾痕は生成しない
	void SpawnImpactEffects(const Vector3& position, const Vector3& normal, ImpactSurface surface);

	Vector3 m_velocity{ 0.0f, 0.0f, 0.0f };
	int m_NormalDamage = 0;
	float m_HeadshotMultiplier = 1.0f;
	float m_LegsMultiplier = 1.0f;
	float m_remainingLifetime = 0.0f;

	// 光の筋と共有する、弾の位置の情報（nullptr なら、光の筋なし）
	std::shared_ptr<BulletTrack> m_Track;

	bool m_RecordHit = true;	// 命中を、HUD へ記録するか

	// 着弾エフェクトを生成するための窓口。シーン側（ObjectManager）が所有するものを指すだけで、寿命管理はしない
	IObjectSpawner* m_Spawner = nullptr;

};
