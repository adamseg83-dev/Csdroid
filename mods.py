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
#include "ScrollView.h"
#include "Action.h"
#include <string.h>

static const char *g_saveCvars[] = {
	"cl_mobile_scale", "cl_vfov", "cl_fov", "viewmodel_fov",
	"cl_viewmodel_shift_x", "cl_viewmodel_shift_y", "cl_viewmodel_shift_z",
	"cl_keep_loadout", "csdroid_mode",
	"cl_tracer", "cl_tracer_width", "cl_tracer_life", "cl_tracer_alpha",
	"cl_weather_fx", "cl_weather_type", "cl_weather_density", "cl_weather_speed", "cl_weather_wind", "cl_weather_cycle",
	"cl_recoil_scale", "mp_recoil_scale", "cl_recoil_recover",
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
	void Show() override;
	void Hide() override;
	void Draw() override;
	void _Init() override;
	void ShowTab( int tab );
	CMenuPicButton done;
	CMenuAction buildTag;
	CMenuPicButton tabs[9];
	CMenuScrollView pages[9];
	CMenuSlider s[64];
	CMenuCheckBox c[48];
	CMenuAction values[64];
	CMenuField soundDir;
	CMenuField soundDirt;
	CMenuField soundMetal;
	CMenuField soundWood;
	CMenuField soundConcrete;
	CMenuField soundGlass;
	CMenuField soundWater;
	CMenuField soundFlesh;
	int tab;
	int rows[9];
	int sliderCount;
};

static CMenuCsdroidSettings *g_settings;

static void TabPressed( CMenuBaseItem *, void *extra )
{
	if( g_settings )
		g_settings->ShowTab( (int)(intptr_t)extra );
}

void CMenuCsdroidSettings::ShowTab( int next )
{
	tab = next;
	for( int i = 0; i < 9; i++ )
	{
		if( i == tab ) pages[i].Show();
		else pages[i].Hide();
	}
}

static CMenuAction g_rowLabels[96];
static int g_rowLabelCount;

static void AddRowCheck( CMenuCsdroidSettings *menu, int page, CMenuCheckBox &c, const char *name, const char *cvar )
{
	int y = 8 + menu->rows[page] * 44;
	CMenuAction &label = g_rowLabels[g_rowLabelCount++];
	c.SetNameAndStatus( "", cvar );
	c.LinkCvar( cvar );
	c.bUpdateImmediately = true;
	c.SetRect( 12, y + 6, 32, 32 );
	label.szName = name;
	label.SetRect( 52, y + 4, 520, 36 );
	label.iFlags |= QMF_INACTIVE;
	menu->pages[page].AddItem( c );
	menu->pages[page].AddItem( label );
	menu->rows[page]++;
}

static void AddRowSlider( CMenuCsdroidSettings *menu, int page, CMenuSlider &sl, CMenuAction &value, const char *name, const char *cvar, float lo, float hi, float step )
{
	int y = 8 + menu->rows[page] * 44;
	CMenuAction &label = g_rowLabels[g_rowLabelCount++];
	sl.SetNameAndStatus( "", cvar );
	sl.Setup( lo, hi, step );
	sl.LinkCvar( cvar );
	sl.bUpdateImmediately = true;
	sl.SetRect( 250, y + 8, 280, 28 );
	label.szName = name;
	label.SetRect( 12, y + 4, 230, 36 );
	label.iFlags |= QMF_INACTIVE;
	value.szName = "";
	value.szStatusText = cvar;
	value.SetRect( 540, y + 4, 90, 36 );
	value.iFlags |= QMF_INACTIVE;
	menu->pages[page].AddItem( label );
	menu->pages[page].AddItem( sl );
	menu->pages[page].AddItem( value );
	menu->rows[page]++;
	menu->sliderCount++;
}

void CMenuCsdroidSettings::Show()
{
	EngFuncs::CvarRegister( "ui_csdroid_live", "0", 0 );
	if( EngFuncs::ClientInGame() )
	{
		EngFuncs::CvarSetValue( "ui_renderworld", 1 );
		EngFuncs::CvarSetValue( "ui_csdroid_live", 1 );
	}
	CMenuFramework::Show();
}

void CMenuCsdroidSettings::Hide()
{
	EngFuncs::CvarSetValue( "ui_csdroid_live", 0 );
	CMenuFramework::Hide();
}

void CMenuCsdroidSettings::Draw()
{
	if( EngFuncs::ClientInGame() )
		EngFuncs::FillRGBA( 0, 0, ScreenWidth, ScreenHeight, 0, 0, 0, 120 );
	else
	{
		EngFuncs::FillRGBA( 760, 90, 220, 160, 0, 0, 0, 180 );
		int cx = 870, cy = 170;
		int size = (int)EngFuncs::GetCvarFloat( "cl_xh_size" );
		int gap = (int)EngFuncs::GetCvarFloat( "cl_xh_gap" );
		if( size < 2 ) size = 8;
		EngFuncs::FillRGBA( cx - gap - size, cy - 1, size, 2, 0, 255, 0, 255 );
		EngFuncs::FillRGBA( cx + gap, cy - 1, size, 2, 0, 255, 0, 255 );
		EngFuncs::FillRGBA( cx - 1, cy - gap - size, 2, size, 0, 255, 0, 255 );
		EngFuncs::FillRGBA( cx - 1, cy + gap, 2, size, 0, 255, 0, 255 );
	}

	for( int i = 0; i < sliderCount; i++ )
	{
		static char texts[64][16];
		snprintf( texts[i], sizeof( texts[i] ), "%.2f", EngFuncs::GetCvarFloat( values[i].szStatusText ) );
		values[i].szName = texts[i];
	}

	CMenuFramework::Draw();
}

