#include "ely_account.h"
#include "menus.h"
#include "bestclient/ui_theme/style.h"
#include <base/str.h>
#include <base/io.h>
#include <cstdlib>
#include <base/time.h>
#include <base/net.h>
#include <base/windows.h>
#include <engine/client.h>
#include <engine/console.h>
#include <engine/font_icons.h>
#include <engine/gfx/image_loader.h>
#include <engine/keys.h>
#include <engine/map.h>
#include <engine/serverbrowser.h>
#include <engine/shared/config.h>
#include <engine/shared/json.h>
#include <engine/shared/jsonwriter.h>
#include <engine/storage.h>
#include <engine/textrender.h>
#include <game/client/animstate.h>
#include <game/client/gameclient.h>
#include <game/client/ui.h>
#include <game/client/components/skins.h>
#include <game/client/components/skins7.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <ctime>
#if defined(CONF_FAMILY_WINDOWS)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define IStorage IWindowsStorage
#include <windows.h>
#include <shobjidl.h>
#include <wincodec.h>
#include <wrl/client.h>
#undef IStorage
#undef LoadImage
#endif

namespace {
IGraphics::CTextureHandle s_BrandTexture;
bool s_ProfileText=false;
float s_ContentOpacity=1;
bool s_PreviewLoadUsed=false;
int s_AnimationPage=-1;unsigned s_PageSerial=0;
void AnimationPage(int Key){if(Key!=s_AnimationPage){s_AnimationPage=Key;++s_PageSerial;}}
struct SPageEntry {
 int64_t m_Start=0,m_Last=0;unsigned m_Serial=~0u;
 float Progress(){const auto Now=time_get_impl();if(m_Serial!=s_PageSerial||!m_Last||Now-m_Last>time_freq()*2)m_Start=Now;m_Last=Now;m_Serial=s_PageSerial;if(!g_Config.m_BcAnimations)return 1;const float T=std::clamp((Now-m_Start)/(float)time_freq()/.22f,0.f,1.f);return 1-std::pow(1-T,3.f);}
};
float SmoothHover(float &Value,bool Hot,float Delta){Value=mix(Value,Hot?1.f:0.f,g_Config.m_BcAnimations?1-std::exp(-std::clamp(Delta,0.f,.1f)*16.f):1.f);return Value;}
CUIRect Grow(CUIRect R,float Scale){R.x-=R.w*(Scale-1)*.5f;R.y-=R.h*(Scale-1)*.5f;R.w*=Scale;R.h*=Scale;return R;}

// Older profile files do not contain map hashes or map paths.
const char *ProfileString(const json_value *V){return V&&V->type==json_string&&V->u.string.ptr?V->u.string.ptr:"";}
int ProfileInt(const json_value *V){return V&&V->type==json_integer?(int)V->u.integer:0;}
const char *ProfilePath="ely/account/profile.json";
std::string Date(int Timestamp)
{
 std::time_t T=Timestamp;std::tm Parts{};
#if defined(CONF_FAMILY_WINDOWS)
 localtime_s(&Parts,&T);
#else
 localtime_r(&T,&Parts);
#endif
 char Buf[40];std::strftime(Buf,sizeof(Buf),"%d.%m.%Y",&Parts);return Buf;
}
std::string PickImage(uintptr_t Owner)
{
#if defined(CONF_FAMILY_WINDOWS)
 const HRESULT Init=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
 if(FAILED(Init))return {};
 std::string Result;
 {
 Microsoft::WRL::ComPtr<IFileOpenDialog> Dialog;
 if(SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&Dialog))))
 {
  const COMDLG_FILTERSPEC Filters[]={{L"Images (PNG, JPEG, BMP)",L"*.png;*.jpg;*.jpeg;*.bmp"}};
  Dialog->SetFileTypes(1,Filters);Dialog->SetTitle(L"Ely — choose profile image");
  Dialog->SetOptions(FOS_FORCEFILESYSTEM|FOS_FILEMUSTEXIST|FOS_PATHMUSTEXIST|FOS_NOCHANGEDIR);
  if(SUCCEEDED(Dialog->Show(reinterpret_cast<HWND>(Owner))))
  {
   Microsoft::WRL::ComPtr<IShellItem> Item;
   if(SUCCEEDED(Dialog->GetResult(&Item)))
   {
    PWSTR Path=nullptr;
    if(SUCCEEDED(Item->GetDisplayName(SIGDN_FILESYSPATH,&Path)))
    { auto Utf8=windows_wide_to_utf8(Path);if(Utf8)Result=*Utf8;CoTaskMemFree(Path); }
   }
  }
 }
 }
 CoUninitialize();return Result;
#else
 return {};
#endif
}
}

