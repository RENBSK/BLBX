#include "SoccerWorld.h"
#include "Soccer/AI/Keys/BlackBoardKeys.h"

#include "Graphics/Camera/Camera.h"
#include "Scene/SceneManager.h"
#include "Scene/SceneGame.h"
#include "Scene/SceneTitle.h"
#include "Input/Input.h"


#include <ImGuiCtrl.h>
#include <imgui.h>
#include <limits>
#include <Windows.h>
#include <algorithm>
#include <cmath>

void SoccerWorld::Initialize(const PlayerConfig& teamconfig, const PlayerConfig& enemyconfig)
{
	//ボール初期化
	m_ball.Initialize();
    m_startBallPos = m_ball.GetPosition();
	//プレイヤー初期化
    PlayerManager::Instance().CreateTeam(0, PLAYER_COUNT, teamconfig);
    PlayerManager::Instance().CreateTeam(1, PLAYER_COUNT, enemyconfig);
    //選手を管理するPlayerManager本体を取得
    auto& playerManager = PlayerManager::Instance();
    //Managerが持つ選手一覧を参照で取得
    auto& manager = PlayerManager::Instance().GetPlayers();
    //AIシステム初期化
    m_soccerAISystem.Initialize(static_cast<int>(manager.size()));
    //開始選手(KickOffでボールを持たせる選手)
    SoccerPlayer* starter = playerManager.GetPlayer(0);
    //プレイヤーを初期位置に設定
    PlacePlayers();
    //画像
    sprites = std::make_unique<Sprite>(Graphics::Instance().GetDevice(), L"./Data/Sprite/Goal.png");
    //2DOverLay
    m_soccer2DOverLay.Initialize();

    if (starter)
    {
        m_ball.Stop();

        playerManager.GetSharedBlackBoard().Set(
            PlayerKeys::ControlledIndex, 0);

        playerManager.SetBallOwner(0);
    }

    //変数の初期化
    m_passElapsed = 0.0f;
    m_kickoffTargetIndex = -1;
    m_dribbleController.Reset();
    m_matchPhase = MatchPhase::KickOff;

    const auto& graphics = Graphics::Instance();

    // 基準の画面サイズに対する倍率
    const float width = graphics.GetScreenWidth() ;
    const float height = graphics.GetScreenHeight();

    m_spriteX = width / 4;
    m_spriteY = height / 4;
    m_spriteW = width / 2;
    m_spriteH = height / 2;
    
    m_isGoal = false;
    m_goalElapsed = 0.0f;
    m_drawImGui = false;

    m_passPlayerIndex = -1;
    m_passTargetIndex = -1;

    m_stealPlayerIndex = -1;
    m_stealElapsed = 0.0f;
}

void SoccerWorld::Finalize()
{
	//ボール終了化
	m_ball.Finalize();
	//プレイヤー終了化
    PlayerManager::Instance().Finalize();
    //2DOverLay終了化
    m_soccer2DOverLay.Finalize();
}

