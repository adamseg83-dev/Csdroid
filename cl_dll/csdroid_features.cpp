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
#include "../pm_shared/pm_materials.h"
#include "com_weapons.h"
#include <dirent.h>
#include <sys/stat.h>
#include <strings.h>

extern render_api_t gRenderAPI;

static int g_mapTex;
static char g_mapTexName[64];
static float g_ovOrigin[2];
static float g_ovZoom = 1.0f;
static int g_ovRotated;

static void LoadOverviewInfo( const char *map )
{
	g_ovOrigin[0] = g_ovOrigin[1] = 0.0f;
	g_ovZoom = 1.0f;
	g_ovRotated = 0;
	char path[80];
	snprintf( path, sizeof( path ), "overviews/%s.txt", map );
	int length = 0;
	char *text = (char *)gEngfuncs.COM_LoadFile( path, 5, &length );
	(void)length;
	if( !text )
		return;
	char *cursor = text;
	while( *cursor )
	{
		while( *cursor == ' ' || *cursor == '\t' || *cursor == '\r' || *cursor == '\n' )
			cursor++;
		char key[32];
		int n = 0;
		while( *cursor && *cursor != ' ' && *cursor != '\t' && *cursor != '\r' && *cursor != '\n' && n < 31 )
			key[n++] = *cursor++;
		key[n] = 0;
		if( !strcasecmp( key, "ORIGIN" ) )
		{
			g_ovOrigin[0] = strtof( cursor, &cursor );
			g_ovOrigin[1] = strtof( cursor, &cursor );
		}
		else if( !strcasecmp( key, "ZOOM" ) )
			g_ovZoom = strtof( cursor, &cursor );
		else if( !strcasecmp( key, "ROTATED" ) )
			g_ovRotated = (int)strtof( cursor, &cursor );
		while( *cursor && *cursor != '\n' )
			cursor++;
	}
	gEngfuncs.COM_FreeFile( text );
	if( g_ovZoom < 0.1f )
		g_ovZoom = 0.1f;
}

static void WorldToOverview( float wx, float wy, float *u, float *v )
{
	const float aspect = 4.0f / 3.0f;
	float left = g_ovOrigin[0] - 4096.0f / g_ovZoom;
	float top = g_ovOrigin[1] + 4096.0f / ( g_ovZoom * aspect );
	float width = 2.0f * 4096.0f / g_ovZoom;
	float height = 2.0f * 4096.0f / ( g_ovZoom * aspect );
	if( g_ovRotated )
	{
		float t = wx;
		wx = wy;
		wy = t;
	}
	*u = ( wx - left ) / width;
	*v = ( top - wy ) / height;
}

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
	LoadOverviewInfo( map );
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

struct ImpactBit
{
	float x, y, z, vx, vy, vz, life;
	int r, g, b;
};
static ImpactBit g_bits[24];
static int g_bitCount;

static const char *MaterialName( int texture )
{
	switch( texture )
	{
	case CHAR_TEX_DIRT: return "dirt";
	case CHAR_TEX_METAL: case CHAR_TEX_VENT: case CHAR_TEX_GRATE: return "metal";
	case CHAR_TEX_WOOD: return "wood";
	case CHAR_TEX_CONCRETE: case CHAR_TEX_TILE: return "concrete";
	case CHAR_TEX_GLASS: case CHAR_TEX_COMPUTER: return "glass";
	case CHAR_TEX_SLOSH: return "water";
	case CHAR_TEX_FLESH: return "flesh";
	default: return "concrete";
	}
}

