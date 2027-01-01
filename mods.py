# Build-time menu and HUD hooks. The stock main menu, team menu and buy menu stay unchanged.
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

patch('cl_dll/hud.cpp', r'default_fov\s*=\s*CVAR_CREATE\([^;]*;', '''
	CVAR_CREATE( "hud_hp_size", "1", FCVAR_ARCHIVE );
	CVAR_CREATE( "hud_hp_x", "0", FCVAR_ARCHIVE );
	CVAR_CREATE( "hud_hp_y", "100", FCVAR_ARCHIVE );
	CVAR_CREATE( "hud_am_size", "1", FCVAR_ARCHIVE );
	CVAR_CREATE( "hud_am_x", "100", FCVAR_ARCHIVE );
	CVAR_CREATE( "hud_am_y", "100", FCVAR_ARCHIVE );
	CVAR_CREATE( "hud_st_size", "1", FCVAR_ARCHIVE );
	CVAR_CREATE( "hud_st_x", "0", FCVAR_ARCHIVE );
	CVAR_CREATE( "hud_st_y", "35", FCVAR_ARCHIVE );''')

patch('cl_dll/hud.h', r'class CHudMoney[^{;]*\{', '\n	friend class CHudHealth;')
patch('cl_dll/hud.h', r'friend class CHudSpectatorGui;(?=\s*public:\s*int Init[\s\S]{0,200}RoundTime)', '\n	friend class CHudHealth; // timer')


# ---- Bunnyhop stays optional and only on a local ReGameDLL server ----
BOOST = '''
		pmove->fuser2 = 0;
		const float spd = sqrt( pmove->velocity[0] * pmove->velocity[0] + pmove->velocity[1] * pmove->velocity[1] );
		if( spd > 100.0f && spd < pmove->maxspeed * 2.0f )
		{
			pmove->velocity[0] *= 1.08f;
			pmove->velocity[1] *= 1.08f;
		}'''

patch('3rdparty/ReGameDLL_CS/regamedll/pm_shared/pm_shared.cpp', r'pmove->fuser2 = 1315\.789429[^;]*;', '''
#ifdef REGAMEDLL_ADD
	if( sv_autobunnyhopping.value > 0.0 )
	{''' + BOOST + '''
	}
#endif''')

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


