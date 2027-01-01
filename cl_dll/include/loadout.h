// Loadout: custom team/buy menu and client-side model skins
#pragma once

struct model_s;
struct cl_entity_s;

void Loadout_Init( void );
// returns true if the menu was handled by the loadout menu
bool Loadout_OpenMenu( int menuType );
void Loadout_Close( void );
void Loadout_Draw( void );
void Loadout_VidInit( void );
void Loadout_CreatePreview( void );
// return NULL to keep the original model
struct model_s *Loadout_PlayerModel( int team );
struct model_s *Loadout_ViewModel( const struct model_s *original );