void CElyAccount::OnInit()
{
 Load();Save();
 Console()->Register("ely_account","",CFGFLAG_CLIENT,[](IConsole::IResult *,void *pUser){auto *p=static_cast<CElyAccount *>(pUser);if(p->Client()->State()==IClient::STATE_OFFLINE){p->GameClient()->m_Menus.SetShowStart(false);p->GameClient()->m_Menus.SetMenuPage(CMenus::PAGE_ACCOUNT);}},this,"Open Ely Account");
}
void CElyAccount::Load()
{
 m_Created=(int)std::time(nullptr);m_Name.Set(g_Config.m_PlayerName[0]?g_Config.m_PlayerName:"Игрок");
 char *pData=Storage()->ReadFileStr(ProfilePath,IStorage::TYPE_SAVE);
 if(!pData)return;
 json_value *pRoot=JsonParse(pData,str_length(pData));free(pData);if(!pRoot)return;
 if(pRoot->type==json_object)
 {
  const char *pName=ProfileString(json_object_get(pRoot,"display_name"));if(pName[0])m_Name.Set(pName);
  m_About.Set(ProfileString(json_object_get(pRoot,"about")));m_Note.Set(ProfileString(json_object_get(pRoot,"note")));
  int Created=ProfileInt(json_object_get(pRoot,"created"));if(Created>0&&Created<=m_Created)m_Created=Created;
  const json_value *pRows=json_object_get(pRoot,"activity");
  for(int I=0;I<std::min(128,json_array_length(pRows));++I)
  {
   const auto *pRow=json_array_get(pRows,I);SActivity Row;
   Row.m_Map=ProfileString(json_object_get(pRow,"map"));Row.m_Server=ProfileString(json_object_get(pRow,"server"));Row.m_Address=ProfileString(json_object_get(pRow,"address"));
   Row.m_MapPath=ProfileString(json_object_get(pRow,"map_path"));Row.m_Sha256=ProfileString(json_object_get(pRow,"map_sha256"));Row.m_MapUrl=ProfileString(json_object_get(pRow,"map_url"));Row.m_MapCrc=ProfileInt(json_object_get(pRow,"map_crc"));Row.m_MapSize=ProfileInt(json_object_get(pRow,"map_size"));
   Row.m_Started=ProfileInt(json_object_get(pRow,"started"));Row.m_Seconds=std::clamp(ProfileInt(json_object_get(pRow,"seconds")),0,31536000);
   if(!Row.m_Map.empty())m_Activity.push_back(std::move(Row));
  }
 }
 json_value_free(pRoot);
}
void CElyAccount::Save()
{
 Storage()->CreateFolder("ely",IStorage::TYPE_SAVE);Storage()->CreateFolder("ely/account",IStorage::TYPE_SAVE);
 IOHANDLE File=Storage()->OpenFile("ely/account/profile.json.tmp",IOFLAG_WRITE,IStorage::TYPE_SAVE);if(!File){m_Error="Не удалось сохранить профиль";return;}
 {
 CJsonFileWriter W(File);W.BeginObject();
 W.WriteAttribute("version");W.WriteIntValue(1);W.WriteAttribute("display_name");W.WriteStrValue(m_Name.GetString());W.WriteAttribute("about");W.WriteStrValue(m_About.GetString());W.WriteAttribute("note");W.WriteStrValue(m_Note.GetString());W.WriteAttribute("created");W.WriteIntValue(m_Created);
 W.WriteAttribute("orbs");W.WriteIntValue(0);
 W.WriteAttribute("activity");W.BeginArray();
 for(const auto &Row:m_Activity){W.BeginObject();W.WriteAttribute("map");W.WriteStrValue(Row.m_Map.c_str());W.WriteAttribute("server");W.WriteStrValue(Row.m_Server.c_str());W.WriteAttribute("address");W.WriteStrValue(Row.m_Address.c_str());W.WriteAttribute("started");W.WriteIntValue(Row.m_Started);W.WriteAttribute("seconds");W.WriteIntValue((int)Row.m_Seconds);W.WriteAttribute("map_path");W.WriteStrValue(Row.m_MapPath.c_str());W.WriteAttribute("map_sha256");W.WriteStrValue(Row.m_Sha256.c_str());W.WriteAttribute("map_url");W.WriteStrValue(Row.m_MapUrl.c_str());W.WriteAttribute("map_crc");W.WriteIntValue(Row.m_MapCrc);W.WriteAttribute("map_size");W.WriteIntValue(Row.m_MapSize);W.EndObject();}
 W.EndArray();W.EndObject();
 }
 if(!Storage()->RenameFile("ely/account/profile.json.tmp",ProfilePath,IStorage::TYPE_SAVE))m_Error="Не удалось заменить файл профиля";
 m_LastSave=time_get();
}
void CElyAccount::OnUpdate()
{
 const int64_t Now=time_get();const double Delta=m_LastTick?std::clamp((Now-m_LastTick)/(double)time_freq(),0.0,5.0):0;m_LastTick=Now;
 if(Client()->State()==IClient::STATE_ONLINE)
 {
  const auto &Server=Client()->ServerInfo();const char *pMap=GameClient()->Map()->BaseName();char Address[NETADDR_MAXSTRSIZE];net_addr_str(&Client()->ServerAddress(),Address,sizeof(Address),true);
  if(pMap&&pMap[0])
  {
   if(!m_WasOnline||m_Activity.empty()||m_Activity.front().m_Map!=pMap||m_Activity.front().m_Address!=Address)
   {
    m_Activity.insert(m_Activity.begin(),{pMap,Server.m_aName[0]?Server.m_aName:Address,Address,(int)std::time(nullptr),0});if(m_Activity.size()>128)m_Activity.resize(128);
    auto &A=m_Activity.front();A.m_MapPath=GameClient()->Map()->Path();A.m_MapCrc=(int)GameClient()->Map()->Crc();A.m_MapSize=GameClient()->Map()->Size();A.m_MapUrl=Server.m_aMapUrl;char Hash[SHA256_MAXSTRSIZE];sha256_str(GameClient()->Map()->Sha256(),Hash,sizeof(Hash));A.m_Sha256=Hash;Save();
   }
   if(Server.m_aName[0])m_Activity.front().m_Server=Server.m_aName;
   m_Activity.front().m_Seconds+=Delta;
   if(Now-m_LastSave>30*time_freq())Save();
  }
 }
 else if(m_WasOnline)Save();
 m_WasOnline=Client()->State()==IClient::STATE_ONLINE;
 if(m_Dialog.valid()&&m_Dialog.wait_for(std::chrono::milliseconds(0))==std::future_status::ready)
 {std::string Path=m_Dialog.get();if(!Path.empty())ImportImage(Path.c_str(),m_PendingImage);m_PendingImage=-1;}
}
void CElyAccount::OnShutdown()
{
 Save();m_MapPreviews.clear();for(auto &Image:m_Artwork)Graphics()->UnloadTexture(&Image.m_Texture);for(auto &Image:m_Home)Graphics()->UnloadTexture(&Image.m_Texture);Graphics()->UnloadTexture(&s_BrandTexture);for(auto *p:{&m_Background,&m_Avatar,&m_Banner,&m_Buttons[0],&m_Buttons[1],&m_Buttons[2]})Graphics()->UnloadTexture(&p->m_Texture);
}
void CElyAccount::LoadImage(SImage &Img,const char *pPath,int Type)
{
 if(!Storage()->FileExists(pPath,Type))return;
 CImageInfo Info;if(!Graphics()->LoadPng(Info,pPath,Type))return;
 // Dim the supplied chrome while retaining the white lettering in its artwork.
 const bool Chrome=str_find(pPath,"ely/account/")&& !str_find(pPath,"background")&&!str_find(pPath,"brand")&&!str_find(pPath,"default-")&&!str_find(pPath,"avatar.png")&&!str_find(pPath,"banner.png");
 if(Chrome){const bool Lift=str_find(pPath,"message")||str_find(pPath,"friends")||str_find(pPath,"more")||str_find(pPath,"about")||str_find(pPath,"details");const float Base=Lift?.465f:(str_find(pPath,"row")?.40f:.34f);const size_t C=CImageInfo::PixelSize(Info.m_Format);if(C>=3)for(size_t P=0;P<Info.m_Width*Info.m_Height;++P){auto *D=Info.m_pData+P*C;for(int I=0;I<3;++I){float V=D[I];float F=Base+(1-Base)*std::clamp((V-205.f)/50.f,0.f,1.f);D[I]=(uint8_t)(V*F);}}}
 Graphics()->UnloadTexture(&Img.m_Texture);Img.m_Width=(int)Info.m_Width;Img.m_Height=(int)Info.m_Height;Img.m_Texture=Graphics()->LoadTextureRawMove(Info,0,pPath);
}
void CElyAccount::ChooseImage(int Target)
{
 if(m_Dialog.valid())return;
 m_PendingImage=Target;m_Error.clear();uintptr_t Owner=0;
#if defined(CONF_FAMILY_WINDOWS)
 Owner=reinterpret_cast<uintptr_t>(GetActiveWindow());
#endif
 try {m_Dialog=std::async(std::launch::async,PickImage,Owner);}catch(const std::exception &){m_PendingImage=-1;m_Error="Не удалось открыть выбор изображения";}
}
bool CElyAccount::ImportImage(const char *pPath,int Target)
{
 CImageInfo Info;
#if defined(CONF_FAMILY_WINDOWS)
 const HRESULT Init=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
 bool Success=false;
 {
 Microsoft::WRL::ComPtr<IWICImagingFactory> Factory;Microsoft::WRL::ComPtr<IWICBitmapDecoder> Decoder;Microsoft::WRL::ComPtr<IWICBitmapFrameDecode> Frame;Microsoft::WRL::ComPtr<IWICFormatConverter> Convert;Microsoft::WRL::ComPtr<IWICBitmapScaler> Scaler;
 if(SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&Factory)))&&SUCCEEDED(Factory->CreateDecoderFromFilename(windows_utf8_to_wide(pPath).c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnDemand,&Decoder))&&SUCCEEDED(Decoder->GetFrame(0,&Frame)))
 {
  UINT W=0,H=0;Frame->GetSize(&W,&H);
  if(W>0&&H>0&&W<=32768&&H<=32768)
  {
   const double Scale=std::min(1.0,4096.0/std::max(W,H));UINT OutW=std::max(1u,(UINT)(W*Scale)),OutH=std::max(1u,(UINT)(H*Scale));
   Microsoft::WRL::ComPtr<IWICBitmapSource> Source;Frame.As(&Source);
   if(Scale<1&&SUCCEEDED(Factory->CreateBitmapScaler(&Scaler))&&SUCCEEDED(Scaler->Initialize(Frame.Get(),OutW,OutH,WICBitmapInterpolationModeFant)))Scaler.As(&Source);
   if(SUCCEEDED(Factory->CreateFormatConverter(&Convert))&&SUCCEEDED(Convert->Initialize(Source.Get(),GUID_WICPixelFormat32bppRGBA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom)))
   {Info.m_Width=OutW;Info.m_Height=OutH;Info.m_Format=CImageInfo::FORMAT_RGBA;Info.Allocate();Success=SUCCEEDED(Convert->CopyPixels(nullptr,OutW*4,OutW*OutH*4,Info.m_pData));}
  }
 }
 }
 if(SUCCEEDED(Init))CoUninitialize();
 if(!Success){m_Error="Не удалось прочитать изображение. Выбери PNG, JPEG или BMP.";return false;}
