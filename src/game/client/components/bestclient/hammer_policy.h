#ifndef GAME_CLIENT_COMPONENTS_BESTCLIENT_HAMMER_POLICY_H
#define GAME_CLIENT_COMPONENTS_BESTCLIENT_HAMMER_POLICY_H
#include <cmath>
#include <string>
#include <string_view>
#include <vector>

namespace ElyHammer
{
// Tabs cannot occur in a sanitized player name. Keep complete names, including spaces.
inline std::vector<std::string> Names(std::string_view List)
{
    std::vector<std::string> Result;
    while(!List.empty())
    {
        const auto End = List.find('\t');
        const auto Name = List.substr(0, End);
        if(!Name.empty()) Result.emplace_back(Name);
        if(End == std::string_view::npos) break;
        List.remove_prefix(End + 1);
    }
    return Result;
}
inline bool Contains(std::string_view List, std::string_view Name)
{
    for(const auto &Entry : Names(List)) if(Entry == Name) return true;
    return false;
}
inline bool Allowed(int Mode, std::string_view List, std::string_view Name, bool LiveOnly, bool Frozen)
{
    if(LiveOnly && Frozen) return false;
    return Mode == 0 || (Contains(List, Name) == (Mode == 1));
}
inline bool InSwing(float X, float Y, float AimX, float AimY)
{
    // Same query as CCharacter::FireWeapon: center + 28 * .75, radius 14 + 28.
    const float Dx = X - AimX * 21.0f, Dy = Y - AimY * 21.0f;
    return Dx * Dx + Dy * Dy < 42.0f * 42.0f;
}
struct CTarget
{
    float m_X, m_Y;
    bool m_Allowed;
};
inline bool SelectTarget(const std::vector<CTarget> &Targets, float &AimX, float &AimY)
{
    float Best = 64.0f;
    bool Found = false;
    for(const auto &Target : Targets)
    {
        if(!Target.m_Allowed) continue;
        const float Dist = std::sqrt(Target.m_X * Target.m_X + Target.m_Y * Target.m_Y);
        const float X = Dist > .001f ? Target.m_X / Dist : 1.0f;
        const float Y = Dist > .001f ? Target.m_Y / Dist : 0.0f;
        if(Dist >= Best || !InSwing(Target.m_X, Target.m_Y, X, Y)) continue;
        bool Protected = false;
        for(const auto &Other : Targets)
            if(!Other.m_Allowed && InSwing(Other.m_X, Other.m_Y, X, Y)) { Protected = true; break; }
        if(!Protected) { Best = Dist; AimX = X; AimY = Y; Found = true; }
    }
    return Found;
}
struct CFireState
{
    int m_Offset = 0;
    int m_LastPhysical = 0;
    int m_NextTick = 0;
    bool Update(int Physical, bool Request, int Tick, int Delay, int Mask, int &Outgoing)
    {
        const bool Changed = Physical != m_LastPhysical;
        m_LastPhysical = Physical;
        const bool Release = (m_Offset & 1) != 0;
        if(Release) ++m_Offset;
        const bool Press = !Release && !Changed && !(Physical & 1) && Request && Tick >= m_NextTick;
        if(Press)
        {
            ++m_Offset;
            m_NextTick = Tick + Delay;
        }
        m_Offset &= Mask;
        Outgoing = (Physical + m_Offset) & Mask;
        return Press || Release;
    }
};
}
#endif