void SoccerWorld::Update(float elapsedTime)
{
    // ゴール後はゲームの更新を止める
    if (m_isGoal)
    {
        m_goalElapsed += elapsedTime;
        //仮に四秒後にタイトルに戻す。
        if (m_goalElapsed > 4.0f)
        {
            SceneManager::Instance().ChangeScene(new SceneTitle);
        }
        return;
    }

    // 演出中は配置を止め、タイマーだけ進める
    if (m_stealPlayerIndex >= 0)
    {
        m_stealElapsed += elapsedTime;

        if (m_stealElapsed >= 3.0f)
        {
            //SceneManager::Instance().ChangeScene(new SceneGame);
            ResetMatch();
        }

        return;
    }

    auto& manager = PlayerManager::Instance();
    auto& bb = manager.GetSharedBlackBoard();
    bb.Set(PlayerKeys::AutoPlay, m_autoPlay);

    if (m_matchPhase == MatchPhase::KickOff)
    {
        UpdateKickoff();
        m_ball.Update(elapsedTime);
        manager.Update(elapsedTime);

        return;
    }
    //ボール取得
    UpdateBallOwner();
    //2D更新
    UpdateOverlayData(m_soccer2DOverLay);

    // 奪われたフレームから操作とAI更新を止める
    if (m_stealPlayerIndex >= 0)
    {
        return;
    }

    const int ownerIndex = bb.Get<int>(BallKeys::OwnerIndex).value_or(-1);

    SoccerPlayer* owner = manager.GetPlayer(ownerIndex);

    const int currentControlPlayer = bb.Get<int>(PlayerKeys::ControlledIndex).value_or(-1);

    if (owner && owner->GetTeamNumber() == 0 && currentControlPlayer != ownerIndex)
    {
        bb.Set(PlayerKeys::ControlledIndex, ownerIndex);
        m_dribbleController.Reset();
    }

    const int ControledIndex = bb.Get<int>(PlayerKeys::ControlledIndex).value_or(-1);

    SoccerPlayer* player = manager.GetPlayer(ControledIndex);


    if (player&&!m_autoPlay)
    {
        const auto state = player->GetAnimationState();

        bool pass = state == PlayerAnimationState::Pass_Right
            || state == PlayerAnimationState::Pass_Left;

        // パス開始前だけ相手を探す
        // 操作選手が変わった場合も、その選手で選び直す
        if (!pass || m_passPlayerIndex != ControledIndex)
        {
            m_passPlayerIndex = ControledIndex;
            m_passTargetIndex = FinPassTarget(*player);
        }

        // パス動作中は、保存した番号の選手を使う
        const int supportIndex = m_passTargetIndex;


        ControllerInfo info;
        info.GoalPos = bb.Get<DirectX::XMFLOAT3>(TeamKeys::GoalPosition).value_or(DirectX::XMFLOAT3{});
        info.passTarget = manager.GetPlayer(supportIndex);
        const int receiverIndex = bb.Get<int>(BallKeys::PassTarget).value_or(-1);

        if (ownerIndex < 0 && receiverIndex == ControledIndex)
        {
            info.receivePos = bb.Get<DirectX::XMFLOAT3>(BallKeys::PassPosition);
        }

        if (m_playerController.Update(*player, m_ball, m_dribbleController,info, elapsedTime))
        {
            manager.SetBallOwner(-1);
            //パスをしたなら、ブラックボードに情報を設定する。
            if (pass)
            {
                bb.Set(BallKeys::PassPosition, player->GetPassTargetPos());
                bb.Set(BallKeys::PassTeam, player->GetTeamNumber());
                bb.Set(BallKeys::PassTarget, supportIndex);
                bb.Set(PlayerKeys::ControlledIndex, supportIndex);
                m_passElapsed = 0.0f;
            }

            m_passPlayerIndex = -1;
            m_passTargetIndex = -1;
        }

    }
    else if (!player)
    {
        m_dribbleController.Reset();
    }

    // ボール更新
    m_ball.Update(elapsedTime);

    if (IsGoal())
    {
        m_isGoal = true;
        m_goalElapsed = 0.0f;
        m_ball.Stop();
        return;
    }
    //パス処理
    UpdatePass(elapsedTime);
    //AIシステム更新
    m_soccerAISystem.Update(manager.GetPlayers(), &m_ball, bb, elapsedTime);

    if (m_autoPlay)
    {
        const int ownerIndex =
            bb.Get<int>(BallKeys::OwnerIndex).value_or(-1);

        SoccerPlayer* ballCarrier = manager.GetPlayer(ownerIndex);

        if (ballCarrier && m_soccerAISystem.IsBallOwnerMove(ownerIndex))
        {
            m_dribbleController.UpdateDribble(
                *ballCarrier,
                m_ball,
                ballCarrier->GetVelocity(),
                ballCarrier->GetForward(),
                elapsedTime);
        }
    }
    // プレイヤーのアニメーション更新
    manager.Update(elapsedTime);
}

