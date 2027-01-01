// Kill-feed markers. Later features append to this file in their own commits.
#include "hud.h"
#include "cl_util.h"
#include "csdroid_features.h"
#include "com_model.h"
#include "cl_entity.h"
#include "studio.h"
#include "r_studioint.h"
#include "custom_weapons.h"
#include "draw_util.h"
#include <math.h>
#include "triangleapi.h"
#include "render_api.h"

extern render_api_t gRenderAPI;

static int g_mapTex;
static char g_mapTexName[64];

static void LoadMapTexture( void )
{
	const char *level = gEngfuncs.pfnGetLevelName();
	if( !level || !level[0] )
		return;
	const char *slash = strrchr( level, '/' );
	char map[32];
	strncpy( map, slash ? slash + 1 : level, sizeof( map ) - 1 );
	map[sizeof( map ) - 1] = 0;
	char *dot = strrchr( map, '.' );
	if( dot ) *dot = 0;
	if( !strcmp( g_mapTexName, map ) )
		return;
	strncpy( g_mapTexName, map, sizeof( g_mapTexName ) - 1 );
	g_mapTex = 0;
	char path[80];
	snprintf( path, sizeof( path ), "overviews/%s.bmp", map );
	g_mapTex = gRenderAPI.GL_LoadTexture( path, NULL, 0, 0 );
	if( !g_mapTex )
	{
		snprintf( path, sizeof( path ), "overviews/%s.tga", map );
		g_mapTex = gRenderAPI.GL_LoadTexture( path, NULL, 0, 0 );
	}
}

static void DrawMinimap( void )
{
	if( CVAR_GET_FLOAT( "cl_minimap" ) == 0.0f || g_iUser1 )
		return;
	LoadMapTexture();
	int size = (int)CVAR_GET_FLOAT( "cl_minimap_size" );
	if( size < 64 ) size = 64;
	if( size > 280 ) size = 280;
	int preset = (int)CVAR_GET_FLOAT( "cl_minimap_pos" );
	int x = 8 + (int)CVAR_GET_FLOAT( "cl_minimap_x" );
	int y = 8 + (int)CVAR_GET_FLOAT( "cl_minimap_y" );
	if( preset == 1 ) x = ( ScreenWidth - size ) / 2;
	else if( preset == 2 ) x = ScreenWidth - size - 8;
	else if( preset == 3 ) y = ( ScreenHeight - size ) / 2;
	else if( preset == 4 ) { x = ScreenWidth - size - 8; y = ( ScreenHeight - size ) / 2; }
	else if( preset == 5 ) y = ScreenHeight - size - 8;
	else if( preset == 6 ) { x = ( ScreenWidth - size ) / 2; y = ScreenHeight - size - 8; }
	else if( preset == 7 ) { x = ScreenWidth - size - 8; y = ScreenHeight - size - 8; }

	int alpha = (int)CVAR_GET_FLOAT( "cl_minimap_alpha" );
	FillRGBA( x, y, size, size, 0, 0, 0, alpha );
	if( g_mapTex && CVAR_GET_FLOAT( "cl_minimap_mode" ) != 0.0f )
	{
		gRenderAPI.GL_Bind( 0, g_mapTex );
	}

	cl_entity_t *local = gEngfuncs.GetLocalPlayer();
	if( !local )
		return;
	float zoom = CVAR_GET_FLOAT( "cl_minimap_zoom" );
	if( zoom < 0.2f ) zoom = 0.2f;
	int rotate = CVAR_GET_FLOAT( "cl_minimap_rotate" ) != 0.0f;
	float yaw = local->angles[1] * 3.14159265f / 180.0f;
	int enemiesAlways = CVAR_GET_FLOAT( "cl_minimap_enemies" ) != 0.0f;
	int icon = (int)CVAR_GET_FLOAT( "cl_minimap_icon_size" );
	if( icon < 2 ) icon = 2;

	for( int i = 1; i <= 32; i++ )
	{
		cl_entity_t *ent = gEngfuncs.GetEntityByIndex( i );
		if( !ent || !ent->player || ent->curstate.effects & EF_NODRAW )
			continue;
		int teammate = g_PlayerExtraInfo[i].teamnumber == g_PlayerExtraInfo[local->index].teamnumber;
		if( i != local->index && !teammate && !enemiesAlways && g_PlayerExtraInfo[i].radarflashes <= 0 )
			continue;
		float dx = ent->origin[0] - local->origin[0];
		float dy = ent->origin[1] - local->origin[1];
		if( rotate )
		{
			float rx = dx * cosf( yaw ) + dy * sinf( yaw );
			float ry = -dx * sinf( yaw ) + dy * cosf( yaw );
			dx = rx;
			dy = ry;
		}
		int px = x + size / 2 + (int)( dx * zoom * 0.04f );
		int py = y + size / 2 - (int)( dy * zoom * 0.04f );
		if( px < x || py < y || px > x + size || py > y + size )
			continue;
		int r = 80, g = 180, b = 255;
		if( i == local->index ) { r = 255; g = 255; b = 255; }
		else if( !teammate ) { r = 255; g = 60; b = 60; }
		FillRGBA( px, py, icon, icon, r, g, b, 230 );
	}
}

