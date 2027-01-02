// Draws the effects scripts play. The file is read by bg_efx.c, particles move by cg_fxsim.c
void CG_InitFx( void );
// handle is the script's, as in CS_EFFECTS
void CG_PlayFx( int handle, const vec3_t origin, const vec3_t forward );
// an effect file a weapon names, along axis[0]
void CG_PlayFxFile( const char *path, const vec3_t origin, vec3_t axis[3] );
void CG_AddFx( void );
// a bullet went from one to the other, through a cloud that fills the space
void CG_SmokeShot( const vec3_t from, const vec3_t to );

