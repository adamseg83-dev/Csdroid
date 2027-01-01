// Client copy of weapon scripts so prediction uses the same cycle, clip, and spread.
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "hud.h"
#include "cl_util.h"
#include "custom_weapons.h"
#include "com_model.h"
#include "com_weapons.h"

namespace
{
const int MAX_SCRIPTS = 96;

struct ClientScript
{
	int used;
	int custom;
	int weaponId;
	int clip;
	int fireMode;
	int tracer;
	int color[3];
	float damage;
	float rangeModifier;
	float cycleTime;
	float stockCycle;
	float reloadTime;
	float spreadStand;
	float stockSpread;
	float viewFov;
	float offset[3];
	float adsFov;
	float adsOffset[3];
	char inspectSeq[32];
	char adsModel[64];
	char key[32];
	char base[24];
	char modelV[64];
};

struct Stock
{
	const char *key;
	int id;
	int clip;
	float damage;
	float rangeModifier;
	float cycle;
	float spread;
};

const Stock kStock[] =
{
	{ "p228", 1, 13, 32, 0.8f, 0.15f, 0 },
	{ "scout", 3, 10, 75, 0.98f, 1.25f, 0 },
	{ "xm1014", 5, 7, 20, 0, 0.25f, 0 },
	{ "mac10", 7, 30, 29, 0.82f, 0.07f, 0 },
	{ "aug", 8, 30, 32, 0.96f, 0.0825f, 0 },
	{ "elite", 10, 30, 36, 0.75f, 0.2f, 0 },
	{ "fiveseven", 11, 20, 20, 0.885f, 0.15f, 0.02f },
	{ "ump45", 12, 25, 30, 0.82f, 0.1f, 0 },
	{ "sg550", 13, 30, 70, 0.98f, 0.25f, 0 },
	{ "galil", 14, 35, 30, 0.98f, 0.0875f, 0.0375f },
	{ "famas", 15, 25, 30, 0.96f, 0.0825f, 0.02f },
	{ "usp", 16, 12, 34, 0.79f, 0.15f, 0 },
	{ "glock", 17, 20, 25, 0.75f, 0.2f, 0 },
	{ "awp", 18, 10, 115, 0.99f, 1.45f, 0 },
	{ "mp5", 19, 30, 26, 0.84f, 0.08f, 0 },
	{ "m249", 20, 100, 32, 0.97f, 0.08f, 0 },
	{ "m3", 21, 8, 20, 0, 0.875f, 0 },
	{ "m4a1", 22, 30, 32, 0.97f, 0.0875f, 0.02f },
	{ "tmp", 23, 30, 20, 0.85f, 0.07f, 0 },
	{ "g3sg1", 24, 20, 80, 0.98f, 0.25f, 0 },
	{ "deagle", 26, 7, 54, 0.81f, 0.225f, 0 },
	{ "sg552", 27, 30, 33, 0.955f, 0.0825f, 0 },
	{ "ak47", 28, 30, 36, 0.98f, 0.0955f, 0.0275f },
	{ "p90", 30, 50, 21, 0.885f, 0.066f, 0 },
};

ClientScript g_scripts[MAX_SCRIPTS];
int g_count = 0;
int g_semi = 0;

const Stock *FindStock( const char *key )
{
	for( size_t i = 0; i < sizeof( kStock ) / sizeof( kStock[0] ); i++ )
	{
		if( !strcasecmp( kStock[i].key, key ) )
			return &kStock[i];
	}
	if( !strcasecmp( key, "glock18" ) ) return FindStock( "glock" );
	if( !strcasecmp( key, "mp5navy" ) ) return FindStock( "mp5" );
	return NULL;
}

const Stock *FindId( int id )
{
	for( size_t i = 0; i < sizeof( kStock ) / sizeof( kStock[0] ); i++ )
	{
		if( kStock[i].id == id )
			return &kStock[i];
	}
	return NULL;
}

void GameFile( char *out, int size, const char *relative )
{
	const char *dir = gEngfuncs.pfnGetGameDirectory();
	snprintf( out, size, "%s/%s", dir && dir[0] ? dir : "cstrike", relative );
}

void LoadFile( ClientScript &script, const char *relative )
{
	char path[260];
	GameFile( path, sizeof( path ), relative );
	FILE *fp = fopen( path, "r" );
	if( !fp )
		return;
	char line[256];
	while( fgets( line, sizeof( line ), fp ) )
	{
		char key[64] = {0};
		char value[160] = {0};
		if( line[0] == '/' || line[0] == '#' || line[0] == '\n' )
			continue;
		if( sscanf( line, "%63s %159[^\n]", key, value ) < 2 )
			continue;
		if( !strcasecmp( key, "base" ) ) strncpy( script.base, value, sizeof( script.base ) - 1 );
		else if( !strcasecmp( key, "model_v" ) ) strncpy( script.modelV, value, sizeof( script.modelV ) - 1 );
		else if( !strcasecmp( key, "clip" ) ) script.clip = atoi( value );
		else if( !strcasecmp( key, "damage" ) ) script.damage = (float)atof( value );
		else if( !strcasecmp( key, "range_modifier" ) ) script.rangeModifier = (float)atof( value );
		else if( !strcasecmp( key, "cycle_time" ) ) script.cycleTime = (float)atof( value );
		else if( !strcasecmp( key, "reload_time" ) ) script.reloadTime = (float)atof( value );
		else if( !strcasecmp( key, "spread_stand" ) ) script.spreadStand = (float)atof( value );
		else if( !strcasecmp( key, "viewmodel_fov" ) ) script.viewFov = (float)atof( value );
		else if( !strcasecmp( key, "tracer" ) ) script.tracer = atoi( value ) ? 1 : 0;
		else if( !strcasecmp( key, "fire_mode" ) )
			script.fireMode = !strcasecmp( value, "semi" ) ? 1 : !strcasecmp( value, "burst" ) ? 2 : 0;
		else if( !strcasecmp( key, "tracer_color" ) )
			sscanf( value, "%d %d %d", &script.color[0], &script.color[1], &script.color[2] );
		else if( !strcasecmp( key, "viewmodel_offset" ) )
			sscanf( value, "%f %f %f", &script.offset[0], &script.offset[1], &script.offset[2] );
		else if( !strcasecmp( key, "inspect_seq" ) ) strncpy( script.inspectSeq, value, sizeof( script.inspectSeq ) - 1 );
		else if( !strcasecmp( key, "ads_model" ) ) strncpy( script.adsModel, value, sizeof( script.adsModel ) - 1 );
		else if( !strcasecmp( key, "ads_fov" ) ) script.adsFov = (float)atof( value );
		else if( !strcasecmp( key, "ads_offset" ) )
			sscanf( value, "%f %f %f", &script.adsOffset[0], &script.adsOffset[1], &script.adsOffset[2] );
	}
	fclose( fp );
}

void AddStock( const Stock &stock )
{
	if( g_count >= MAX_SCRIPTS )
		return;
	ClientScript &script = g_scripts[g_count++];
	memset( &script, 0, sizeof( script ) );
	script.used = 1;
	script.weaponId = stock.id;
	script.clip = stock.clip;
	script.damage = stock.damage;
	script.rangeModifier = stock.rangeModifier;
	script.cycleTime = stock.cycle;
	script.stockCycle = stock.cycle;
	script.spreadStand = stock.spread;
	script.stockSpread = stock.spread;
	script.tracer = 1;
	script.color[0] = 255;
	script.color[1] = 200;
	script.color[2] = 80;
	strncpy( script.key, stock.key, sizeof( script.key ) - 1 );
	strncpy( script.base, stock.key, sizeof( script.base ) - 1 );
	char relative[80];
	snprintf( relative, sizeof( relative ), "scripts/weapons/%s.txt", stock.key );
	LoadFile( script, relative );
}

void ScanCustom()
{
	char root[260];
	GameFile( root, sizeof( root ), "models/weapons" );
	DIR *dir = opendir( root );
	if( !dir )
		return;
	char folders[64][48];
	int count = 0;
	while( dirent *ent = readdir( dir ) )
	{
		if( ent->d_name[0] == '.' || count >= 64 )
			continue;
		char child[300];
		snprintf( child, sizeof( child ), "%s/%s", root, ent->d_name );
		struct stat st;
		if( stat( child, &st ) || !S_ISDIR( st.st_mode ) )
			continue;
		strncpy( folders[count++], ent->d_name, 47 );
	}
	closedir( dir );
	for( int i = 0; i < count; i++ )
	{
		for( int j = i + 1; j < count; j++ )
		{
			if( strcasecmp( folders[j], folders[i] ) < 0 )
			{
				char tmp[48];
				strcpy( tmp, folders[i] );
				strcpy( folders[i], folders[j] );
				strcpy( folders[j], tmp );
			}
		}
	}
	for( int i = 0; i < count && g_count < MAX_SCRIPTS; i++ )
	{
		char relative[96];
		snprintf( relative, sizeof( relative ), "scripts/weapons/%s.txt", folders[i] );
		ClientScript script;
		memset( &script, 0, sizeof( script ) );
		script.custom = 1;
		script.tracer = 1;
		strncpy( script.key, folders[i], sizeof( script.key ) - 1 );
		LoadFile( script, relative );
		const Stock *stock = FindStock( script.base );
		if( !stock )
			continue;
		script.weaponId = stock->id;
		script.stockCycle = stock->cycle;
		script.stockSpread = stock->spread;
		if( script.cycleTime <= 0 ) script.cycleTime = stock->cycle;
		if( script.damage <= 0 ) script.damage = stock->damage;
		g_scripts[g_count++] = script;
	}
}

ClientScript *Active()
{
	const int id = HUD_GetWeapon();
	cl_entity_t *view = gEngfuncs.GetViewModel();
	if( view && view->model )
	{
		for( int i = 0; i < g_count; i++ )
		{
			if( g_scripts[i].custom && g_scripts[i].modelV[0] && strstr( view->model->name, g_scripts[i].modelV ) )
				return &g_scripts[i];
		}
	}
	for( int i = 0; i < g_count; i++ )
	{
		if( !g_scripts[i].custom && g_scripts[i].weaponId == id )
			return &g_scripts[i];
	}
	return NULL;
}
}