#else
 if(!Graphics()->LoadPng(Info,pPath,IStorage::TYPE_ABSOLUTE)){m_Error="Не удалось открыть PNG";return false;}
#endif
 Storage()->CreateFolder("ely",IStorage::TYPE_SAVE);Storage()->CreateFolder("ely/account",IStorage::TYPE_SAVE);
 const char *pTemp=Target==0?"ely/account/avatar.tmp":"ely/account/banner.tmp";const char *pDest=Target==0?"ely/account/avatar.png":"ely/account/banner.png";
 if(!CImageLoader::SavePng(Storage()->OpenFile(pTemp,IOFLAG_WRITE,IStorage::TYPE_SAVE),pTemp,Info)||!Storage()->RenameFile(pTemp,pDest,IStorage::TYPE_SAVE)){m_Error="Не удалось сохранить изображение";return false;}
 SImage &Img=Target==0?m_Avatar:m_Banner;Graphics()->UnloadTexture(&Img.m_Texture);Img.m_Width=(int)Info.m_Width;Img.m_Height=(int)Info.m_Height;Img.m_Texture=Graphics()->LoadTextureRawMove(Info,0,pDest);Save();return true;
}
void CElyAccount::Text(CUIRect R,const char *pText,float Size,ColorRGBA Color,int Align)

{
 Color.a*=s_ContentOpacity;

 if(s_ProfileText){
  const float W=TextRender()->TextWidth(Size,pText);float XX=R.x;
  if(Align==TEXTALIGN_MC)XX+=std::max(0.f,(R.w-W)*.5f);else if(Align==TEXTALIGN_MR)XX+=std::max(0.f,R.w-W);
  const auto Outline=TextRender()->GetTextOutlineColor();TextRender()->TextColor(Color);TextRender()->TextOutlineColor(0,0,0,0);
  Ui()->ClipEnable(&R);CTextCursor Cursor;Cursor.SetPosition(vec2(XX,R.y+(R.h-Size)*.5f));Cursor.m_FontSize=Size;Cursor.m_Flags=TEXTFLAG_RENDER|TEXTFLAG_STOP_AT_END;Cursor.m_LineWidth=R.w;TextRender()->TextEx(&Cursor,pText,-1);Ui()->ClipDisable();TextRender()->TextOutlineColor(Outline);TextRender()->TextColor(1,1,1,1);return;
 }
 TextRender()->TextColor(Color);Ui()->ClipEnable(&R);Ui()->DoLabel(&R,pText,Size,Align?Align:TEXTALIGN_ML);Ui()->ClipDisable();TextRender()->TextColor(1,1,1,1);
}

