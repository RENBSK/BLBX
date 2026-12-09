#pragma once

// 選手番号は、PlayerManagerが持つ選手一覧全体のインデックス。
// 選手番号・チーム番号の-1は「該当なし」を表す。

/**
 * @brief ボールの現在状態と、パス中の情報に使うキー。
 */
namespace BallKeys
{
    // XMFLOAT3：現在のボールのワールド座標
    inline constexpr char Position[] = "Ball.Position";
    // int：ボール保持者の選手番号。-1なら保持者なし
    inline constexpr char OwnerIndex[] = "Ball.OwnerIndex";
    // int：保持チーム番号。0＝味方、1＝敵、-1＝保持者なし
    inline constexpr char OwnerTeam[] = "Ball.OwnerTeam";
    // パス中は保持者がいなくても、出し手のチームと受け手を参照できる。
    // int：パスを出したチーム番号。-1ならパス情報なし
    inline constexpr char PassTeam[] = "Ball.PassTeam";
    // int：パスの受け手の選手番号。-1ならパス情報なし
    inline constexpr char PassTarget[] = "Ball.PassTargetIndex";
    // XMFLOAT3：蹴った時点で確定したパス先のワールド座標
    // PassTargetが有効な間、受け手の自動移動に使用する
    inline constexpr char PassPosition[] = "Ball.PassPosition";
}
/**
 * @brief 操作対象と、チーム内の役割担当に使うキー。
 * @details 値はすべてintの選手番号。-1は担当なし。
 */
namespace PlayerKeys
{
    // プレイヤーが操作する選手
    inline constexpr char ControlledIndex[] ="Player.ControlledIndex";
    // 相手のボール保持者などへプレスする選手
    inline constexpr char PressPlayerIndex[] ="Player.PressPlayerIndex";
    // プレスをかける対象の相手選手
    inline constexpr char PressTargetIndex[] ="Player.PressTargetIndex";
    // プレス担当の後ろなどで守備を補う選手
    inline constexpr char DefenceCoverIndex[] ="Player.DefenceCoverIndex";
    // 攻撃時、保持者を支援してパスを受ける選手
    inline constexpr char AttackSupportPlayerIndex[] ="Player.AttackSupportPlayerIndex";
    // 攻撃時、横幅を取ってスペースを作る選手
    inline constexpr char AttackWidePlayerIndex[] ="Player.AttackWidePlayerIndex";
    // 守備時、相手のパスの受け手をマークする選手
    inline constexpr char PassMarkPlayerIndex[] ="Player.PassMarkPlayerIndex";
    // パスマーク担当が警戒する相手選手
    inline constexpr char PassMarkTargetIndex[] ="Player.PassMarkTargetIndex";
    // 保持者のいないボールを追いかける選手
    inline constexpr char FreeBallPlayerIndex[] ="Player.FreeBallPlayerIndex";
    // bool：trueなら、現在の操作対象をAIに任せる
    inline constexpr char AutoPlay[] = "Player.AutoPlay";
}
/**
 * @brief 各チームの攻守状態と、攻める・守るゴールに使うキー。
 * @details ゴール位置は、そのチームの視点で登録する。
 */
namespace TeamKeys
{
    // bool：このチームが攻撃側として行動するか
    inline constexpr char IsAttacking[] = "Team.Attacking";
    // bool：このチームが守備側として行動するか
    inline constexpr char IsDefending[] = "Team.Defending";
    // XMFLOAT3：このチームが攻める、相手のゴール位置
    inline constexpr char GoalPosition[] = "Goal.Position";
    // XMFLOAT3：このチームが守る、自分たちのゴール位置
    inline constexpr char DefendGoalPosition[] ="Goal.DefendGoalPosition";
}