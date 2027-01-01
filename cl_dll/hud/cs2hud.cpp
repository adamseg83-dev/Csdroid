// CS2 style HUD: health/armor/money bottom left, ammo and weapons bottom right,
// score, round time and players alive at the top
#include <stdio.h>
#include <string.h>

#include "hud.h"
#include "cl_util.h"
#include "draw_util.h"
#include "ammohistory.h"
#include "modern_hud.h"
#include "csdroid.h"

static cvar_t *cs2_marginx, *cs2_marginy, *cs2_size;

#define GREEN 150, 230, 140

static void Fill( int x, int y, int w, int h, int r, int g, int b, int a )
{
	ModernHud::Box( x, y, w, h, r, g, b, a );
}

static int NumberWidth( int h, int value )
{
	int digits = value > 99 ? 3 : ( value > 9 ? 2 : 1 );
	return digits * ( h / 2 + h / 6 );
}

int CHudCS2::Init( void )
{
	CVAR_CREATE( "hud_cs2", "0", FCVAR_ARCHIVE );
	cs2_marginx = CVAR_CREATE( "hud_cs2_x", "0", FCVAR_ARCHIVE );
	cs2_marginy = CVAR_CREATE( "hud_cs2_y", "0", FCVAR_ARCHIVE );
	cs2_size = CVAR_CREATE( "hud_cs2_size", "1", FCVAR_ARCHIVE );

	gHUD.AddHudElem( this );
	m_iFlags |= HUD_DRAW;
	return 1;
}

int CHudCS2::VidInit( void )
{
	return 1;
}

int CHudCS2::Draw( float flTime )
{
	Csdroid_Frame( flTime );

	if( !ModernHud::CS2() || g_iUser1 || ( gHUD.m_iHideHUDDisplay & HIDEHUD_ALL ))
		return 1;

	if( !( gHUD.m_iWeaponBits & ( 1 << WEAPON_SUIT )))
		return 1;

	const float u = ScreenHeight / 480.0f * ModernHud::Clamp( cs2_size->value, 0.5f, 2.0f );
	const int mx = (int)( cs2_marginx->value * u ), my = (int)( cs2_marginy->value * u );

	DrawTop( u );

	if( !gHUD.m_fPlayerDead )
	{
		DrawVitals( u, mx, my );
		DrawWeapons( u, mx, my );
	}
	return 1;
}

void CHudCS2::DrawVitals( float u, int mx, int my )
{
	const int h = (int)( 18 * u ), pad = (int)( 6 * u ), bar = (int)( 50 * u );
	const int stripH = h + pad * 2, y = ScreenHeight - my - stripH;
	const int values[2] = { gHUD.m_Health.m_iHealth, gHUD.m_Battery.m_iBat };
	int x = mx + pad;

	Fill( mx, y, (int)( 250 * u ), stripH, 0, 0, 0, 110 );

	for( int i = 0; i < 2; i++ )
	{
		int r = 150, g = 230, b = 140;
		if( i == 0 && values[i] <= 25 ) { r = 255; g = 60; b = 60; }

		const int s = h * 2 / 3, iy = y + pad + h / 6;
		if( i == 0 ) // cross
		{
			Fill( x + s / 3, iy, s / 3, s, r, g, b, 255 );
			Fill( x, iy + s / 3, s, s / 3, r, g, b, 255 );
		}
		else // shield
		{
			Fill( x, iy, s, s * 2 / 3, r, g, b, 255 );
			Fill( x + s / 4, iy + s * 2 / 3, s / 2, s / 3, r, g, b, 255 );
		}
		x += s + pad;
		ModernHud::Number( x, y + pad, h, values[i], r, g, b );
		x += NumberWidth( h, 100 ) + pad / 2;

		const int bh = (int)( 4 * u ), by = y + stripH / 2 - bh / 2;
		Fill( x, by, bar, bh, 255, 255, 255, 40 );
		Fill( x, by, bar * (int)ModernHud::Clamp( values[i], 0, 100 ) / 100, bh, r, g, b, 255 );
		x += bar + pad * 2;
	}

	// money above the strip
	char money[16];
	snprintf( money, sizeof( money ), "$%d", gHUD.m_Money.m_iMoneyCount );
	const int px = (int)( 2 * u ) > 0 ? (int)( 2 * u ) : 1;
	ModernHud::Text( mx + pad, y - px * 7 - pad, px, money, false );
}