void CElyAccount::Panel(CUIRect R,float Radius)
{
 ArtworkPanel(R,Radius);
}
void CElyAccount::Image(const SImage &Img,CUIRect R,float Radius,float Brightness,bool Cover)
{
 if(!Img.m_Texture.IsValid()||Img.m_Texture.IsNullTexture())return;
 float U0=0,V0=0,U1=1,V1=1;
 if(Cover){float A=Img.m_Width/(float)Img.m_Height,B=R.w/R.h;if(A>B){float F=B/A;U0=(1-F)*.5f;U1=1-U0;}else{float F=A/B;V0=(1-F)*.5f;V1=1-V0;}}
 auto *G=Graphics();G->TextureSet(Img.m_Texture);G->QuadsBegin();G->SetColor(Brightness,Brightness,Brightness,s_ContentOpacity);
 if(Radius<=0){G->QuadsSetSubset(U0,V0,U1,V1);IGraphics::CQuadItem Q(R.x,R.y,R.w,R.h);G->QuadsDrawTL(&Q,1);}
 else
 {
  const vec2 Center=R.Center();std::vector<vec2> Points;
  for(int C=0;C<4;++C){const vec2 P[]={vec2(R.x+R.w-Radius,R.y+Radius),vec2(R.x+R.w-Radius,R.y+R.h-Radius),vec2(R.x+Radius,R.y+R.h-Radius),vec2(R.x+Radius,R.y+Radius)};for(int I=0;I<=12;++I){float A=(-.5f+C*.5f+I/24.0f)*pi;Points.push_back(P[C]+direction(A)*Radius);}}
  const auto UV=[&](vec2 P){return vec2(mix(U0,U1,(P.x-R.x)/R.w),mix(V0,V1,(P.y-R.y)/R.h));};const vec2 CU=UV(Center);
  for(size_t I=0;I<Points.size();++I){vec2 A=Points[I],B=Points[(I+1)%Points.size()],AU=UV(A),BU=UV(B);G->QuadsSetSubsetFree(CU.x,CU.y,AU.x,AU.y,BU.x,BU.y,BU.x,BU.y);IGraphics::CFreeformItem Q(Center.x,Center.y,A.x,A.y,B.x,B.y,B.x,B.y);G->QuadsDrawFreeform(&Q,1);}
 }
 G->QuadsEnd();G->QuadsSetSubset(0,0,1,1);
}
void CElyAccount::Tee(CUIRect Banner,bool Avatar)
{
 CTeeRenderInfo Info;const CSkin *pSkin=GameClient()->m_Skins.Find(g_Config.m_ClPlayerSkin);if(!pSkin)pSkin=GameClient()->m_Skins.Find("default");if(!pSkin)return;
 Info.Apply(pSkin);Info.ApplyColors(g_Config.m_ClPlayerUseCustomColor,g_Config.m_ClPlayerColorBody,g_Config.m_ClPlayerColorFeet);
 const int Local=GameClient()->m_aLocalIds[g_Config.m_ClDummy];if(Client()->State()==IClient::STATE_ONLINE&&Local>=0)Info=GameClient()->m_aClients[Local].m_RenderInfo;
 Info.m_Size=Avatar?Banner.w*.85f:128.f*m_Scale;vec2 Pos=Avatar?Banner.Center():vec2(Banner.x+Banner.w*.80f,Banner.y-20.f*m_Scale);
 vec2 Delta=Ui()->MousePos()-Pos;vec2 Dir=length(Delta)>0.01f?normalize(Delta):vec2(1,0);const int Emote=time_get()<m_SquintUntil?EMOTE_BLINK:EMOTE_NORMAL;
 if(!Avatar){CUIRect Clip={Banner.x,Banner.y-90.f*m_Scale,Banner.w,90.f*m_Scale};Ui()->ClipEnable(&Clip);}
 RenderTools()->RenderTee(CAnimState::GetIdle(),&Info,Emote,Dir,Pos,1.f,false,vec2(1,1),Avatar?vec2(1,1):vec2(0,0));
 if(!Avatar){Ui()->ClipDisable();GameClient()->m_Players.RenderHand6(&Info,vec2(Pos.x-48*m_Scale,Banner.y),0,1);GameClient()->m_Players.RenderHand6(&Info,vec2(Pos.x+48*m_Scale,Banner.y),0,1);CUIRect Hit={Pos.x-66*m_Scale,Banner.y-75*m_Scale,132*m_Scale,88*m_Scale};static int s_Tee;if(Ui()->DoButtonLogic(&s_Tee,0,&Hit,BUTTONFLAG_LEFT))m_SquintUntil=time_get()+time_freq()*.55;}
}
void CElyAccount::RenderPage(CUIRect View)
{
 s_PreviewLoadUsed=false;
 if(!m_Loaded)
 {
  LoadImage(m_Background,"ely/account/background.png",IStorage::TYPE_ALL);
  s_BrandTexture=Graphics()->LoadTexture("ely/account/brand.png",IStorage::TYPE_ALL,0);
  LoadImage(m_Avatar,"ely/account/avatar.png",IStorage::TYPE_SAVE);LoadImage(m_Banner,"ely/account/banner.png",IStorage::TYPE_SAVE);
  if(!m_Avatar.m_Texture.IsValid())LoadImage(m_Avatar,"ely/account/default-avatar.png",IStorage::TYPE_ALL);
  if(!m_Banner.m_Texture.IsValid())LoadImage(m_Banner,"ely/account/default-banner.png",IStorage::TYPE_ALL);
  const char *Art[]={"frame","about","details","avatar-frame","avatar-ring","row"};for(int I=0;I<6;++I){char Path[96];str_format(Path,sizeof(Path),"ely/account/%s.png",Art[I]);LoadImage(m_Artwork[I],Path,IStorage::TYPE_ALL);}
  const char *Paths[]={"ely/account/message.png","ely/account/friends.png","ely/account/more.png"};for(int I=0;I<3;++I)LoadImage(m_Buttons[I],Paths[I],IStorage::TYPE_ALL);m_Loaded=true;
 }
 const float S=std::min(View.w/1672.f,View.h/941.f);m_Scale=S;
 AnimationPage(3);static SPageEntry Entry;const float Reveal=Entry.Progress();float RightLift=0;
 const float X=View.x+(View.w-1672*S)*.5f,Y=View.y+(View.h-941*S)*.5f+10*S*(1-Reveal);
 const auto R=[&](float x,float y,float w,float h){return CUIRect{X+x*S,Y+y*S+((x>=790&&y>=210)?RightLift:0),w*S,h*S};};
 const auto T=[&](float x,float y,float w,float h,const char *p,float Size,ColorRGBA Color=ColorRGBA(1,1,1,1),int Align=TEXTALIGN_ML){Text(R(x,y,w,h),p,Size*S,Color,Align);};
 const ColorRGBA Muted(.52f,.52f,.54f,1);
 // Use the supplied wide card with proportional end caps. Its clean center
 // excludes the empty image slot baked into the original artwork.
 const auto SessionPanel=[&](CUIRect Card){
  const float Cap=146.f*Card.h/418.f;
  Sprite(m_Artwork[5],{Card.x,Card.y,Cap,Card.h},44.f/2400,466.f/1350,190.f/2400,884.f/1350);
  Sprite(m_Artwork[5],{Card.x+Cap,Card.y,Card.w-2*Cap,Card.h},850.f/2400,466.f/1350,2210.f/2400,884.f/1350);
  Sprite(m_Artwork[5],{Card.x+Card.w-Cap,Card.y,Cap,Card.h},2210.f/2400,466.f/1350,2356.f/2400,884.f/1350);
 };

 View.Draw(ColorRGBA(.025f,.025f,.025f,1),IGraphics::CORNER_NONE,0);Image(m_Background,View);
 TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);TextRender()->SetCustomFace("Google Sans");
 s_ContentOpacity=1;s_ProfileText=false;RenderNavigation(View,3);
 s_ProfileText=true;s_ContentOpacity=Reveal;TextRender()->SetCustomFace("Inter 24pt SemiBold");
 const bool WasEnabled=Ui()->Enabled();if(Reveal<.7f)Ui()->SetEnabled(false);
 ArtworkPanel(R(164,123,1345,748),37*S);
 const CUIRect Banner=R(198,149,548,167),Avatar=R(228,251,152,152);
 const bool AvatarHover=Ui()->MouseHovered(&Avatar);

 const bool BannerHover=Ui()->MouseHovered(&Banner)&&!AvatarHover;
 const float Blend=std::min(1.f,Client()->RenderFrameTime()*12.f);
 m_BannerBrightness=mix(m_BannerBrightness,BannerHover?.78f:1.f,Blend);m_AvatarBrightness=mix(m_AvatarBrightness,AvatarHover?.78f:1.f,Blend);
 Image(m_Banner.m_Texture.IsValid()?m_Banner:m_Background,Banner,24*S,m_BannerBrightness);
 
 // The peeking Tee is temporarily hidden as requested.
 static int s_Avatar,s_Banner;
 CUIRect Portrait=R(236,259,136,136);Portrait.Draw(ColorRGBA(.06f,.06f,.06f,1),IGraphics::CORNER_ALL,68*S);
 if(m_Avatar.m_Texture.IsValid())Image(m_Avatar,Portrait,68*S,m_AvatarBrightness);else{Tee(Portrait,true);if(AvatarHover)Portrait.Draw(ColorRGBA(0,0,0,.2f),IGraphics::CORNER_ALL,68*S);}
 Sprite(m_Artwork[3],R(223,246,165,164),707.f/2400,138.f/1350,1705.f/2400,1127.f/1350);
 if(Ui()->DoButtonLogic(&s_Avatar,0,&Avatar,BUTTONFLAG_LEFT))ChooseImage(0);
 if(!AvatarHover&&Ui()->DoButtonLogic(&s_Banner,0,&Banner,BUTTONFLAG_LEFT))ChooseImage(1);
 const auto InlineText=[&](CLineInput &Value,CUIRect Rect,float Size,ColorRGBA Color,bool Multiline=false){
  SInPlaceEditStyle Style;Style.m_Color=Color;Style.m_Color.a*=s_ContentOpacity;Style.m_Multiline=Multiline;
  if(Ui()->DoEditBox(&Value,&Rect,Size*S,IGraphics::CORNER_NONE,{},&Style))Save();
 };
 CUIRect Name=R(400,326,326,43);InlineText(m_Name,Name,30,ColorRGBA(1,1,1,1));m_EditName=m_Name.IsActive();
 if(!m_EditName&&m_Name.IsEmpty()){m_Name.Set(g_Config.m_PlayerName[0]?g_Config.m_PlayerName:"Игрок");Save();}
 T(401,371,193,28,g_Config.m_PlayerName[0]?g_Config.m_PlayerName:"Профиль игрока",18,Muted);T(600,371,133,28,Client()->State()==IClient::STATE_ONLINE?"В игре":"Локальный",16,Muted);
 // Supplied button artwork is cropped to its actual face and scaled uniformly.
 const float Widths[]={1994.f,1756.f,810.f};const float Lefts[]={203.f,322.f,795.f};float BX=198;
 for(int I=0;I<3;++I)
 {
  const float H=450.f*516.f/4560.f;float W=H*Widths[I]/450.f;CUIRect B=R(BX,420,W,H);auto *G=Graphics();G->TextureSet(m_Buttons[I].m_Texture);G->QuadsBegin();static float Hover[3]{};float Hov=SmoothHover(Hover[I],Ui()->MouseHovered(&B),Client()->RenderFrameTime());B=Grow(B,1+.025f*Hov);float Bright=1-.11f*Hov;G->SetColor(Bright,Bright,Bright,s_ContentOpacity);G->QuadsSetSubset(Lefts[I]/2400.f,452.f/1350.f,(Lefts[I]+Widths[I])/2400.f,902.f/1350.f);IGraphics::CQuadItem Q(B.x,B.y,B.w,B.h);G->QuadsDrawTL(&Q,1);G->QuadsEnd();BX+=W+16;
 }
 // Original supplied artwork, with only profile values drawn dynamically.
 Sprite(m_Artwork[1],R(198,490,548,137),175.f/2400,418.f/1350,2224.f/2400,929.f/1350);
 const auto Hint=[&](CUIRect Rect,const char *Label,float Size){
  TextRender()->SetCustomFace("Inter Italic");Text(Rect,Label,Size*S,Muted);TextRender()->SetCustomFace("Inter 24pt SemiBold");
 };
 CUIRect About=R(232,539,478,73);
 if(m_About.IsEmpty())Hint({About.x,About.y,About.w,22.5f*S},"Напишите о себе…",18);
 InlineText(m_About,About,18,ColorRGBA(1,1,1,1),true);m_EditAbout=m_About.IsActive();
 Sprite(m_Artwork[2],R(198,638,548,200),153.f/2400,290.f/1350,2248.f/2400,1060.f/1350);
 T(542,652,184,25,Date(m_Created).c_str(),17,ColorRGBA(.92f,.92f,.92f,1),TEXTALIGN_MR);
 CUIRect Note=R(278,718,440,23);
 if(m_Note.IsEmpty())Hint(Note,"Напишите заметку…",16);
 InlineText(m_Note,Note,16,Muted);m_EditNote=m_Note.IsActive();
 T(688,799,37,26,"0",22,ColorRGBA(1,1,1,1),TEXTALIGN_MR);
 const char *Tabs[]={"Overview","Activity","Wishlist"};static int s_Tab[3];static int64_t s_TabStart=0;static float s_TabPosition=1;
 for(int I=0;I<3;++I){CUIRect B=R(798+I*145,146,137,44);Text(B,Tabs[I],20*S,I==m_Tab?ColorRGBA(1,1,1,1):Muted,TEXTALIGN_MC);if(Ui()->DoButtonLogic(&s_Tab[I],0,&B,BUTTONFLAG_LEFT)){m_Tab=I;m_Scroll=0;}}
 s_TabPosition=mix(s_TabPosition,(float)m_Tab,g_Config.m_BcAnimations?1-std::exp(-Client()->RenderFrameTime()*18):1.f);R(805+s_TabPosition*145,195,124,2).Draw(ColorRGBA(1,1,1,Reveal),IGraphics::CORNER_NONE,0);
 R(793,197,686,1).Draw(ColorRGBA(.32f,.32f,.32f,.7f),IGraphics::CORNER_NONE,0);
 static int LastTab=m_Tab;if(LastTab!=m_Tab){LastTab=m_Tab;s_TabStart=time_get();}
 const float TabT=!g_Config.m_BcAnimations||!s_TabStart?1.f:std::clamp((time_get()-s_TabStart)/(float)time_freq()/.20f,0.f,1.f);const float TabReveal=1-std::pow(1-TabT,3.f);s_ContentOpacity=Reveal*TabReveal;RightLift=8*S*(1-TabReveal);
 if(m_Tab!=2&&m_Activity.empty()){T(793,491,686,70,"Тут пока что ничего нет…",20,Muted,TEXTALIGN_MC);}
 else if(m_Tab==2){Panel(R(793,219,686,130),23*S);T(825,247,620,40,"Список желаемого пуст",24);T(825,292,620,30,"Добавленные элементы появятся здесь",18,Muted);}
 else
 {
  SessionPanel(R(793,219,686,129));
  if(m_Activity.empty()){T(825,242,620,35,"Пока нет игровой активности",23);T(825,282,620,42,"История начнёт заполняться после игры на сервере",18,Muted);}
  else
  {
   const auto &A=m_Activity.front();CUIRect Tile=R(814,241,115,87);MapThumbnail(A,Tile);
   T(951,239,410,28,Client()->State()==IClient::STATE_ONLINE?"CURRENT SESSION":"LAST SESSION",14,Muted);T(951,270,450,31,A.m_Map.c_str(),24);
   char Buf[160];if(A.m_Seconds<60)str_format(Buf,sizeof(Buf),"%s  ·  %d сек",A.m_Server.c_str(),(int)A.m_Seconds);else str_format(Buf,sizeof(Buf),"%s  ·  %d мин",A.m_Server.c_str(),(int)A.m_Seconds/60);T(951,310,500,24,Buf,16,Muted);
  }
  if(m_Tab==0)
  {
   double Seconds=0;for(const auto &A:m_Activity)Seconds+=A.m_Seconds;char Buf[128];str_format(Buf,sizeof(Buf),"%d сессий  ·  %d мин в игре",(int)m_Activity.size(),(int)Seconds/60);T(800,372,650,40,"Обзор аккаунта",23);Panel(R(793,422,686,139),23*S);T(825,438,620,35,Buf,24);T(825,483,620,55,"Статистика записывается локально с этой версии Ely",18,Muted);
  }
  else
  {
   T(793,363,515,35,"Recent map activity",21);char Count[48];str_format(Count,sizeof(Count),"Сессий: %d",(int)m_Activity.size());T(1305,363,170,35,Count,17,Muted,TEXTALIGN_MR);
   const int Rows=6;CUIRect List=R(793,405,686,426);if(Ui()->MouseHovered(&List)){if(Input()->KeyPress(KEY_MOUSE_WHEEL_DOWN))m_Scroll=std::min(std::max(0,(int)m_Activity.size()-Rows),m_Scroll+1);if(Input()->KeyPress(KEY_MOUSE_WHEEL_UP))m_Scroll=std::max(0,m_Scroll-1);}
   for(int I=0;I<Rows&&m_Scroll+I<(int)m_Activity.size();++I)
   {
    const auto &A=m_Activity[m_Scroll+I];float YRow=406+I*72;SessionPanel(R(793,YRow,686,64));
    CUIRect Thumb=R(814,YRow+7,132,50);MapThumbnail(A,Thumb);
    T(969,YRow+4,317,28,A.m_Map.c_str(),20);T(969,YRow+33,315,25,A.m_Server.c_str(),16,Muted);
    char Buf[48];if(A.m_Seconds<60)str_format(Buf,sizeof(Buf),"%d сек",(int)A.m_Seconds);else str_format(Buf,sizeof(Buf),"%d мин",(int)A.m_Seconds/60);T(1295,YRow+4,161,28,Buf,18,ColorRGBA(.92f,.92f,.92f,1),TEXTALIGN_MR);T(1295,YRow+33,161,24,Date(A.m_Started).c_str(),15,Muted,TEXTALIGN_MR);
   }
   if(m_Activity.empty())T(820,440,620,80,"Здесь будут реальные карты, серверы и время игры",19,Muted);
  }
 }
 if(m_PendingImage>=0)T(805,835,650,26,"Выбор изображения…",16,Muted);
 if(!m_Error.empty())T(199,878,1280,30,m_Error.c_str(),17,ColorRGBA(1,.6f,.6f,1));
 s_ContentOpacity=1;Ui()->SetEnabled(WasEnabled);s_ProfileText=false;TextRender()->SetCustomFace("Google Sans");
 TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);TextRender()->TextColor(1,1,1,1);
}
void CElyAccount::EnsureHomeAssets()

