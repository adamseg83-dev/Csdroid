# Tambah FOV, weapon FOV dan aspect ratio. Dipanggil oleh CMakeLists.txt masa build.
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parent


def patch(path, pattern, add, after=True):
    f = ROOT / path
    s = f.read_bytes().decode('utf-8', 'surrogateescape')
    if add.strip() in s.replace('\r\n', '\n'):
        return
    m = re.search(pattern, s)
    assert m, (path, pattern)
    i = m.end() if after else m.start()
    f.write_bytes((s[:i] + add + s[i:]).encode('utf-8', 'surrogateescape'))


patch('cl_dll/hud.cpp', r'default_fov\s*=\s*CVAR_CREATE\([^;]*;', '''
	CVAR_CREATE( "cl_fov", "90", FCVAR_ARCHIVE );
	CVAR_CREATE( "viewmodel_fov", "90", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_aspect", "0", FCVAR_ARCHIVE );''')

# FOV biasa sahaja (90). Zoom scope tak diubah.
patch('cl_dll/hud_update.cpp', r'cdata->fov = m_iFOV;', '''
	if( m_iFOV == 90 )
	{
		const float fov = gEngfuncs.pfnGetCvarFloat( "cl_fov" );
		if( fov >= 70.0f && fov <= 120.0f )
			cdata->fov = fov;
	}''')

# Weapon FOV: skala model senjata pada paksi kiri/kanan dan atas/bawah
patch('cl_dll/StudioModelRenderer.cpp',
      r'void CStudioModelRenderer::StudioSetUpTransform[\s\S]*?(?=\r?\n\})', '''

	const float vmfov = gEngfuncs.pfnGetCvarFloat( "viewmodel_fov" );
	if( m_pCurrentEntity == gEngfuncs.GetViewModel() && gHUD.m_iFOV == 90 && vmfov >= 60.0f && vmfov <= 120.0f )
	{
		float world = gEngfuncs.pfnGetCvarFloat( "cl_fov" );
		if( world < 70.0f || world > 120.0f )
			world = 90.0f;
		const float k = tan( world * M_PI / 360.0 ) / tan( vmfov * M_PI / 360.0 );

		for( int c = 0; c < 4; c++ )
		{
			float v[3];
			for( int r = 0; r < 3; r++ )
				v[r] = (*m_protationmatrix)[r][c] - ( c == 3 ? m_vRenderOrigin[r] : 0.0f );

			const float fwd = v[0] * m_vNormal[0] + v[1] * m_vNormal[1] + v[2] * m_vNormal[2];
			for( int r = 0; r < 3; r++ )
				(*m_protationmatrix)[r][c] = k * v[r] + ( 1.0f - k ) * fwd * m_vNormal[r]
					+ ( c == 3 ? m_vRenderOrigin[r] : 0.0f );
		}
	}''')

# Slider dalam Game options
MENU = '3rdparty/mainui_cpp/menus/GameOptions.cpp'
patch(MENU, r'#include "CheckBox.h"', '\n#include "Slider.h"')
patch(MENU, r'CMenuSpinControl\s+maxFPS;', '\n\tCMenuSlider\tfov, vmfov, aspect;')
patch(MENU, r'maxFPS\.WriteCvar\(\);', '\n\tfov.WriteCvar();\n\tvmfov.WriteCvar();\n\taspect.WriteCvar();')
patch(MENU, r'maxFPS\.DiscardChanges\(\);', '\n\tfov.DiscardChanges();\n\tvmfov.DiscardChanges();\n\taspect.DiscardChanges();')
patch(MENU, r'AddItem\( maxFPS \);', '''
	fov.SetNameAndStatus( "FOV", "Field of view" );
	fov.Setup( 70, 120, 1 );
	fov.LinkCvar( "cl_fov" );
	fov.SetCoord( 720, 280 );
	AddItem( fov );

	vmfov.SetNameAndStatus( "Weapon FOV", "Weapon model field of view" );
	vmfov.Setup( 60, 120, 1 );
	vmfov.LinkCvar( "viewmodel_fov" );
	vmfov.SetCoord( 720, 360 );
	AddItem( vmfov );

	aspect.SetNameAndStatus( "Aspect ratio", "Far left = auto, 1.33 = 4:3, 1.78 = 16:9" );
	aspect.Setup( 0, 2.4, 0.01 );
	aspect.LinkCvar( "cl_aspect" );
	aspect.SetCoord( 720, 440 );
	AddItem( aspect );''')