#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include <stdio.h>
#include <sys/stat.h>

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

static void CmdAdsDown( void );
static void CmdAdsUp( void );
static void EnsureIronDir( void );
static int g_ads;
static float g_adsBlend;
static void DrawCrosshairShape( void );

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

	CVAR_CREATE( "cl_ads", "1", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_ads_hold", "0", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_ads_fov", "55", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_ads_speed", "8", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_ads_sens", "0.7", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_ads_spread", "0.65", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_ads_generic", "0", FCVAR_ARCHIVE );
	gEngfuncs.pfnAddCommand( "+ads", CmdAdsDown );
	gEngfuncs.pfnAddCommand( "-ads", CmdAdsUp );
	gEngfuncs.pfnAddCommand( "ads", CmdAdsDown );
	EnsureIronDir();

	CVAR_CREATE( "cl_xh", "0", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_xh_style", "1", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_xh_size", "6", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_xh_thick", "2", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_xh_gap", "4", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_xh_dyn", "3", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_xh_r", "0", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_xh_g", "255", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_xh_b", "0", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_xh_a", "220", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_xh_outline", "1", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_xh_outline_thick", "1", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_xh_dot", "0", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_xh_dot_size", "2", FCVAR_ARCHIVE );

	CVAR_CREATE( "cl_minimap", "0", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_minimap_size", "140", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_minimap_shape", "0", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_minimap_pos", "0", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_minimap_x", "0", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_minimap_y", "0", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_minimap_zoom", "1", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_minimap_rotate", "1", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_minimap_alpha", "140", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_minimap_mode", "1", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_minimap_enemies", "0", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_minimap_icon_size", "4", FCVAR_ARCHIVE );
}

void CsdroidFeatures_Draw( void )
{
	if( Csdroid_CustomCrosshair() && !g_iUser1 )
		DrawCrosshairShape();
	DrawMinimap();
}

void CsdroidFeatures_Frame( float flTime )
{
	(void)flTime;
	float speed = CVAR_GET_FLOAT( "cl_ads_speed" );
	if( speed < 1.0f ) speed = 1.0f;
	float step = speed * 0.05f;
	static float lastSpread = -1.0f;
	float spreadNow = CVAR_GET_FLOAT( "cl_ads_spread" );
	if( CVAR_GET_FLOAT( "host_serverstate" ) != 0.0f && spreadNow != lastSpread )
	{
		char cmd[64];
		snprintf( cmd, sizeof( cmd ), "mp_ads_spread %.2f\n", spreadNow );
		gEngfuncs.pfnClientCmd( cmd );
		lastSpread = spreadNow;
	}
	if( g_ads )
		g_adsBlend = g_adsBlend + step > 1.0f ? 1.0f : g_adsBlend + step;
	else
		g_adsBlend = g_adsBlend - step < 0.0f ? 0.0f : g_adsBlend - step;
}

static model_t *g_adsModel;

static int AdsAvailable( void )
{
	if( CustomWeapons_AdsModel() )
		return 1;
	if( FindSequence( "ads", "iron" ) >= 0 )
		return 1;
	const char *key = CustomWeapons_Key();
	if( key && key[0] )
	{
		char path[96];
		snprintf( path, sizeof( path ), "models/ironsight/%s.mdl", key );
		int index = 0;
		if( gEngfuncs.CL_LoadModel( path, &index ) )
			return 1;
	}
	return CVAR_GET_FLOAT( "cl_ads_generic" ) != 0.0f;
}

static void SetAds( int on )
{
	if( on && !AdsAvailable() )
		on = 0;
	g_ads = on;
	gEngfuncs.pfnClientCmd( on ? "csdroid_ads 1\n" : "csdroid_ads 0\n" );
}

static void CmdAdsDown( void )
{
	if( CVAR_GET_FLOAT( "cl_ads" ) == 0.0f )
		return;
	if( CVAR_GET_FLOAT( "cl_ads_hold" ) != 0.0f )
		SetAds( 1 );
	else
		SetAds( !g_ads );
}

static void CmdAdsUp( void )
{
	if( CVAR_GET_FLOAT( "cl_ads_hold" ) != 0.0f )
		SetAds( 0 );
}

static void EnsureIronDir( void )
{
	const char *dir = gEngfuncs.pfnGetGameDirectory();
	char path[260];
	snprintf( path, sizeof( path ), "%s/models/ironsight", dir && dir[0] ? dir : "cstrike" );
	mkdir( path, 0755 );
}

float Csdroid_AdsFov( float fov )
{
	if( g_adsBlend <= 0.01f )
		return fov;
	float ads = CustomWeapons_AdsFov();
	if( ads < 20.0f )
		ads = CVAR_GET_FLOAT( "cl_ads_fov" );
	if( ads < 20.0f ) ads = 20.0f;
	if( ads > 90.0f ) ads = 90.0f;
	return fov + ( ads - fov ) * g_adsBlend;
}

float Csdroid_AdsSensitivity( float sensitivity )
{
	if( g_adsBlend <= 0.01f )
		return sensitivity;
	float scale = CVAR_GET_FLOAT( "cl_ads_sens" );
	if( scale < 0.1f ) scale = 0.1f;
	if( scale > 2.0f ) scale = 2.0f;
	return sensitivity * ( 1.0f + ( scale - 1.0f ) * g_adsBlend );
}

float Csdroid_AdsSpread( float spread )
{
	if( g_adsBlend <= 0.01f )
		return spread;
	float scale = CVAR_GET_FLOAT( "cl_ads_spread" );
	if( scale < 0.05f ) scale = 0.05f;
	if( scale > 1.5f ) scale = 1.5f;
	return spread * ( 1.0f + ( scale - 1.0f ) * g_adsBlend );
}

struct model_s *Csdroid_AdsViewModel( struct model_s *current )
{
	if( g_adsBlend < 0.5f )
		return current;
	const char *path = CustomWeapons_AdsModel();
	char fallback[96];
	if( !path || !path[0] )
	{
		const char *key = CustomWeapons_Key();
		if( !key || !key[0] )
			return current;
		snprintf( fallback, sizeof( fallback ), "models/ironsight/%s.mdl", key );
		path = fallback;
	}
	int index = 0;
	model_t *model = gEngfuncs.CL_LoadModel( path, &index );
	return model ? model : current;
}

int Csdroid_CustomCrosshair( void )
{
	return CVAR_GET_FLOAT( "cl_xh" ) != 0.0f;
}

static void DrawBar( int x, int y, int w, int h, int r, int g, int b, int a )
{
	if( w > 0 && h > 0 )
		FillRGBA( x, y, w, h, r, g, b, a );
}

static void DrawCrosshairShape( void )
{
	int style = (int)CVAR_GET_FLOAT( "cl_xh_style" );
	int len = (int)CVAR_GET_FLOAT( "cl_xh_size" );
	int thick = (int)CVAR_GET_FLOAT( "cl_xh_thick" );
	int gap = (int)CVAR_GET_FLOAT( "cl_xh_gap" );
	int r = (int)CVAR_GET_FLOAT( "cl_xh_r" );
	int g = (int)CVAR_GET_FLOAT( "cl_xh_g" );
	int b = (int)CVAR_GET_FLOAT( "cl_xh_b" );
	int a = (int)CVAR_GET_FLOAT( "cl_xh_a" );
	if( len < 1 ) len = 1;
	if( thick < 1 ) thick = 1;
	if( style == 2 )
		gap += (int)( gHUD.m_flTime * 0 ) + (int)CVAR_GET_FLOAT( "cl_xh_dyn" );
	int cx = ScreenWidth / 2;
	int cy = ScreenHeight / 2;
	int outline = CVAR_GET_FLOAT( "cl_xh_outline" ) != 0.0f;
	int ot = (int)CVAR_GET_FLOAT( "cl_xh_outline_thick" );
	if( ot < 1 ) ot = 1;

	if( style == 4 )
	{
		int rad = len;
		for( int i = 0; i < 24; i++ )
		{
			float a0 = i * 6.2831853f / 24.0f;
			int x = cx + (int)( cosf( a0 ) * rad );
			int y = cy + (int)( sinf( a0 ) * rad );
			DrawBar( x, y, thick, thick, r, g, b, a );
		}
	}
	else if( style != 3 )
	{
		if( outline )
		{
			DrawBar( cx - gap - len - ot, cy - thick / 2 - ot, len + ot * 2, thick + ot * 2, 0, 0, 0, a );
			DrawBar( cx + gap - ot, cy - thick / 2 - ot, len + ot * 2, thick + ot * 2, 0, 0, 0, a );
			if( style != 5 )
				DrawBar( cx - thick / 2 - ot, cy - gap - len - ot, thick + ot * 2, len + ot * 2, 0, 0, 0, a );
			DrawBar( cx - thick / 2 - ot, cy + gap - ot, thick + ot * 2, len + ot * 2, 0, 0, 0, a );
		}
		DrawBar( cx - gap - len, cy - thick / 2, len, thick, r, g, b, a );
		DrawBar( cx + gap, cy - thick / 2, len, thick, r, g, b, a );
		if( style != 5 )
			DrawBar( cx - thick / 2, cy - gap - len, thick, len, r, g, b, a );
		DrawBar( cx - thick / 2, cy + gap, thick, len, r, g, b, a );
	}

	if( style == 3 || CVAR_GET_FLOAT( "cl_xh_dot" ) != 0.0f )
	{
		int ds = (int)CVAR_GET_FLOAT( "cl_xh_dot_size" );
		if( ds < 1 ) ds = 1;
		DrawBar( cx - ds / 2, cy - ds / 2, ds, ds, r, g, b, a );
	}
}