{

 if(m_HomeLoaded)return;

 const char *Files[]={"home-background","home-mascot","home-brand","home-wordmark","home-play","home-servers","home-mods","home-folder","home-nav"};

 for(int I=0;I<9;++I)

 {

  char Path[96];str_format(Path,sizeof(Path),"ely/%s.png",Files[I]);CImageInfo Info;

  if(!Graphics()->LoadPng(Info,Path,IStorage::TYPE_ALL))continue;

  const size_t C=CImageInfo::PixelSize(Info.m_Format);

  if(C>=3)for(size_t P=0;P<Info.m_Width*Info.m_Height;++P){auto *D=Info.m_pData+P*C;uint8_t V=(uint8_t)(.2126f*D[0]+.7152f*D[1]+.0722f*D[2]);D[0]=D[1]=D[2]=V;}

  m_Home[I].m_Width=(int)Info.m_Width;m_Home[I].m_Height=(int)Info.m_Height;m_Home[I].m_Texture=Graphics()->LoadTextureRawMove(Info,0,Path);

 }

 m_HomeLoaded=true;

}

void CElyAccount::Sprite(const SImage &Img,CUIRect R,float U0,float V0,float U1,float V1,float Alpha)

{

 if(!Img.m_Texture.IsValid()||Img.m_Texture.IsNullTexture())return;

 auto *G=Graphics();G->TextureSet(Img.m_Texture);G->QuadsBegin();G->QuadsSetSubset(U0,V0,U1,V1);G->SetColor(1,1,1,Alpha*s_ContentOpacity);IGraphics::CQuadItem Q(R.x,R.y,R.w,R.h);G->QuadsDrawTL(&Q,1);G->QuadsEnd();G->QuadsSetSubset(0,0,1,1);

}

