// HUD moden: digit dilukis terus, jadi tajam pada semua resolution
#pragma once

namespace ModernHud
{
inline bool Enabled() { return gEngfuncs.pfnGetCvarFloat( "hud_modern" ) != 0.0f; }

inline void Box( int x, int y, int w, int h, int r, int g, int b, int a )
{
	if( w > 0 && h > 0 )
		FillRGBABlend( x, y, w, h, r, g, b, a );
}

inline void Digit( int x, int y, int w, int h, int t, int d, int r, int g, int b )
{
	// bit: atas, kanan atas, kanan bawah, bawah, kiri bawah, kiri atas, tengah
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

// panel = nombor + bar. slot 0 = darah, slot 1 = armor
inline void Panel( int slot, int value, int r, int g, int b )
{
	if( value < 0 ) value = 0;
	if( value > 999 ) value = 999;

	const int h = ScreenHeight / 18, w = h / 2, t = h / 8 > 2 ? h / 8 : 2;
	const int pad = h / 3, gap = w / 3;
	const int panelW = 3 * ( w + gap ) + pad * 2 + h;
	const int panelH = h + pad * 2;
	const int x = pad + slot * ( panelW + pad );
	const int y = ScreenHeight - panelH - pad;

	Box( x, y, panelW, panelH, 0, 0, 0, 140 );
	Box( x, y, t, panelH, r, g, b, 255 );

	int digits[3], n = 0, v = value;
	do { digits[n++] = v % 10; v /= 10; } while( v && n < 3 );

	int dx = x + pad;
	while( n-- )
	{
		Digit( dx, y + pad, w, h, t, digits[n], 255, 255, 255 );
		dx += w + gap;
	}

	const int barW = panelW - pad * 2;
	const int fill = barW * ( value > 100 ? 100 : value ) / 100;
	const int barY = y + panelH - pad / 2 - t / 2;
	Box( x + pad, barY, barW, t, 255, 255, 255, 50 );
	Box( x + pad, barY, fill, t, r, g, b, 255 );
}
}
