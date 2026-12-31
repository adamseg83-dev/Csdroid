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
