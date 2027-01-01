// Kill-feed markers. Later features append to this file in their own commits.
#include "hud.h"
#include "cl_util.h"
#include "csdroid_features.h"

static float g_wallbangUntil;

void Csdroid_NotePenetration( void )
{
	g_wallbangUntil = gHUD.m_flTime + 0.35f;
}

int Csdroid_ConsumeWallbang( void )
{
	if( gHUD.m_flTime <= g_wallbangUntil )
	{
		g_wallbangUntil = 0;
		return 1;
	}
	return 0;
}

void CsdroidFeatures_Init( void )
{
	CVAR_CREATE( "hud_killfeed_time", "6", FCVAR_ARCHIVE );
	CVAR_CREATE( "hud_killfeed_lines", "4", FCVAR_ARCHIVE );
	CVAR_CREATE( "hud_killfeed_size", "1", FCVAR_ARCHIVE );
	CVAR_CREATE( "hud_killfeed_x", "0", FCVAR_ARCHIVE );
	CVAR_CREATE( "hud_killfeed_y", "0", FCVAR_ARCHIVE );
	CVAR_CREATE( "hud_killfeed_headshot", "1", FCVAR_ARCHIVE );
	CVAR_CREATE( "hud_killfeed_wallbang", "1", FCVAR_ARCHIVE );
	CVAR_CREATE( "hud_killfeed_hs_r", "255", FCVAR_ARCHIVE );
	CVAR_CREATE( "hud_killfeed_hs_g", "80", FCVAR_ARCHIVE );
	CVAR_CREATE( "hud_killfeed_hs_b", "0", FCVAR_ARCHIVE );
	CVAR_CREATE( "hud_killfeed_wb_r", "80", FCVAR_ARCHIVE );
	CVAR_CREATE( "hud_killfeed_wb_g", "180", FCVAR_ARCHIVE );
	CVAR_CREATE( "hud_killfeed_wb_b", "255", FCVAR_ARCHIVE );
}

void CsdroidFeatures_Draw( void )
{
}

void CsdroidFeatures_Frame( float flTime )
{
	(void)flTime;
}

float Csdroid_AdsFov( float fov ) { return fov; }
float Csdroid_AdsSensitivity( float sensitivity ) { return sensitivity; }
struct model_s *Csdroid_AdsViewModel( struct model_s *current ) { return current; }