# ---- HUD boleh laras ----
patch('cl_dll/hud.cpp', r'default_fov\s*=\s*CVAR_CREATE\([^;]*;', '''
	CVAR_CREATE( "hud_scale", "1", FCVAR_ARCHIVE );
	CVAR_CREATE( "hud_alpha", "110", FCVAR_ARCHIVE );
	CVAR_CREATE( "hud_hue", "345", FCVAR_ARCHIVE );
	CVAR_CREATE( "hud_rainbow", "1", FCVAR_ARCHIVE );
	CVAR_CREATE( "hud_speed", "60", FCVAR_ARCHIVE );
	CVAR_CREATE( "hud_stats", "1", FCVAR_ARCHIVE );
	CVAR_CREATE( "hud_offx", "0", FCVAR_ARCHIVE );
	CVAR_CREATE( "hud_offy", "0", FCVAR_ARCHIVE );''')

patch('cl_dll/health.cpp', r'DrawHealthBar\( flTime \);', '''
		if( ModernHud::Enabled() )
		{
			const int idx = gEngfuncs.GetLocalPlayer()->index;
			if( idx >= 1 && idx <= MAX_PLAYERS )
				ModernHud::Stats( g_PlayerExtraInfo[idx].frags, g_PlayerExtraInfo[idx].deaths,
					gHUD.m_Money.m_iMoneyCount,
					(int)( gHUD.m_Timer.m_iTime + gHUD.m_Timer.m_fStartTime - gHUD.m_flTime ) );
		}''')

patch('cl_dll/ammo.cpp', r'#include "draw_util.h"', '\n#include "modern_hud.h"')
patch('cl_dll/ammo.cpp', r'int CHudAmmo::Draw\(float flTime\)[\s\S]*?DrawUtils::ScaleColors\(r, g, b, a \);', '''

	if( ModernHud::Enabled() )
	{
		if( pw->iAmmoType > 0 )
			ModernHud::Ammo( pw->iClip, gWR.CountAmmo( pw->iAmmoType ) );
		return 1;
	}''')

# Saiz dan kedudukan yang diguna oleh modern_hud.h (0..100)
patch('cl_dll/hud.cpp', r'default_fov\s*=\s*CVAR_CREATE\([^;]*;', '''
\tCVAR_CREATE( "hud_hp_size", "1", FCVAR_ARCHIVE );
\tCVAR_CREATE( "hud_hp_x", "0", FCVAR_ARCHIVE );
\tCVAR_CREATE( "hud_hp_y", "100", FCVAR_ARCHIVE );
\tCVAR_CREATE( "hud_am_size", "1", FCVAR_ARCHIVE );
\tCVAR_CREATE( "hud_am_x", "100", FCVAR_ARCHIVE );
\tCVAR_CREATE( "hud_am_y", "100", FCVAR_ARCHIVE );
\tCVAR_CREATE( "hud_st_size", "1", FCVAR_ARCHIVE );
\tCVAR_CREATE( "hud_st_x", "0", FCVAR_ARCHIVE );
\tCVAR_CREATE( "hud_st_y", "35", FCVAR_ARCHIVE );''')

# Menu "HUD settings"
UI = ROOT / '3rdparty/mainui_cpp/menus'
rows = [('hud_scale', 'Size', 0.6, 1.6, 0.05), ('hud_alpha', 'Background', 0, 255, 5),
        ('hud_hue', 'Colour', 0, 360, 5), ('hud_offx', 'Side margin', 0, 20, 1),
        ('hud_offy', 'Bottom/top margin', 0, 20, 1),
        ('hud_speed', 'RGB speed', 0, 360, 10)]
