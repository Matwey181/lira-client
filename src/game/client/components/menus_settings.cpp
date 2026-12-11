/* (c) Magnus Auvinen. See licence.txt in the root of the distribution for more information. */
/* If you are missing that file, acquire a complete release at teeworlds.com.                */
#include "menus.h"

#include <base/dbg.h>
#include <base/math.h>
#include <base/str.h>

#include <engine/graphics.h>
#include <engine/font_icons.h>
#include <engine/keys.h>
#include <base/time.h>
#include <cmath>
#include <engine/shared/config.h>
// bestclient
#include <engine/updater.h>
#include <SDL.h>
// bestclient

#include <game/client/components/menu_background.h>
#include <game/client/gameclient.h>
#include <game/client/ui.h>
#include <game/client/ui_listbox.h> // bestclient
// bestclient
#include <game/client/components/bestclient/ui_theme/settings_nav.h>
#include <game/client/components/bestclient/ui_theme/style.h>
#include <game/client/components/bestclient/settings_search.h>
// bestclient
#include <game/localization.h>

void CMenus::SetNeedSendInfo()
{
	if(m_Dummy)
		m_NeedSendDummyinfo = true;
	else
		m_NeedSendinfo = true;
}

CUi::EPopupMenuFunctionResult CMenus::PopupSettingsCountrySelection(void *pContext, CUIRect View, bool Active) // bestclient
{
	SPopupSettingsCountrySelectionContext *pPopupContext = static_cast<SPopupSettingsCountrySelectionContext *>(pContext);
	CMenus *pMenus = pPopupContext->m_pMenus;

	static CListBox s_ListBox;
	s_ListBox.SetActive(Active);
	s_ListBox.DoStart(50.0f, pMenus->GameClient()->m_CountryFlags.Num(), 8, 1, -1, &View, false);

	if(pPopupContext->m_New)
	{
		pPopupContext->m_New = false;
		s_ListBox.ScrollToSelected();
	}

	for(size_t i = 0; i < pMenus->GameClient()->m_CountryFlags.Num(); ++i)
	{
		const CCountryFlags::CCountryFlag &Entry = pMenus->GameClient()->m_CountryFlags.GetByIndex(i);
		const CListboxItem Item = s_ListBox.DoNextItem(&Entry, Entry.m_CountryCode == pPopupContext->m_Selection);
		if(!Item.m_Visible)
			continue;

		CUIRect FlagRect, Label;
		Item.m_Rect.Margin(5.0f, &FlagRect);
		FlagRect.HSplitBottom(12.0f, &FlagRect, &Label);
		Label.HSplitTop(2.0f, nullptr, &Label);
		const float OldWidth = FlagRect.w;
		FlagRect.w = FlagRect.h * 2.0f;
		FlagRect.x += (OldWidth - FlagRect.w) / 2.0f;
		pMenus->GameClient()->m_CountryFlags.Render(Entry.m_CountryCode, ColorRGBA(1.0f, 1.0f, 1.0f, 1.0f), FlagRect.x, FlagRect.y, FlagRect.w, FlagRect.h);
		pMenus->Ui()->DoLabel(&Label, Entry.m_aCountryCodeString, 10.0f, TEXTALIGN_MC);
	}

	const int NewSelected = s_ListBox.DoEnd();
	if(NewSelected >= 0 && (size_t)NewSelected < pMenus->GameClient()->m_CountryFlags.Num())
		pPopupContext->m_Selection = pMenus->GameClient()->m_CountryFlags.GetByIndex(NewSelected).m_CountryCode;
	if(s_ListBox.WasItemSelected() || s_ListBox.WasItemActivated())
	{
		if(pPopupContext->m_pCountry != nullptr && NewSelected >= 0 && (size_t)NewSelected < pMenus->GameClient()->m_CountryFlags.Num())
		{
			*pPopupContext->m_pCountry = pPopupContext->m_Selection;
			pMenus->SetNeedSendInfo();
		}
		return CUi::POPUP_CLOSE_CURRENT;
	}

	return CUi::POPUP_KEEP_OPEN;
} // bestclient


