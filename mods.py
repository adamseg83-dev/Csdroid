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
#include "Field.h"

static const char *g_saveCvars[] = {
	"cl_mobile_scale", "cl_vfov", "cl_fov", "viewmodel_fov",
	"cl_viewmodel_shift_x", "cl_viewmodel_shift_y", "cl_viewmodel_shift_z",
	"cl_keep_loadout", "csdroid_mode",
	"cl_tracer", "cl_tracer_width", "cl_tracer_life", "cl_tracer_alpha",
	"cl_weather_fx", "cl_weather_type", "cl_weather_density", "cl_weather_speed", "cl_weather_wind", "cl_weather_cycle",
	"cl_recoil_scale", "cl_recoil_recover",
	"r_postfx", "r_bloom", "r_motionblur", "r_tonemap", "r_exposure", "r_contrast", "r_saturation", "r_fisheye",
	"hud_modern", "hud_scale", "hud_cs2",
	"cl_player_skins",
	"mp_custom_weapons_max", "mp_custom_players_max", "mp_weapon_scripts",
	"hud_killfeed_time", "hud_killfeed_lines", "hud_killfeed_size", "hud_killfeed_x", "hud_killfeed_y",
	"hud_killfeed_headshot", "hud_killfeed_wallbang",
	"hud_killfeed_hs_r", "hud_killfeed_hs_g", "hud_killfeed_hs_b",
	"hud_killfeed_wb_r", "hud_killfeed_wb_g", "hud_killfeed_wb_b",
	"cl_inspect",
	"cl_ads", "cl_ads_hold", "cl_ads_fov", "cl_ads_speed", "cl_ads_sens", "cl_ads_spread", "cl_ads_generic",
	"mp_ads_spread",
	"cl_xh", "cl_xh_style", "cl_xh_size", "cl_xh_thick", "cl_xh_gap", "cl_xh_dyn",
	"cl_xh_r", "cl_xh_g", "cl_xh_b", "cl_xh_a", "cl_xh_outline", "cl_xh_outline_thick",
	"cl_xh_dot", "cl_xh_dot_size",
	"cl_minimap", "cl_minimap_size", "cl_minimap_shape", "cl_minimap_pos", "cl_minimap_x", "cl_minimap_y",
	"cl_minimap_zoom", "cl_minimap_rotate", "cl_minimap_alpha", "cl_minimap_mode", "cl_minimap_enemies",
	"cl_minimap_icon_size",
	"cl_impact", "cl_impact_count", "cl_impact_size", "cl_impact_life", "cl_impact_gravity",
	"cl_impact_dirt", "cl_impact_metal", "cl_impact_wood", "cl_impact_concrete",
	"cl_impact_glass", "cl_impact_water", "cl_impact_flesh",
	"cl_impact_sound", "cl_impact_sound_dir",
	"cl_impact_sound_dir_dirt", "cl_impact_sound_dir_metal", "cl_impact_sound_dir_wood",
	"cl_impact_sound_dir_concrete", "cl_impact_sound_dir_glass", "cl_impact_sound_dir_water",
	"cl_impact_sound_dir_flesh",
	"cl_loadingscreen", "cl_loading_stage", "cl_loading_file", "cl_loading_eta", "cl_loading_console",
	"cl_loading_bar_r", "cl_loading_bar_g", "cl_loading_bar_b", "cl_loading_bg", "cl_fastload",
	"r_pbr", "r_pbr_viewmodel", "r_pbr_players", "r_pbr_players_dist",
	"r_pbr_specular", "r_pbr_normal", "r_pbr_light_x", "r_pbr_light_y", "r_pbr_light_z",
	"r_pbr_ambient", "r_pbr_emissive"
};