void SoccerWorld::Render()
{
	//ボール
	m_ball.Render();
	//プレイヤー
    PlayerManager::Instance().Render();

    auto& graphics = Graphics::Instance();
    auto* renderer = graphics.GetPrimitiveRenderer();

    if (!renderer)
    {
        return;
    }

    m_soccerAISystem.DrawDebug(
        *renderer,
        PlayerManager::Instance().GetPlayers());

    const auto& camera = Camera::Instance();

    // デバッグ線は、モデルや地面に隠れず見えるようにする
    graphics.SetDepthState(1);

    renderer->Render(
        graphics.GetContext(),
        camera.GetView(),
        camera.GetProjection(),
        D3D11_PRIMITIVE_TOPOLOGY_LINELIST);

    graphics.SetDepthState(0);

    if (m_isGoal && sprites)
    {
        float t = m_goalElapsed / m_goalDuration;

        if (t > 1.0f)
        {
            t = 1.0f;
        }

        // 最初は速く、最後はゆっくり拡大
        float scale = 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);

        float width = m_spriteW * scale;
        float height = m_spriteH * scale;

        // 中心を固定して拡大
        float x = m_spriteX + (m_spriteW - width) * 0.5f;
        float y = m_spriteY + (m_spriteH - height) * 0.5f;

        sprites->render(
            Graphics::Instance().GetContext(),
            x, y,
            width, height,
            1, 1, 1, 1,
            0);

        m_drawImGui = true;
    }

    DrawStealEffect();
    //2DOverLay描画
    m_soccer2DOverLay.Render();
}

void SoccerWorld::DrawImGui(bool showBall, bool showPlayer)
{
    {
//#ifdef USE_IMGUI
//
//        ImGui::SetNextWindowSize(
//            ImVec2(650.0f, 600.0f),
//            ImGuiCond_FirstUseEver);
//
//        if (ImGui::Begin("Soccer Debug"))
//        {
//            if (ImGui::BeginTabBar("DebugTabs"))
//            {
//                if (showPlayer && ImGui::BeginTabItem("Players"))
//                {
//                    ImGui::PushID("Players");
//
//                    PlayerManager::Instance().DrawImGui(m_ball);
//                    m_playerController.DrawImgui();
//
//                    ImGui::PopID();
//                    ImGui::EndTabItem();
//                }
//
//                if (showBall && ImGui::BeginTabItem("Ball"))
//                {
//                    ImGui::PushID("Ball");
//
//                    m_ball.DrawImGui();
//
//                    ImGui::PopID();
//                    ImGui::EndTabItem();
//                }
//
//                if (ImGui::BeginTabItem("AI"))
//                {
//                    m_soccerAISystem.DrawImGui();
//
//                    ImGui::EndTabItem();
//                }
//
//                if (ImGui::BeginTabItem("Sprite"))
//                {
//                    ImGui::PushID("Sprite");
//
//                    ImGui::TextUnformatted("Position");
//                    ImGui::DragFloat("X", &m_spriteX, 0.1f);
//                    ImGui::DragFloat("Y", &m_spriteY, 0.1f);
//
//                    ImGui::Separator();
//
//                    ImGui::TextUnformatted("Size");
//                    ImGui::DragFloat("Width", &m_spriteW, 0.1f);
//                    ImGui::DragFloat("Height", &m_spriteH, 0.1f);
//
//                    ImGui::PopID();
//                    ImGui::EndTabItem();
//                }
//
//                ImGui::EndTabBar();
//            }
//        }
//
//        // Beginがfalseでも、Endは必ず呼ぶ
//        ImGui::End();
//
//
//#endif
//        // チェックボックスの設定を使って描画
//        if (!m_drawImGui)
//        {
//            m_soccerAISystem.DrawDebugOverlay(PlayerManager::Instance().GetPlayers());
//        }
//
//        if (m_show2DOverLayDebug)
//        {
//            m_soccer2DOverLay.DrawImGui();
//        }
    }

#ifdef USE_IMGUI
    ImGui::SetNextWindowSize(
        ImVec2(650.0f, 600.0f),
        ImGuiCond_FirstUseEver);

    if (ImGui::Begin("Soccer Debug"))
    {
        DrawTabsImGui(showBall, showPlayer);
    }

    // BeginがfalseでもEndは呼ぶ
    ImGui::End();

    // コート上の役割名や移動先の表示
    if (!m_drawImGui)
    {
        m_soccerAISystem.DrawDebugOverlay(
            PlayerManager::Instance().GetPlayers());
    }
#endif
}

