#include <base/time.h>
#include <base/vmath.h>

#include <engine/graphics.h>
#include <engine/keys.h>
#include <engine/shared/config.h>

#include <game/client/components/controls.h>
#include <game/client/gameclient.h>
#include <game/collision.h>
#include <game/client/prediction/entities/character.h>

#include <algorithm>
#include <array>
#include <cmath>

namespace
{
float AngleDelta(float To, float From)
{
	return std::remainder(To - From, 2.0f * pi);
}
}

bool CControls::HookAimReady() const
{
	const auto *pGame = GameClient();
	return g_Config.m_BcHookAim && Client()->State() == IClient::STATE_ONLINE &&
	       pGame->m_Snap.m_pLocalCharacter && !pGame->m_Snap.m_SpecInfo.m_Active &&
	       !pGame->m_Menus.IsActive() && !pGame->m_GameConsole.IsActive() && !pGame->m_Chat.IsActive() &&
	       static_cast<IEngineGraphics *>(Graphics())->WindowActive();
}

float CControls::HookAimReach() const
{
	const float Hook = GameClient()->m_aTuning[g_Config.m_ClDummy].m_HookLength;
	return g_Config.m_BcHookAimRange > 0 ? std::min(Hook, (float)g_Config.m_BcHookAimRange) : Hook;
}

bool CControls::HookAimHeld() const
{
	if(!HookAimReady() || g_Config.m_BcHookAimKey == KEY_UNKNOWN || !Input()->KeyIsPressed(g_Config.m_BcHookAimKey))
		return false;
	return (CBinds::GetModifierMask(Input()) & g_Config.m_BcHookAimModifiers) == g_Config.m_BcHookAimModifiers;
}

void CControls::UpdateHookAim()
{
	const int Conn = g_Config.m_ClDummy;
	if(!HookAimHeld())
	{
		m_HookAimTarget = -1;
		m_HookAimTime = 0;
		return;
	}
	if(m_HookAimConn != Conn)
	{
		m_HookAimConn = Conn;
		m_HookAimTarget = -1;
		m_HookAimTime = 0;
	}
	const int64_t Now = time_get();
	const float Dt = m_HookAimTime ? std::min(0.1f, (Now - m_HookAimTime) / (float)time_freq()) : 0.0f;
	m_HookAimTime = Now;
	const auto *pGame = GameClient();
	const int Local = pGame->m_Snap.m_LocalClientId;
	if(Local < 0 || Local >= MAX_CLIENTS || !pGame->m_Snap.m_aCharacters[Local].m_Active)
		return;
	const vec2 Origin = pGame->m_aClients[Local].m_RenderPos;
	const float Reach = HookAimReach(), Half = g_Config.m_BcHookAimFov * pi / 360.0f;
	const float Current = angle(m_aMousePos[Conn]);
	int Best = -1;
	float BestAngle = Half;
	for(int Id = 0; Id < MAX_CLIENTS; ++Id)
	{
		if(Id == Local || !pGame->m_Snap.m_aCharacters[Id].m_Active ||
			(g_Config.m_BcHookAimDummyOnly && (!Client()->DummyConnected() || Id != pGame->m_aLocalIds[!Conn])))
			continue;
		const vec2 Pos = pGame->m_aClients[Id].m_RenderPos;
		const vec2 Delta = Pos - Origin;
		const float Distance = length(Delta), Error = std::abs(AngleDelta(angle(Delta), Current));
		if(Distance <= 1.0f || Distance > Reach || Error > Half || (Id != m_HookAimTarget && Best >= 0 && Error >= BestAngle))
			continue;
		int Tele = 0;
		if(g_Config.m_BcHookAimWalls && Collision()->IntersectLineTeleHook(Origin, Pos, nullptr, nullptr, &Tele) != 0)
			continue;
		Best = Id;
		BestAngle = Error;
		if(Id == m_HookAimTarget)
			break;
	}
	m_HookAimTarget = Best;
	if(Best < 0)
		return;
	const vec2 Delta = pGame->m_aClients[Best].m_RenderPos - Origin;
	const float Smooth = (g_Config.m_BcHookAimSmooth - 1) / 99.0f;
	const float Alpha = Smooth == 0.0f ? 1.0f : -std::expm1(-Dt / (0.005f + Smooth * Smooth * 0.6f));
	vec2 Aim = direction(Current + AngleDelta(angle(Delta), Current) * Alpha) * std::min(Reach, std::max(80.0f, length(Delta)));
	m_aMousePos[Conn] = Aim;
	m_aMouseInputType[Conn] = EMouseInputType::AUTOMATED;
	ClampMousePos();
}