void CustomWeapons_Reload( void )
{
	g_count = 0;
	memset( g_scripts, 0, sizeof( g_scripts ) );
	for( size_t i = 0; i < sizeof( kStock ) / sizeof( kStock[0] ); i++ )
		AddStock( kStock[i] );
	ScanCustom();
}

void CustomWeapons_Init( void )
{
	CustomWeapons_Reload();
	gEngfuncs.pfnAddCommand( "csdroid_reload_scripts_client", CustomWeapons_Reload );
}

const char *CustomWeapons_ViewModel( int weaponId, const char *fallback )
{
	cl_entity_t *view = gEngfuncs.GetViewModel();
	(void)view;
	ClientScript *script = Active();
	if( script && script->custom && script->modelV[0] && script->weaponId == weaponId )
		return script->modelV;
	if( script && !script->custom && script->modelV[0] )
		return script->modelV;
	return fallback;
}

void CustomWeapons_AdjustBullet( float *spread, float *rangeModifier, int *damage )
{
	ClientScript *script = Active();
	const Stock *stock = script ? FindId( script->weaponId ) : NULL;
	if( !script || !stock )
		return;
	if( damage && script->damage > 0 && script->damage != stock->damage )
		*damage = (int)script->damage;
	if( rangeModifier && script->rangeModifier > 0 && script->rangeModifier != stock->rangeModifier )
		*rangeModifier = script->rangeModifier;
	if( spread && script->spreadStand != script->stockSpread )
		*spread = script->spreadStand;
}

