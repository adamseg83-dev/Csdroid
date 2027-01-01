// HUD moden: panel darah/armor, peluru dan statistik. Semua boleh laras.
#pragma once
#include <math.h>
#include <stdio.h>
#include <string.h>

namespace ModernHud
{
inline float Cvar( const char *n ) { return gEngfuncs.pfnGetCvarFloat( n ); }
inline bool Enabled() { return Cvar( "hud_modern" ) != 0.0f; }

inline bool CS2() { return Enabled() && Cvar( "hud_cs2" ) != 0.0f; }

inline float Clamp( float v, float lo, float hi ) { return v < lo ? lo : ( v > hi ? hi : v ); }
inline int Unit( const char *size ) { return (int)( ScreenHeight / 18 * Clamp( Cvar( size ), 0.5f, 2.5f ) ); }
// kedudukan 0..100 ikut ruang yang tinggal pada skrin
inline int Pos( const char *n, int screen, int panel ) { return (int)( ( screen - panel ) * Clamp( Cvar( n ), 0, 100 ) / 100 ); }

// warna tema; "shift" untuk kesan rainbow
inline void Theme( float shift, int &r, int &g, int &b )
{
	float hue = Cvar( "hud_hue" );
	if( Cvar( "hud_rainbow" ) != 0.0f ) hue += shift + gHUD.m_flTime * Cvar( "hud_speed" );
	hue = fmodf( hue, 360.0f );
	if( hue < 0 ) hue += 360.0f;
	int c[3];
	const float base[3] = { 5, 3, 1 };
	for( int i = 0; i < 3; i++ )
	{
		const float k = fmodf( base[i] + hue / 60.0f, 6.0f );
		c[i] = (int)( 255 * ( 1.0f - 0.75f * Clamp( k < 4 - k ? k : 4 - k, 0, 1 ) ) );
	}
	r = c[0]; g = c[1]; b = c[2];
}

inline void Box( int x, int y, int w, int h, int r, int g, int b, int a )
{
	if( w > 0 && h > 0 )
		FillRGBABlend( x, y, w, h, r, g, b, a );
}

inline void Back( int x, int y, int w, int h ) { Box( x, y, w, h, 0, 0, 0, (int)Clamp( Cvar( "hud_alpha" ), 0, 255 ) ); }

inline void Digit( int x, int y, int w, int h, int t, int d, int r, int g, int b )
{
	static const unsigned char seg[10] = { 0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F };
	const unsigned char s = seg[d];
	const int half = h / 2;
	if( s & 0x01 ) Box( x, y, w, t, r, g, b, 255 );
	if( s & 0x02 ) Box( x + w - t, y, t, half, r, g, b, 255 );
	if( s & 0x04 ) Box( x + w - t, y + half, t, h - half, r, g, b, 255 );
	if( s & 0x08 ) Box( x, y + h - t, w, t, r, g, b, 255 );
	if( s & 0x10 ) Box( x, y + half, t, h - half, r, g, b, 255 );
	if( s & 0x20 ) Box( x, y, t, half, r, g, b, 255 );
	if( s & 0x40 ) Box( x, y + half - t / 2, w, t, r, g, b, 255 );
}

// lukis nombor 3 digit maksimum, pulangkan x selepasnya
inline int Number( int x, int y, int h, int value, int r, int g, int b )
{
	const int w = h / 2, t = h / 9 > 2 ? h / 9 : 2;
	int v = (int)Clamp( value, 0, 999 ), digits[3], n = 0;
	do { digits[n++] = v % 10; v /= 10; } while( v && n < 3 );
	while( n-- )
	{
		Digit( x, y, w, h, t, digits[n], r, g, b );
		x += w + w / 3;
	}
	return x;
}

// slot 0 = darah, slot 1 = armor, dalam satu panel kiri bawah
inline void Panel( int slot, int value, int, int, int )
{
	if( CS2() )
		return; // drawn by CHudCS2

	const int h = Unit( "hud_hp_size" ), pad = h / 3, t = h / 9 > 2 ? h / 9 : 2;
	const int colW = h * 3, panelH = h + pad * 2;
	const int x = Pos( "hud_hp_x", ScreenWidth, colW * 2 ) + slot * colW;
	const int y = Pos( "hud_hp_y", ScreenHeight, panelH );
	int r, g, b;
	Theme( slot * 40.0f, r, g, b );
	if( slot == 0 && value <= 25 ) { r = 255; g = 40; b = 40; }

	Back( x, y, colW, panelH );

	// ikon: tanda tambah atau perisai
	const int ix = x + pad, iy = y + pad + h / 4, s = h / 2;
	if( slot == 0 )
	{
		Box( ix + s / 3, iy, s / 3, s, r, g, b, 255 );
		Box( ix, iy + s / 3, s, s / 3, r, g, b, 255 );
	}
	else
	{
		Box( ix, iy, s, s * 2 / 3, r, g, b, 255 );
		Box( ix + s / 4, iy + s * 2 / 3, s / 2, s / 3, r, g, b, 255 );
	}

	Number( ix + s + pad, y + pad, h, value, r, g, b );
	const int barW = colW - pad * 2;
	Box( ix, y + panelH - pad / 2, barW, t, 255, 255, 255, 40 );
	Box( ix, y + panelH - pad / 2, barW * (int)Clamp( value, 0, 100 ) / 100, t, r, g, b, 255 );
}

// kanan bawah: clip | simpanan. clip < 0 = senjata tanpa clip
inline void Ammo( int clip, int reserve )
{
	if( CS2() )
		return;

	const int h = Unit( "hud_am_size" ), pad = h / 3, t = h / 9 > 2 ? h / 9 : 2;
	const int panelW = h * 5, panelH = h + pad * 2;
	const int x = Pos( "hud_am_x", ScreenWidth, panelW );
	const int y = Pos( "hud_am_y", ScreenHeight, panelH );
	int r, g, b;
	Theme( 320.0f, r, g, b );

	Back( x, y, panelW, panelH );
	int dx = x + pad;
	if( clip >= 0 )
	{
		dx = Number( dx, y + pad, h, clip, r, g, b );
		Box( dx, y + pad, t, h, r, g, b, 255 );
		dx += t + h / 4;
	}
	Number( dx, y + pad, h, reserve, r, g, b );
	Box( x + pad, y + panelH - pad / 2, panelW - pad * 2, t, r, g, b, 255 );
}

// font 5x7 supaya saiz teks boleh ditukar
inline void Text( int x, int y, int px, const char *s, bool rgb )
{
	static const char keys[] = "ADEHIKLMNOSTY0123456789$:";
	static const unsigned char font[][7] = {
		{14,17,17,31,17,17,17}, {30,17,17,17,17,17,30}, {31,16,16,30,16,16,31}, {17,17,17,31,17,17,17},
		{14,4,4,4,4,4,14}, {17,18,20,24,20,18,17}, {16,16,16,16,16,16,31}, {17,27,21,21,17,17,17},
		{17,25,21,19,17,17,17}, {14,17,17,17,17,17,14}, {15,16,16,14,1,1,30}, {31,4,4,4,4,4,4},
		{17,17,10,4,4,4,4}, {14,17,19,21,25,17,14}, {4,12,4,4,4,4,14}, {14,17,1,2,4,8,31},
		{30,1,1,14,1,1,30}, {2,6,10,18,31,2,2}, {31,16,30,1,1,17,14}, {6,8,16,30,17,17,14},
		{31,1,2,4,8,8,8}, {14,17,17,14,17,17,14}, {14,17,17,15,1,2,12}, {4,15,20,14,5,30,4},
		{0,4,0,0,0,4,0} };
	for( int i = 0; s[i]; i++, x += px * 6 )
	{
		const char *k = strchr( keys, s[i] );
		if( !k ) continue;
		int r = 255, g = 255, b = 255;
		if( rgb ) Theme( i * 25.0f, r, g, b );
		const unsigned char *rows = font[k - keys];
		for( int row = 0; row < 7; row++ )
			for( int col = 0; col < 5; col++ )
				if( rows[row] & ( 16 >> col ) )
					Box( x + col * px, y + row * px, px, px, r, g, b, 255 );
	}
}

// statistik: kedudukan dan saiz sendiri
inline void Stats( int kills, int deaths, int money, int seconds )
{
	if( Cvar( "hud_stats" ) == 0.0f || CS2() )
		return;

	int px = (int)( ScreenHeight / 270.0f * Clamp( Cvar( "hud_st_size" ), 0.5f, 2.5f ) + 0.5f );
	if( px < 1 ) px = 1;
	const int line = px * 10, col = px * 44;
	const int w = col + px * 40, ht = line * 4 + px;
	const int x = Pos( "hud_st_x", ScreenWidth, w ), y = Pos( "hud_st_y", ScreenHeight, ht );
	const char *names[4] = { "KILLS", "DEATHS", "MONEY", "TIME" };
	char val[4][16];
	if( seconds < 0 ) seconds = 0;
	snprintf( val[0], 16, "%d", kills );
	snprintf( val[1], 16, "%d", deaths );
	snprintf( val[2], 16, "$%d", money );
	snprintf( val[3], 16, "%d:%02d", seconds / 60, seconds % 60 );

	Back( x, y, w, ht );
	for( int i = 0; i < 4; i++ )
	{
		Text( x + px * 2, y + px * 2 + i * line, px, names[i], true );
		Text( x + col, y + px * 2 + i * line, px, val[i], false );
	}
}
}