namespace
{
void ElyCard(const CUIRect &Rect, float Radius, bool Hot = false)
{
	Rect.Draw(ColorRGBA(0.27f, 0.27f, 0.30f, Hot ? 0.85f : 0.60f), IGraphics::CORNER_ALL, Radius);
	CUIRect Inner = Rect;
	Inner.Margin(0.65f, &Inner);
	Inner.Draw(ColorRGBA(Hot ? 0.105f : 0.073f, Hot ? 0.105f : 0.073f, Hot ? 0.12f : 0.085f, 0.98f), IGraphics::CORNER_ALL, std::max(0.0f, Radius - 0.65f));
}
}

void CMenus::RenderSettingsElyGeneral(CUIRect MainView)
{
	const float S = Ui()->Screen()->h / 941.0f;
	static bool s_More = false;
	static CButtonContainer s_MoreButton;
	CUIRect More = {MainView.x + 240.0f * S, MainView.y - 66.0f * S, 210.0f * S, 30.0f * S};
	ElyCard(More, 15.0f * S, Ui()->MouseHovered(&More));
	Ui()->DoLabel(&More, s_More ? Localize("Back") : Localize("More settings"), 15.0f * S, TEXTALIGN_MC);
	if(Ui()->DoButtonLogic(&s_MoreButton, 0, &More, BUTTONFLAG_LEFT))
		s_More = !s_More;

	static CScrollRegion s_Scroll;
	CScrollRegionParams Params;
	Params.m_ScrollbarThickness = 6.0f;
	Params.m_ScrollUnit = 55.0f * S;
	Params.m_ScrollbarNoOuterMargin = true;
	s_Scroll.Begin(&MainView, &Params);
	CUIRect Body = MainView;
	Body.h = s_More ? std::max(650.0f, MainView.h) : std::max(MainView.h, (g_Config.m_ClDyncam ? 500.0f : 430.0f) * S);
	s_Scroll.AddRect(Body);
	if(s_More)
		RenderSettingsGeneral(Body);
	else
	{
		CUIRect Left, Right;
		Body.VSplitMid(&Left, &Right, 38.0f * S);
		const float RowHeight = 62.0f * S, Gap = 12.0f * S;
		const auto Check = [&](CUIRect &Column, const void *pId, const char *pName, int *pValue) {
			CUIRect Row;
			Column.HSplitTop(RowHeight, &Row, &Column);
			Column.HSplitTop(Gap, nullptr, &Column);
			if(DoButton_CheckBox(pId, pName, *pValue != 0, &Row))
				*pValue = !*pValue;
		};
		const auto Slider = [&](CUIRect &Column, int *pValue, const char *pName, int Min, int Max, unsigned Flags) {
			CUIRect Card, Inside;
			Column.HSplitTop(96.0f * S, &Card, &Column);
			Column.HSplitTop(Gap, nullptr, &Column);
			ElyCard(Card, 22.0f * S);
			Card.Margin(22.0f * S, &Inside);
			Inside.h = Card.h - 28.0f * S;
			Ui()->DoScrollbarOption(pValue, pValue, &Inside, pName, Min, Max, &CUi::ms_LinearScrollbarScale, Flags | CUi::SCROLLBAR_OPTION_MULTILINE);
		};

		const bool Dyncam = g_Config.m_ClDyncam || g_Config.m_ClMouseFollowfactor > 0;
		CUIRect CameraRow;
		Left.HSplitTop(RowHeight, &CameraRow, &Left);
		Left.HSplitTop(Gap, nullptr, &Left);
		if(DoButton_CheckBox(&g_Config.m_ClDyncam, Localize("Dynamic Camera"), Dyncam, &CameraRow))
		{
			g_Config.m_ClDyncam = !Dyncam;
			if(Dyncam)
				g_Config.m_ClMouseFollowfactor = 0;
		}
		if(g_Config.m_ClDyncam)
		{
			int Smooth = g_Config.m_ClDyncamSmoothness != 0;
			const int Previous = Smooth;
			Check(Left, &g_Config.m_ClDyncamSmoothness, Localize("Smooth Dynamic Camera"), &Smooth);
			if(Smooth != Previous)
			{
				g_Config.m_ClDyncamSmoothness = Smooth ? 50 : 0;
				if(Smooth)
					g_Config.m_ClDyncamStabilizing = 50;
			}
		}
		Check(Left, &g_Config.m_ClAutoswitchWeapons, Localize("Switch weapon on pickup"), &g_Config.m_ClAutoswitchWeapons);
		Check(Left, &g_Config.m_ClAutoswitchWeaponsOutOfAmmo, Localize("Switch weapon when out of ammo"), &g_Config.m_ClAutoswitchWeaponsOutOfAmmo);
		Slider(Left, &g_Config.m_ClRefreshRate, Localize("Update Rate"), 10, 1000, CUi::SCROLLBAR_OPTION_INFINITE | CUi::SCROLLBAR_OPTION_NOCLAMPVALUE | CUi::SCROLLBAR_OPTION_DELAYUPDATE);
		static char s_PowerId;
		int Power = g_Config.m_ClRefreshRate != 0 && g_Config.m_ClRefreshRate <= 480;
		const int PreviousPower = Power;
		Check(Left, &s_PowerId, Localize("Save power by lowering update rate"), &Power);
		if(Power != PreviousPower)
			g_Config.m_ClRefreshRate = Power ? 480 : 0;

		Check(Right, &g_Config.m_ClAutoDemoRecord, Localize("Automatically record demos"), &g_Config.m_ClAutoDemoRecord);
		Slider(Right, &g_Config.m_ClAutoDemoMax, Localize("Max demos"), 1, 1000, CUi::SCROLLBAR_OPTION_INFINITE);
		Check(Right, &g_Config.m_ClAutoScreenshot, Localize("Automatically take game over screenshot"), &g_Config.m_ClAutoScreenshot);
		Check(Right, &g_Config.m_ClAutoStatboardScreenshot, Localize("Automatically take statboard screenshot"), &g_Config.m_ClAutoStatboardScreenshot);
		Check(Right, &g_Config.m_ClAutoCSV, Localize("Automatically create statboard csv"), &g_Config.m_ClAutoCSV);
	}
	s_Scroll.End();
}

