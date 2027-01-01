// Loadout: custom team/buy menu and client-side model skins.
//
// Every .mdl under models/ is found automatically, nothing needs to be listed.
// A weapon shows the v_ models named after it (or kept in a folder with its
// name), players show models/player/<x>/<x>.mdl. The ALL button lists the rest,
// so a model with any file name can still be picked.
//
// Models are loaded only when previewed or actually drawn (lazy).
// Everything here is client side: other players do not see your skins.

#include "hud.h"
#include "cl_util.h"
#include "draw_util.h"
#include "com_model.h"
#include "cl_entity.h"
#include "studio.h"
#include "r_studioint.h"
#include "entity_types.h"
#include "strl.h"
#include "loadout.h"

#include <string.h>
#include <stdlib.h>
#include <math.h>

extern engine_studio_api_t IEngineStudio;
extern vec3_t v_origin;

namespace
{

const int MAX_MODELS = 2048;
const int MAX_DIRS = 512;
const int MAX_LOADS_PER_MAP = 512; // the engine keeps models until map change
const int PER_PAGE = 12;

// only the path is kept in memory until a model is actually needed
struct ModelFile
{
	char path[96];
};

// the part of the engine's VFileSystem009 interface that is needed for listing
// files, the placeholders keep the virtual table layout
class IFileList
{
public:
	virtual ~IFileList() {}
	virtual void u00() = 0; virtual void u01() = 0; virtual void u02() = 0; virtual void u03() = 0;
	virtual void u04() = 0; virtual void u05() = 0; virtual void u06() = 0; virtual void u07() = 0;
	virtual void u08() = 0; virtual void u09() = 0; virtual void u10() = 0; virtual void u11() = 0;
	virtual void u12() = 0; virtual void u13() = 0; virtual void u14() = 0; virtual void u15() = 0;
	virtual void u16() = 0; virtual void u17() = 0; virtual void u18() = 0; virtual void u19() = 0;
	virtual void u20() = 0; virtual void u21() = 0; virtual void u22() = 0; virtual void u23() = 0;
	virtual void u24() = 0; virtual void u25() = 0;
	virtual const char *FindFirst( const char *pattern, int *handle, const char *pathID ) = 0;
	virtual const char *FindNext( int handle ) = 0;
	virtual bool FindIsDirectory( int handle ) = 0;
	virtual void FindClose( int handle ) = 0;
};

struct Weapon
{
	const char *name;  // used in v_<name>.mdl and skins.txt
	const char *buy;   // buy command
	const char *label;
	int category;
	int team;          // 0 = both, TEAM_TERRORIST, TEAM_CT
};

const char *const g_categories[] = { "PISTOL", "SHOTGUN", "SMG", "RIFLE", "MG", "GEAR" };
const int NUM_CATEGORIES = 6;

const Weapon g_weapons[] =
{
	{ "glock18", "glock", "Glock-18", 0, 0 }, { "usp", "usp", "USP", 0, 0 },
	{ "p228", "p228", "P228", 0, 0 }, { "deagle", "deagle", "Desert Eagle", 0, 0 },
	{ "elite", "elites", "Dual Elites", 0, TEAM_TERRORIST }, { "fiveseven", "fn57", "Five-SeveN", 0, TEAM_CT },
	{ "m3", "m3", "M3", 1, 0 }, { "xm1014", "xm1014", "XM1014", 1, 0 },
	{ "mac10", "mac10", "MAC-10", 2, TEAM_TERRORIST }, { "tmp", "tmp", "TMP", 2, TEAM_CT },
	{ "mp5", "mp5", "MP5", 2, 0 }, { "ump45", "ump45", "UMP45", 2, 0 }, { "p90", "p90", "P90", 2, 0 },
	{ "galil", "galil", "Galil", 3, TEAM_TERRORIST }, { "famas", "famas", "FAMAS", 3, TEAM_CT },
	{ "ak47", "ak47", "AK-47", 3, TEAM_TERRORIST }, { "m4a1", "m4a1", "M4A1", 3, TEAM_CT },
	{ "sg552", "sg552", "SG-552", 3, TEAM_TERRORIST }, { "aug", "aug", "AUG", 3, TEAM_CT },
	{ "scout", "scout", "Scout", 3, 0 }, { "awp", "awp", "AWP", 3, 0 },
	{ "g3sg1", "g3sg1", "G3SG1", 3, TEAM_TERRORIST }, { "sg550", "sg550", "SG-550", 3, TEAM_CT },
	{ "m249", "m249", "M249", 4, 0 },
	{ "knife", NULL, "Knife Skin", 5, 0 },
	{ NULL, "vest", "Kevlar", 5, 0 }, { NULL, "vesthelm", "Kevlar+Helm", 5, 0 },
	{ "hegrenade", "hegren", "HE Grenade", 5, 0 }, { "flashbang", "flash", "Flashbang", 5, 0 },
	{ "smokegrenade", "sgren", "Smoke", 5, 0 }, { NULL, "defuser", "Defuse Kit", 5, TEAM_CT },
	{ NULL, "nvgs", "Nightvision", 5, 0 }, { "shield", "shield", "Shield", 5, TEAM_CT },
	{ NULL, "primammo", "Primary Ammo", 5, 0 }, { NULL, "secammo", "Pistol Ammo", 5, 0 },
};
const int NUM_WEAPONS = sizeof( g_weapons ) / sizeof( g_weapons[0] );

enum Screen { CLOSED, TEAM, AGENTS, BUY, SKINS };

ModelFile g_files[MAX_MODELS];
int g_numFiles;
bool g_scanned;
bool g_showAll;

Screen g_screen = CLOSED;
int g_category, g_page, g_weapon;
int g_side = TEAM_TERRORIST;
bool g_pickClass;

cvar_t *g_enabled, *g_tSkin, *g_ctSkin;
cvar_t *g_wpnSkin[NUM_WEAPONS];
char g_wpnCvarName[NUM_WEAPONS][32];

// models already requested on this map
char g_loaded[MAX_LOADS_PER_MAP][96];
bool g_exists[MAX_LOADS_PER_MAP];
int g_numLoaded;

cl_entity_t g_preview;
model_t *g_previewModel;
float g_previewStart;

struct Item { char text[40]; int file; bool selected; };
Item g_items[1 + MAX_MODELS];
int g_numItems;

model_t *LazyLoad( const char *path )
{
	int i;
	for( i = 0; i < g_numLoaded; i++ )
		if( !strcmp( g_loaded[i], path ))
			break;

	if( i == g_numLoaded )
	{
		if( g_numLoaded >= MAX_LOADS_PER_MAP )
			return NULL;

		// check the file once, remember missing ones so they are not retried every frame
		int len = 0;
		void *file = gEngfuncs.COM_LoadFile( path, 5, &len );
		g_exists[i] = file != NULL;
		if( file )
			gEngfuncs.COM_FreeFile( file );
		strlcpy( g_loaded[g_numLoaded++], path, sizeof( g_loaded[0] ));
	}

	if( !g_exists[i] )
		return NULL;

	// cheap for an already cached model
	return gEngfuncs.CL_LoadModel( path, NULL );
}

bool HasFile( const char *path )
{
	for( int i = 0; i < g_numFiles; i++ )
		if( !stricmp( g_files[i].path, path ))
			return true;
	return false;
}

// models/x/nameT.mdl and models/x/name01.mdl belong to models/x/name.mdl
bool IsCompanionFile( const char *path )
{
	int len = strlen( path ) - 4;
	int cut = 0;
	if( len > 1 && ( path[len - 1] == 't' || path[len - 1] == 'T' ))
		cut = 1;
	else if( len > 2 && path[len - 2] >= '0' && path[len - 2] <= '9' && path[len - 1] >= '0' && path[len - 1] <= '9' )
		cut = 2;

	if( !cut )
		return false;

	char base[96];
	snprintf( base, sizeof( base ), "%.*s.mdl", len - cut, path );
	return HasFile( base );
}

void ScanModels( void )
{
	g_numFiles = 0;
	if( !g_iMobileAPIVersion || !gMobileAPI.pfnGetNativeObject )
		return;

	IFileList *fs = (IFileList *)gMobileAPI.pfnGetNativeObject( "VFileSystem009" );
	if( !fs )
	{
		gEngfuncs.Con_Printf( "loadout: the engine can't list files, update Xash3D FWGS\n" );
		return;
	}

	static char dirs[MAX_DIRS][96];
	int numDirs = 1;
	strlcpy( dirs[0], "models", sizeof( dirs[0] ));

	// breadth first, the list of folders grows while it is walked
	for( int d = 0; d < numDirs; d++ )
	{
		char pattern[128];
		snprintf( pattern, sizeof( pattern ), "%s/*", dirs[d] );

		int handle = 0;
		const char *name = fs->FindFirst( pattern, &handle, NULL );
		if( !name )
			continue;

		for( ; name; name = fs->FindNext( handle ))
		{
			char path[128];
			if( strchr( name, '/' ))
				strlcpy( path, name, sizeof( path ));
			else snprintf( path, sizeof( path ), "%s/%s", dirs[d], name );

			size_t len = strlen( path );
			const char *leaf = strrchr( path, '/' ) + 1;

			if( len < sizeof( g_files[0].path ) && leaf[0] != '.' )
			{
				if( fs->FindIsDirectory( handle ))
				{
					bool known = false;
					for( int i = 0; i < numDirs && !known; i++ )
						known = !stricmp( dirs[i], path );
					if( !known && numDirs < MAX_DIRS )
						strlcpy( dirs[numDirs++], path, sizeof( dirs[0] ));
				}
				else if( len > 4 && len < 64 && !stricmp( path + len - 4, ".mdl" ) && g_numFiles < MAX_MODELS && !HasFile( path ))
				{
					strlcpy( g_files[g_numFiles++].path, path, sizeof( g_files[0].path ));
				}
			}
		}
		fs->FindClose( handle );
	}

	int count = 0;
	for( int i = 0; i < g_numFiles; i++ )
	{
		if( !IsCompanionFile( g_files[i].path ))
			g_files[count++] = g_files[i];
	}
	g_numFiles = count;
}

const char *LeafName( const char *path )
{
	const char *p = strrchr( path, '/' );
	return p ? p + 1 : path;
}

void Lower( char *out, const char *in, size_t size )
{
	size_t i;
	for( i = 0; in[i] && i + 1 < size; i++ )
		out[i] = in[i] >= 'A' && in[i] <= 'Z' ? in[i] + 32 : in[i];
	out[i] = 0;
}

// weapon is NULL for player models
bool Matches( const char *file, const char *weapon, bool all )
{
	char path[96];
	Lower( path, file, sizeof( path ));
	const char *leaf = LeafName( path );
	bool view = !strncmp( leaf, "v_", 2 );

	if( weapon )
	{
		if( all )
			return view;

		char folder[32], prefix[32];
		snprintf( folder, sizeof( folder ), "/%s/", weapon );
		snprintf( prefix, sizeof( prefix ), "v_%s", weapon );
		if( strstr( path, folder ))
			return strncmp( leaf, "p_", 2 ) && strncmp( leaf, "w_", 2 );

		size_t len = strlen( prefix );
		return !strncmp( leaf, prefix, len ) && ( leaf[len] == '.' || leaf[len] == '_' || leaf[len] == '-' );
	}

	if( view || !strncmp( leaf, "p_", 2 ) || !strncmp( leaf, "w_", 2 ))
		return false;
	if( all )
		return true;

	// models/player/<name>/<name>.mdl
	if( strncmp( path, "models/player/", 14 ))
		return false;
	const char *folder = path + 14;
	const char *slash = strchr( folder, '/' );
	size_t len = slash ? slash - folder : 0;
	return len && slash + 1 == leaf && !strncmp( leaf, folder, len ) && !strcmp( leaf + len, ".mdl" );
}

int MyTeam( void )
{
	return g_PlayerExtraInfo[gHUD.m_Scoreboard.m_iPlayerNum].teamnumber;
}

// weapons shown in the current category, returns index into g_weapons or -1
int NthWeapon( int index )
{
	int team = MyTeam();
	for( int i = 0; i < NUM_WEAPONS; i++ )
	{
		const Weapon &w = g_weapons[i];
		if( w.category != g_category || ( w.team && w.team != team ))
			continue;
		if( index-- == 0 )
			return i;
	}
	return -1;
}

void AddItem( const char *text, int file, bool selected )
{
	if( g_numItems >= (int)( sizeof( g_items ) / sizeof( g_items[0] )))
		return;
	strlcpy( g_items[g_numItems].text, text, sizeof( g_items[0].text ));
	g_items[g_numItems].file = file;
	g_items[g_numItems++].selected = selected;
}

cvar_t *CurrentCvar( void )
{
	if( g_screen == AGENTS )
		return g_side == TEAM_CT ? g_ctSkin : g_tSkin;
	return g_wpnSkin[g_weapon];
}

void BuildItems( void )
{
	g_numItems = 0;

	if( g_screen == TEAM )
	{
		AddItem( "Terrorist", -1, false );
		AddItem( "Counter-Terrorist", -1, false );
		AddItem( "Auto", -1, false );
		AddItem( "Spectate", -1, false );
	}
	else if( g_screen == BUY )
	{
		for( int i = 0, w; ( w = NthWeapon( i )) >= 0; i++ )
			AddItem( g_weapons[w].label, -1, false );
	}
	else if( g_screen == AGENTS || g_screen == SKINS )
	{
		cvar_t *cv = CurrentCvar();
		const char *weapon = g_screen == AGENTS ? NULL : g_weapons[g_weapon].name;

		AddItem( "Default", -1, !cv->string[0] );
		for( int i = 0; i < g_numFiles; i++ )
		{
			const char *path = g_files[i].path;
			if( !Matches( path, weapon, g_showAll ))
				continue;

			char label[40];
			snprintf( label, sizeof( label ), "%.*s", (int)strlen( LeafName( path )) - 4, LeafName( path ));
			AddItem( label, i, !strcmp( cv->string, path ));
		}
	}
}

struct Rect { float x, y, w, h; };

void Button( int id, const Rect &r )
{
	char name[32], cmd[32];
	unsigned char color[4] = { 255, 255, 255, 12 };

	snprintf( name, sizeof( name ), "_menu_ld%d", id );
	snprintf( cmd, sizeof( cmd ), "_ld %d", id );
	gMobileAPI.pfnTouchAddClientButton( name, "*white", cmd, r.x, r.y, r.x + r.w, r.y + r.h, color, 0, 0.0f, 0 );
}

// button ids
enum { ID_CLOSE = 900, ID_PREV, ID_NEXT, ID_SKINS, ID_BACK, ID_ALL, ID_TAB = 950 };

Rect TabRect( int i ) { Rect r = { 0.03f + i * 0.105f, 0.13f, 0.10f, 0.08f }; return r; }

// grid adapts to the number of items on the page
Rect CellRect( int i, int count )
{
	int cols = count <= 4 ? 1 : count <= 8 ? 2 : 3;
	int rows = ( count + cols - 1 ) / cols;
	if( rows < 4 ) rows = 4;
	float w = 0.63f / cols, h = 0.56f / rows;
	Rect r = { 0.03f + ( i % cols ) * w, 0.24f + ( i / cols ) * h, w - 0.01f, h - 0.015f };
	return r;
}

const Rect g_rPrev = { 0.03f, 0.83f, 0.10f, 0.09f };
const Rect g_rNext = { 0.14f, 0.83f, 0.10f, 0.09f };
const Rect g_rBack = { 0.27f, 0.83f, 0.14f, 0.09f };
const Rect g_rSkins = { 0.43f, 0.83f, 0.23f, 0.09f };
const Rect g_rClose = { 0.56f, 0.03f, 0.10f, 0.08f };

int PageCount( void ) { return g_numItems ? ( g_numItems + PER_PAGE - 1 ) / PER_PAGE : 1; }
int OnPage( void )
{
	int n = g_numItems - g_page * PER_PAGE;
	return n < 0 ? 0 : n > PER_PAGE ? PER_PAGE : n;
}

void Refresh( void )
{
	BuildItems();
	if( g_page >= PageCount( )) g_page = 0;

	gMobileAPI.pfnTouchRemoveButton( "_menu_*" );
	gMobileAPI.pfnTouchSetClientOnly( 1 );

	int count = OnPage();
	for( int i = 0; i < count; i++ )
		Button( i, CellRect( i, count ));

	Button( ID_CLOSE, g_rClose );
	if( PageCount() > 1 )
	{
		Button( ID_PREV, g_rPrev );
		Button( ID_NEXT, g_rNext );
	}
	if( g_screen == BUY )
	{
		for( int i = 0; i < NUM_CATEGORIES; i++ )
			Button( ID_TAB + i, TabRect( i ));
		Button( ID_SKINS, g_rSkins );
	}
	if( g_screen == SKINS || g_screen == AGENTS )
	{
		Button( ID_BACK, g_rBack );
		Button( ID_ALL, g_rSkins );
	}
}

void Open( Screen screen )
{
	g_screen = screen;
	g_page = 0;
	g_showAll = false;
	g_previewModel = NULL;
	Refresh();
}

void Preview( const char *path )
{
	g_previewModel = path ? LazyLoad( path ) : NULL;
	g_previewStart = gEngfuncs.GetClientTime();
}

// in SKINS mode the next tap on a weapon opens its skins instead of buying
bool g_skinMode;

void Select( int index )
{
	if( index < 0 || index >= g_numItems )
		return;

	if( g_screen == TEAM )
	{
		static const int join[] = { 1, 2, 5, 6 };
		char cmd[32];
		snprintf( cmd, sizeof( cmd ), "jointeam %d\n", join[index] );
		g_pickClass = index < 3;
		gEngfuncs.pfnServerCmd( cmd );
		if( index < 2 )
		{
			g_side = index == 0 ? TEAM_TERRORIST : TEAM_CT;
			Open( AGENTS );
		}
		else Loadout_Close();
	}
	else if( g_screen == BUY )
	{
		int w = NthWeapon( index );
		if( w < 0 )
			return;

		// items that can not be bought (knife) only have skins
		if( g_skinMode || !g_weapons[w].buy )
		{
			if( !g_weapons[w].name )
				return;
			g_weapon = w;
			g_skinMode = false;
			Open( SKINS );
		}
		else
		{
			char cmd[32];
			snprintf( cmd, sizeof( cmd ), "%s\n", g_weapons[w].buy );
			gEngfuncs.pfnClientCmd( cmd );
			Loadout_Close();
		}
	}
	else
	{
		cvar_t *cv = CurrentCvar();
		int file = g_items[index].file;
		const char *path = file >= 0 ? g_files[file].path : NULL;

		gEngfuncs.Cvar_Set( (char *)cv->name, (char *)( path ? path : "" ));
		Preview( path );
		Refresh();
	}
}

void Command( void )
{
	if( g_screen == CLOSED || gEngfuncs.Cmd_Argc() < 2 )
		return;

	int id = atoi( gEngfuncs.Cmd_Argv( 1 ));
	gEngfuncs.pfnClientCmd( "play media/launch_select1.wav\n" );

	if( id >= ID_TAB && id < ID_TAB + NUM_CATEGORIES )
	{
		g_category = id - ID_TAB;
		g_page = 0;
		Refresh();
	}
	else if( id == ID_CLOSE ) Loadout_Close();
	else if( id == ID_PREV ) { g_page = ( g_page + PageCount() - 1 ) % PageCount(); Refresh(); }
	else if( id == ID_NEXT ) { g_page = ( g_page + 1 ) % PageCount(); Refresh(); }
	else if( id == ID_BACK ) Open( g_screen == SKINS ? BUY : TEAM );
	else if( id == ID_SKINS ) g_skinMode = !g_skinMode;
	else if( id == ID_ALL ) { g_showAll = !g_showAll; g_page = 0; Refresh(); }
	else Select( g_page * PER_PAGE + id );
}

void Panel( const Rect &r, const char *text, bool active )
{
	int x = r.x * ScreenWidth, y = r.y * ScreenHeight;
	int w = r.w * ScreenWidth, h = r.h * ScreenHeight;

	FillRGBABlend( x, y, w, h, 12, 14, 18, 200 );
	FillRGBABlend( x, y, 3, h, 255, 174, 0, active ? 255 : 70 );
	DrawUtils::DrawHudString( x + 10, y + ( h - gHUD.GetCharHeight( )) / 2, x + w, text,
		255, active ? 174 : 235, active ? 0 : 235 );
}

} // namespace