void SoccerWorld::UpdateBallOwner()
{
    auto& manager = PlayerManager::Instance();
    auto& bb = manager.GetSharedBlackBoard();
    const auto ballPos = m_ball.GetPosition();

    //ボールの取得処理
    constexpr float acquireDistance = 0.2f;
    constexpr float releaseDistance = 0.6f;

    const int ownerIndex = bb.Get<int>(BallKeys::OwnerIndex).value_or(-1);

    SoccerPlayer* owner = manager.GetPlayer(ownerIndex);

    if (owner)
    {
        const auto ownerPos = owner->GetPosition();

        const float dx = ballPos.x - ownerPos.x;
        const float dz = ballPos.z - ownerPos.z;
        const float distanceSq = dx * dx + dz * dz;

        // 保持者から離れたらフリーボールにする
        if (distanceSq > releaseDistance * releaseDistance)
        {
            manager.SetBallOwner(-1);
            m_dribbleController.Reset();
            return;
        }

        // ボールに触れられる距離。まずは仮の値
        constexpr float stealDistance = 0.35f;

        const auto& players = manager.GetPlayers();

        int stealIndex = -1;
        float nearestDistSq = stealDistance * stealDistance;

        for (int i = 0; i < static_cast<int>(players.size()); ++i)
        {
            const auto* candidate = players[i].get();

            // 保持者と同じチームは対象外
            if (!candidate)
            {
                continue;
            }

            // GetTeamNumberが非constなので、playersから直接取得
            if (players[i]->GetTeamNumber() == owner->GetTeamNumber())
            {
                continue;
            }

            const auto position = candidate->GetPosition();

            const float dx = ballPos.x - position.x;
            const float dz = ballPos.z - position.z;
            const float distSq = dx * dx + dz * dz;

            if (distSq < nearestDistSq)
            {
                nearestDistSq = distSq;
                stealIndex = i;
            }
        }

        if (stealIndex >= 0)
        {
            // 元の保持者のHasBallも、Manager側で解除される
            manager.SetBallOwner(stealIndex);
            m_ball.Stop();
            m_dribbleController.Reset();

            if (players[stealIndex]->GetTeamNumber() == 0)
            {
                bb.Set(PlayerKeys::ControlledIndex, stealIndex);
            }
            else
            {
                // 今の取得処理と同じく、敵に取られたらリスタート
                StartSteal(stealIndex);
            }
        }

        return;
    }

    const auto& players = manager.GetPlayers();

    //保持者がいなければ、一番近い人を探す。
    int bestIndex = -1;
    float bestLength = std::numeric_limits<float>::infinity();

    for (int i = 0; i < static_cast<int>(players.size()); ++i)
    {
        if (!players[i])
        {
            continue;
        }

        DirectX::XMFLOAT3 playerPos = players[i]->GetPosition();

        const float dx = ballPos.x - playerPos.x;
        const float dz = ballPos.z - playerPos.z;

        const float length = std::sqrt(dx * dx + dz * dz);

        if (length < bestLength)
        {
            bestLength = length;
            bestIndex = i;
        }
    }

    if (bestIndex >= 0 && bestLength < acquireDistance)
    {
        const int passTarget =bb.Get<int>(BallKeys::PassTarget).value_or(-1);
        const int controlledIndex =bb.Get<int>(PlayerKeys::ControlledIndex).value_or(-1);

        const bool isManualPassReception =
            !m_autoPlay &&
            players[bestIndex]->GetTeamNumber() == 0 &&
            bestIndex == passTarget &&
            bestIndex == controlledIndex;

        manager.SetBallOwner(bestIndex);

        if (players[bestIndex]->GetTeamNumber() == 0)
        {
            m_dribbleController.Reset();

            if (isManualPassReception)
            {
                m_dribbleController.BeginFirstTouch(
                    m_ball, m_playerController.GetMoveDirection());
            }
        }
        else
        {
            StartSteal(bestIndex);
        }
    }

}

