// HUD moden: panel darah/armor, peluru dan statistik. Semua boleh laras.
#pragma once
#include <math.h>
#include <stdio.h>

namespace ModernHud
{
inline float Cvar( const char *n ) { return gEngfuncs.pfnGetCvarFloat( n ); }
inline bool Enabled() { return Cvar( "hud_modern" ) != 0.0f; }

inline float Clamp( float v, float lo, float hi ) { return v < lo ? lo : ( v > hi ? hi : v ); }
inline int Unit() { return (int)( ScreenHeight / 18 * Clamp( Cvar( "hud_scale" ), 0.6f, 1.6f ) ); }
inline int MarginX() { return (int)( ScreenWidth * Clamp( Cvar( "hud_offx" ), 0, 20 ) / 100 ); }
inline int MarginY() { return (int)( ScreenHeight * Clamp( Cvar( "hud_offy" ), 0, 20 ) / 100 ); }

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
	const int h = Unit(), pad = h / 3, t = h / 9 > 2 ? h / 9 : 2;
	const int colW = h * 3, panelH = h + pad * 2;
	const int x = pad + MarginX() + slot * colW;
	const int y = ScreenHeight - panelH - pad - MarginY();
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
	const int h = Unit(), pad = h / 3, t = h / 9 > 2 ? h / 9 : 2;
	const int panelW = h * 5, panelH = h + pad * 2;
	const int x = ScreenWidth - panelW - pad - MarginX();
	const int y = ScreenHeight - panelH - pad - MarginY();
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

inline void Label( int x, int y, const char *s )
{
	char one[2] = { 0, 0 };
	for( int i = 0; s[i]; i++ )
	{
		int r, g, b;
		Theme( i * 25.0f, r, g, b );
		one[0] = s[i];
		x = DrawUtils::DrawHudString( x, y, ScreenWidth, one, r, g, b );
	}
}

// kiri atas
inline void Stats( int kills, int deaths, int money, int seconds )
{
	if( Cvar( "hud_stats" ) == 0.0f )
		return;

	const int line = gHUD.GetCharHeight() + 4, col = line * 5;
	const int x = MarginX() + 8, y = MarginY() + 8;
	const char *names[4] = { "KILLS", "DEATHS", "MONEY", "TIME" };
	char val[4][16];
	if( seconds < 0 ) seconds = 0;
	snprintf( val[0], 16, "%d", kills );
	snprintf( val[1], 16, "%d", deaths );
	snprintf( val[2], 16, "$%d", money );
	snprintf( val[3], 16, "%d:%02d", seconds / 60, seconds % 60 );

	Back( x, y, col + line * 4, line * 4 + 8 );
	for( int i = 0; i < 4; i++ )
	{
		Label( x + 4, y + 4 + i * line, names[i] );
		DrawUtils::DrawHudString( x + col, y + 4 + i * line, ScreenWidth, val[i], 255, 255, 255 );
	}
}
}
