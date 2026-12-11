#ifndef GAME_CLIENT_COMPONENTS_ELY_ACCOUNT_H
#define GAME_CLIENT_COMPONENTS_ELY_ACCOUNT_H
#include <game/client/component.h>
#include <game/client/lineinput.h>
#include <game/client/ui_rect.h>
#include <engine/graphics.h>
#include <future>
#include "bestclient/server_map_preview.h"
#include <map>
#include <string>
#include <vector>

class CElyAccount : public CComponent
{
 struct SActivity { std::string m_Map, m_Server, m_Address; int m_Started = 0; double m_Seconds = 0; std::string m_MapPath,m_Sha256,m_MapUrl; int m_MapCrc=0,m_MapSize=0; };
 struct SImage { IGraphics::CTextureHandle m_Texture; int m_Width=1, m_Height=1; };
 std::map<std::string,std::unique_ptr<CServerMapPreview>> m_MapPreviews;
 void MapThumbnail(const SActivity &Activity,CUIRect Rect);
 SImage m_Home[9];
 bool m_HomeLoaded=false;
 void EnsureHomeAssets();
 void Sprite(const SImage &Image,CUIRect Rect,float U0=0,float V0=0,float U1=1,float V1=1,float Alpha=1);
 SImage m_Artwork[6];
 void ArtworkPanel(CUIRect Rect,float Radius);
 SImage m_Background, m_Avatar, m_Banner, m_Buttons[3];
 bool m_WasOnline=false;
 bool m_Loaded=false, m_EditName=false, m_EditAbout=false, m_EditNote=false;
 int m_Tab=1, m_Created=0, m_PendingImage=-1;
 int64_t m_LastTick=0, m_LastSave=0, m_SquintUntil=0;
 std::vector<SActivity> m_Activity;
 std::future<std::string> m_Dialog;
 CLineInputBuffered<128> m_Name;
 CLineInputBuffered<1024> m_About, m_Note;
 std::string m_Error;
 int m_Scroll=0;
 float m_Scale=1, m_BannerBrightness=1, m_AvatarBrightness=1;
 void Save();
 void Load();
 void LoadImage(SImage &Image,const char *pPath,int Type);
 bool ImportImage(const char *pPath,int Target);
 void ChooseImage(int Target);
 void Panel(CUIRect Rect,float Radius=22);
 void Image(const SImage &Image,CUIRect Rect,float Radius=0,float Brightness=1,bool Cover=true);
 void Text(CUIRect Rect,const char *pText,float Size,ColorRGBA Color=ColorRGBA(1,1,1,1),int Align=0);
 void Tee(CUIRect Banner, bool Avatar=false);
public:
 int Sizeof() const override {return sizeof(*this);}
 void OnInit() override;
 void OnUpdate() override;
 void OnShutdown() override;
 void RenderPage(CUIRect View);
 void RenderHome(CUIRect View);
 void RenderBackground(CUIRect View,bool Settings=false);
 void RenderNavigation(CUIRect View,int Active,bool Brand=true,bool Settings=true);
};
#endif