void CElyAccount::RenderBackground(CUIRect View,bool Settings)

{

 EnsureHomeAssets();View.Draw(ColorRGBA(.02f,.02f,.02f,1),IGraphics::CORNER_NONE,0);Image(m_Home[0],View);

 const float W=std::min(View.w*.46f,View.h*.82f)*(Settings?.8f:1.f),H=W*904.f/1160.f;

 Sprite(m_Home[1],{View.x+View.w*.59f,View.y+View.h*.38f,W,H},94.f/1254,350.f/1254,1,1,Settings?.45f:1.f);

}

void CElyAccount::RenderNavigation(CUIRect View,int Active,bool Brand,bool Settings)

{
 AnimationPage(Active);

 EnsureHomeAssets();const float S=std::min(View.w/1672.f,View.h/941.f);auto &M=GameClient()->m_Menus;

 const bool CanUse=!M.HasOpenPopup()&&!Ui()->IsPopupOpen()&&!GameClient()->m_GameConsole.IsActive();

 TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);TextRender()->SetCustomFace("Google Sans");

 if(Brand){const float W=View.w*.14f;Sprite(m_Home[2],{View.x+View.w*.048f,View.y+View.h*.045f,W,W*322.f/1641.f},250.f/2172,209.f/724,1891.f/2172,531.f/724);}

 const float NavX[]={.329f,.409f,.489f,.592f},NavW[]={.070f,.070f,.091f,.089f};const char *Names[]={"Play","Mods","Settings","Account"};static int s_Buttons[4];

 static float s_X=.329f,s_W=.070f;const float Blend=g_Config.m_BcAnimations?1-std::exp(-Client()->RenderFrameTime()*18):1;

 s_X=mix(s_X,NavX[Active],Blend);s_W=mix(s_W,NavW[Active],Blend);

 Sprite(m_Home[8],{View.x+View.w*s_X,View.y+View.h*.024f,View.w*s_W,View.h*.058f},844.f/2172,272.f/724,1259.f/2172,452.f/724);

 for(int I=0;I<4;++I)

 {

  CUIRect B={View.x+View.w*NavX[I],View.y+View.h*.024f,View.w*NavW[I],View.h*.058f};bool Hover=CanUse&&Ui()->MouseHovered(&B);

  static float NavHover[4]{};const float H=SmoothHover(NavHover[I],Hover,Client()->RenderFrameTime());if(I!=Active)Grow(B,1+.025f*H).Draw(ColorRGBA(1,1,1,.04f*H),IGraphics::CORNER_ALL,25*S);

  const float Tint=I==Active?1.f:.65f+.18f*H;Text(B,Names[I],25*S*(1+.025f*H),ColorRGBA(Tint,Tint,Tint,1),TEXTALIGN_MC);

  if(CanUse&&Ui()->DoButtonLogic(&s_Buttons[I],0,&B,BUTTONFLAG_LEFT))

  {

   if(I==0)M.SetShowStart(true);

   else {M.SetShowStart(false);M.SetMenuPage(I==3?CMenus::PAGE_ACCOUNT:CMenus::PAGE_SETTINGS);if(I==1){g_Config.m_UiSettingsPage=CMenus::SETTINGS_BESTCLIENT;M.SetBestClientSettingsTab(0);}else if(I==2)g_Config.m_UiSettingsPage=CMenus::SETTINGS_GENERAL;}

  }

 }

 if(Settings)

 {

  CUIRect B={View.x+View.w*.932f,View.y+View.h*.094f,View.w*.033f,View.h*.058f};static float GearHover=0;const float GH=SmoothHover(GearHover,CanUse&&Ui()->MouseHovered(&B),Client()->RenderFrameTime());CUIRect Gear=Grow(B,1+.04f*GH);Gear.Draw(ColorRGBA(.13f+.025f*GH,.13f+.025f*GH,.13f+.025f*GH,1),IGraphics::CORNER_ALL,17*S);

  TextRender()->SetCustomFace("Material Icons Outlined");Text(Gear,"\uE8B8",31*S*(1+.04f*GH),ColorRGBA(1,1,1,1),TEXTALIGN_MC);TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);TextRender()->SetCustomFace("Google Sans");static int s_Gear;

  if(CanUse&&Ui()->DoButtonLogic(&s_Gear,0,&B,BUTTONFLAG_LEFT)){g_Config.m_UiSettingsPage=CMenus::SETTINGS_GENERAL;M.SetShowStart(false);M.SetMenuPage(CMenus::PAGE_SETTINGS);}

 }

 static int s_Windows[3];

 for(int I=0;I<3;++I)

 {

  CUIRect B={View.x+View.w-(40+48+(2-I)*60)*S,View.y+12*S,48*S,48*S};static float WindowHover[3]{};float WH=SmoothHover(WindowHover[I],CanUse&&Ui()->MouseHovered(&B),Client()->RenderFrameTime());B.Draw(ColorRGBA(1,1,1,.07f*WH),IGraphics::CORNER_ALL,10*S);

  auto *G=Graphics();G->TextureClear();G->QuadsBegin();G->SetColor(1,1,1,1);const vec2 C=B.Center();const float R=7*S;

  const auto L=[&](vec2 A,vec2 Z){vec2 D=Z-A,N=vec2(-D.y,D.x)*(S/length(D));IGraphics::CFreeformItem Q(A+N,Z+N,A-N,Z-N);G->QuadsDrawFreeform(&Q,1);};

  if(I==0)L(C+vec2(-R,0),C+vec2(R,0));else if(I==1){vec2 P[]={C+vec2(-R,-R),C+vec2(R,-R),C+vec2(R,R),C+vec2(-R,R)};for(int J=0;J<4;++J)L(P[J],P[(J+1)%4]);}else{L(C+vec2(-R,-R),C+vec2(R,R));L(C+vec2(-R,R),C+vec2(R,-R));}G->QuadsEnd();

  if(CanUse&&Ui()->DoButtonLogic(&s_Windows[I],0,&B,BUTTONFLAG_LEFT))

  {

   if(I==0)static_cast<IEngineGraphics *>(Graphics())->Minimize();else if(I==2)Client()->Quit();

#if defined(CONF_FAMILY_WINDOWS)

   else {HWND Window=GetActiveWindow();if(Window)ShowWindow(Window,IsZoomed(Window)?SW_RESTORE:SW_MAXIMIZE);}

#endif

  }

 }

}

