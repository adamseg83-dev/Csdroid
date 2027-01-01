// Csdroid client features: FOV, mobile scale, TDM/DM helpers, respawn loadout,
// weather, and gamesettings.cfg. Heavy effects stay off unless the player turns them on.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hud.h"
#include "cl_util.h"
#include "triangleapi.h"
#include "r_efx.h"
#include "event_api.h"
#include "com_model.h"
#include "cl_entity.h"
#include "csdroid.h"
#include "custom_weapons.h"
#include "csdroid_features.h"
#include "environment.h"
#include "eventscripts.h"
#include "strl.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static cvar_t *cv_fov, *cv_vfov, *cv_mobile, *cv_vmfov;
static cvar_t *cv_vm_x, *cv_vm_y, *cv_vm_z;
static cvar_t *cv_keep, *cv_mode;
static cvar_t *cv_weather, *cv_weather_type, *cv_weather_density, *cv_weather_speed;
static cvar_t *cv_weather_wind, *cv_weather_color, *cv_weather_cycle;
static cvar_t *cv_tracer, *cv_tracer_width, *cv_tracer_life, *cv_tracer_alpha, *cv_tracer_color;

static int g_savedWeapons;
static int g_lastWeapons;
static bool g_dead;
static float g_buyAt;
static float g_nextSave;
static int g_weatherApplied = -1;
static float g_cycleAt;

struct Drop { float x, y, z, vx, vy, vz, life; };
static Drop g_drops[96];
static int g_dropCount;

static const struct { int id; const char *buy; } g_items[] = {
	{ 3, "scout" }, { 5, "xm1014" }, { 7, "mac10" }, { 8, "aug" }, { 12, "ump45" }, { 13, "sg550" },
	{ 14, "galil" }, { 15, "famas" }, { 18, "awp" }, { 19, "mp5" }, { 20, "m249" }, { 21, "m3" },
	{ 22, "m4a1" }, { 23, "tmp" }, { 24, "g3sg1" }, { 27, "sg552" }, { 28, "ak47" }, { 30, "p90" },
	{ 1, "p228" }, { 10, "elites" }, { 11, "fn57" }, { 16, "usp" }, { 17, "glock" }, { 26, "deagle" },
	{ 4, "hegren" }, { 9, "sgren" }, { 25, "flash" },
};

static int WeaponMask( void )
{
	int mask = 0;
	for( size_t i = 0; i < sizeof( g_items ) / sizeof( g_items[0] ); i++ )
		mask |= 1 << g_items[i].id;
	return gHUD.m_iWeaponBits & mask;
}

static bool CvarExists( const char *name )
{
	return gEngfuncs.pfnGetCvarPointer( (char *)name ) != NULL;
}

static void SetIfPresent( const char *name, const char *value )
{
	if( CvarExists( name ) )
	{
		char cmd[128];
		snprintf( cmd, sizeof( cmd ), "%s %s\n", name, value );
		gEngfuncs.pfnServerCmd( cmd );
	}
}

static void ApplyMode( int mode )
{
	// Only touch ReGameDLL mode cvars when they exist. Other mods keep their own rules.
	if( !CvarExists( "mp_round_infinite" ) && !CvarExists( "mp_forcerespawn" ) )
	{
		gEngfuncs.Con_Printf( "Csdroid: this server has no TDM/DM cvars, leaving the mod rules alone.\n" );
		return;
	}

	if( mode <= 0 )
	{
		SetIfPresent( "mp_round_infinite", "0" );
		SetIfPresent( "mp_freeforall", "0" );
		SetIfPresent( "mp_forcerespawn", "0" );
		SetIfPresent( "mp_randomspawn", "0" );
		SetIfPresent( "mp_buy_anywhere", "0" );
	}
	else
	{
		SetIfPresent( "mp_round_infinite", "1" );
		SetIfPresent( "mp_freeforall", mode == 2 ? "1" : "0" );
		SetIfPresent( "mp_forcerespawn", "2" );
		SetIfPresent( "mp_randomspawn", "1" );
		SetIfPresent( "mp_buy_anywhere", "1" );
		SetIfPresent( "mp_freezetime", "0" );
		SetIfPresent( "mp_buytime", "-1" );
		SetIfPresent( "mp_startmoney", "16000" );
	}
}

static void CmdClassic( void ) { gEngfuncs.Cvar_SetValue( "csdroid_mode", 0 ); ApplyMode( 0 ); }
static void CmdTdm( void ) { gEngfuncs.Cvar_SetValue( "csdroid_mode", 1 ); ApplyMode( 1 ); }
static void CmdDm( void ) { gEngfuncs.Cvar_SetValue( "csdroid_mode", 2 ); ApplyMode( 2 ); }