checks = [('hud_modern', 'Modern HUD'), ('hud_rainbow', 'RGB'), ('hud_stats', 'Stats panel'), ('hud_cs2', 'CS2 HUD')]
init = []
for i, (cvar, name, lo, hi, step) in enumerate(rows):
    init.append(f's[{i}].SetNameAndStatus( "{name}", "{name}" ); s[{i}].Setup( {lo}, {hi}, {step} ); '
                f's[{i}].LinkCvar( "{cvar}" ); s[{i}].bUpdateImmediately = true; '
                f's[{i}].SetCoord( 360, {260 + i * 80} ); AddItem( s[{i}] );')
for i, (cvar, name) in enumerate(checks):
    init.append(f'c[{i}].SetNameAndStatus( "{name}", "{name}" ); c[{i}].LinkCvar( "{cvar}" ); '
                f'c[{i}].bUpdateImmediately = true; c[{i}].SetCoord( 660, {260 + i * 60} ); AddItem( c[{i}] );')

(UI / 'HudSettings.cpp').write_text('''#include "Framework.h"
#include "PicButton.h"
#include "Slider.h"
#include "CheckBox.h"

class CMenuHudSettings : public CMenuFramework
{
public:
	CMenuHudSettings() : CMenuFramework( "CMenuHudSettings" ) { }
private:
	void _Init() override;
	CMenuSlider s[6];
	CMenuCheckBox c[4];
};

void CMenuHudSettings::_Init()
{
	AddButton( "Done", nullptr, PC_DONE, VoidCb( &CMenuHudSettings::Hide ) );
	''' + '\n\t'.join(init) + '''
}

ADD_MENU( menu_hudsettings, CMenuHudSettings, UI_HudSettings_Menu );
''')

patch(MENU, r'class CMenuGameOptions', 'void UI_HudSettings_Menu( void );\n\n', after=False)
patch(MENU, r'AddItem\( banner \);', '\n\tAddButton( "HUD settings", nullptr, PC_CUSTOMIZE, UI_HudSettings_Menu );')
patch('cl_dll/hud.h', r'class CHudMoney[^{;]*\{', '\n\tfriend class CHudHealth;')
patch('cl_dll/hud.h', r'friend class CHudSpectatorGui;(?=\s*public:\s*int Init[\s\S]{0,200}RoundTime)', '\n\tfriend class CHudHealth; // timer')


# ---- Menu utama baru + pilih map / mode ----
FONT = '''#include "Framework.h"
#include "Action.h"
#include "font/FontManager.h"

static void BigText( CMenuAction &a, HFont font, int size, int x, int y, int w )
{
	a.SetRect( x, y, w, size + 12 );
	a.font = font;
	a.charSize = size;
}
'''

(UI / 'Main.cpp').write_text(FONT + r'''
void UI_Play_Menu( void );
void UI_GameOptions_Menu( void );
void UI_Options_Menu( void );

class CMenuMain : public CMenuFramework
{
public:
	CMenuMain() : CMenuFramework( "CMenuMain" ) { }
	bool KeyDown( int key ) override
	{
		if( UI::Key::IsEscape( key ))
		{
			if( CL_IsActive( )) UI_CloseMenu();
			return true;
		}
		return CMenuFramework::KeyDown( key );
	}
	void Quit() { EngFuncs::ClientCmd( false, "quit\n" ); }
private:
	void _Init() override;
	void _VidInit() override;
	CMenuAction title, b[5];
};

void CMenuMain::_Init()
{
	const char *names[5] = { "RESUME", "PLAY", "GAME SETTINGS", "SETTINGS", "EXIT" };
	title.szName = "COUNTER-STRIKE";
	title.iFlags = QMF_INACTIVE | QMF_DROPSHADOW;
	AddItem( title );
	for( int i = 0; i < 5; i++ )
	{
		b[i].szName = names[i];
		b[i].iFlags |= QMF_DROPSHADOW;
		AddItem( b[i] );
	}
	b[0].onReleased = UI_CloseMenu;
	b[1].onReleased = UI_Play_Menu;
	b[2].onReleased = UI_GameOptions_Menu;
	b[3].onReleased = UI_Options_Menu;
	b[4].onReleased = VoidCb( &CMenuMain::Quit );
}

void CMenuMain::_VidInit()
{
	const HFont big = CFontBuilder( "Trebuchet MS", (int)( 56 * uiStatic.scaleY ), 900 ).Create();
	BigText( title, big, 56, 72, 110, 800 );
	for( int i = 0; i < 5; i++ )
		BigText( b[i], big, 52, 72, 250 + i * 90, 600 );
	b[0].SetVisibility( CL_IsActive( ));
}

ADD_MENU( menu_main, CMenuMain, UI_Main_Menu );

static void UI_QuitNow_f( void ) { EngFuncs::ClientCmd( false, "quit\n" ); }
ADD_COMMAND( menu_quit, UI_QuitNow_f );
''')

