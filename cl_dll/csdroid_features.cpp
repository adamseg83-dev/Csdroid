// Kill-feed markers. Later features append to this file in their own commits.
#include "hud.h"
#include "cl_util.h"
#include "csdroid_features.h"
#include "com_model.h"
#include "cl_entity.h"
#include "studio.h"
#include "r_studioint.h"
#include "custom_weapons.h"

#include <string.h>
#include <strings.h>
#include <stdlib.h>

extern engine_studio_api_t IEngineStudio;

static int FindSequence( const char *a, const char *b )
{
	cl_entity_t *view = gEngfuncs.GetViewModel();
	if( !view || !view->model )
		return -1;
	studiohdr_t *hdr = (studiohdr_t *)IEngineStudio.Mod_Extradata( view->model );
	if( !hdr )
		return -1;
	mstudioseqdesc_t *seq = (mstudioseqdesc_t *)( (byte *)hdr + hdr->seqindex );
	for( int i = 0; i < hdr->numseq; i++ )
	{
		if( strcasestr( seq[i].label, a ) || ( b && strcasestr( seq[i].label, b ) ) )
			return i;
	}
	return -1;
}

static void CmdInspect( void )
{
	if( CVAR_GET_FLOAT( "cl_inspect" ) == 0.0f )
		return;

	// A weapon script can force the sequence by number or by exact label.
	const char *forced = CustomWeapons_InspectSeq();
	int seq = -1;
	if( forced && forced[0] )
	{
		char *end = NULL;
		long number = strtol( forced, &end, 10 );
		if( end && *end == '\0' )
			seq = (int)number;
		else
			seq = FindSequence( forced, NULL );
	}
	else
	{
		seq = FindSequence( "inspect", "lookat" );
	}
	if( seq >= 0 )
		gEngfuncs.pfnWeaponAnim( seq, 0 );
}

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
	CVAR_CREATE( "cl_inspect", "1", FCVAR_ARCHIVE );
	gEngfuncs.pfnAddCommand( "inspect", CmdInspect );
	gEngfuncs.pfnAddCommand( "+inspect", CmdInspect );
	gEngfuncs.pfnAddCommand( "-inspect", CmdInspect );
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