void SoccerWorld::UpdatePass(float elapsedTime)
{                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                           


    auto& manager = PlayerManager::Instance();
    auto& bb = manager.GetSharedBlackBoard();

    //パスをミスしたり、届かなかった場合は解除
    const int passTarget = bb.Get<int>(BallKeys::PassTarget).value_or(-1);

    if (passTarget >= 0)
    {
        m_passElapsed += elapsedTime;

        const auto velocity = m_ball.GetVelocity();
        const float speedSq = velocity.x * velocity.x + velocity.z * velocity.z;

        constexpr float stopSpeed = 0.1f;
        constexpr float maxPassTime = 2.0f;

        const bool stopped = speedSq < stopSpeed * stopSpeed;
        const bool timedOut = m_passElapsed >= maxPassTime;
        const bool invalidTarget = manager.GetPlayer(passTarget) == nullptr;

        if (stopped || timedOut || invalidTarget)
        {
            manager.ClearPass();
            m_passElapsed = 0.0f;
        }
    }
    else
    {
        m_passElapsed = 0.0f;
    }
}

int SoccerWorld::FinPassTarget(SoccerPlayer& player)
{
    auto& manager = PlayerManager::Instance();
    const auto& players = manager.GetPlayers();

    //パス相手の設定
    int supportIndex = -1;
    float bestScore = -std::numeric_limits<float>::infinity();

    const auto passerPos = player.GetPosition();

    auto aimDirection = m_playerController.GetMoveDirection();

    // 入力がなければ選手の向きを使う
    if (aimDirection.x * aimDirection.x +
        aimDirection.z * aimDirection.z < 0.00001f)
    {
        aimDirection = player.GetForward();
    }

    for (int i = 0; i < static_cast<int>(players.size()); ++i)
    {
        SoccerPlayer* candidate = players[i].get();

        if (!candidate || candidate == &player ||
            candidate->GetTeamNumber() != player.GetTeamNumber())
        {
            continue;
        }

        const auto candidatePos = candidate->GetPosition();

        const float dx = candidatePos.x - passerPos.x;
        const float dz = candidatePos.z - passerPos.z;

        const float distance = std::sqrt(dx * dx + dz * dz);

        if (distance < 0.00001f)
        {
            continue;
        }

        // 味方への方向を正規化して、狙い方向との内積を取る
        const float dot = (dx * aimDirection.x + dz * aimDirection.z) / distance;

        // 狙い方向より後ろの味方は除外
        if (dot <= 0.0f)
        {
            continue;
        }

        // 近いほど1に近くなる
        const float nearScore = 1.0f / (1.0f + distance);

        // 仮の配分。方向を重視する
        const float score = dot * 0.6f + nearScore * 0.4f;

        if (score > bestScore)
        {
            bestScore = score;
            supportIndex = i;
        }
    }

    return supportIndex;
}

bool SoccerWorld::IsGoal() const
{
    const auto position = m_ball.GetPosition();

    // ゴール幅・高さの範囲内で、奥のラインへ到達
    return position.x >= -0.55f &&
        position.x <= 0.76f &&
        position.y >= 0.0f &&
        position.y <= 1.44f &&
        position.z >= 10.60f;
}

void SoccerWorld::ResetMatch()
{
    auto& playerManager = PlayerManager::Instance();
    SoccerPlayer* starter = playerManager.GetPlayer(0);
    //Managerが持つ選手一覧を参照で取得
    auto& manager = PlayerManager::Instance().GetPlayers();

    m_ball.Stop();
    m_ball.SetPosition(m_startBallPos);

    for (auto& player : manager)
    {
        if (player)
        {
            player->ResetPlayer();
        }
    }
    //AIシステム初期化
    m_soccerAISystem.Reset(static_cast<int>(manager.size()));

    PlacePlayers();

    // リセット後に、操作選手と保持者を設定する
    playerManager.GetSharedBlackBoard().Set(PlayerKeys::ControlledIndex, 0);

    playerManager.SetBallOwner(0);

    //変数の初期化
    m_passElapsed = 0.0f;
    m_kickoffTargetIndex = -1;
    m_dribbleController.Reset();
    m_matchPhase = MatchPhase::KickOff;

    // 奪取演出を解除する
    m_stealPlayerIndex = -1;
    m_stealElapsed = 0.0f;

    // ゴール状態を解除する
    m_isGoal = false;
    m_goalElapsed = 0.0f;

    // 前のパス相手を解除する
    m_passPlayerIndex = -1;
    m_passTargetIndex = -1;
}