(UI / 'Play.cpp').write_text(FONT + r'''
#define SHOWN 6

class CMenuPlay : public CMenuFramework
{
public:
	CMenuPlay() : CMenuFramework( "CMenuPlay" ), first( 0 ), sel( 0 ), mode( 0 ), bots( 9 ) { }
	void Show() override { LoadMaps(); CMenuFramework::Show(); Refresh(); }
private:
	void _Init() override;
	void _VidInit() override;
	void LoadMaps();
	void Refresh();
	void Pick( void *p ) { sel = first + (int)(size_t)p; Refresh(); }
	static void PickCb( CMenuBaseItem *self, void *p ) { ((CMenuPlay *)self->Parent())->Pick( p ); }
	void More() { first += SHOWN; if( first >= maps.Count( )) first = 0; Refresh(); }
	void Mode() { mode = ( mode + 1 ) % 3; Refresh(); }
	void Bots() { bots = ( bots + 2 ) % 21; Refresh(); }
	void Start();
	void Back() { Hide(); }

	CUtlVector<CUtlString> maps;
	int first, sel, mode, bots;
	char modeText[32], botText[32];
	CMenuAction map[SHOWN], more, modeBtn, botBtn, start, back;
};

void CMenuPlay::LoadMaps()
{
	maps.RemoveAll();
	char *file = NULL;
	if( !EngFuncs::CreateMapsList( true ) || !( file = (char *)EngFuncs::COM_LoadFile( "maps.lst", NULL )))
		return;
	char token[1024];
	char *p = file;
	// maps.lst: nama map diikuti keterangan
	while(( p = EngFuncs::COM_ParseFile( p, token, sizeof( token ))) != NULL )
	{
		maps.AddToTail( CUtlString( token ));
		if(( p = EngFuncs::COM_ParseFile( p, token, sizeof( token ))) == NULL ) break;
	}
	EngFuncs::COM_FreeFile( file );
	if( sel >= maps.Count( )) sel = first = 0;
}

void CMenuPlay::Refresh()
{
	static const char *modes[3] = { "DEFUSE", "TEAM DEATHMATCH", "DEATHMATCH" };
	for( int i = 0; i < SHOWN; i++ )
	{
		const int n = first + i;
		map[i].szName = n < maps.Count() ? maps[n].String() : "-";
		map[i].colorBase = n == sel ? PackRGB( 255, 80, 110 ) : PackRGB( 230, 230, 230 );
	}
	snprintf( modeText, sizeof( modeText ), "MODE: %s", modes[mode] );
	snprintf( botText, sizeof( botText ), "BOTS: %d", bots );
	modeBtn.szName = modeText;
	botBtn.szName = botText;
}

void CMenuPlay::_Init()
{
	for( int i = 0; i < SHOWN; i++ )
	{
		map[i].szName = "-";
		map[i].onReleased = PickCb;
		map[i].onReleased.pExtra = (void *)(size_t)i;
		AddItem( map[i] );
	}
	more.szName = "MORE MAPS >";
	more.onReleased = VoidCb( &CMenuPlay::More );
	modeBtn.onReleased = VoidCb( &CMenuPlay::Mode );
	botBtn.onReleased = VoidCb( &CMenuPlay::Bots );
	start.szName = "START";
	start.onReleased = VoidCb( &CMenuPlay::Start );
	back.szName = "BACK";
	back.onReleased = VoidCb( &CMenuPlay::Back );
	AddItem( more ); AddItem( modeBtn ); AddItem( botBtn ); AddItem( start ); AddItem( back );
}

void CMenuPlay::_VidInit()
{
	const HFont f = CFontBuilder( "Trebuchet MS", (int)( 44 * uiStatic.scaleY ), 900 ).Create();
	for( int i = 0; i < SHOWN; i++ )
		BigText( map[i], f, 40, 72, 160 + i * 70, 420 );
	BigText( more, f, 36, 72, 600, 420 );
	BigText( modeBtn, f, 40, 530, 160, 480 );
	BigText( botBtn, f, 40, 530, 250, 480 );
	BigText( start, f, 56, 530, 420, 300 );
	BigText( back, f, 36, 530, 600, 300 );
}

void CMenuPlay::Start()
{
	if( sel >= maps.Count() || !EngFuncs::IsMapValid( maps[sel].String( )))
		return;
	if( EngFuncs::GetCvarFloat( "host_serverstate" ))
		EngFuncs::HostEndGame( "starting new server" );
	EngFuncs::CvarSetValue( "deathmatch", 1.0f );

	char name[256], cmd[1024];
	Com_EscapeCommand( name, maps[sel].String(), sizeof( name ));
	snprintf( cmd, sizeof( cmd ), "disconnect;menu_connectionprogress localserver;wait;wait;wait;maxplayers 32;latch;map %s\n", name );
	EngFuncs::ClientCmd( false, cmd );

	// cvar mode hanya wujud selepas map dimuatkan
	const bool dm = mode != 0;
	for( int i = 0; i < 30; i++ )
		EngFuncs::ClientCmd( false, "wait\n" );
	snprintf( cmd, sizeof( cmd ),
		"mp_round_infinite %d;mp_freeforall %d;mp_forcerespawn %d;mp_randomspawn %d;"
		"mp_respawn_immunitytime %d;mp_buy_anywhere %d;mp_freezetime %d;mp_autoteambalance 1;"
		"yb_quota_mode normal;yb_quota %d;sv_restart 1\n",
		dm, mode == 2, dm ? 2 : 0, dm, dm ? 2 : 0, dm, dm ? 0 : 6, bots );
	EngFuncs::ClientCmd( false, cmd );
}

ADD_MENU( menu_play, CMenuPlay, UI_Play_Menu );
''')


