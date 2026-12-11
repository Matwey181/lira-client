/* Copyright © 2026 BestProject Team */
#include "client_indicator.h"
#include <engine/shared/config.h>

// Ely does not register with BestClient, fetch its token/user directory, or
// classify itself/other clients using BestClient's official-build service.
CClientIndicator::CClientIndicator() = default;
void CClientIndicator::OnInit()
{
 g_Config.m_BcDiscordRPC = 0; g_Config.m_BcAutoUpdate = 0;
 g_Config.m_BcMastersrv = 0; g_Config.m_BcVoiceChatEnable = 0;
 g_Config.m_BrFilterBestclient = 0;
 g_Config.m_BcClientIndicatorServerAddress[0] = '\0';
 g_Config.m_BcClientIndicatorBrowserUrl[0] = '\0';
 g_Config.m_BcClientIndicatorTokenUrl[0] = '\0';
 g_Config.m_BcClientIndicatorSharedToken[0] = '\0';
 g_Config.m_BcClientIndicatorSecretKey[0] = '\0';
}
void CClientIndicator::OnReset() {}
void CClientIndicator::OnUpdate() {}
void CClientIndicator::OnStateChange(int NewState, int OldState) { (void)NewState; (void)OldState; }
void CClientIndicator::OnShutdown() {}
bool CClientIndicator::IsPlayerBestClient(int ClientId) const { (void)ClientId; return false; }
bool CClientIndicator::IsPlayerDeveloper(int ClientId) const { (void)ClientId; return false; }
bool CClientIndicator::IsPlayerFakeVersion(int ClientId) const { (void)ClientId; return false; }
bool CClientIndicator::IsPlayerLightEdition(int ClientId) const { (void)ClientId; return false; }
bool CClientIndicator::GetPlayerVersionLabel(int ClientId, char *pVersion, int VersionSize) const
{
 (void)ClientId;
 if(pVersion && VersionSize > 0) pVersion[0] = '\0';
 return false;
}
void CClientIndicator::RefreshBrowserCache(bool Force) { (void)Force; }
void CClientIndicator::RefreshToken(bool Force) { (void)Force; }
void CClientIndicator::ReapplyBrowserSnapshot() {}
bool CClientIndicator::IsBrowserCacheRefreshing() const { return false; }