void CHudCS2::DrawWeapons( float u, int mx, int my )
{
	const int h = (int)( 18 * u ), pad = (int)( 6 * u );
	const int stripH = h + pad * 2, stripW = (int)( 150 * u );
	const int right = ScreenWidth - mx, y = ScreenHeight - my - stripH;
	WEAPON *current = gHUD.m_Ammo.m_pWeapon;

	Fill( right - stripW, y, stripW, stripH, 0, 0, 0, 110 );

	if( current && current->iAmmoType > 0 )
	{
		int x = right - stripW + pad;
		if( current->iClip >= 0 )
		{
			x = ModernHud::Number( x, y + pad, h, current->iClip, GREEN ) + pad / 2;
			Fill( x, y + pad, (int)( 2 * u ), h, 255, 255, 255, 90 );
			x += pad * 2;
		}
		const int small = h * 3 / 4;
		ModernHud::Number( x, y + pad + h - small, small, gWR.CountAmmo( current->iAmmoType ), GREEN );
	}

	// owned weapons, slot 1 on top, the one in hand is bright
	int bottom = y - pad;
	for( int slot = 4; slot >= 0; slot-- )
	{
		for( int id = 1; id < MAX_WEAPONS; id++ )
		{
			WEAPON *p = gWR.GetWeapon( id );

			if( !( gHUD.m_iWeaponBits & ( 1 << id )) || !p->iId || p->iSlot != slot || !p->hInactive )
				continue;

			// grenades share a slot, show them side by side would overlap the ammo
			const int w = p->rcInactive.Width(), ht = p->rcInactive.Height();
			const int fade = p == current ? 255 : 110;

			bottom -= ht;
			SPR_Set( p->hInactive, 150 * fade / 255, 230 * fade / 255, 140 * fade / 255 );
			SPR_DrawAdditive( 0, right - w - pad, bottom, &p->rcInactive );
		}
	}
}

void CHudCS2::DrawTop( float u )
{
	int alive[2] = { 0, 0 }, total[2] = { 0, 0 }, score[2] = { 0, 0 };

	gHUD.m_Scoreboard.GetAllPlayersInfo();

	for( int i = 1; i <= MAX_PLAYERS; i++ )
	{
		const int team = g_PlayerExtraInfo[i].teamnumber;

		if( !g_PlayerInfoList[i].name || !g_PlayerInfoList[i].name[0] || ( team != 1 && team != 2 ))
			continue;

		total[team - 1]++;
		if( !g_PlayerExtraInfo[i].dead )
			alive[team - 1]++;
	}

	for( int i = 0; i <= MAX_TEAMS; i++ )
	{
		if( !stricmp( g_TeamInfo[i].name, "TERRORIST" ))
			score[0] = g_TeamInfo[i].frags;
		else if( !stricmp( g_TeamInfo[i].name, "CT" ))
			score[1] = g_TeamInfo[i].frags;
	}

	const int h = (int)( 14 * u ), pad = (int)( 4 * u ), stripH = h + pad * 2;
	const int mid = ScreenWidth / 2, timeW = (int)( 48 * u ), scoreW = (int)( 30 * u );
	const int colors[2][3] = { { 230, 80, 70 }, { 100, 160, 255 } };

	// round time
	int left = (int)( gHUD.m_Timer.m_iTime + gHUD.m_Timer.m_fStartTime - gHUD.m_flTime );
	if( left < 0 ) left = 0;
	char time[16];
	snprintf( time, sizeof( time ), "%d:%02d", left / 60, left % 60 );
	const int px = (int)( 1.8f * u ) > 0 ? (int)( 1.8f * u ) : 1;

	Fill( mid - timeW / 2, 0, timeW, stripH, 0, 0, 0, 150 );
	ModernHud::Text( mid - (int)strlen( time ) * px * 6 / 2, ( stripH - px * 7 ) / 2, px, time, false );

	// T on the left, CT on the right
	for( int t = 0; t < 2; t++ )
	{
		const int dir = t ? 1 : -1;
		const int sx = t ? mid + timeW / 2 : mid - timeW / 2 - scoreW;
		const int *c = colors[t];

		Fill( sx, 0, scoreW, stripH, 0, 0, 0, 120 );
		ModernHud::Number( sx + ( scoreW - NumberWidth( h, score[t] )) / 2, pad, h, score[t], c[0], c[1], c[2] );

		// one marker per player, dim when dead
		const int size = (int)( 9 * u ), gap = (int)( 3 * u );
		int x = mid + dir * ( timeW / 2 + scoreW + gap );

		for( int i = 0; i < total[t] && i < 10; i++ )
		{
			const int ix = t ? x : x - size;
			const int a = i < alive[t] ? 255 : 60;

			Fill( ix + size / 4, pad, size / 2, size / 2, c[0], c[1], c[2], a );
			Fill( ix, pad + size / 2 + 1, size, size / 2, c[0], c[1], c[2], a );
			x += dir * ( size + gap );
		}
	}
}