void Loadout_Init( void )
{
	g_enabled = CVAR_CREATE( "cl_skin_menu", "0", FCVAR_ARCHIVE );
	CVAR_CREATE( "cl_player_skins", "0", FCVAR_ARCHIVE );
	g_tSkin = CVAR_CREATE( "skin_player_t", "", FCVAR_ARCHIVE );
	g_ctSkin = CVAR_CREATE( "skin_player_ct", "", FCVAR_ARCHIVE );

	for( int i = 0; i < NUM_WEAPONS; i++ )
	{
		if( !g_weapons[i].name )
			continue;
		snprintf( g_wpnCvarName[i], sizeof( g_wpnCvarName[i] ), "skin_%s", g_weapons[i].name );
		g_wpnSkin[i] = CVAR_CREATE( g_wpnCvarName[i], "", FCVAR_ARCHIVE );
	}

	gEngfuncs.pfnAddCommand( "_ld", Command );
}

void Loadout_VidInit( void )
{
	g_numLoaded = 0;
	g_previewModel = NULL;
	g_screen = CLOSED;
	g_scanned = false;
}

bool Loadout_OpenMenu( int menuType )
{
	// Stock team and buy menus stay in charge. This menu is no longer opened.
	(void)menuType;
	return false;

	if( !g_iMobileAPIVersion || !g_enabled || !g_enabled->value )
		return false;

	// files added while playing show up after the next map change
	if( !g_scanned && menuType != MENU_CLASS_T && menuType != MENU_CLASS_CT )
	{
		ScanModels();
		g_scanned = true;
	}

	switch( menuType )
	{
	case MENU_TEAM:
		Open( TEAM );
		return true;
	case MENU_CLASS_T:
	case MENU_CLASS_CT:
		if( !g_pickClass )
			return false;
		// the model is chosen here instead, take any class
		g_pickClass = false;
		gEngfuncs.pfnServerCmd( gHUD.GetGameType() == GAME_CZERO ? "joinclass 6\n" : "joinclass 5\n" );
		return true;
	case MENU_BUY:
	case MENU_BUY_ITEM:
	case MENU_BUY_PISTOL:
	case MENU_BUY_SHOTGUN:
	case MENU_BUY_RIFLE:
	case MENU_BUY_SUBMACHINEGUN:
	case MENU_BUY_MACHINEGUN:
		g_category = menuType == MENU_BUY_SHOTGUN ? 1 : menuType == MENU_BUY_SUBMACHINEGUN ? 2 :
			menuType == MENU_BUY_RIFLE ? 3 : menuType == MENU_BUY_MACHINEGUN ? 4 :
			menuType == MENU_BUY_ITEM ? 5 : 0;
		g_skinMode = false;
		Open( BUY );
		return true;
	}
	return false;
}