void Csdroid_Impact( int texture, const float *origin )
{
	if( !origin )
		return;
	const char *mat = MaterialName( texture );
	char toggle[40];
	snprintf( toggle, sizeof( toggle ), "cl_impact_%s", mat );
	int goreOff = texture == CHAR_TEX_FLESH && CVAR_GET_FLOAT( "violence_hblood" ) == 0.0f;
	if( !goreOff && CVAR_GET_FLOAT( "cl_impact" ) != 0.0f && CVAR_GET_FLOAT( toggle ) != 0.0f )
	{
		int count = (int)CVAR_GET_FLOAT( "cl_impact_count" );
		if( count < 1 ) count = 1;
		if( count > 6 ) count = 6;
		for( int i = 0; i < count && g_bitCount < 24; i++ )
		{
			ImpactBit &bit = g_bits[g_bitCount++];
			bit.x = origin[0];
			bit.y = origin[1];
			bit.z = origin[2];
			bit.vx = gEngfuncs.pfnRandomFloat( -40, 40 );
			bit.vy = gEngfuncs.pfnRandomFloat( -40, 40 );
			bit.vz = gEngfuncs.pfnRandomFloat( 20, 80 );
			bit.life = CVAR_GET_FLOAT( "cl_impact_life" );
			bit.r = texture == CHAR_TEX_FLESH ? 120 : 160;
			bit.g = texture == CHAR_TEX_FLESH ? 20 : 140;
			bit.b = texture == CHAR_TEX_METAL ? 80 : 90;
		}
	}

	if( CVAR_GET_FLOAT( "cl_impact_sound" ) == 0.0f )
		return;
	const char *base = CVAR_GET_STRING( "cl_impact_sound_dir" );
	char folderCvar[48];
	snprintf( folderCvar, sizeof( folderCvar ), "cl_impact_sound_dir_%s", mat );
	const char *specific = CVAR_GET_STRING( folderCvar );
	const char *folder = ( specific && specific[0] ) ? specific : base;
	if( !folder || !folder[0] )
		return;
	const char *game = gEngfuncs.pfnGetGameDirectory();
	char dir[260];
	snprintf( dir, sizeof( dir ), "%s/sound/%s/%s", game && game[0] ? game : "cstrike", folder, specific && specific[0] ? "" : mat );
	if( specific && specific[0] )
		snprintf( dir, sizeof( dir ), "%s/sound/%s", game && game[0] ? game : "cstrike", specific );
	DIR *d = opendir( dir );
	if( !d )
		return;
	char names[8][64];
	int n = 0;
	while( dirent *ent = readdir( d ) )
	{
		int len = (int)strlen( ent->d_name );
		if( len > 4 && !strcasecmp( ent->d_name + len - 4, ".wav" ) && n < 8 )
			strncpy( names[n++], ent->d_name, 63 );
	}
	closedir( d );
	if( !n )
		return;
	char sound[128];
	const char *pick = names[ rand() % n ];
	if( specific && specific[0] )
		snprintf( sound, sizeof( sound ), "%s/%s", specific, pick );
	else
		snprintf( sound, sizeof( sound ), "%s/%s/%s", folder, mat, pick );
	gEngfuncs.pfnPlaySoundByNameAtLocation( sound, 0.8f, (float *)origin );
}