static void SaveGameSettings()
{
	char buf[16384];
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
	CMenuSlider s[64];
	CMenuCheckBox c[43];
	CMenuField soundDir;
	CMenuField soundDirt;
	CMenuField soundMetal;
	CMenuField soundWood;
	CMenuField soundConcrete;
	CMenuField soundGlass;
	CMenuField soundWater;
	CMenuField soundFlesh;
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
	AddSlider( this, s[16], "Custom weapons precached", "mp_custom_weapons_max", 0, 32, 1, 80, 740 );
	AddSlider( this, s[17], "Custom players precached", "mp_custom_players_max", 0, 16, 1, 400, 740 );
	AddCheck( this, c[10], "Weapon scripts", "mp_weapon_scripts", 720, 740 );
	AddSlider( this, s[18], "Kill feed time", "hud_killfeed_time", 1, 15, 1, 80, 800 );
	AddSlider( this, s[19], "Kill feed lines", "hud_killfeed_lines", 1, 8, 1, 280, 800 );
	AddSlider( this, s[20], "Kill feed size", "hud_killfeed_size", 0.6, 2, 0.1, 480, 800 );
	AddSlider( this, s[21], "Kill feed X", "hud_killfeed_x", -200, 200, 4, 680, 800 );
	AddSlider( this, s[22], "Kill feed Y", "hud_killfeed_y", -100, 200, 4, 80, 860 );
	AddCheck( this, c[11], "Headshot icon", "hud_killfeed_headshot", 280, 860 );
	AddCheck( this, c[12], "Wallbang icon", "hud_killfeed_wallbang", 480, 860 );
	AddSlider( this, s[23], "Headshot red", "hud_killfeed_hs_r", 0, 255, 5, 680, 860 );
	AddCheck( this, c[13], "Inspect animation", "cl_inspect", 80, 920 );
	AddCheck( this, c[14], "Aim down sight", "cl_ads", 280, 920 );
	AddCheck( this, c[15], "ADS hold", "cl_ads_hold", 480, 920 );
	AddCheck( this, c[16], "Generic ADS", "cl_ads_generic", 680, 920 );
	AddSlider( this, s[24], "ADS FOV", "cl_ads_fov", 20, 90, 1, 80, 980 );
	AddSlider( this, s[25], "ADS speed", "cl_ads_speed", 1, 20, 1, 280, 980 );
	AddSlider( this, s[26], "ADS sensitivity", "cl_ads_sens", 0.2, 1.5, 0.05, 480, 980 );
	AddSlider( this, s[27], "ADS spread", "cl_ads_spread", 0.1, 1.5, 0.05, 680, 980 );
	AddCheck( this, c[17], "Custom crosshair", "cl_xh", 80, 1040 );
	AddSlider( this, s[28], "Crosshair style 0-5", "cl_xh_style", 0, 5, 1, 280, 1040 );
	AddSlider( this, s[29], "Crosshair size", "cl_xh_size", 1, 20, 1, 480, 1040 );
	AddSlider( this, s[30], "Crosshair thickness", "cl_xh_thick", 1, 8, 1, 680, 1040 );
	AddSlider( this, s[31], "Crosshair gap", "cl_xh_gap", 0, 20, 1, 80, 1100 );
	AddSlider( this, s[32], "Crosshair red", "cl_xh_r", 0, 255, 5, 280, 1100 );
	AddSlider( this, s[33], "Crosshair green", "cl_xh_g", 0, 255, 5, 480, 1100 );
	AddSlider( this, s[34], "Crosshair blue", "cl_xh_b", 0, 255, 5, 680, 1100 );
	AddCheck( this, c[18], "Crosshair outline", "cl_xh_outline", 80, 1160 );
	AddCheck( this, c[19], "Centre dot", "cl_xh_dot", 280, 1160 );
	AddSlider( this, s[35], "Crosshair alpha", "cl_xh_a", 20, 255, 5, 480, 1160 );
	AddCheck( this, c[20], "Minimap", "cl_minimap", 80, 1220 );
	AddSlider( this, s[36], "Minimap size", "cl_minimap_size", 64, 280, 4, 280, 1220 );
	AddSlider( this, s[37], "Minimap position 0-7", "cl_minimap_pos", 0, 7, 1, 480, 1220 );
	AddSlider( this, s[38], "Minimap zoom", "cl_minimap_zoom", 0.2, 4, 0.1, 680, 1220 );
	AddCheck( this, c[21], "Minimap rotate", "cl_minimap_rotate", 80, 1280 );
	AddCheck( this, c[22], "Show enemies always", "cl_minimap_enemies", 280, 1280 );
	AddSlider( this, s[39], "Minimap alpha", "cl_minimap_alpha", 20, 255, 5, 480, 1280 );
	AddSlider( this, s[40], "Minimap mode 0-2", "cl_minimap_mode", 0, 2, 1, 680, 1280 );
	AddCheck( this, c[23], "Impact particles", "cl_impact", 80, 1340 );
	AddSlider( this, s[41], "Impact count", "cl_impact_count", 1, 6, 1, 280, 1340 );
	AddSlider( this, s[42], "Impact life", "cl_impact_life", 0.1, 1.0, 0.05, 480, 1340 );
	AddCheck( this, c[24], "Dirt bits", "cl_impact_dirt", 80, 1400 );
	AddCheck( this, c[25], "Metal bits", "cl_impact_metal", 220, 1400 );
	AddCheck( this, c[26], "Wood bits", "cl_impact_wood", 360, 1400 );
	AddCheck( this, c[27], "Concrete bits", "cl_impact_concrete", 500, 1400 );
	AddCheck( this, c[28], "Glass bits", "cl_impact_glass", 680, 1400 );
	AddCheck( this, c[29], "Water bits", "cl_impact_water", 80, 1460 );
	AddCheck( this, c[30], "Flesh bits", "cl_impact_flesh", 220, 1460 );
	AddCheck( this, c[31], "Impact sounds", "cl_impact_sound", 400, 1460 );
	soundDir.szName = "Impact sound folder";
	soundDir.SetRect( 80, 1520, 280, 32 );
	soundDir.LinkCvar( "cl_impact_sound_dir" );
	AddItem( soundDir );
	soundDirt.szName = "Dirt folder";
	soundDirt.SetRect( 380, 1520, 180, 32 );
	soundDirt.LinkCvar( "cl_impact_sound_dir_dirt" );
	AddItem( soundDirt );
	soundMetal.szName = "Metal folder";
	soundMetal.SetRect( 580, 1520, 180, 32 );
	soundMetal.LinkCvar( "cl_impact_sound_dir_metal" );
	AddItem( soundMetal );
	soundWood.szName = "Wood folder";
	soundWood.SetRect( 80, 1580, 180, 32 );
	soundWood.LinkCvar( "cl_impact_sound_dir_wood" );
	AddItem( soundWood );
	soundConcrete.szName = "Concrete folder";
	soundConcrete.SetRect( 280, 1580, 180, 32 );
	soundConcrete.LinkCvar( "cl_impact_sound_dir_concrete" );
	AddItem( soundConcrete );
	soundGlass.szName = "Glass folder";
	soundGlass.SetRect( 480, 1580, 180, 32 );
	soundGlass.LinkCvar( "cl_impact_sound_dir_glass" );
	AddItem( soundGlass );
	soundWater.szName = "Water folder";
	soundWater.SetRect( 80, 1640, 180, 32 );
	soundWater.LinkCvar( "cl_impact_sound_dir_water" );
	AddItem( soundWater );
	soundFlesh.szName = "Flesh folder";
	soundFlesh.SetRect( 280, 1640, 180, 32 );
	soundFlesh.LinkCvar( "cl_impact_sound_dir_flesh" );
	AddItem( soundFlesh );

	AddCheck( this, c[32], "Loading screen", "cl_loadingscreen", 80, 1700 );
	AddCheck( this, c[33], "Loading stage text", "cl_loading_stage", 280, 1700 );
	AddCheck( this, c[34], "Loading file name", "cl_loading_file", 520, 1700 );
	AddCheck( this, c[35], "Loading ETA", "cl_loading_eta", 80, 1760 );
	AddCheck( this, c[36], "Console while loading", "cl_loading_console", 280, 1760 );
	AddCheck( this, c[37], "Faster map load", "cl_fastload", 560, 1760 );
	AddSlider( this, s[43], "Load bar red", "cl_loading_bar_r", 0, 255, 5, 80, 1820 );
	AddSlider( this, s[44], "Load bar green", "cl_loading_bar_g", 0, 255, 5, 280, 1820 );
	AddSlider( this, s[45], "Load bar blue", "cl_loading_bar_b", 0, 255, 5, 480, 1820 );
	AddSlider( this, s[46], "Load background 0-2", "cl_loading_bg", 0, 2, 1, 680, 1820 );

	AddCheck( this, c[38], "Model PBR", "r_pbr", 80, 1880 );
	AddCheck( this, c[39], "PBR viewmodel", "r_pbr_viewmodel", 280, 1880 );
	AddCheck( this, c[40], "PBR players", "r_pbr_players", 520, 1880 );
	AddCheck( this, c[41], "PBR emissive", "r_pbr_emissive", 80, 1940 );
	AddSlider( this, s[47], "Player PBR distance", "r_pbr_players_dist", 0, 2048, 64, 280, 1940 );
	AddSlider( this, s[48], "Specular", "r_pbr_specular", 0, 2, 0.1, 560, 1940 );
	AddSlider( this, s[49], "Normal strength", "r_pbr_normal", 0, 2, 0.1, 80, 2000 );
	AddSlider( this, s[50], "PBR ambient", "r_pbr_ambient", 0, 1, 0.05, 280, 2000 );
	AddSlider( this, s[51], "Light X", "r_pbr_light_x", -1, 1, 0.1, 480, 2000 );
	AddSlider( this, s[52], "Light Y", "r_pbr_light_y", -1, 1, 0.1, 680, 2000 );
	AddSlider( this, s[53], "Light Z", "r_pbr_light_z", -1, 1, 0.1, 80, 2060 );
}

