#pragma once

void CustomWeapons_Init( void );
void CustomWeapons_Reload( void );
const char *CustomWeapons_ViewModel( int weaponId, const char *fallback );
void CustomWeapons_AdjustBullet( float *spread, float *rangeModifier, int *damage );
void CustomWeapons_AfterAttack( int weaponId, float *nextPrimary, float previousNext, int previousClip, int clip );
int CustomWeapons_BlockPrimary( int weaponId, int attackDown );
int CustomWeapons_Clip( int weaponId, int stockClip );
void CustomWeapons_ReloadTime( int weaponId, float *delay );
int CustomWeapons_TracerEnabled( void );
void CustomWeapons_TracerColor( int *r, int *g, int *b );
float CustomWeapons_ViewFov( float fallback );
void CustomWeapons_ViewOffset( float *x, float *y, float *z );
const char *CustomWeapons_InspectSeq( void );
const char *CustomWeapons_AdsModel( void );
float CustomWeapons_AdsFov( void );
void CustomWeapons_AdsOffset( float *x, float *y, float *z );
const char *CustomWeapons_Key( void );
