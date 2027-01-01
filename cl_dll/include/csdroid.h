#pragma once

void Csdroid_Init( void );
void Csdroid_Frame( float flTime );
float Csdroid_Fov( int currentFov );
void Csdroid_ViewModelScale( float *rotationMatrix, const float *renderOrigin, const float *forward );

// muzzle tracer from the weapon model to the real impact point
void FX_Tracer( int idx, const float *src, const float *end, const float *right );