# ---- In-game Csdroid settings, stock menu style ----
UI = ROOT / '3rdparty/mainui_cpp/menus'
(UI / 'CsdroidSettings.cpp').write_text(r'''#include "Framework.h"
#include "PicButton.h"
#include "Slider.h"
#include "CheckBox.h"
#include "TabView.h"

static const char *g_saveCvars[] = {
	"cl_mobile_scale", "cl_vfov", "cl_fov", "viewmodel_fov",
	"cl_viewmodel_shift_x", "cl_viewmodel_shift_y", "cl_viewmodel_shift_z",
	"cl_keep_loadout", "csdroid_mode",
	"cl_tracer", "cl_tracer_width", "cl_tracer_life", "cl_tracer_alpha",
	"cl_weather_fx", "cl_weather_type", "cl_weather_density", "cl_weather_speed", "cl_weather_wind", "cl_weather_cycle",
	"cl_recoil_scale", "cl_recoil_recover",
	"r_postfx", "r_bloom", "r_motionblur", "r_tonemap", "r_exposure", "r_contrast", "r_saturation", "r_fisheye",
	"hud_modern", "hud_scale", "hud_cs2",
	"cl_player_skins"
};

static void SaveGameSettings()
{
	char buf[4096];
	int len = 0;
	len += snprintf( buf + len, sizeof( buf ) - len, "// Csdroid settings\n" );
	for( size_t i = 0; i < sizeof( g_saveCvars ) / sizeof( g_saveCvars[0] ); i++ )
	{
		const char *value = EngFuncs::GetCvarString( g_saveCvars[i] );
		len += snprintf( buf + len, sizeof( buf ) - len, "%s \"%s\"\n", g_saveCvars[i], value ? value : "" );
		if( len >= (int)sizeof( buf ) - 80 )
			break;
	}
	EngFuncs::COM_SaveFile( "gamesettings.cfg", buf, len );
	EngFuncs::ClientCmd( false, "host_writeconfig\n" );
}

class CMenuCsdroidSettings : public CMenuFramework
{
public:
	CMenuCsdroidSettings() : CMenuFramework( "CMenuCsdroidSettings" ) { }
	void SaveAndClose()
	{
		SaveGameSettings();
		Hide();
	}
private:
	void _Init() override;
	CMenuSlider s[16];
	CMenuCheckBox c[10];
};

static void AddSlider( CMenuCsdroidSettings *menu, CMenuSlider &s, const char *name, const char *cvar,
	float lo, float hi, float step, int x, int y )
{
	s.SetNameAndStatus( name, name );
	s.Setup( lo, hi, step );
	s.LinkCvar( cvar );
	s.bUpdateImmediately = true;
	s.SetCoord( x, y );
	menu->AddItem( s );
}

static void AddCheck( CMenuCsdroidSettings *menu, CMenuCheckBox &c, const char *name, const char *cvar, int x, int y )
{
	c.SetNameAndStatus( name, name );
	c.LinkCvar( cvar );
	c.bUpdateImmediately = true;
	c.SetCoord( x, y );
	menu->AddItem( c );
}

void CMenuCsdroidSettings::_Init()
{
	AddButton( "Done", nullptr, PC_DONE, VoidCb( &CMenuCsdroidSettings::SaveAndClose ) );

	AddCheck( this, c[0], "Mobile scale", "cl_mobile_scale", 80, 140 );
	AddSlider( this, s[0], "Vertical FOV", "cl_vfov", 60, 100, 1, 80, 190 );
	AddSlider( this, s[1], "Horizontal FOV (0 = auto)", "cl_fov", 0, 120, 1, 80, 250 );
	AddSlider( this, s[2], "Weapon FOV", "viewmodel_fov", 50, 100, 1, 80, 310 );
	AddSlider( this, s[3], "Weapon shift Z", "cl_viewmodel_shift_z", -8, 8, 0.5, 80, 370 );

	AddCheck( this, c[1], "Keep loadout on respawn", "cl_keep_loadout", 80, 440 );
	AddSlider( this, s[4], "Recoil strength", "cl_recoil_scale", 0.2, 1.5, 0.05, 80, 490 );
	AddSlider( this, s[5], "Recoil recovery", "cl_recoil_recover", 0.5, 3.0, 0.05, 80, 550 );

	AddCheck( this, c[2], "Bullet tracers", "cl_tracer", 520, 140 );
	AddSlider( this, s[6], "Tracer width", "cl_tracer_width", 0.2, 3.0, 0.1, 520, 190 );
	AddSlider( this, s[7], "Tracer life", "cl_tracer_life", 0.02, 0.3, 0.01, 520, 250 );

	AddCheck( this, c[3], "Weather", "cl_weather_fx", 520, 320 );
	AddSlider( this, s[8], "Weather type 0-3", "cl_weather_type", 0, 3, 1, 520, 370 );
	AddSlider( this, s[9], "Weather density", "cl_weather_density", 0, 96, 4, 520, 430 );
	AddSlider( this, s[10], "Weather speed", "cl_weather_speed", 0.2, 3.0, 0.1, 520, 490 );
	AddCheck( this, c[4], "Weather cycle", "cl_weather_cycle", 520, 550 );

	AddCheck( this, c[5], "Post FX", "r_postfx", 80, 620 );
	AddSlider( this, s[11], "Bloom", "r_bloom", 0, 1, 0.05, 280, 620 );
	AddSlider( this, s[12], "Motion blur", "r_motionblur", 0, 0.6, 0.05, 480, 620 );
	AddSlider( this, s[13], "Fisheye", "r_fisheye", 0, 0.6, 0.05, 680, 620 );
	AddSlider( this, s[14], "Exposure", "r_exposure", -1, 1, 0.05, 280, 680 );
	AddSlider( this, s[15], "Saturation", "r_saturation", 0, 2, 0.05, 480, 680 );
	AddCheck( this, c[6], "Tonemap", "r_tonemap", 680, 680 );
}

ADD_MENU( menu_csdroid, CMenuCsdroidSettings, UI_CsdroidSettings_Menu );
''')

patch('3rdparty/mainui_cpp/menus/Configuration.cpp', r'class CMenuOptions', 'void UI_CsdroidSettings_Menu( void );\n\n', after=False)
patch('3rdparty/mainui_cpp/menus/Configuration.cpp', r'AddButton\( L\( "GameUI_Video" \)',
      '\tAddButton( "Csdroid settings", "FOV, recoil, weather, tracers and effects.", PC_CUSTOMIZE, UI_CsdroidSettings_Menu, QMF_NOTIFY );\n\t',
      after=False)