ADD_MENU( menu_csdroid, CMenuCsdroidSettings, UI_CsdroidSettings_Menu );
''')

patch('3rdparty/mainui_cpp/menus/Configuration.cpp', r'class CMenuOptions', 'void UI_CsdroidSettings_Menu( void );\n\n', after=False)
patch('3rdparty/mainui_cpp/menus/Configuration.cpp', r'AddButton\( L\( "GameUI_Video" \)',
      '\tAddButton( "Csdroid settings", "FOV, recoil, weather, tracers and effects.", PC_CUSTOMIZE, UI_CsdroidSettings_Menu, QMF_NOTIFY );\n\t',
      after=False)

# ---- Paginated buy and class menus fed by folder scan ----
def replace_once(path, old, new):
    f = ROOT / path
    s = f.read_text()
    if new in s:
        return
    assert old in s, (path, old)
    f.write_text(s.replace(old, new, 1))

replace_once('3rdparty/mainui_cpp/menus/client/BuyMenu.cpp', '#include "CheckBox.h"',
      '#include "CheckBox.h"\n#include <dirent.h>\n#include <stdio.h>\n#include <string.h>\n#include <sys/stat.h>')
replace_once('3rdparty/mainui_cpp/menus/client/BuyMenu.cpp', 'BuyMenuWeaponInfo weapons[10];',
      'BuyMenuWeaponInfo weapons[48];\n\tCMenuAction *weaponButtons[48];\n\tint buyPage;\n\tint buyCategory;')
replace_once('3rdparty/mainui_cpp/menus/client/BuyMenu.cpp',
      'CMenuAction *btn = AddButton( key, L( labelKey.String() ), pt, pressCb );',
      'CMenuAction *btn = AddButton( key, info.command && !strncmp( info.command, "buy_custom", 10 ) ? info.name : L( labelKey.String() ), pt, pressCb );\n\t\tweaponButtons[numWeapons] = btn;')
patch('3rdparty/mainui_cpp/menus/client/BuyMenu.cpp', r'void CClientMainBuyMenu::_Init\(\)',
      r'''static void CustomBuy_Next( CMenuBaseItem *item, void * );