static void CmdSaveSettings( void )
{
	// The menu writes gamesettings.cfg. This command asks the engine to persist archive cvars too.
	gEngfuncs.pfnClientCmd( "host_writeconfig\n" );
}

static void CmdOpenSettings( void )
{
	gEngfuncs.pfnClientCmd( "menu_csdroid\n" );
}

static void CmdStatus( void )
{
	gEngfuncs.Con_Printf( "client build phone-fix-4\n" );
	gEngfuncs.Con_Printf( "cl_xh %.0f cl_minimap %.0f cl_tracer %.0f cl_weather_fx %.0f\n",
		CVAR_GET_FLOAT( "cl_xh" ), CVAR_GET_FLOAT( "cl_minimap" ),
		CVAR_GET_FLOAT( "cl_tracer" ), CVAR_GET_FLOAT( "cl_weather_fx" ) );
	gEngfuncs.Con_Printf( "cl_fov %.0f cl_vfov %.0f viewmodel_fov %.0f mp_recoil_scale %.2f\n",
		CVAR_GET_FLOAT( "cl_fov" ), CVAR_GET_FLOAT( "cl_vfov" ),
		CVAR_GET_FLOAT( "viewmodel_fov" ), CVAR_GET_FLOAT( "mp_recoil_scale" ) );
	gEngfuncs.Con_Printf( "r_postfx %.0f r_bloom %.2f hud_killfeed_time %.0f\n",
		CVAR_GET_FLOAT( "r_postfx" ), CVAR_GET_FLOAT( "r_bloom" ),
		CVAR_GET_FLOAT( "hud_killfeed_time" ) );
}

float CL_RecoilRecover( void )
{
	float recover = CVAR_GET_FLOAT( "cl_recoil_recover" );
	if( recover < 0.5f ) recover = 0.5f;
	if( recover > 3.0f ) recover = 3.0f;
	return recover;
}