void CustomWeapons_AfterAttack( int weaponId, float *nextPrimary, float previousNext, int previousClip, int clip )
{
	ClientScript *script = Active();
	if( !script || script->weaponId != weaponId || !nextPrimary )
		return;
	if( clip < previousClip && script->stockCycle > 0.0f && script->cycleTime > 0.0f
		&& script->cycleTime != script->stockCycle && *nextPrimary > previousNext )
	{
		const float delay = *nextPrimary - previousNext;
		*nextPrimary = previousNext + delay * ( script->cycleTime / script->stockCycle );
	}
	if( clip < previousClip && script->fireMode != 0 )
		g_semi = 1;
}

int CustomWeapons_BlockPrimary( int weaponId, int attackDown )
{
	if( !attackDown )
	{
		g_semi = 0;
		return 0;
	}
	ClientScript *script = Active();
	if( !script || script->weaponId != weaponId || script->fireMode == 0 )
		return 0;
	return g_semi;
}

int CustomWeapons_Clip( int weaponId, int stockClip )
{
	for( int i = 0; i < g_count; i++ )
	{
		if( !g_scripts[i].custom && g_scripts[i].weaponId == weaponId && g_scripts[i].clip > 0 && g_scripts[i].clip < stockClip )
			return g_scripts[i].clip;
	}
	ClientScript *script = Active();
	if( script && script->weaponId == weaponId && script->clip > 0 && script->clip < stockClip )
		return script->clip;
	return stockClip;
}

void CustomWeapons_ReloadTime( int weaponId, float *delay )
{
	ClientScript *script = Active();
	if( script && script->weaponId == weaponId && script->reloadTime > 0 && delay )
		*delay = script->reloadTime;
}

int CustomWeapons_TracerEnabled( void )
{
	ClientScript *script = Active();
	return !script || script->tracer;
}

void CustomWeapons_TracerColor( int *r, int *g, int *b )
{
	ClientScript *script = Active();
	if( !script )
		return;
	*r = script->color[0];
	*g = script->color[1];
	*b = script->color[2];
}

float CustomWeapons_ViewFov( float fallback )
{
	ClientScript *script = Active();
	if( script && script->viewFov >= 50.0f )
		return script->viewFov;
	return fallback;
}

void CustomWeapons_ViewOffset( float *x, float *y, float *z )
{
	ClientScript *script = Active();
	if( !script )
		return;
	if( x ) *x += script->offset[0];
	if( y ) *y += script->offset[1];
	if( z ) *z += script->offset[2];
}

const char *CustomWeapons_InspectSeq( void )
{
	ClientScript *script = Active();
	return script && script->inspectSeq[0] ? script->inspectSeq : NULL;
}

const char *CustomWeapons_AdsModel( void )
{
	ClientScript *script = Active();
	return script && script->adsModel[0] ? script->adsModel : NULL;
}

float CustomWeapons_AdsFov( void )
{
	ClientScript *script = Active();
	return script ? script->adsFov : 0.0f;
}

void CustomWeapons_AdsOffset( float *x, float *y, float *z )
{
	ClientScript *script = Active();
	if( !script )
		return;
	if( x ) *x += script->adsOffset[0];
	if( y ) *y += script->adsOffset[1];
	if( z ) *z += script->adsOffset[2];
}

const char *CustomWeapons_Key( void )
{
	ClientScript *script = Active();
	return script ? script->key : "";
}