static void CustomBuy_Prev( CMenuBaseItem *item, void * );
static char g_customName[48][32];
static char g_customCmd[48][24];
static char g_customCat[48][16];
static int g_customCount;
''', after=False)
patch('3rdparty/mainui_cpp/menus/client/BuyMenu.cpp', r'void CClientMainBuyMenu::_Init\(\)',
      r'''
static void CustomScanBuy()
{
	g_customCount = 0;
	char root[260];
	char gameDir[64] = "cstrike";
	EngFuncs::GetGameDir( gameDir );
	snprintf( root, sizeof( root ), "%s/models/weapons", gameDir );
	DIR *dir = opendir( root );
	if( !dir )
		return;
	char folders[48][48];
	int n = 0;
	while( dirent *ent = readdir( dir ) )
	{
		if( ent->d_name[0] == '.' || n >= 48 )
			continue;
		char child[320];
		snprintf( child, sizeof( child ), "%s/%s", root, ent->d_name );
		struct stat st;
		if( stat( child, &st ) || !S_ISDIR( st.st_mode ) )
			continue;
		DIR *sub = opendir( child );
		int hasView = 0;
		if( sub )
		{
			while( dirent *file = readdir( sub ) )
			{
				if( !strncasecmp( file->d_name, "v_", 2 ) )
					hasView = 1;
			}
			closedir( sub );
		}
		if( !hasView )
			continue;
		strncpy( folders[n++], ent->d_name, 47 );
	}
	closedir( dir );
	for( int i = 0; i < n; i++ )
		for( int j = i + 1; j < n; j++ )
			if( strcasecmp( folders[j], folders[i] ) < 0 )
			{
				char tmp[48];
				strcpy( tmp, folders[i] );
				strcpy( folders[i], folders[j] );
				strcpy( folders[j], tmp );
			}
	for( int i = 0; i < n && g_customCount < 48; i++ )
	{
		char script[300];
		snprintf( script, sizeof( script ), "%s/scripts/weapons/%s.txt", gameDir, folders[i] );
		char category[16] = "rifle";
		char display[32];
		strncpy( display, folders[i], 31 );
		FILE *fp = fopen( script, "r" );
		if( fp )
		{
			char line[160], key[32], value[64];
			while( fgets( line, sizeof( line ), fp ) )
			{
				if( sscanf( line, "%31s %63s", key, value ) != 2 )
					continue;
				if( !strcasecmp( key, "category" ) ) strncpy( category, value, 15 );
				if( !strcasecmp( key, "name" ) ) strncpy( display, value, 31 );
			}
			fclose( fp );
		}
		static const char *known[] = { "p228","scout","xm1014","mac10","aug","elite","elites","fiveseven","ump45","sg550","galil","famas","usp","glock","glock18","awp","mp5","m249","m3","m4a1","tmp","g3sg1","deagle","sg552","ak47","p90", NULL };
		char baseName[24] = "";
		fp = fopen( script, "r" );
		if( fp )
		{
			char line[160], key[32], value[64];
			while( fgets( line, sizeof( line ), fp ) )
				if( sscanf( line, "%31s %63s", key, value ) == 2 && !strcasecmp( key, "base" ) )
					strncpy( baseName, value, 23 );
			fclose( fp );
		}
		int knownBase = 0;
		for( int k = 0; known[k]; k++ )
			if( baseName[0] && !strcasecmp( baseName, known[k] ) )
				knownBase = 1;
		if( !knownBase )
			continue;
		strncpy( g_customName[g_customCount], display, 31 );
		strncpy( g_customCat[g_customCount], category, 15 );
		snprintf( g_customCmd[g_customCount], 24, "buy_custom %d", g_customCount );
		g_customCount++;
	}
}

