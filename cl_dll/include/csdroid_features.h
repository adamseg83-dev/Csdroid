#pragma once

void CsdroidFeatures_Init( void );
void CsdroidFeatures_Draw( void );
void CsdroidFeatures_Frame( float flTime );
void Csdroid_NotePenetration( void );
void Csdroid_Impact( int texture, const float *origin );
int Csdroid_ConsumeWallbang( void );
float Csdroid_AdsFov( float fov );
float Csdroid_AdsSensitivity( float sensitivity );
float Csdroid_AdsSpread( float spread );
int Csdroid_CustomCrosshair( void );
struct model_s;
struct model_s *Csdroid_AdsViewModel( struct model_s *current );