void Loadout_Close( void )
{
	if( g_screen == CLOSED )
		return;

	g_screen = CLOSED;
	g_previewModel = NULL;
	gMobileAPI.pfnTouchRemoveButton( "_menu_*" );
	gMobileAPI.pfnTouchSetClientOnly( 0 );
}

void Loadout_Draw( void )
{
	if( g_screen == CLOSED )
		return;

	static const char *const titles[] = { "", "CHOOSE TEAM", "CHOOSE AGENT", "BUY", "SKINS" };
	Rect title = { 0.03f, 0.03f, 0.52f, 0.08f };
	Panel( title, titles[g_screen], true );
	Panel( g_rClose, "CLOSE", false );

	int count = OnPage();
	for( int i = 0; i < count; i++ )
	{
		const Item &it = g_items[g_page * PER_PAGE + i];
		Panel( CellRect( i, count ), it.text, it.selected );
	}

	if( g_screen == BUY )
	{
		for( int i = 0; i < NUM_CATEGORIES; i++ )
			Panel( TabRect( i ), g_categories[i], i == g_category );
		Panel( g_rSkins, g_skinMode ? "TAP A WEAPON" : "SKINS", g_skinMode );
	}
	if( g_screen == SKINS || g_screen == AGENTS )
	{
		Panel( g_rBack, g_screen == SKINS ? "BACK" : "TEAMS", false );
		Panel( g_rSkins, g_showAll ? "ALL: ON" : "ALL: OFF", g_showAll );
	}

	if( PageCount() > 1 )
	{
		Panel( g_rPrev, "<", false );
		Panel( g_rNext, ">", false );
	}
}