static void CustomBuy_Add( CClientBaseBuyMenu *menu, const char *category )
{
	CustomScanBuy();
	for( int i = 0; i < g_customCount; i++ )
	{
		if( strcasecmp( g_customCat[i], category ) )
			continue;
		menu->AddWeapon( BuyMenuWeaponInfo{ g_customName[i], "ak47", g_customCmd[i], g_customName[i] } );
	}
	if( menu->numWeapons > 6 )
	{
		menu->AddButton( '9', "Prev", Point( 100, 450 ), CEventCallback( CustomBuy_Prev ) );
		menu->AddButton( '8', "Next", Point( 220, 450 ), CEventCallback( CustomBuy_Next ) );
	}
}

static void CustomBuy_Page( CClientBaseBuyMenu *menu, int delta )
{
	const int perPage = 6;
	menu->buyPage += delta;
	int pages = ( menu->numWeapons + perPage - 1 ) / perPage;
	if( pages < 1 ) pages = 1;
	if( menu->buyPage < 0 ) menu->buyPage = 0;
	if( menu->buyPage >= pages ) menu->buyPage = pages - 1;
	for( int i = 0; i < menu->numWeapons; i++ )
	{
		if( !menu->weaponButtons[i] )
			continue;
		const bool show = i >= menu->buyPage * perPage && i < ( menu->buyPage + 1 ) * perPage;
		menu->weaponButtons[i]->SetVisibility( show );
		menu->weaponButtons[i]->pos.y = 180 + ( i - menu->buyPage * perPage ) * 42;
	}
}