static void DrawImpacts( void )
{
	if( g_bitCount <= 0 )
		return;
	float gravity = CVAR_GET_FLOAT( "cl_impact_gravity" );
	float size = CVAR_GET_FLOAT( "cl_impact_size" );
	if( size < 0.4f ) size = 0.4f;
	gEngfuncs.pTriAPI->RenderMode( kRenderTransAdd );
	gEngfuncs.pTriAPI->Begin( TRI_LINES );
	for( int i = 0; i < g_bitCount; )
	{
		ImpactBit &bit = g_bits[i];
		bit.life -= 0.02f;
		bit.vz -= gravity * 0.02f;
		bit.x += bit.vx * 0.02f;
		bit.y += bit.vy * 0.02f;
		bit.z += bit.vz * 0.02f;
		if( bit.life <= 0.0f )
		{
			g_bits[i] = g_bits[--g_bitCount];
			continue;
		}
		gEngfuncs.pTriAPI->Color4f( bit.r / 255.0f, bit.g / 255.0f, bit.b / 255.0f, 0.8f );
		gEngfuncs.pTriAPI->Vertex3f( bit.x, bit.y, bit.z );
		gEngfuncs.pTriAPI->Vertex3f( bit.x, bit.y, bit.z + size );
		i++;
	}
	gEngfuncs.pTriAPI->End();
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
	cl_entity_t *local = gEngfuncs.GetLocalPlayer();
	if( !local )
		return;
	float zoom = CVAR_GET_FLOAT( "cl_minimap_zoom" );
	if( zoom < 0.2f ) zoom = 0.2f;
	int rotate = CVAR_GET_FLOAT( "cl_minimap_rotate" ) != 0.0f;
	float yaw = local->angles[1] * 3.14159265f / 180.0f;
	float scale = zoom * 0.04f;

	if( g_mapTex && CVAR_GET_FLOAT( "cl_minimap_mode" ) != 0.0f )
	{
		gRenderAPI.GL_SelectTexture( 0 );
		gRenderAPI.GL_Bind( 0, g_mapTex );
		gEngfuncs.pTriAPI->RenderMode( kRenderTransTexture );
		gEngfuncs.pTriAPI->Color4ub( 255, 255, 255, alpha );
		gEngfuncs.pTriAPI->Begin( TRI_QUADS );
		const int corners[4][2] = { { 0, 0 }, { size, 0 }, { size, size }, { 0, size } };
		for( int c = 0; c < 4; c++ )
		{
			float sx = (float)corners[c][0] - size * 0.5f;
			float sy = size * 0.5f - (float)corners[c][1];
			float dx = sx / scale;
			float dy = sy / scale;
			if( rotate )
			{
				float rx = dx * cosf( yaw ) - dy * sinf( yaw );
				float ry = dx * sinf( yaw ) + dy * cosf( yaw );
				dx = rx;
				dy = ry;
			}
			float u, v;
			WorldToOverview( local->origin[0] + dx, local->origin[1] + dy, &u, &v );
			gEngfuncs.pTriAPI->TexCoord2f( u, v );
			gEngfuncs.pTriAPI->Vertex3f( x + corners[c][0], y + corners[c][1], 0 );
		}
		gEngfuncs.pTriAPI->End();
	}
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
#include <dirent.h>
#include "pm_materials.h"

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
static void EnsureImpactDirs( void );
static int g_ads;
static float g_adsBlend;
static void DrawCrosshairShape( void );
static void DrawImpacts( void );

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

	CVAR_CREATE( "cl_minimap", "1", FCVAR_ARCHIVE );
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

	CVAR_CREATE( "cl_impact", "0", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_impact_count", "3", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_impact_size", "2", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_impact_life", "0.35", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_impact_gravity", "400", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_impact_dirt", "1", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_impact_metal", "1", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_impact_wood", "1", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_impact_concrete", "1", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_impact_glass", "1", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_impact_water", "1", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_impact_flesh", "1", FCVAR_ARCHIVE );

	CVAR_CREATE( "cl_impact_sound", "0", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_impact_sound_dir", "csdroid/impact", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_impact_sound_dir_dirt", "", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_impact_sound_dir_metal", "", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_impact_sound_dir_wood", "", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_impact_sound_dir_concrete", "", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_impact_sound_dir_glass", "", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_impact_sound_dir_water", "", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_impact_sound_dir_flesh", "", FCVAR_ARCHIVE );
	EnsureImpactDirs();
}

static void CsdroidDebugLine( int y, const char *text )
{
	gEngfuncs.pfnDrawConsoleString( 12, y, (char *)text );
}

void CsdroidFeatures_Draw( void )
{
	if( Csdroid_CustomCrosshair() && !g_iUser1 )
		DrawCrosshairShape();
	DrawMinimap();
	DrawImpacts();

	if( CVAR_GET_FLOAT( "csdroid_debug" ) == 0.0f )
		return;

	char line[96];
	int y = 80;
	FillRGBA( 8, 72, 420, 150, 0, 0, 0, 160 );
	CsdroidDebugLine( y, "client build phone-fix-4" ); y += 16;
	snprintf( line, sizeof( line ), "xh %.0f minimap %.0f tracer %.0f weather %.0f",
		CVAR_GET_FLOAT( "cl_xh" ), CVAR_GET_FLOAT( "cl_minimap" ),
		CVAR_GET_FLOAT( "cl_tracer" ), CVAR_GET_FLOAT( "cl_weather_fx" ) );
	CsdroidDebugLine( y, line ); y += 16;
	snprintf( line, sizeof( line ), "fov %.0f vfov %.0f vmfov %.0f recoil %.2f",
		CVAR_GET_FLOAT( "cl_fov" ), CVAR_GET_FLOAT( "cl_vfov" ),
		CVAR_GET_FLOAT( "viewmodel_fov" ), CVAR_GET_FLOAT( "mp_recoil_scale" ) );
	CsdroidDebugLine( y, line ); y += 16;
	snprintf( line, sizeof( line ), "postfx %.0f bloom %.2f killfeed %.0f",
		CVAR_GET_FLOAT( "r_postfx" ), CVAR_GET_FLOAT( "r_bloom" ),
		CVAR_GET_FLOAT( "hud_killfeed_time" ) );
	CsdroidDebugLine( y, line ); y += 16;
	snprintf( line, sizeof( line ), "draw xh %d minimap %d",
		Csdroid_CustomCrosshair() && !g_iUser1,
		CVAR_GET_FLOAT( "cl_minimap" ) != 0.0f && !g_iUser1 );
	CsdroidDebugLine( y, line );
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

static void EnsureImpactDirs( void )
{
	const char *game = gEngfuncs.pfnGetGameDirectory();
	const char *mats[] = { "dirt", "metal", "wood", "concrete", "glass", "water", "flesh" };
	char path[260];
	snprintf( path, sizeof( path ), "%s/sound/csdroid", game && game[0] ? game : "cstrike" );
	mkdir( path, 0755 );
	snprintf( path, sizeof( path ), "%s/sound/csdroid/impact", game && game[0] ? game : "cstrike" );
	mkdir( path, 0755 );
	for( int i = 0; i < 7; i++ )
	{
		snprintf( path, sizeof( path ), "%s/sound/csdroid/impact/%s", game && game[0] ? game : "cstrike", mats[i] );
		mkdir( path, 0755 );
	}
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
	if( style != 3 && style != 4 && CVAR_GET_FLOAT( "cl_xh_dyn" ) != 0.0f )
	{
		static float lastX, lastY, lastTime;
		cl_entity_t *local = gEngfuncs.GetLocalPlayer();
		float now = gEngfuncs.GetClientTime();
		float speed = 0.0f;
		if( local && lastTime > 0.0f && now > lastTime )
		{
			float dx = local->origin[0] - lastX;
			float dy = local->origin[1] - lastY;
			speed = sqrtf( dx * dx + dy * dy ) / ( now - lastTime );
		}
		if( local )
		{
			lastX = local->origin[0];
			lastY = local->origin[1];
			lastTime = now;
		}
		gap += (int)( speed * 0.015f );
		if( !( g_iPlayerFlags & FL_ONGROUND ) )
			gap += 6;
		if( gHUD.m_iKeyBits & IN_ATTACK )
			gap += 4;
		if( gap > 40 )
			gap = 40;
	}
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
