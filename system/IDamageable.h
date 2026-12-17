#pragma once

/**
 * @class IDamageable
 * @brief 被弾処理を行うオブジェクトの共通インターフェース
 * @details
 *   TargetBoard（訓練場の的）やEnemyBot（対AIの敵）など、「弾が当たるとダメージを受ける」
 *   オブジェクトが実装する。Bulletはこのインターフェース越しにダメージを与える。
 *
 *   設計方針（設計ドキュメント4.1）：
 *     被弾時はダメージ数値表示＋色変化のみとし、撃破・ダウン・リスポーンといった
 *     大掛かりな状態遷移は持たせない。そのためGetHP()やIsDead()のような
 *     生死判定は今のところ用意していない（必要になったら追加する）。
 */
class IDamageable
{
public:
	virtual ~IDamageable() = default;

	// ダメージを与える
	//   amount     : ダメージ量
	//   isHeadshot : 中心（ヘッドショット判定エリア）に当たったか
	virtual void TakeDamage(int amount, bool isHeadshot) = 0;
};