void SoccerWorld::UpdateKickoff()
{
    auto& manager = PlayerManager::Instance();
    auto& bb = manager.GetSharedBlackBoard();

    const auto& pad = Input::Instance().GetGamePad();

    SoccerPlayer* starter = manager.GetPlayer(0);

    if (!starter || m_autoPlay)
    {
        return;
    }

    const auto state = starter->GetAnimationState();

    const bool isPassing =
        state == PlayerAnimationState::Pass_Right ||
        state == PlayerAnimationState::Pass_Left;

    const bool passInput =(pad.GetButtonDown() & GamePad::BTN_A) != 0 ||(GetAsyncKeyState('P') & 0x8000) != 0;

    // 開始した瞬間の入力方向で相手を決める
    if (!isPassing)
    {
        const auto direction = m_playerController.GetMoveDirection();

        if (direction.x * direction.x + direction.z * direction.z > 0.001f)
        {
            starter->FaceToMoveDirection(direction);
        }

        if (!passInput)
        {
            return;
        }
        m_kickoffTargetIndex = FinPassTarget(*starter);

        
    }

    SoccerPlayer* receiver = manager.GetPlayer(m_kickoffTargetIndex);

    if (!receiver)
    {
        return;
    }

    // 実際に蹴るタイミングまではfalseが返る
    if (!starter->Pass(m_ball, receiver->GetPosition(), 10.0f))
    {
        return;
    }

    // ここからは、実際に蹴った瞬間の処理
    manager.SetBallOwner(-1);

    bb.Set(BallKeys::PassTeam, starter->GetTeamNumber());
    bb.Set(BallKeys::PassTarget, m_kickoffTargetIndex);
    bb.Set(PlayerKeys::ControlledIndex, m_kickoffTargetIndex);
    bb.Set(BallKeys::PassPosition, starter->GetPassTargetPos());


    m_passElapsed = 0.0f;
    m_dribbleController.Reset();

    m_kickoffTargetIndex = -1;
    m_matchPhase = MatchPhase::Playing;
}

void SoccerWorld::PlacePlayers()
{
    auto& manager = PlayerManager::Instance();

    SoccerPlayer* starter = manager.GetPlayer(0);

    if (!starter)
    {
        return;
    }


    const auto ballPos = m_ball.GetPosition();
    const auto forward = starter->GetForward();

    const DirectX::XMFLOAT3 startPosition[2][3] =
    {

        {
            {ballPos.x,starter->GetPosition().y,ballPos.z - 0.2f}, // Player0：中央のボール
            { -2.0f, 0.64f,  1.5f }, // Player1：左前
            {  2.0f, 0.64f,  1.5f }  // Player2：右前
        },
        {
            { -0.0f, 0.64f, 4.5f },  // Player3
            {  -2.0f, 0.64f, 5.5 },  // Player4
            {  2.0f, 0.64f, 5.5f }   // Player5
        }
    };

    for (int team = 0; team < 2; ++team)
    {
        for (int i = 0; i < PLAYER_COUNT && i < 3; ++i)
        {
            SoccerPlayer* player = manager.GetPlayer(team * PLAYER_COUNT + i);

            if (!player)
            {
                continue;
            }

            player->SetPosition(startPosition[team][i]);

            player->FaceToMoveDirection({ 0.0f,0.0f,team == 0 ? 1.0f : -1.0f });
        }
    }
}