void CMenuCsdroidSettings::_Init()
{
	static const char *tabNames[] = {
		"Display", "Crosshair", "HUD", "Minimap", "Effects", "Weather", "Weapons", "Audio", "Loading"
	};
	g_settings = this;
	tab = 0;
	sliderCount = 0;
	g_rowLabelCount = 0;
	memset( rows, 0, sizeof( rows ) );

	done.szName = "Done";
	done.SetRect( 840, 690, 140, 40 );
	done.onReleased = VoidCb( &CMenuCsdroidSettings::SaveAndClose );
	AddItem( done );

	buildTag.szName = "Csdroid build phone-fix-4";
	buildTag.SetRect( 300, 690, 420, 36 );
	buildTag.iFlags |= QMF_INACTIVE;
	AddItem( buildTag );

	for( int i = 0; i < 9; i++ )
	{
		tabs[i].szName = tabNames[i];
		tabs[i].SetRect( 300 + i * 76, 36, 72, 32 );
		tabs[i].onReleased = CEventCallback( TabPressed, (void *)(intptr_t)i );
		AddItem( tabs[i] );
		pages[i].SetRect( 300, 78, 700, 600 );
		AddItem( pages[i] );
	}

	AddRowCheck( this, 0, c[0], "Mobile scale", "cl_mobile_scale" );
	AddRowSlider( this, 0, s[0], values[0], "Vertical FOV", "cl_vfov", 60, 100, 1 );
	AddRowSlider( this, 0, s[1], values[1], "Horizontal FOV, 0 auto", "cl_fov", 0, 120, 1 );
	AddRowSlider( this, 0, s[2], values[2], "Weapon FOV", "viewmodel_fov", 50, 100, 1 );
	AddRowSlider( this, 0, s[3], values[3], "Weapon shift Z", "cl_viewmodel_shift_z", -8, 8, 0.5 );
	AddRowCheck( this, 0, c[1], "Keep loadout on respawn", "cl_keep_loadout" );
	AddRowSlider( this, 0, s[4], values[4], "Recoil strength", "cl_recoil_scale", 0.2, 1.5, 0.05 );
	AddRowSlider( this, 0, s[5], values[5], "Recoil recovery", "cl_recoil_recover", 0.5, 3.0, 0.05 );

	AddRowCheck( this, 1, c[16], "Custom crosshair", "cl_xh" );
	AddRowSlider( this, 1, s[24], values[6], "Style", "cl_xh_style", 0, 5, 1 );
	AddRowSlider( this, 1, s[25], values[7], "Size", "cl_xh_size", 1, 30, 1 );
	AddRowSlider( this, 1, s[26], values[8], "Thickness", "cl_xh_thick", 1, 8, 1 );
	AddRowSlider( this, 1, s[27], values[9], "Gap", "cl_xh_gap", 0, 20, 1 );
	AddRowCheck( this, 1, c[17], "Dynamic gap", "cl_xh_dyn" );
	AddRowSlider( this, 1, s[28], values[10], "Red", "cl_xh_r", 0, 255, 5 );
	AddRowSlider( this, 1, s[29], values[11], "Green", "cl_xh_g", 0, 255, 5 );
	AddRowSlider( this, 1, s[30], values[12], "Blue", "cl_xh_b", 0, 255, 5 );
	AddRowCheck( this, 1, c[18], "Outline", "cl_xh_outline" );
	AddRowCheck( this, 1, c[19], "Center dot", "cl_xh_dot" );

	AddRowSlider( this, 2, s[18], values[13], "Kill feed time", "hud_killfeed_time", 1, 15, 1 );
	AddRowSlider( this, 2, s[19], values[14], "Kill feed lines", "hud_killfeed_lines", 1, 8, 1 );
	AddRowSlider( this, 2, s[20], values[15], "Kill feed size", "hud_killfeed_size", 0.6, 2, 0.1 );
	AddRowCheck( this, 2, c[11], "Headshot icon", "hud_killfeed_headshot" );
	AddRowCheck( this, 2, c[12], "Wallbang icon", "hud_killfeed_wallbang" );
	AddRowCheck( this, 2, c[7], "Modern HUD", "hud_modern" );

	AddRowCheck( this, 3, c[20], "Minimap", "cl_minimap" );
	AddRowSlider( this, 3, s[36], values[16], "Minimap size", "cl_minimap_size", 64, 280, 4 );
	AddRowSlider( this, 3, s[37], values[17], "Position 0-7", "cl_minimap_pos", 0, 7, 1 );
	AddRowSlider( this, 3, s[38], values[18], "Zoom", "cl_minimap_zoom", 0.2, 4, 0.1 );
	AddRowCheck( this, 3, c[21], "Rotate with view", "cl_minimap_rotate" );
	AddRowCheck( this, 3, c[22], "Show enemies", "cl_minimap_enemies" );
	AddRowSlider( this, 3, s[39], values[19], "Opacity", "cl_minimap_alpha", 20, 255, 5 );
	AddRowSlider( this, 3, s[40], values[20], "Map picture 0-2", "cl_minimap_mode", 0, 2, 1 );

	AddRowCheck( this, 4, c[2], "Bullet tracers", "cl_tracer" );
	AddRowCheck( this, 4, c[5], "Post FX", "r_postfx" );
	AddRowSlider( this, 4, s[11], values[21], "Bloom", "r_bloom", 0, 1, 0.05 );
	AddRowSlider( this, 4, s[12], values[22], "Motion blur", "r_motionblur", 0, 0.6, 0.05 );
	AddRowSlider( this, 4, s[14], values[23], "Exposure", "r_exposure", -1, 1, 0.05 );
	AddRowSlider( this, 4, s[15], values[24], "Saturation", "r_saturation", 0, 2, 0.05 );
	AddRowCheck( this, 4, c[6], "Tonemap", "r_tonemap" );
	AddRowCheck( this, 4, c[38], "Model PBR", "r_pbr" );
	AddRowCheck( this, 4, c[39], "PBR viewmodel", "r_pbr_viewmodel" );
	AddRowCheck( this, 4, c[40], "PBR players", "r_pbr_players" );
	AddRowSlider( this, 4, s[47], values[25], "Player PBR distance", "r_pbr_players_dist", 0, 2048, 64 );

	AddRowCheck( this, 5, c[3], "Weather", "cl_weather_fx" );
	AddRowSlider( this, 5, s[8], values[26], "Weather type 0-3", "cl_weather_type", 0, 3, 1 );
	AddRowSlider( this, 5, s[9], values[27], "Density", "cl_weather_density", 0, 96, 4 );
	AddRowSlider( this, 5, s[10], values[28], "Speed", "cl_weather_speed", 0.2, 3, 0.1 );
	AddRowCheck( this, 5, c[4], "Weather cycle", "cl_weather_cycle" );

	AddRowSlider( this, 6, s[16], values[29], "Custom weapons", "mp_custom_weapons_max", 0, 32, 1 );
	AddRowSlider( this, 6, s[17], values[30], "Custom players", "mp_custom_players_max", 0, 16, 1 );
	AddRowCheck( this, 6, c[10], "Weapon scripts", "mp_weapon_scripts" );
	AddRowCheck( this, 6, c[13], "Inspect", "cl_inspect" );
	AddRowCheck( this, 6, c[14], "Aim down sight", "cl_ads" );
	AddRowCheck( this, 6, c[15], "ADS hold", "cl_ads_hold" );
	AddRowSlider( this, 6, s[31], values[31], "ADS FOV", "cl_ads_fov", 40, 90, 1 );

	AddRowCheck( this, 7, c[23], "Impact particles", "cl_impact" );
	AddRowCheck( this, 7, c[24], "Impact sounds", "cl_impact_sound" );
	soundDir.szName = "Impact sound folder";
	soundDir.SetRect( 12, 8 + rows[7] * 44, 520, 36 );
	soundDir.LinkCvar( "cl_impact_sound_dir" );
	pages[7].AddItem( soundDir );
	rows[7]++;

	AddRowCheck( this, 8, c[32], "Loading screen", "cl_loadingscreen" );
	AddRowCheck( this, 8, c[33], "Loading stage", "cl_loading_stage" );
	AddRowCheck( this, 8, c[35], "Loading ETA", "cl_loading_eta" );
	AddRowCheck( this, 8, c[37], "Faster map load", "cl_fastload" );
	AddRowSlider( this, 8, s[46], values[32], "Load background 0-2", "cl_loading_bg", 0, 2, 1 );

	ShowTab( 0 );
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

patch('3rdparty/mainui_cpp/controls/BackgroundBitmap.cpp', r'void CMenuBackgroundBitmap::Draw\(\)\n\{\n',
      '\tif( EngFuncs::GetCvarFloat( "ui_csdroid_live" ) )\n\t\treturn;\n\n')
patch('3rdparty/mainui_cpp/menus/Main.cpp', r'#include "MovieBanner.h"\n',
      'void UI_CsdroidSettings_Menu( void );\n')
patch('3rdparty/mainui_cpp/menus/Main.cpp', r'\tAddItem\( configuration \);\n',
      '\tAddItem( configuration );\n\n\tstatic CMenuPicButton csdroidSettings;\n\tcsdroidSettings.SetNameAndStatus( "Csdroid settings", "FOV, crosshair, minimap and effects." );\n\tcsdroidSettings.SetPicture( PC_CUSTOMIZE );\n\tcsdroidSettings.iFlags |= QMF_NOTIFY;\n\tcsdroidSettings.onReleased = UI_CsdroidSettings_Menu;\n\tAddItem( csdroidSettings );\n')