void CElyAccount::RenderHome(CUIRect V)

{

 s_ContentOpacity=1;RenderBackground(V);RenderNavigation(V,0);
 static SPageEntry Entry;const float Reveal=Entry.Progress();s_ContentOpacity=Reveal;

 const float S=std::min(V.w/1672.f,V.h/941.f);m_Scale=S;

 const float Lift=8*S*(1-Reveal);
 const auto R=[&](float x,float y,float w,float h){return CUIRect{V.x+V.w*x,V.y+V.h*y+Lift,V.w*w,V.h*h};};

 const float W=V.w*.125f;Sprite(m_Home[3],{V.x+V.w*.086f,V.y+V.h*.310f+Lift,W,W*788.f/1355.f},368.f/2048,669.f/2048,1723.f/2048,1457.f/2048);

 Text(R(.086f,.448f,.33f,.043f),"A modern DDNet client",29*S,ColorRGBA(.65f,.65f,.65f,1));

 auto &M=GameClient()->m_Menus;const bool CanUse=Reveal>.7f&&!M.HasOpenPopup()&&!Ui()->IsPopupOpen()&&!GameClient()->m_GameConsole.IsActive();

 static int s_Play;CUIRect Play={V.x+V.w*.086f,V.y+V.h*.538f+Lift,466.488f*S,466.488f*S*455.f/1954.f};

 const bool PlayHot=CanUse&&Ui()->MouseHovered(&Play);static float PlayHover=0;const float PH=SmoothHover(PlayHover,PlayHot,Client()->RenderFrameTime());CUIRect DrawPlay=Grow(Play,1+.025f*PH);DrawPlay.y-=2*S*PH;

 Sprite(m_Home[4],DrawPlay,107.f/2172,131.f/724,2061.f/2172,586.f/724);if(PH>.001f)DrawPlay.Draw(ColorRGBA(1,1,1,.04f*PH*Reveal),IGraphics::CORNER_ALL,DrawPlay.h*.5f);

 if(CanUse&&(Ui()->DoButtonLogic(&s_Play,0,&Play,BUTTONFLAG_LEFT)||Ui()->ConsumeHotkey(CUi::HOTKEY_ENTER)||Input()->KeyPress(KEY_P))){M.SetShowStart(false);M.SetMenuPage(CMenus::PAGE_INTERNET);}

 CUIRect Status=R(.086f,.665f,.40f,.040f),Dot={Status.x,Status.y+Status.h*.5f-6*S,13*S,13*S};Dot.Draw(ColorRGBA(1,1,1,1),IGraphics::CORNER_ALL,6.5f*S);

 Text({Status.x+32*S,Status.y,90*S,Status.h},"DDNet",22*S);CUIRect Divider={Status.x+122*S,Status.y+9*S,S,Status.h-18*S};Divider.Draw(ColorRGBA(.5f,.5f,.5f,.55f),IGraphics::CORNER_NONE,0);

 char Last[192];str_format(Last,sizeof(Last),"Last server: %s",m_Activity.empty()?"-":m_Activity.front().m_Server.c_str());Text({Status.x+151*S,Status.y,Status.w-151*S,Status.h},Last,22*S,ColorRGBA(.65f,.65f,.65f,1));

 static int s_Quick[3];

 for(int I=0;I<3;++I)

 {

  CUIRect B={V.x+V.w*.086f+I*123.728f*S,V.y+V.h*.795f+Lift,99.484f*S,99.484f*S*1514.f/1532.f};bool Hot=CanUse&&Ui()->MouseHovered(&B);static float Hover[3]{};const float Hov=SmoothHover(Hover[I],Hot,Client()->RenderFrameTime());CUIRect D=Grow(B,1+.04f*Hov);D.y-=2*S*Hov;

  Sprite(m_Home[5+I],D,259.f/2048,269.f/2048,1791.f/2048,1783.f/2048);if(Hov>.001f)D.Draw(ColorRGBA(1,1,1,.06f*Hov*Reveal),IGraphics::CORNER_ALL,22*S);

  if(CanUse&&Ui()->DoButtonLogic(&s_Quick[I],0,&B,BUTTONFLAG_LEFT))

  {

   if(I==0){M.SetShowStart(false);M.SetMenuPage(CMenus::PAGE_INTERNET);}else if(I==1){g_Config.m_UiSettingsPage=CMenus::SETTINGS_BESTCLIENT;M.SetShowStart(false);M.SetMenuPage(CMenus::PAGE_SETTINGS);}else{char Path[IO_MAX_PATH_LENGTH];Storage()->GetCompletePath(IStorage::TYPE_SAVE,"",Path,sizeof(Path));Client()->ViewFile(Path);}

  }

 }

 s_ContentOpacity=1;
 TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);TextRender()->TextColor(1,1,1,1);

}