void SoccerWorld::UpdateOverlayData(Soccer2DOverlay& overlay) const
{
    overlay.ClearPlayers();
    auto& manager = PlayerManager::Instance();
    const auto& players = manager.GetPlayers();
    auto& bb = manager.GetSharedBlackBoard();

    const auto OwnerIndex = bb.Get<int>(BallKeys::OwnerIndex).value_or(-1);
    const auto selectPlayerIndex = bb.Get<int>(PlayerKeys::ControlledIndex).value_or(-1);
    const auto passTargetIndex = bb.Get<int>(BallKeys::PassTarget).value_or(-1);

    for (int i = 0; i < static_cast<int>(players.size()); ++i)
    {
        SoccerPlayer* player = players[i].get();

        if (!player)
        {
            continue;
        }

        const bool isSelected = i == selectPlayerIndex;
        const bool isBallOwner = i == OwnerIndex;

        // パス前の候補、またはパス中の受け手
        const bool isPassTarget =
            i == m_passTargetIndex ||
            i == passTargetIndex;

        overlay.AddPlayer(
            player->GetPosition(),
            player->GetTeamNumber(),
            isSelected,
            isBallOwner,
            isPassTarget);
    }

    // 今のWorldはボールを実体で持っている
    overlay.SetBallPosition(m_ball.GetPosition());
}

void SoccerWorld::StartSteal(int playerIndex)
{
    m_stealPlayerIndex = playerIndex;
    m_stealElapsed = 0.0f;

    m_ball.Stop();
    m_dribbleController.Reset();
}

void SoccerWorld::DrawStealEffect() const
{
    // 最初の0.15秒は、停止した場面だけを見せる
    if (m_stealPlayerIndex < 0 || m_stealElapsed < 0.15f)
    {
        return;
    }

    auto* viewport = ImGui::GetMainViewport();
    auto* draw = ImGui::GetForegroundDrawList(viewport);
    auto* font = ImGui::GetFont();

    const float scale = viewport->Size.y / 720.0f;

    // 0.35秒から、0.2秒かけて暗転と文字を表示
    const float alpha = std::clamp(
        (m_stealElapsed - 0.35f) / 0.2f,
        0.0f, 1.0f);

    draw->AddRectFilled(
        viewport->Pos,
        {
            viewport->Pos.x + viewport->Size.x,
            viewport->Pos.y + viewport->Size.y
        },
        IM_COL32(0, 0, 0, static_cast<int>(110.0f * alpha)));

    // 奪ったDFの位置を画面座標へ変換
    const auto* player = PlayerManager::Instance().GetPlayer(m_stealPlayerIndex);

    if (player)
    {
        const auto& camera = Camera::Instance();
        const auto position = player->GetPosition();

        DirectX::XMFLOAT3 screen;

        DirectX::XMStoreFloat3(
            &screen,
            DirectX::XMVector3Project(
                DirectX::XMLoadFloat3(&position), viewport->Pos.x, viewport->Pos.y, viewport->Size.x, viewport->Size.y,
                0.0f, 1.0f,
                DirectX::XMLoadFloat4x4(&camera.GetProjection()),
                DirectX::XMLoadFloat4x4(&camera.GetView()),
                DirectX::XMMatrixIdentity()));

        if (screen.z >= 0.0f && screen.z <= 1.0f)
        {
            const ImU32 color = IM_COL32(255, 225, 40, 255);

            // DFの位置を示す、脈打つ輪
            const float radius =
                (26.0f + std::sin(m_stealElapsed * 10.0f) * 3.0f)
                * scale;

            draw->AddCircle(
                { screen.x, screen.y },
                radius, color, 32, 3.0f * scale);

            const float fontSize = 22.0f * scale;
            const ImVec2 textSize = font->CalcTextSizeA(fontSize, viewport->Size.x, 0.0f, "STEAL!");

            draw->AddText(
                font, fontSize,
                {
                    screen.x - textSize.x * 0.5f,
                    screen.y - 65.0f * scale
                },
                color, "STEAL!");
        }
    }

    // 画面中央に、ふわっと表示
    if (alpha > 0.0f)
    {
        const float fontSize = 52.0f * scale;
        const ImVec2 textSize = font->CalcTextSizeA(
            fontSize, viewport->Size.x, 0.0f, "BALL LOST");

        draw->AddText(
            font, fontSize,
            {
                viewport->Pos.x + (viewport->Size.x - textSize.x) * 0.5f,
                viewport->Pos.y + (viewport->Size.y - textSize.y) * 0.5f
            },
            IM_COL32(255, 245, 225, static_cast<int>(255.0f * alpha)),
            "BALL LOST");
    }
}