void CMenus::RenderSettings(CUIRect MainView)
{
	// bestclient
	if(m_AssetsEditorState.m_Open)
		SDL_ShowCursor(SDL_ENABLE);
	if(m_AssetsEditorState.m_Open && m_AssetsEditorState.m_ExploreSide >= 0 && !Ui()->IsPopupOpen() && Ui()->ConsumeHotkey(CUi::HOTKEY_ESCAPE))
		m_AssetsEditorState.m_ExploreSide = -1;
	if(m_AssetsEditorState.m_Open && m_AssetsEditorState.m_ExploreSide < 0 && g_Config.m_UiSettingsPage == SETTINGS_ASSETS)
	{
		RenderAssetsEditorScreen(*Ui()->Screen());
		return;
	}
	// bestclient


	BestClientUiTheme::CElySettingsScope ElyScope;
	TextRender()->SetCustomFace("Google Sans");
	TextRender()->TextColor(0.96f, 0.96f, 0.975f, 1.0f);
	const bool Ingame = Client()->State() == IClient::STATE_ONLINE;
	const CUIRect Screen = Ingame ? MainView : *Ui()->Screen();
	const float S = std::min(Screen.h / 941.0f, Screen.w / 1050.0f);
	const float Margin = 44.0f * S;
	m_MenusStart.RenderElyBackground(Screen, true);
	const auto Label = [&](CUIRect Rect, const char *pText, float Size, int Align = TEXTALIGN_ML) {
		Ui()->DoLabel(&Rect, pText, Size * S, Align);
	};
	const auto Icon = [&](CUIRect Rect, const char *pText, float Size) {
		TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
		Label(Rect, pText, Size, TEXTALIGN_MC);
		TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
	};
	const bool Modal = HasOpenPopup() || GameClient()->m_GameConsole.IsActive();
	const auto Click = [&](const void *pId, CUIRect Rect) {
		return !Modal && Ui()->DoButtonLogic(pId, 0, &Rect, BUTTONFLAG_LEFT);
	};
	static char s_Home;
	const CUIRect Brand = {Screen.x + Margin, Screen.y + 21.0f * S, 72.0f * S, 45.0f * S};
	TextRender()->SetCustomFace(BESTCLIENT_BETTER_FONT_FACE);
	Label(Brand, "ely.", 38.0f);
	TextRender()->SetCustomFace("Google Sans");
	if(Click(&s_Home, Brand))
		SetShowStart(true);
	CUIRect Version = {Brand.x + 78.0f * S, Brand.y + 7.0f * S, 78.0f * S, 31.0f * S};
	ElyCard(Version, 15.5f * S);
	Label(Version, "v1.0.0", 17.0f, TEXTALIGN_MC);

	BestClientSettingsSearch::Update(Client()->RenderFrameTime());
	const float SearchWidth = std::min(500.0f * S, Screen.w * 0.35f);
	const CUIRect Search = {Screen.x + Screen.w - Margin - SearchWidth, Screen.y + 86.0f * S, SearchWidth, 44.0f * S};
	BestClientSettingsSearch::RenderElySearch(this, Ui(), GameClient(), Input(), Search);



	if(g_Config.m_UiSettingsPage == SETTINGS_LANGUAGE || g_Config.m_UiSettingsPage == SETTINGS_PLAYER)
		g_Config.m_UiSettingsPage = g_Config.m_UiSettingsPage == SETTINGS_LANGUAGE ? SETTINGS_GENERAL : SETTINGS_TEE;

	const int aPages[] = {SETTINGS_GENERAL, SETTINGS_TEE, SETTINGS_APPEARANCE, SETTINGS_ASSETS, SETTINGS_CONTROLS, SETTINGS_GRAPHICS, SETTINGS_SOUND, SETTINGS_DDNET, SETTINGS_TCLIENT, SETTINGS_BESTCLIENT};
	const char *apIcons[] = {FontIcon::GEAR, FontIcon::USER, "\uF553", FontIcon::BRUSH, FontIcon::KEYBOARD, "\uF390", "\uF028", FontIcon::EARTH_AMERICAS, FontIcon::LAYER_GROUP, "\uE2CA"};
	const char *apTitles[] = {Localize("General"), Localize("Tee"), Localize("Appearance"), Localize("Assets"), Localize("Controls"), Localize("Graphics"), Localize("Sound"), Localize("DDNet"), "TClient", "Ely Client"};
	constexpr int NumPages = 10;
	int Selected = 0;
	for(int i = 0; i < NumPages; ++i)
	{
		if(g_Config.m_UiSettingsPage == aPages[i])
			Selected = i;
	}
	if(g_Config.m_UiSettingsPage == SETTINGS_PROFILES || g_Config.m_UiSettingsPage == SETTINGS_CONFIGS || g_Config.m_UiSettingsPage == SETTINGS_CREDITS)
		Selected = 8;

	const float DockWidth = std::min(770.0f * S, Screen.w - Margin * 2.0f);
	const CUIRect Dock = {Screen.x + (Screen.w - DockWidth) * 0.5f, Screen.y + Screen.h - 78.0f * S, DockWidth, 60.0f * S};
	ElyCard(Dock, Dock.h * 0.5f);
	const float SlotWidth = (Dock.w - 20.0f * S) / NumPages;
	static float s_SelectedPosition = 0.0f;
	const float Blend = g_Config.m_BcAnimations ? 1.0f - std::exp(-Client()->RenderFrameTime() * 18.0f) : 1.0f;
	s_SelectedPosition = mix(s_SelectedPosition, (float)Selected, Blend);
	const CUIRect Selection = {Dock.x + 10.0f * S + s_SelectedPosition * SlotWidth, Dock.y + 7.0f * S, SlotWidth, Dock.h - 14.0f * S};
	Selection.Draw(ColorRGBA(0.28f, 0.28f, 0.31f, 0.92f), IGraphics::CORNER_ALL, Selection.h * 0.5f);
	static CButtonContainer s_aDock[NumPages];
	for(int i = 0; i < NumPages; ++i)
	{
		const CUIRect Slot = {Dock.x + 10.0f * S + i * SlotWidth, Dock.y + 7.0f * S, SlotWidth, Dock.h - 14.0f * S};
		TextRender()->TextColor(1, 1, 1, Selected == i || Ui()->MouseHovered(&Slot) ? 1.0f : 0.78f);
		static const char *Material[]={"\uE8B8","\uE7FD","\uE40A","\uE2C7","\uE312","\uE30A","\uE050","\uF06E","\uE429","\uE65F"};
        TextRender()->SetCustomFace("Material Icons Outlined");Label(Slot,Material[i],30.0f,TEXTALIGN_MC);TextRender()->SetCustomFace("Google Sans");
		GameClient()->m_Tooltips.DoToolTip(&s_aDock[i], &Slot, apTitles[i]);
		if(Click(&s_aDock[i], Slot))
		{
			g_Config.m_UiSettingsPage = aPages[i];
			Selected = i;
		}
	}
	TextRender()->TextColor(0.96f, 0.96f, 0.975f, 1);

	const bool NeedRestart = m_NeedRestartGraphics || m_NeedRestartSound || m_NeedRestartUpdate || m_NeedRestartDiscord;
	CUIRect RestartBar = {Screen.x + Margin, Dock.y - 34.0f * S, Screen.w - Margin * 2, 25.0f * S};
	const char *pHeading = apTitles[Selected];
	if(g_Config.m_UiSettingsPage == SETTINGS_PROFILES)
		pHeading = Localize("Profiles");
	else if(g_Config.m_UiSettingsPage == SETTINGS_CONFIGS)
		pHeading = Localize("Configs");
	else if(g_Config.m_UiSettingsPage == SETTINGS_CREDITS)
		pHeading = Localize("Credits");
	Label({Screen.x + Margin, Screen.y + 78.0f * S, Screen.w * 0.52f, 36.0f * S}, pHeading, 28.0f);

	MainView = {Screen.x + Margin, Screen.y + 148.0f * S, Screen.w - 2 * Margin, Dock.y - Screen.y - 164.0f * S};
	if(NeedRestart)
		MainView.h -= 35.0f * S;
	if(g_Config.m_UiSettingsPage == SETTINGS_GENERAL && Screen.w / Screen.h > 1.5f)
		MainView.w *= 0.92f;

	if(Selected == 8)
	{
		static CButtonContainer s_aExtras[4];
		const int aExtraPages[] = {SETTINGS_TCLIENT, SETTINGS_PROFILES, SETTINGS_CONFIGS, SETTINGS_CREDITS};
		const char *apExtras[] = {"TClient", Localize("Profiles"), Localize("Configs"), Localize("Credits")};
		CUIRect Tabs;
		MainView.HSplitTop(30.0f * S, &Tabs, &MainView);
		MainView.HSplitTop(12.0f * S, nullptr, &MainView);
		for(int i = 0; i < 4; ++i)
		{
			CUIRect Button;
			Tabs.VSplitLeft(Tabs.w / (4 - i), &Button, &Tabs);
			Button.VMargin(3.0f * S, &Button);
			if(DoButton_Menu(&s_aExtras[i], apExtras[i], g_Config.m_UiSettingsPage == aExtraPages[i], &Button))
				g_Config.m_UiSettingsPage = aExtraPages[i];
		}
	}

	const int Key = g_Config.m_UiSettingsPage * 10000 + GetTClientSettingsTab() * 100 + GetBestClientSettingsTab();
	static int s_LastKey = -1;
	static int64_t s_LastFrame = 0;
	static float s_Reveal = 0;
	const int64_t Now = time_get();
	if(Key != s_LastKey || Now - s_LastFrame > time_freq() / 2)
	{
		s_LastKey = Key;
		s_Reveal = 0;
	}
	s_LastFrame = Now;
	s_Reveal = g_Config.m_BcAnimations ? std::min(1.0f, s_Reveal + Client()->RenderFrameTime() / 0.23f) : 1.0f;
	const float Eased = 1.0f - std::pow(1.0f - s_Reveal, 3.0f);
	CUIRect Animated = MainView;
	Animated.y += (1.0f - Eased) * 18.0f * S;
	const bool Enabled = Ui()->Enabled();
	if(s_Reveal < 0.65f && !Ui()->IsPopupOpen())
		Ui()->SetEnabled(false);
	if(g_Config.m_UiSettingsPage == SETTINGS_GENERAL)
		RenderSettingsElyGeneral(Animated);
	else
	{
		Ui()->ClipEnable(&MainView);
		RenderSettingsPage(Animated);
		Ui()->ClipDisable();
	}
	Ui()->SetEnabled(Enabled);
	if(Eased < 1.0f)
		MainView.Draw(ColorRGBA(0.035f, 0.035f, 0.045f, (1.0f - Eased) * 0.94f), IGraphics::CORNER_NONE, 0);

	if(NeedRestart)
	{
		// bestclient
		CUIRect RestartWarning, RestartButton;
#if defined(CONF_AUTOUPDATE)
		const bool UpdateReady = Updater()->GetCurrentState() == IUpdater::NEED_RESTART;
#else
		const bool UpdateReady = false;
#endif
		if(UpdateReady)
		{
			TextRender()->TextColor(0.7f, 1.0f, 0.7f, 1.0f);
			Ui()->DoLabel(&RestartBar, Localize("BestClient update downloaded! Restart to apply."), 14.0f, TEXTALIGN_ML);
			TextRender()->TextColor(1.0f, 1.0f, 1.0f, 1.0f);
		}
		else
		{
			RestartBar.VSplitRight(125.0f, &RestartWarning, &RestartButton);
			RestartWarning.VSplitRight(10.0f, &RestartWarning, nullptr);
			Ui()->DoLabel(&RestartWarning, Localize("You must restart the game for all settings to take effect."), 14.0f, TEXTALIGN_ML);

			static CButtonContainer s_RestartButton;
			if(DoButton_Menu(&s_RestartButton, Localize("Restart"), 0, &RestartButton))
			{
				if(Client()->State() == IClient::STATE_ONLINE || GameClient()->Editor()->HasUnsavedData())
				{
					m_Popup = POPUP_RESTART;
				}
				else
				{
					Client()->Restart();
				}
			}
		}
		// bestclient
	}
	TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
	if(!Ingame) GameClient()->m_ElyAccount.RenderNavigation(Screen, g_Config.m_UiSettingsPage == SETTINGS_BESTCLIENT ? 1 : 2, false, false);
	BestClientApplyMenuFont(TextRender());
	TextRender()->TextColor(TextRender()->DefaultTextColor());
}