# ---- Bunnyhop (auto lompat, tiada slow, tambah laju) ----
BOOST = '''
		pmove->fuser2 = 0;
		const float spd = sqrt( pmove->velocity[0] * pmove->velocity[0] + pmove->velocity[1] * pmove->velocity[1] );
		if( spd > 100.0f && spd < pmove->maxspeed * 2.0f )
		{
			pmove->velocity[0] *= 1.08f;
			pmove->velocity[1] *= 1.08f;
		}'''

# server
patch('3rdparty/ReGameDLL_CS/regamedll/pm_shared/pm_shared.cpp', r'pmove->fuser2 = 1315\.789429[^;]*;', '''
#ifdef REGAMEDLL_ADD
	if( sv_autobunnyhopping.value > 0.0 )
	{''' + BOOST + '''
	}
#endif''')

# client (prediction mesti sama dengan server)
PM = 'pm_shared/pm_shared.cpp'
patch(PM, r'void PM_PreventMegaBunnyJumping\(\)', 'int CL_Bhop( void );\n\n', after=False)
patch(PM, r"// don't pogo stick\s*if \(pmove->oldbuttons & IN_JUMP", ' && !CL_Bhop()')
patch(PM, r'pmove->onground = -1;\s+(?=PM_PreventMegaBunnyJumping\(\);)', 'if( !CL_Bhop() )\n\t\t')
patch(PM, r'pmove->fuser2 = 1315\.789429[^;]*;', '''
	if( CL_Bhop() )
	{''' + BOOST + '''
	}''')