void CElyAccount::ArtworkPanel(CUIRect R,float Radius)
{
 // Nine source slices preserve the supplied border and corner proportions.
 const float C=std::min({Radius*2.2f,R.w*.25f,R.h*.45f});
 const float X[]={R.x,R.x+C,R.x+R.w-C,R.x+R.w},Y[]={R.y,R.y+C,R.y+R.h-C,R.y+R.h};
 const float U[]={226.f/2400,386.f/2400,2014.f/2400,2174.f/2400},V[]={113.f/1350,273.f/1350,1094.f/1350,1254.f/1350};
 for(int J=0;J<3;++J)for(int I=0;I<3;++I)Sprite(m_Artwork[0],{X[I],Y[J],X[I+1]-X[I],Y[J+1]-Y[J]},U[I],V[J],U[I+1],V[J+1]);
}

void CElyAccount::MapThumbnail(const SActivity &A,CUIRect Rect)
{
 Rect.Draw(ColorRGBA(.025f,.025f,.025f,1),IGraphics::CORNER_ALL,8*m_Scale);
 const std::string Key=A.m_Map+"/"+A.m_Sha256;
 auto It=m_MapPreviews.find(Key);
 if(It==m_MapPreviews.end()){
  if(s_ContentOpacity<.98f||s_PreviewLoadUsed){Text(Rect,"Загрузка…",10*m_Scale,ColorRGBA(.45f,.45f,.47f,1),TEXTALIGN_MC);return;}
  s_PreviewLoadUsed=true;
  if(m_MapPreviews.size()>=8){
   const auto Needed=[&](const std::string &K){if(!m_Activity.empty()&&K==m_Activity.front().m_Map+"/"+m_Activity.front().m_Sha256)return true;for(int I=m_Scroll;I<std::min(m_Scroll+6,(int)m_Activity.size());++I)if(K==m_Activity[I].m_Map+"/"+m_Activity[I].m_Sha256)return true;return false;};
   auto Old=std::find_if(m_MapPreviews.begin(),m_MapPreviews.end(),[&](const auto &P){return !Needed(P.first);});if(Old!=m_MapPreviews.end())m_MapPreviews.erase(Old);
  }
  auto P=std::make_unique<CServerMapPreview>();P->OnInterfacesInit(GameClient());It=m_MapPreviews.emplace(Key,std::move(P)).first;
 }
 CServerInfo Info{};str_copy(Info.m_aMap,A.m_Map.c_str());Info.m_MapCrc=A.m_MapCrc;Info.m_MapSize=A.m_MapSize;Info.m_HasMapSha256=sha256_from_str(&Info.m_MapSha256,A.m_Sha256.c_str())==0;str_copy(Info.m_aMapUrl,A.m_MapUrl.c_str());
 const char *Path=(str_startswith(A.m_MapPath.c_str(),"maps/")||str_startswith(A.m_MapPath.c_str(),"downloadedmaps/"))&&!str_find(A.m_MapPath.c_str(),"..")?A.m_MapPath.c_str():"";
 if(!It->second->RenderThumbnail(&Info,Rect,Path))Text(Rect,"Нет превью",10*m_Scale,ColorRGBA(.45f,.45f,.47f,1),TEXTALIGN_MC);
 // The map renderer is opaque, so fade its rectangle together with the pane.
 Rect.Draw(ColorRGBA(.025f,.025f,.025f,1-s_ContentOpacity),IGraphics::CORNER_ALL,0);
}