static void CustomBuy_Next( CMenuBaseItem *item, void * )
{
	CustomBuy_Page( static_cast<CClientBaseBuyMenu *>( item->Parent() ), 1 );
}

static void CustomBuy_Prev( CMenuBaseItem *item, void * )
{
	CustomBuy_Page( static_cast<CClientBaseBuyMenu *>( item->Parent() ), -1 );
}

''', after=False)

for fn, cat, last in [
    ('CClientPistolsTMenu', 'pistol', 'AddWeapon( BuyMenuWeaponInfo{ "Elites", "elites", "elites", "Elites" });'),
    ('CClientPistolsCTMenu', 'pistol', 'AddWeapon( BuyMenuWeaponInfo{ "FiveSeven", "fiveseven", "fiveseven", "FiveSeven" });'),
    ('CClientShotgunsMenu', 'shotgun', 'AddWeapon( BuyMenuWeaponInfo{ "xm1014", "xm1014", "xm1014",\t"XM1014" });'),
    ('CClientSubMachineGunsTMenu', 'smg', 'AddWeapon( BuyMenuWeaponInfo{ "P90", "p90", "p90", "P90" });'),
    ('CClientSubMachineGunsCTMenu', 'smg', 'AddWeapon( BuyMenuWeaponInfo{ "P90", "p90", "p90", "P90" });'),
    ('CClientRiflesTMenu', 'rifle', 'AddWeapon( BuyMenuWeaponInfo{ "G3SG1", "g3sg1", "g3sg1", "G3SG1" });'),
    ('CClientRiflesCTMenu', 'rifle', 'AddWeapon( BuyMenuWeaponInfo{ "AWP_CT", "awp", "awp", "AWP" });'),
    ('CClientMachineGunsMenu', 'machinegun', 'AddWeapon( BuyMenuWeaponInfo{ "M249", "m249", "m249", "M249" });'),
]:
    marker = f'void {fn}::_Init()'
    text = (ROOT / '3rdparty/mainui_cpp/menus/client/BuyMenu.cpp').read_text()
    start = text.find(marker)
    end = text.find('\n}', start)
    block = text[start:end]
    if 'CustomBuy_Add' not in block:
        text = text[:end] + f'\n\tbuyPage = 0;\n\tCustomBuy_Add( this, "{cat}" );\n\tCustomBuy_Page( this, 0 );' + text[end:]
        (ROOT / '3rdparty/mainui_cpp/menus/client/BuyMenu.cpp').write_text(text)

replace_once('3rdparty/mainui_cpp/menus/client/JoinClass.cpp', '#include "PlayerModelView.h"',
      '#include "PlayerModelView.h"\n#include <dirent.h>\n#include <stdio.h>\n#include <string.h>\n#include <sys/stat.h>')
patch('3rdparty/mainui_cpp/menus/client/JoinClass.cpp', r'void CClientJoinClassT::_Init\(\)\n\{',
      r'''
	static char customCmd[16][32];
	static char customLabel[16][32];
	char gameDir[64] = "cstrike";
	EngFuncs::GetGameDir( gameDir );
	char root[260];
	snprintf( root, sizeof( root ), "%s/models/players", gameDir );
	DIR *dir = opendir( root );
	int added = 0;
	if( dir )
	{
		char folders[16][32];
		int n = 0;
		while( dirent *ent = readdir( dir ) )
		{
			if( ent->d_name[0] == '.' || n >= 16 )
				continue;
			strncpy( folders[n++], ent->d_name, 31 );
		}
		closedir( dir );
		for( int i = 0; i < n; i++ )
			for( int j = i + 1; j < n; j++ )
				if( strcasecmp( folders[j], folders[i] ) < 0 )
				{
					char tmp[32];
					strcpy( tmp, folders[i] );
					strcpy( folders[i], folders[j] );
					strcpy( folders[j], tmp );
				}
		for( int i = 0; i < n && added < 4; i++ )
		{
			snprintf( customCmd[added], 32, "joinclass 1\\ncustom_model %d\\n", i );
			strncpy( customLabel[added], folders[i], 31 );
			AddButton( '7' + added, customLabel[added], customCmd[added], Point( 100, 480 + added * 36 ) );
			added++;
		}
	}