void Csdroid_Init( void )
{
	cv_mobile = CVAR_CREATE( "cl_mobile_scale", "1", FCVAR_ARCHIVE );
	cv_vfov = CVAR_CREATE( "cl_vfov", "80", FCVAR_ARCHIVE );
	cv_fov = CVAR_CREATE( "cl_fov", "0", FCVAR_ARCHIVE );
	cv_vmfov = CVAR_CREATE( "viewmodel_fov", "68", FCVAR_ARCHIVE );
	cv_vm_x = CVAR_CREATE( "cl_viewmodel_shift_x", "0", FCVAR_ARCHIVE );
	cv_vm_y = CVAR_CREATE( "cl_viewmodel_shift_y", "0", FCVAR_ARCHIVE );
	cv_vm_z = CVAR_CREATE( "cl_viewmodel_shift_z", "-1", FCVAR_ARCHIVE );
	cv_keep = CVAR_CREATE( "cl_keep_loadout", "1", FCVAR_ARCHIVE );
	cv_mode = CVAR_CREATE( "csdroid_mode", "0", FCVAR_ARCHIVE );
	cv_weather = CVAR_CREATE( "cl_weather_fx", "0", FCVAR_ARCHIVE );
	cv_weather_type = CVAR_CREATE( "cl_weather_type", "0", FCVAR_ARCHIVE );
	cv_weather_density = CVAR_CREATE( "cl_weather_density", "40", FCVAR_ARCHIVE );
	cv_weather_speed = CVAR_CREATE( "cl_weather_speed", "1", FCVAR_ARCHIVE );
	cv_weather_wind = CVAR_CREATE( "cl_weather_wind", "0.2", FCVAR_ARCHIVE );
	cv_weather_color = CVAR_CREATE( "cl_weather_color", "200 210 220", FCVAR_ARCHIVE );
	cv_weather_cycle = CVAR_CREATE( "cl_weather_cycle", "0", FCVAR_ARCHIVE );
	cv_tracer = CVAR_CREATE( "cl_tracer", "0", FCVAR_ARCHIVE );
	cv_tracer_width = CVAR_CREATE( "cl_tracer_width", "0.8", FCVAR_ARCHIVE );
	cv_tracer_life = CVAR_CREATE( "cl_tracer_life", "0.06", FCVAR_ARCHIVE );
	cv_tracer_alpha = CVAR_CREATE( "cl_tracer_alpha", "0.7", FCVAR_ARCHIVE );
	cv_tracer_color = CVAR_CREATE( "cl_tracer_color", "255 200 80", FCVAR_ARCHIVE );

	CVAR_CREATE( "cl_recoil_scale", "0.55", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_recoil_recover", "1.45", FCVAR_ARCHIVE );
	CVAR_CREATE( "r_postfx", "0", FCVAR_ARCHIVE );
	CVAR_CREATE( "r_bloom", "0", FCVAR_ARCHIVE );
	CVAR_CREATE( "r_motionblur", "0", FCVAR_ARCHIVE );
	CVAR_CREATE( "r_tonemap", "0", FCVAR_ARCHIVE );
	CVAR_CREATE( "r_exposure", "0", FCVAR_ARCHIVE );
	CVAR_CREATE( "r_contrast", "0", FCVAR_ARCHIVE );
	CVAR_CREATE( "r_saturation", "1", FCVAR_ARCHIVE );
	CVAR_CREATE( "r_fisheye", "0", FCVAR_ARCHIVE );

	gEngfuncs.pfnAddCommand( "csdroid_classic", CmdClassic );
	gEngfuncs.pfnAddCommand( "csdroid_tdm", CmdTdm );
	gEngfuncs.pfnAddCommand( "csdroid_dm", CmdDm );
	gEngfuncs.pfnAddCommand( "csdroid_savesettings", CmdSaveSettings );
	gEngfuncs.pfnAddCommand( "csdroid_settings", CmdOpenSettings );
	gEngfuncs.pfnAddCommand( "csdroid_status", CmdStatus );
	CVAR_CREATE( "csdroid_debug", "0", 0 );

	g_savedWeapons = g_lastWeapons = 0;
	g_dead = false;
	g_buyAt = g_nextSave = g_cycleAt = 0.0f;
	g_dropCount = 0;
	g_weatherApplied = -1;

	gEngfuncs.pfnClientCmd( "exec gamesettings.cfg\n" );
	gEngfuncs.pfnClientCmd( "touch_addbutton csdroid_settings touch/gfx/settings csdroid_settings 0.90 0.02 0.99 0.12 255 255 255 180 0\n" );
	CustomWeapons_Init();
	CsdroidFeatures_Init();
}

float Csdroid_Fov( int currentFov )
{
	if( currentFov != 90 )
		return (float)currentFov;

	// Explicit horizontal FOV wins. 0 means use the phone profile.
	if( cv_fov && cv_fov->value >= 70.0f && cv_fov->value <= 120.0f )
		return cv_fov->value;

	if( !cv_mobile || cv_mobile->value == 0.0f )
		return 90.0f;

	float aspect = ScreenHeight > 0 ? (float)ScreenWidth / (float)ScreenHeight : 4.0f / 3.0f;
	float vfov = cv_vfov ? cv_vfov->value : 80.0f;
	if( vfov < 60.0f ) vfov = 60.0f;
	if( vfov > 100.0f ) vfov = 100.0f;

	// GoldSrc FOV is horizontal. Convert the chosen vertical FOV for this screen
	// so a wide phone shows more of the map without crushing the vertical view.
	float hfov = 2.0f * atanf( tanf( vfov * (float)M_PI / 360.0f ) * aspect ) * 180.0f / (float)M_PI;
	if( hfov < 75.0f ) hfov = 75.0f;
	if( hfov > 150.0f ) hfov = 150.0f;
	return hfov;
}

void Csdroid_ViewModelScale( float *rotationMatrix, const float *renderOrigin, const float *forward )
{
	const float vmfov = CustomWeapons_ViewFov( cv_vmfov ? cv_vmfov->value : 68.0f );
	if( vmfov < 50.0f || vmfov > 120.0f )
		return;

	float world = Csdroid_Fov( 90 );
	const float k = tanf( world * (float)M_PI / 360.0f ) / tanf( vmfov * (float)M_PI / 360.0f );

	for( int c = 0; c < 4; c++ )
	{
		float v[3];
		for( int r = 0; r < 3; r++ )
			v[r] = rotationMatrix[r * 4 + c] - ( c == 3 ? renderOrigin[r] : 0.0f );

		const float fwd = v[0] * forward[0] + v[1] * forward[1] + v[2] * forward[2];
		for( int r = 0; r < 3; r++ )
			rotationMatrix[r * 4 + c] = k * v[r] + ( 1.0f - k ) * fwd * forward[r]
				+ ( c == 3 ? renderOrigin[r] : 0.0f );
	}

	float ox = cv_vm_x ? cv_vm_x->value : 0.0f;
	float oy = cv_vm_y ? cv_vm_y->value : 0.0f;
	float oz = cv_vm_z ? cv_vm_z->value : 0.0f;
	CustomWeapons_ViewOffset( &ox, &oy, &oz );
	rotationMatrix[3] += ox;
	rotationMatrix[7] += oy;
	rotationMatrix[11] += oz;
}

static void ReadColor( const char *text, int *r, int *g, int *b, int dr, int dg, int db )
{
	*r = dr; *g = dg; *b = db;
	if( text )
		sscanf( text, "%d %d %d", r, g, b );
}

void FX_Tracer( int idx, const float *src, const float *end, const float *right )
{
	if( !cv_tracer || cv_tracer->value == 0.0f || !CustomWeapons_TracerEnabled() )
		return;

	static int sprite = 0;
	if( !sprite )
		gEngfuncs.CL_LoadModel( "sprites/laserbeam.spr", &sprite );
	if( !sprite )
		return;

	Vector fallback( src[0], src[1], src[2] );
	Vector start = fallback;
	cl_entity_t *ent = NULL;

	if( EV_IsLocal( idx ) )
		ent = gEngfuncs.GetViewModel();
	else
		ent = gEngfuncs.GetEntityByIndex( idx );

	if( ent )
	{
		// attachment 0 is the muzzle on CS view and world weapon models
		Vector muzzle( ent->attachment[0] );
		Vector delta = muzzle - fallback;
		if( delta.Length() > 1.0f && delta.Length() < 96.0f )
			start = muzzle;
		else if( right )
			start = fallback + Vector( right[0], right[1], right[2] ) * 4.0f;
	}

	int r, g, b;
	ReadColor( cv_tracer_color ? cv_tracer_color->string : NULL, &r, &g, &b, 255, 200, 80 );
	CustomWeapons_TracerColor( &r, &g, &b );
	Vector finish( end[0], end[1], end[2] );
	gEngfuncs.pEfxAPI->R_BeamPoints( start, finish, sprite,
		cv_tracer_life ? cv_tracer_life->value : 0.06f,
		cv_tracer_width ? cv_tracer_width->value : 0.8f,
		0.0f, cv_tracer_alpha ? cv_tracer_alpha->value : 0.7f, 0.0f, 0, 0.0f,
		r / 255.0f, g / 255.0f, b / 255.0f );
}

static void RespawnThink( int health )
{
	const float now = gEngfuncs.GetClientTime();
	const int mask = WeaponMask();
	if( mask )
		g_lastWeapons = mask;

	if( health <= 0 )
	{
		if( !g_dead && g_lastWeapons )
			g_savedWeapons = g_lastWeapons;
		g_dead = true;
		g_buyAt = 0.0f;
		return;
	}

	if( g_dead )
	{
		g_dead = false;
		g_buyAt = now + 0.35f;
	}

	if( !cv_keep || cv_keep->value == 0.0f || !g_buyAt || now < g_buyAt )
		return;

	g_buyAt = 0.0f;

	// Only rebuy on a local server. Remote servers and other mods keep their own buy rules.
	if( CVAR_GET_FLOAT( "host_serverstate" ) == 0.0f )
		return;

	const bool tdm = CVAR_GET_FLOAT( "mp_round_infinite" ) > 0.0f
		|| CVAR_GET_FLOAT( "mp_forcerespawn" ) > 0.0f
		|| ( cv_mode && cv_mode->value > 0.0f );
	if( !tdm || !g_savedWeapons )
		return;

	for( size_t i = 0; i < sizeof( g_items ) / sizeof( g_items[0] ); i++ )
	{
		if( ( g_savedWeapons & ( 1 << g_items[i].id ) ) && !( gHUD.m_iWeaponBits & ( 1 << g_items[i].id ) ) )
		{
			char cmd[32];
			snprintf( cmd, sizeof( cmd ), "%s\n", g_items[i].buy );
			gEngfuncs.pfnClientCmd( cmd );
		}
	}
	gEngfuncs.pfnClientCmd( "vesthelm\nprimammo\nsecammo\n" );
}

static int WeatherTypeNow( void )
{
	int type = cv_weather_type ? (int)cv_weather_type->value : 0;
	if( cv_weather_cycle && cv_weather_cycle->value != 0.0f )
	{
		const float now = gEngfuncs.GetClientTime();
		if( now >= g_cycleAt )
		{
			type = 1 + ( (int)now / 45 ) % 3;
			g_cycleAt = now + 45.0f;
		}
		else
			type = g_weatherApplied > 0 ? g_weatherApplied : 1;
	}
	return type;
}

static void WeatherThink( void )
{
	if( !cv_weather || cv_weather->value == 0.0f )
	{
		g_dropCount = 0;
		return;
	}

	int type = WeatherTypeNow();
	if( type <= 0 )
		type = 1;

	int want = cv_weather_density ? (int)cv_weather_density->value : 40;
	if( want < 0 ) want = 0;
	if( want > 96 ) want = 96;
	if( type == 3 )
		want = want * 3 / 2;
	if( want > 96 ) want = 96;

	const float speed = ( cv_weather_speed ? cv_weather_speed->value : 1.0f ) * ( type == 2 ? 80.0f : 420.0f );
	const float wind = cv_weather_wind ? cv_weather_wind->value : 0.2f;
	const Vector origin = gHUD.m_vecOrigin;

	while( g_dropCount < want )
	{
		Drop &d = g_drops[g_dropCount++];
		d.x = origin.x + gEngfuncs.pfnRandomFloat( -400.0f, 400.0f );
		d.y = origin.y + gEngfuncs.pfnRandomFloat( -400.0f, 400.0f );
		d.z = origin.z + gEngfuncs.pfnRandomFloat( 80.0f, 280.0f );
		d.vx = wind * 40.0f;
		d.vy = wind * 15.0f;
		d.vz = -speed;
		d.life = 1.0f;
	}
	g_dropCount = want;

	const float dt = 0.02f;
	int r, g, b;
	ReadColor( cv_weather_color ? cv_weather_color->string : NULL, &r, &g, &b, 200, 210, 220 );

	gEngfuncs.pTriAPI->RenderMode( kRenderTransAdd );
	gEngfuncs.pTriAPI->CullFace( TRI_NONE );
	gEngfuncs.pTriAPI->Color4f( r / 255.0f, g / 255.0f, b / 255.0f, type == 2 ? 0.7f : 0.45f );
	gEngfuncs.pTriAPI->Begin( TRI_LINES );
	for( int i = 0; i < g_dropCount; i++ )
	{
		Drop &d = g_drops[i];
		d.x += d.vx * dt;
		d.y += d.vy * dt;
		d.z += d.vz * dt;
		if( d.z < origin.z - 40.0f )
		{
			d.x = origin.x + gEngfuncs.pfnRandomFloat( -400.0f, 400.0f );
			d.y = origin.y + gEngfuncs.pfnRandomFloat( -400.0f, 400.0f );
			d.z = origin.z + gEngfuncs.pfnRandomFloat( 120.0f, 280.0f );
		}
		const float len = type == 2 ? 2.0f : 10.0f;
		gEngfuncs.pTriAPI->Vertex3f( d.x, d.y, d.z );
		gEngfuncs.pTriAPI->Vertex3f( d.x - d.vx * 0.01f, d.y, d.z + len );
	}
	gEngfuncs.pTriAPI->End();

	if( type == 3 )
	{
		gEngfuncs.Cvar_SetValue( "cl_fog_density", 0.0008f * ( cv_weather_density ? cv_weather_density->value / 40.0f : 1.0f ) );
	}
}

void Csdroid_Frame( float flTime )
{
	(void)flTime;

	// game.cfg resets ReGameDLL mode cvars on every map. Reapply the chosen local mode.
	static char lastMap[64];
	const char *map = gEngfuncs.pfnGetLevelName();
	if( map && strcmp( lastMap, map ) )
	{
		strlcpy( lastMap, map, sizeof( lastMap ) );
		gEngfuncs.pfnClientCmd( "touch_addbutton csdroid_settings touch/gfx/settings csdroid_settings 0.90 0.02 0.99 0.12 255 255 255 180 0\n" );
		CustomWeapons_Reload();
		if( cv_mode && cv_mode->value > 0.0f && CVAR_GET_FLOAT( "host_serverstate" ) != 0.0f )
			ApplyMode( (int)cv_mode->value );
	}

	{
		static float lastRecoil = -1.0f;
		float recoil = CVAR_GET_FLOAT( "cl_recoil_scale" );
		if( recoil != lastRecoil )
		{
			char cmd[64];
			lastRecoil = recoil;
			snprintf( cmd, sizeof( cmd ), "mp_recoil_scale %.2f\n", recoil );
			gEngfuncs.pfnClientCmd( cmd );
		}
	}

	if( CVAR_GET_FLOAT( "r_postfx" ) != 0.0f && CVAR_GET_FLOAT( "r_bloom" ) == 0.0f
		&& CVAR_GET_FLOAT( "r_motionblur" ) == 0.0f && CVAR_GET_FLOAT( "r_fisheye" ) == 0.0f )
		gEngfuncs.Cvar_SetValue( "r_bloom", 0.35f );

	if( !g_iUser1 )
		RespawnThink( gHUD.m_Health.m_iHealth );
	WeatherThink();
	CsdroidFeatures_Frame( flTime );
}