// one animated model in front of the camera, only while the menu is open
void Loadout_CreatePreview( void )
{
	if( g_screen == CLOSED || !g_previewModel )
		return;

	studiohdr_t *hdr = (studiohdr_t *)IEngineStudio.Mod_Extradata( g_previewModel );
	if( !hdr )
		return;

	bool player = g_screen == AGENTS;
	int sequence = 0;
	if( player )
	{
		mstudioseqdesc_t *seq = (mstudioseqdesc_t *)((byte *)hdr + hdr->seqindex );
		for( int i = 0; i < hdr->numseq; i++ )
		{
			if( !strcmp( seq[i].label, "walk" ))
			{
				sequence = i;
				break;
			}
		}
	}

	vec3_t angles, forward, right, up, origin;
	gEngfuncs.GetViewAngles( angles );
	AngleVectors( angles, forward, right, up );

	float dist = player ? 100.0f : 14.0f;
	float side = player ? 45.0f : 4.0f;
	for( int i = 0; i < 3; i++ )
		origin[i] = v_origin[i] + forward[i] * dist + right[i] * side;

	memset( &g_preview, 0, sizeof( g_preview ));
	g_preview.model = g_previewModel;
	VectorCopy( origin, g_preview.origin );
	VectorCopy( origin, g_preview.curstate.origin );
	VectorCopy( origin, g_preview.latched.prevorigin );

	if( player )
	{
		// turntable
		g_preview.angles[1] = fmod( gEngfuncs.GetClientTime() * 45.0f, 360.0f );
	}
	else
	{
		// view models are built around the eye
		VectorCopy( angles, g_preview.angles );
		g_preview.angles[0] = -g_preview.angles[0];
	}
	VectorCopy( g_preview.angles, g_preview.curstate.angles );
	VectorCopy( g_preview.angles, g_preview.latched.prevangles );

	g_preview.curstate.sequence = g_preview.latched.prevsequence = sequence;
	g_preview.curstate.animtime = g_previewStart;
	g_preview.curstate.framerate = 1.0f;
	g_preview.curstate.scale = 1.0f;

	gEngfuncs.CL_CreateVisibleEntity( ET_NORMAL, &g_preview );
}

model_t *Loadout_PlayerModel( int team )
{
	// Player skins are visual-only and can disagree with server hitboxes.
	if( CVAR_GET_FLOAT( "cl_player_skins" ) == 0.0f )
		return NULL;

	if( team != TEAM_TERRORIST && team != TEAM_CT )
		return NULL;

	cvar_t *cv = team == TEAM_CT ? g_ctSkin : g_tSkin;
	if( !cv )
		return NULL;

	return cv->string[0] ? LazyLoad( cv->string ) : NULL;
}

model_t *Loadout_ViewModel( const model_t *original )
{
	if( !original )
		return NULL;

	// models/v_<name>.mdl
	const char *p = strstr( original->name, "/v_" );
	if( !p )
		return NULL;
	p += 3;

	for( int i = 0; i < NUM_WEAPONS; i++ )
	{
		const char *name = g_weapons[i].name;
		if( !name || !g_wpnSkin[i] )
			continue;

		size_t len = strlen( name );
		if( strncmp( p, name, len ) || strcmp( p + len, ".mdl" ))
			continue;

		return g_wpnSkin[i]->string[0] ? LazyLoad( g_wpnSkin[i]->string ) : NULL;
	}
	return NULL;
}