''')
patch('3rdparty/mainui_cpp/menus/client/JoinClass.cpp', r'void CClientJoinClassCT::_Init\(\)\n\{',
      r'''
	static char customCmdCt[16][32];
	static char customLabelCt[16][32];
	char gameDirCt[64] = "cstrike";
	EngFuncs::GetGameDir( gameDirCt );
	char rootCt[260];
	snprintf( rootCt, sizeof( rootCt ), "%s/models/players", gameDirCt );
	DIR *dirCt = opendir( rootCt );
	int addedCt = 0;
	if( dirCt )
	{
		char folders[16][32];
		int n = 0;
		while( dirent *ent = readdir( dirCt ) )
		{
			if( ent->d_name[0] == '.' || n >= 16 )
				continue;
			strncpy( folders[n++], ent->d_name, 31 );
		}
		closedir( dirCt );
		for( int i = 0; i < n && addedCt < 4; i++ )
		{
			snprintf( customCmdCt[addedCt], 32, "joinclass 1\\ncustom_model %d\\n", i );
			strncpy( customLabelCt[addedCt], folders[i], 31 );
			AddButton( '7' + addedCt, customLabelCt[addedCt], customCmdCt[addedCt], Point( 100, 480 + addedCt * 36 ) );
			addedCt++;
		}
	}
''')
join_path = ROOT / '3rdparty/mainui_cpp/menus/client/JoinClass.cpp'
join_text = join_path.read_text()
join_text = join_text.replace('command.Format( "joinclass %d", entry.joinClass );',
                              'command.Format( "joinclass %d\\ncustom_model\\n", entry.joinClass );')
if 'strstr( sz, "custom_model" )' not in join_text:
    join_text = join_text.replace('if( idx >= TOTAL_CLASSES )\n\t\t\t\tshowModel = false;',
        'if( idx >= TOTAL_CLASSES )\n\t\t\t{\n\t\t\t\tif( strstr( sz, "custom_model" ) )\n\t\t\t\t{\n\t\t\t\t\tcommand = sz;\n\t\t\t\t\tloctext = sz;\n\t\t\t\t}\n\t\t\t\telse\n\t\t\t\t\tshowModel = false;\n\t\t\t}')
join_path.write_text(join_text)

