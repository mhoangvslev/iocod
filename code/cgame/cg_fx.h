// Draws the effects scripts play. The file is read by bg_efx.c, particles move by cg_fxsim.c
void CG_InitFx( void );
// handle is the script's, as in CS_EFFECTS
void CG_PlayFx( int handle, const vec3_t origin, const vec3_t forward );
void CG_AddFx( void );