void CControls::RenderHookAim()
{
	if(!g_Config.m_BcHookAimDraw || !HookAimReady())
		return;
	const auto *pGame = GameClient();
	const int Local = pGame->m_Snap.m_LocalClientId;
	const float Reach = HookAimReach();
	if(Local < 0 || Local >= MAX_CLIENTS || !pGame->m_Snap.m_aCharacters[Local].m_Active || Reach <= 0.0f)
		return;
	const vec2 Origin = pGame->m_aClients[Local].m_RenderPos;
	const float Current = angle(m_aMousePos[g_Config.m_ClDummy]), Half = g_Config.m_BcHookAimFov * pi / 360.0f;
	const auto &Camera = pGame->m_Camera;
	const auto Old = Graphics()->GetScreen();
	const float Aspect = Graphics()->ScreenAspect();
	Graphics()->MapScreen(Graphics()->MapScreenToWorld(Camera.m_Center.x, Camera.m_Center.y, 100, 100, 100, 0, 0, Aspect, Camera.m_Zoom));
	float Width, Height;
	Graphics()->CalcScreenParams(Aspect, Camera.m_Zoom, &Width, &Height);
	const float Pixel = Width / std::max(1, Graphics()->ScreenWidth());
	const bool Locked = m_HookAimTarget >= 0 && HookAimHeld();
	const ColorRGBA Tint = color_cast<ColorRGBA>(ColorHSLA(Locked ? g_Config.m_BcHookAimLockColor : g_Config.m_BcHookAimColor));
	std::array<IGraphics::CFreeformItem, 98> aQuads;
	Graphics()->TextureClear();
	Graphics()->QuadsBegin();
	for(int Pass = 0; Pass < 2; ++Pass)
	{
		const float Thickness = Pixel * (Pass == 0 ? 1.7f : 0.55f);
		Graphics()->SetColor(ColorRGBA(Tint.r, Tint.g, Tint.b, Pass == 0 ? 0.10f : 0.65f));
		auto Segment = [&](int Index, vec2 A, vec2 B) {
			const vec2 D = B - A;
			const float Len = length(D);
			const vec2 N = Len > 0.0001f ? vec2(-D.y, D.x) * (Thickness / Len) : vec2(0, 0);
			aQuads[Index] = IGraphics::CFreeformItem(A + N, B + N, A - N, B - N);
		};
		const float Start = std::min(22.0f, Reach);
		vec2 Prev = Origin + direction(Current - Half) * Reach;
		Segment(0, Origin + direction(Current - Half) * Start, Prev);
		for(int i = 1; i <= 96; ++i)
		{
			const vec2 Next = Origin + direction(Current - Half + 2.0f * Half * i / 96.0f) * Reach;
			Segment(i, Prev, Next);
			Prev = Next;
		}
		Segment(97, Origin + direction(Current + Half) * Start, Prev);
		Graphics()->QuadsDrawFreeform(aQuads.data(), aQuads.size());
	}
	Graphics()->QuadsEnd();
	Graphics()->MapScreen(Old);
}