patch('cl_dll/hud.cpp', r'void CHud\s*::\s*Init\(\s*void\s*\)', '''int CL_Bhop( void )
{
	return gEngfuncs.pfnGetCvarFloat( "host_serverstate" ) != 0.0f
		&& gEngfuncs.pfnGetCvarFloat( "sv_autobunnyhopping" ) > 0.0f;
}

''', after=False)

# ---- Duit tak habis (TDM / DM) ----
patch('cl_dll/hud.cpp', r'default_fov\s*=\s*CVAR_CREATE\([^;]*;', '''
	CVAR_CREATE( "mp_infinite_money", "0", 0 );''')
patch('3rdparty/ReGameDLL_CS/regamedll/dlls/player.cpp', r'(?=m_iAccount \+= amount;)', '''if( CVAR_GET_FLOAT( "mp_infinite_money" ) > 0.0f )
	{
		m_iAccount = maxmoney.value;
		amount = 0;
	}

	''')

# ---- Butang BHOP + setting mode dalam menu Play ----
PLAY = '3rdparty/mainui_cpp/menus/Play.cpp'
patch(PLAY, r'bots\( 9 \)', ', bhop( 1 )')
patch(PLAY, r'void Back\(\) \{ Hide\(\); \}', '\n\tvoid Bhop() { bhop = !bhop; Refresh(); }\n\tint bhop;\n\tCMenuAction bhopBtn;')
patch(PLAY, r'botBtn\.szName = botText;', '\n\tbhopBtn.szName = bhop ? "BHOP: ON" : "BHOP: OFF";')
patch(PLAY, r'AddItem\( back \);', '\n\tbhopBtn.onReleased = VoidCb( &CMenuPlay::Bhop );\n\tAddItem( bhopBtn );')
patch(PLAY, r'BigText\( botBtn[^;]*;', '\n\tBigText( bhopBtn, f, 40, 530, 330, 480 );')
patch(PLAY, r'(?=EngFuncs::ClientCmd\( false, cmd \);\s*\}\s*ADD_MENU)', '''EngFuncs::ClientCmd( false, cmd );
	snprintf( cmd, sizeof( cmd ),
		"mp_infinite_money %d;mp_buytime %s;mp_startmoney %d;"
		"sv_autobunnyhopping %d;sv_enablebunnyhopping %d;sv_airaccelerate %d;sv_restart 1\\n",
		dm, dm ? "-1" : "1.5", dm ? 16000 : 800, bhop, bhop, bhop ? 100 : 10 );
	''')

# ---- Menu Post FX ----
fx = [('r_bloom', 'Bloom', 0, 1), ('r_contrast', 'Contrast', 0, 1),
      ('r_vignette', 'Vignette', 0, 1), ('r_motionblur', 'Motion blur', 0, 0.9)]
init = [f's[{i}].SetNameAndStatus( "{n}", "{n}" ); s[{i}].Setup( {lo}, {hi}, 0.05 ); '
        f's[{i}].LinkCvar( "{c}" ); s[{i}].bUpdateImmediately = true; '
        f's[{i}].SetCoord( 360, {260 + i * 90} ); AddItem( s[{i}] );' for i, (c, n, lo, hi) in enumerate(fx)]
(UI / 'PostFx.cpp').write_text('''#include "Framework.h"
#include "PicButton.h"
#include "Slider.h"

class CMenuPostFx : public CMenuFramework
{
public:
	CMenuPostFx() : CMenuFramework( "CMenuPostFx" ) { }
private:
	void _Init() override;
	CMenuSlider s[4];
};

void CMenuPostFx::_Init()
{
	AddButton( "Done", nullptr, PC_DONE, VoidCb( &CMenuPostFx::Hide ) );
	''' + '\n\t'.join(init) + '''
}

ADD_MENU( menu_postfx, CMenuPostFx, UI_PostFx_Menu );
''')
patch(MENU, r'class CMenuGameOptions', 'void UI_PostFx_Menu( void );\n', after=False)
patch(MENU, r'AddItem\( banner \);', '\n\tAddButton( "Post FX", nullptr, PC_CUSTOMIZE, UI_PostFx_Menu );')
