#pragma once

#include	<cstdint>
#include	<vector>

#include	"GameObject.h"
#include	"../system/IDamageable.h"
#include	"../system/CStaticMesh.h"
#include	"../system/CStaticMeshRenderer.h"
#include	"../system/collision.h"

// 的の、弾が当たった部分
enum class TargetZone
{
	Stand,		// 枠・脚（金属の部分）。ダメージ・ヒットマーカーの対象外で、壁と同じ扱い
	Center,		// 面の中心（33cm角）。ヘッドショット扱い
	Middle,		// 面の中（66cm角の内側で、中心より外）。通常のダメージ
	Edge		// 面の端（1m角の内側で、中より外）。敵の足と同じダメージ
};

// 弾が的に当たった時の結果
struct TargetBoardHit
{
	Vector3 position{ 0.0f, 0.0f, 0.0f };	// 当たった位置（ワールド座標）
	Vector3 normal{ 0.0f, 0.0f, -1.0f };	// 当たった面の向き（面から外向き、正規化済み）
	TargetZone zone = TargetZone::Stand;	// 当たった部分
	float   t = 0.0f;						// 線分上の位置（0=始点、1=終点）。複数の的から一番手前を選ぶために使う
};

/**
 * @class TargetBoard
 * @brief 訓練用の的（金属の枠と脚が付いた、光る四角い面。自作のモデル）
 * @details
 *   ・面は 1m×1m、中心の高さは 1.6m。全体は、幅 約1.86m・高さ 約2.17m
 *   ・判定は、面の中心からの四角で3段階（中心 33cm角・中 66cm角・端 1m角）。境目の線は、見せない
 *   ・面は普段は青で、当たると、HIT_FLASH_DURATION の間だけ赤くなる
 *   ・当たるたびに、その的への累計のダメージが、的の上に出る（EnemyHealthBar::NotifyTargetHit。12/7）
 *   ・チャレンジ中（SetControlled）は、青（有効）と赤（無効）を外から決める。青に当たると、その場で赤になる。赤は、当たり扱いにしない
 *   ・枠と脚に当たった弾は、そこで止まる（ダメージは無し）。脚の間のすき間は、通り抜ける
 *
 *   置いた位置（pos）が足元で、向き（rot.y）が 0 の時、面は -Z（手前）を向く。
 *   モデルの単位は m。モデルと画像は、Python で自作した（素材元.txt）
 */
class TargetBoard : public GameObject, public IDamageable
{
public:
	TargetBoard() = default;
	~TargetBoard() override = default;

	void Initialize() override;
	void Update(uint64_t delta) override;
	void Draw(uint64_t delta) override;
	void Finalize() override;

	// IDamageable
	void TakeDamage(int amount, bool isHeadshot) override;

	// チャレンジ用：controlled が true の間は、active（青＝有効）かどうかを、外から決める。false で、自由練習の的に戻る
	void SetControlled(bool controlled, bool active)
	{
		m_controlled = controlled;
		m_active = active;
		m_justHit = false;
		m_hitFlashTimer = 0.0f;
	}

	// 出す・隠す。隠している間は、描かず、弾も当たらず、プレイヤーも押し戻さない
	void SetEnabled(bool enabled)
	{
		m_enabled = enabled;
		m_justHit = false;
		m_hitFlashTimer = 0.0f;
	}

	// 弾が当たった扱いになるか（チャレンジ中の赤い的は、false）
	bool IsHittable() const { return !m_controlled || m_active; }

	// チャレンジ中に当たったか。受け取ると、消える
	bool ConsumeHit()
	{
		const bool hit = m_justHit;
		m_justHit = false;
		return hit;
	}

	// モデルをロードする（staticにして、一度ロードしたモデルを全インスタンスで使いまわす）
	static void LoadModel();

	// 弾の移動線分（from→to）が、この的に当たったかを調べる。当たったらtrueを返し、outHitに結果を入れる
	bool Raycast(const Vector3& from, const Vector3& to, TargetBoardHit& outHit) const;

	// シーンにある全ての的から、線分（from→to）に一番手前で当たるものを探す
	// 当たったらtrueを返し、outHitに結果、outTargetに当たった的を入れる
	static bool RaycastAll(const Vector3& from, const Vector3& to, TargetBoardHit& outHit, TargetBoard** outTarget);

	// 的の一覧を、取り出して空にする／戻す（SceneManager::Prepare が、先に作っておいたシーンの的を、いったん脇に置くために使う。12/9）
	// ※ 一覧は全シーンで共有なので、出番待ちの訓練場の的に、今のシーン（タイトル）の弾が当たってしまうのを防ぐ
	static std::vector<TargetBoard*> TakeTargets();
	static void PutTargets(std::vector<TargetBoard*> targets);

	// 当たった時に、的の上へ出すダメージ数字を、出すか（標準は true）。タイトルの演出の的は、false
	void SetDamageNumberEnabled(bool enabled) { m_showDamageNumber = enabled; }

	// プレイヤーが通り抜けないようにするための、的全体を囲む判定の箱（ワールド座標。軸に平行な箱）。向き（rot.y）も反映する
	// ※ 弾の当たり判定（Raycast）とは、別。こちらは、脚の間のすき間も含めて、全体を囲む
	GM31::GE::Collision::BoundingBoxAABB GetSolidAABB() const;

	// シーンにある全ての的の、判定の箱を、out の後ろに足す
	static void AppendSolidBoxes(std::vector<GM31::GE::Collision::BoundingBoxAABB>& out);

private:
	// 描画と当たり判定で共通の、モデルのワールド行列（位置・向き）を作る
	Matrix4x4 GetModelMatrix() const;

	int m_hitCount = 0;			// 被弾回数（今は記録のみ）
	int m_headshotCount = 0;	// うち中心（ヘッドショット扱い）の回数（今は記録のみ）
	float m_hitFlashTimer = 0.0f;	// 被弾してから、色が青に戻るまでの残り時間（秒）。普段は0

	bool m_enabled = true;		// 出ているか
	bool m_showDamageNumber = true;	// 当たった時に、ダメージ数字を出すか
	bool m_controlled = false;	// チャレンジが、色と当たりを決めている
	bool m_active = false;		// チャレンジ中の、青（有効）かどうか
	bool m_justHit = false;		// チャレンジ中に当たって、まだ受け取られていない

	// ---- 面の大きさと、判定の区切り（m。区切りは、面の中心からの、四角の半分の長さ）----
	static constexpr float TOTAL_HEIGHT = 2.17f;		// 的全体の、足元からの高さ（ダメージ数字を、この上に出す）
	static constexpr float FACE_CENTER_HEIGHT = 1.6f;	// 面の中心の、足元からの高さ
	static constexpr float CENTER_HALF = 0.165f;		// 中心（33cm角）
	static constexpr float MIDDLE_HALF = 0.33f;			// 中（66cm角）。これより外が端

	// ---- 被弾の色変化 ----
	static constexpr float HIT_FLASH_DURATION = 0.5f;	// 赤くなっている時間（秒）

	// シーンにある全ての的の一覧（Initializeで登録、Finalizeで外す）。弾が当たる的を探すために使う
	static std::vector<TargetBoard*> s_targets;

	// モデルの使いまわし用
	static CStaticMesh m_Mesh;
	static CStaticMesh m_HitMesh;					// 被弾直後用。同じモデルをもう一度読み込んだもの（理由はTargetBoard.cppのLoadModelを参照）
	static CStaticMeshRenderer m_MeshRenderer;		// 普段の描画用：青い面
	static CStaticMeshRenderer m_HitMeshRenderer;	// 被弾直後の描画用：赤い面
};