// Hammer assistance modifies only the outgoing input, never the physical mouse/key state.
bool CControls::ApplyHammerInput(CNetObj_PlayerInput &Outgoing)
{
    const int Conn = g_Config.m_ClDummy;
    auto *pGame = GameClient();
    const int Local = pGame->m_Snap.m_LocalClientId;
    const int Tick = Client()->PredGameTick(Conn);
    vec2 Aim(1.0f, 0.0f);
    bool Request = false;
    const bool Ready = g_Config.m_ElyHammer && Client()->State() == IClient::STATE_ONLINE &&
        Local >= 0 && Local < MAX_CLIENTS && pGame->m_Snap.m_pLocalCharacter &&
        !pGame->m_Snap.m_SpecInfo.m_Active && !pGame->IsWorldPaused() &&
        (Outgoing.m_PlayerFlags & PLAYERFLAG_PLAYING) && !pGame->m_Menus.IsActive() &&
        !pGame->m_Chat.IsActive() && !pGame->m_GameConsole.IsActive() &&
        static_cast<IEngineGraphics *>(Graphics())->WindowActive();
    auto *pLocal = Ready ? pGame->m_PredictedWorld.GetCharacterById(Local) : nullptr;
    if(pLocal && pLocal->GetActiveWeapon() == WEAPON_HAMMER &&
        pGame->m_Snap.m_pLocalCharacter->m_Weapon == WEAPON_HAMMER &&
        !pLocal->HammerHitDisabled() && pLocal->GetWeaponAmmo(WEAPON_HAMMER) != 0 && pLocal->GetReloadTimer() == 0 &&
        !pLocal->m_FreezeTime && !pLocal->Core()->m_DeepFrozen &&
        (!Outgoing.m_WantedWeapon || Outgoing.m_WantedWeapon == WEAPON_HAMMER + 1) &&
        Outgoing.m_NextWeapon == m_aLastData[Conn].m_NextWeapon &&
        Outgoing.m_PrevWeapon == m_aLastData[Conn].m_PrevWeapon && !(Outgoing.m_Fire & 1))
    {
        auto Allowed = [&](int Id, const CCharacter *pChar) {
            const bool Frozen = pChar->m_FreezeTime != 0 || pChar->Core()->m_DeepFrozen ||
                pChar->Core()->m_LiveFrozen || pChar->Core()->m_IsInFreeze ||
                pGame->m_aClients[Id].m_FreezeEnd != 0;
            return ElyHammer::Allowed(g_Config.m_ElyHammerTargetMode, g_Config.m_ElyHammerTargets,
                pGame->m_aClients[Id].m_aName, g_Config.m_ElyHammerLiveOnly != 0, Frozen);
        };
        std::vector<ElyHammer::CTarget> Targets;
        for(int Id = 0; Id < MAX_CLIENTS; ++Id)
        {
            auto *pTarget = pGame->m_PredictedWorld.GetCharacterById(Id);
            if(Id == Local || !pGame->m_Snap.m_aCharacters[Id].m_Active || !pTarget || !pLocal->CanCollide(Id)) continue;
            const vec2 Delta = pTarget->m_Pos - pLocal->m_Pos;
            Targets.push_back({Delta.x, Delta.y, Allowed(Id, pTarget)});
        }
        Request = ElyHammer::SelectTarget(Targets, Aim.x, Aim.y);
    }
    const int Physical = Outgoing.m_Fire;
    const bool WasPressed = (m_aHammerFire[Conn].m_Offset & 1) != 0;
    const int Delay = std::max(1, (int)(pGame->m_aTuning[Conn].m_HammerHitFireDelay * Client()->GameTickSpeed() / 1000.0f));
    const bool Changed = m_aHammerFire[Conn].Update(Physical, Request, Tick, Delay, INPUT_STATE_MASK, Outgoing.m_Fire);
    if(Changed && !WasPressed && Request && (Outgoing.m_Fire & 1))
    {
        m_aHammerAim[Conn] = Aim;
        Outgoing.m_TargetX = (int)(Aim.x * 1000.0f);
        Outgoing.m_TargetY = (int)(Aim.y * 1000.0f);
    }
    return Changed;
}

void CControls::HammerPredictionInput(int Conn, CNetObj_PlayerInput &Input) const
{
    const auto &State = m_aHammerFire[Conn];
    int Offset = State.m_Offset;
    const bool Manual = Input.m_Fire != State.m_LastPhysical || (Input.m_Fire & 1);
    if(Manual && (Offset & 1)) ++Offset;
    Input.m_Fire = (Input.m_Fire + Offset) & INPUT_STATE_MASK;
    if((Offset & 1) && !Manual)
    {
        Input.m_TargetX = (int)(m_aHammerAim[Conn].x * 1000.0f);
        Input.m_TargetY = (int)(m_aHammerAim[Conn].y * 1000.0f);
    }
}
void CControls::HammerInactiveInput(int Conn, CNetObj_PlayerInput &Input)
{
    m_aHammerFire[Conn].Update(Input.m_Fire, false, Client()->PredGameTick(Conn), 1, INPUT_STATE_MASK, Input.m_Fire);
}
