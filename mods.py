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

# Menu "HUD settings"
UI = ROOT / '3rdparty/mainui_cpp/menus'
rows = [('hud_scale', 'Size', 0.6, 1.6, 0.05), ('hud_alpha', 'Background', 0, 255, 5),
        ('hud_hue', 'Colour', 0, 360, 5), ('hud_offx', 'Side margin', 0, 20, 1),
        ('hud_offy', 'Bottom/top margin', 0, 20, 1),
        ('hud_speed', 'RGB speed', 0, 360, 10)]
checks = [('hud_modern', 'Modern HUD'), ('hud_rainbow', 'RGB'), ('hud_stats', 'Stats panel')]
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
	CMenuCheckBox c[3];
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