void SoccerWorld::DrawTabsImGui(bool showBall, bool showPlayer)
{
#ifdef USE_IMGUI
    if (!ImGui::BeginTabBar("DebugTabs"))
    {
        return;
    }

    if (showPlayer &&
        ImGui::BeginTabItem(u8"選手###Players"))
    {
        ImGui::PushID("Players");
        PlayerManager::Instance().DrawImGui(m_ball);
        ImGui::PopID();

        ImGui::EndTabItem();
    }

    if (ImGui::BeginTabItem(u8"操作・キック設定###Controls"))
    {
        ImGui::PushID("Controls");
        // 現在の操作対象への手動入力を止める。
        ImGui::Checkbox(u8"手動操作を停止###AutoPlay", &m_autoPlay);
        ImGui::Separator();

        m_playerController.DrawImgui();

        ImGui::PopID();

        ImGui::EndTabItem();
    }

    if (showBall &&
        ImGui::BeginTabItem(u8"ボール###Ball"))
    {
        ImGui::PushID("Ball");
        m_ball.DrawImGui();
        ImGui::PopID();

        ImGui::EndTabItem();
    }

    if (ImGui::BeginTabItem(u8"AIの判断###AI"))
    {
        ImGui::PushID("AI");
        m_soccerAISystem.DrawImGui();
        ImGui::PopID();

        ImGui::EndTabItem();
    }

    if (ImGui::BeginTabItem(u8"画面表示###Display"))
    {
        ImGui::PushID("Display");
        DrawDisplayImGui();
        ImGui::PopID();

        ImGui::EndTabItem();
    }

    ImGui::EndTabBar();
#endif
}

void SoccerWorld::DrawDisplayImGui()
{
#ifdef USE_IMGUI
    if (ImGui::CollapsingHeader(u8"コート範囲###PitchBounds"))
    {
        auto& pitchBounds = m_ball.GetPitchBounds();
        auto bounds = pitchBounds;

        const bool changedX = ImGui::DragFloatRange2(
            u8"左右 X###PitchRangeX",
            &bounds.minX, &bounds.maxX,
            0.05f, -20.0f, 20.0f,
            u8"最小 %.2f", u8"最大 %.2f",
            ImGuiSliderFlags_AlwaysClamp);

        const bool changedZ = ImGui::DragFloatRange2(
            u8"前後 Z###PitchRangeZ",
            &bounds.minZ, &bounds.maxZ,
            0.05f, -20.0f, 20.0f,
            u8"最小 %.2f", u8"最大 %.2f",
            ImGuiSliderFlags_AlwaysClamp);

        // 横幅と奥行きが正の値になるときだけ反映する。
        if ((changedX || changedZ) &&
            bounds.minX < bounds.maxX &&
            bounds.minZ < bounds.maxZ)
        {
            pitchBounds = bounds;
        }

        if (ImGui::Button(u8"初期値に戻す###ResetPitchBounds"))
        {
            pitchBounds = PitchBounds{};
        }

        const auto& current = pitchBounds;
        ImGui::Text(
            u8"横幅 %.2f  /  奥行き %.2f",
            current.maxX - current.minX,
            current.maxZ - current.minZ);
    }

    if (ImGui::CollapsingHeader("Goal sprite"))
    {
        ImGui::PushID("GoalSprite");
        DrawSpriteImGui();
        ImGui::PopID();
    }

    if (m_show2DOverLayDebug &&
        ImGui::CollapsingHeader("Minimap"))
    {
        ImGui::PushID("Minimap");
        m_soccer2DOverLay.DrawContentsImGui();
        ImGui::PopID();
    }
#endif
}

void SoccerWorld::DrawSpriteImGui()
{
#ifdef USE_IMGUI
    ImGui::TextUnformatted("Position");
    ImGui::DragFloat("X", &m_spriteX, 0.1f);
    ImGui::DragFloat("Y", &m_spriteY, 0.1f);

    ImGui::Separator();

    ImGui::TextUnformatted("Size");
    ImGui::DragFloat("Width", &m_spriteW, 0.1f);
    ImGui::DragFloat("Height", &m_spriteH, 0.1f);
#endif
}