bool CMenus::RenderHslaScrollbars(CUIRect *pRect, unsigned int *pColor, bool Alpha, float DarkestLight)
{
	const unsigned PrevPackedColor = *pColor;
	ColorHSLA Color(*pColor, Alpha);
	const ColorHSLA OriginalColor = Color;
	const char *apLabels[] = {Localize("Hue"), Localize("Sat."), Localize("Lht."), Localize("Alpha")};
	const float SizePerEntry = 20.0f;
	const float MarginPerEntry = 5.0f;
	const float PreviewMargin = 2.5f;
	const float PreviewHeight = 40.0f + 2 * PreviewMargin;
	const float OffY = (SizePerEntry + MarginPerEntry) * (3 + (Alpha ? 1 : 0)) - PreviewHeight;

	CUIRect Preview;
	pRect->VSplitLeft(PreviewHeight, &Preview, pRect);
	Preview.HSplitTop(OffY / 2.0f, nullptr, &Preview);
	Preview.HSplitTop(PreviewHeight, &Preview, nullptr);

	Preview.Draw(ColorRGBA(0.15f, 0.15f, 0.15f, 1.0f), IGraphics::CORNER_ALL, 4.0f + PreviewMargin);
	Preview.Margin(PreviewMargin, &Preview);
	Preview.Draw(color_cast<ColorRGBA>(Color.UnclampLighting(DarkestLight)), IGraphics::CORNER_ALL, 4.0f + PreviewMargin);

	auto &&RenderHueRect = [&](CUIRect *pColorRect) {
		float CurXOff = pColorRect->x;
		const float SizeColor = pColorRect->w / 6;

		// red to yellow
		{
			Graphics()->SetColor4(
				ColorRGBA(1, 0, 0, 1),
				ColorRGBA(1, 1, 0, 1),
				ColorRGBA(1, 1, 0, 1),
				ColorRGBA(1, 0, 0, 1));

			IGraphics::CFreeformItem Freeform(
				CurXOff, pColorRect->y,
				CurXOff + SizeColor, pColorRect->y,
				CurXOff, pColorRect->y + pColorRect->h,
				CurXOff + SizeColor, pColorRect->y + pColorRect->h);
			Graphics()->QuadsDrawFreeform(&Freeform, 1);
		}

		// yellow to green
		CurXOff += SizeColor;
		{
			Graphics()->SetColor4(
				ColorRGBA(1, 1, 0, 1),
				ColorRGBA(0, 1, 0, 1),
				ColorRGBA(0, 1, 0, 1),
				ColorRGBA(1, 1, 0, 1));

			IGraphics::CFreeformItem Freeform(
				CurXOff, pColorRect->y,
				CurXOff + SizeColor, pColorRect->y,
				CurXOff, pColorRect->y + pColorRect->h,
				CurXOff + SizeColor, pColorRect->y + pColorRect->h);
			Graphics()->QuadsDrawFreeform(&Freeform, 1);
		}

		CurXOff += SizeColor;
		// green to turquoise
		{
			Graphics()->SetColor4(
				ColorRGBA(0, 1, 0, 1),
				ColorRGBA(0, 1, 1, 1),
				ColorRGBA(0, 1, 1, 1),
				ColorRGBA(0, 1, 0, 1));

			IGraphics::CFreeformItem Freeform(
				CurXOff, pColorRect->y,
				CurXOff + SizeColor, pColorRect->y,
				CurXOff, pColorRect->y + pColorRect->h,
				CurXOff + SizeColor, pColorRect->y + pColorRect->h);
			Graphics()->QuadsDrawFreeform(&Freeform, 1);
		}

		CurXOff += SizeColor;
		// turquoise to blue
		{
			Graphics()->SetColor4(
				ColorRGBA(0, 1, 1, 1),
				ColorRGBA(0, 0, 1, 1),
				ColorRGBA(0, 0, 1, 1),
				ColorRGBA(0, 1, 1, 1));

			IGraphics::CFreeformItem Freeform(
				CurXOff, pColorRect->y,
				CurXOff + SizeColor, pColorRect->y,
				CurXOff, pColorRect->y + pColorRect->h,
				CurXOff + SizeColor, pColorRect->y + pColorRect->h);
			Graphics()->QuadsDrawFreeform(&Freeform, 1);
		}

		CurXOff += SizeColor;
		// blue to purple
		{
			Graphics()->SetColor4(
				ColorRGBA(0, 0, 1, 1),
				ColorRGBA(1, 0, 1, 1),
				ColorRGBA(1, 0, 1, 1),
				ColorRGBA(0, 0, 1, 1));

			IGraphics::CFreeformItem Freeform(
				CurXOff, pColorRect->y,
				CurXOff + SizeColor, pColorRect->y,
				CurXOff, pColorRect->y + pColorRect->h,
				CurXOff + SizeColor, pColorRect->y + pColorRect->h);
			Graphics()->QuadsDrawFreeform(&Freeform, 1);
		}

		CurXOff += SizeColor;
		// purple to red
		{
			Graphics()->SetColor4(
				ColorRGBA(1, 0, 1, 1),
				ColorRGBA(1, 0, 0, 1),
				ColorRGBA(1, 0, 0, 1),
				ColorRGBA(1, 0, 1, 1));

			IGraphics::CFreeformItem Freeform(
				CurXOff, pColorRect->y,
				CurXOff + SizeColor, pColorRect->y,
				CurXOff, pColorRect->y + pColorRect->h,
				CurXOff + SizeColor, pColorRect->y + pColorRect->h);
			Graphics()->QuadsDrawFreeform(&Freeform, 1);
		}
	};

	auto &&RenderSaturationRect = [&](CUIRect *pColorRect, const ColorRGBA &CurColor) {
		ColorHSLA LeftColor = color_cast<ColorHSLA>(CurColor);
		ColorHSLA RightColor = color_cast<ColorHSLA>(CurColor);

		LeftColor.s = 0.0f;
		RightColor.s = 1.0f;

		const ColorRGBA LeftColorRGBA = color_cast<ColorRGBA>(LeftColor);
		const ColorRGBA RightColorRGBA = color_cast<ColorRGBA>(RightColor);

		Graphics()->SetColor4(LeftColorRGBA, RightColorRGBA, RightColorRGBA, LeftColorRGBA);

		IGraphics::CFreeformItem Freeform(
			pColorRect->x, pColorRect->y,
			pColorRect->x + pColorRect->w, pColorRect->y,
			pColorRect->x, pColorRect->y + pColorRect->h,
			pColorRect->x + pColorRect->w, pColorRect->y + pColorRect->h);
		Graphics()->QuadsDrawFreeform(&Freeform, 1);
	};

	auto &&RenderLightingRect = [&](CUIRect *pColorRect, const ColorRGBA &CurColor) {
		ColorHSLA LeftColor = color_cast<ColorHSLA>(CurColor);
		ColorHSLA RightColor = color_cast<ColorHSLA>(CurColor);

		LeftColor.l = DarkestLight;
		RightColor.l = 1.0f;

		const ColorRGBA LeftColorRGBA = color_cast<ColorRGBA>(LeftColor);
		const ColorRGBA RightColorRGBA = color_cast<ColorRGBA>(RightColor);

		Graphics()->SetColor4(LeftColorRGBA, RightColorRGBA, RightColorRGBA, LeftColorRGBA);

		IGraphics::CFreeformItem Freeform(
			pColorRect->x, pColorRect->y,
			pColorRect->x + pColorRect->w, pColorRect->y,
			pColorRect->x, pColorRect->y + pColorRect->h,
			pColorRect->x + pColorRect->w, pColorRect->y + pColorRect->h);
		Graphics()->QuadsDrawFreeform(&Freeform, 1);
	};

	auto &&RenderAlphaRect = [&](CUIRect *pColorRect, const ColorRGBA &CurColorFull) {
		const ColorRGBA LeftColorRGBA = color_cast<ColorRGBA>(color_cast<ColorHSLA>(CurColorFull).WithAlpha(0.0f));
		const ColorRGBA RightColorRGBA = color_cast<ColorRGBA>(color_cast<ColorHSLA>(CurColorFull).WithAlpha(1.0f));

		Graphics()->SetColor4(LeftColorRGBA, RightColorRGBA, RightColorRGBA, LeftColorRGBA);

		IGraphics::CFreeformItem Freeform(
			pColorRect->x, pColorRect->y,
			pColorRect->x + pColorRect->w, pColorRect->y,
			pColorRect->x, pColorRect->y + pColorRect->h,
			pColorRect->x + pColorRect->w, pColorRect->y + pColorRect->h);
		Graphics()->QuadsDrawFreeform(&Freeform, 1);
	};

	for(int i = 0; i < 3 + Alpha; i++)
	{
		CUIRect Button, Label;
		pRect->HSplitTop(SizePerEntry, &Button, pRect);
		pRect->HSplitTop(MarginPerEntry, nullptr, pRect);
		Button.VSplitLeft(140.0f, &Label, &Button);
		Label.VMargin(10.0f, &Label);

		Button.Draw(ColorRGBA(0.15f, 0.15f, 0.15f, 1.0f), IGraphics::CORNER_ALL, 1.0f);

		CUIRect Rail;
		Button.Margin(2.0f, &Rail);

		char aBuf[32];

		// Hue
		if(i == 0)
			str_format(aBuf, sizeof(aBuf), "%s: %.1f° (%03d)", apLabels[i], Color[i] * 360.0f, round_to_int(Color[i] * 255.0f));
		// Lht
		else if(i == 2)
		{
			// handle internal light clamping, see `UnclampLighting`
			float Lht = DarkestLight + Color[i] * (1.0f - DarkestLight);
			str_format(aBuf, sizeof(aBuf), "%s: %.1f%% (%03d)", apLabels[i], Lht * 100.0f, round_to_int(Color[i] * 255.0f));
		}
		// Sat and Alpha
		else
			str_format(aBuf, sizeof(aBuf), "%s: %.1f%% (%03d)", apLabels[i], Color[i] * 100.0f, round_to_int(Color[i] * 255.0f));
		Ui()->DoLabel(&Label, aBuf, 12.0f, TEXTALIGN_ML);

		ColorRGBA HandleColor;
		Graphics()->TextureClear();
		Graphics()->TrianglesBegin();
		if(i == 0)
		{
			RenderHueRect(&Rail);
			HandleColor = color_cast<ColorRGBA>(ColorHSLA(Color.h, 1.0f, 0.5f, 1.0f));
		}
		else if(i == 1)
		{
			RenderSaturationRect(&Rail, color_cast<ColorRGBA>(ColorHSLA(Color.h, 1.0f, 0.5f, 1.0f)));
			HandleColor = color_cast<ColorRGBA>(ColorHSLA(Color.h, Color.s, 0.5f, 1.0f));
		}
		else if(i == 2)
		{
			RenderLightingRect(&Rail, color_cast<ColorRGBA>(ColorHSLA(Color.h, Color.s, 0.5f, 1.0f)));
			HandleColor = color_cast<ColorRGBA>(ColorHSLA(Color.h, Color.s, Color.l, 1.0f).UnclampLighting(DarkestLight));
		}
		else if(i == 3)
		{
			RenderAlphaRect(&Rail, color_cast<ColorRGBA>(ColorHSLA(Color.h, Color.s, Color.l, 1.0f).UnclampLighting(DarkestLight)));
			HandleColor = color_cast<ColorRGBA>(Color.UnclampLighting(DarkestLight));
		}
		Graphics()->TrianglesEnd();

		Color[i] = Ui()->DoScrollbarH(&((char *)pColor)[i], &Button, Color[i], &HandleColor);
	}

	if(OriginalColor != Color)
	{
		*pColor = Color.Pack(Alpha);
	}
	return PrevPackedColor != *pColor;
}
