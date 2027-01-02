// The muzzle flash of your own weapon, drawn with the view model
void CL_FlashClear( void );
// an effect of the weapon file, played at the gun's tag_flash from time on
void CL_FlashFire( const char *path, int time );
// adds it to the view model's scene, viewed along viewAxis, with the bone where it is now
void CL_FlashAdd( const vec3_t origin, vec3_t axis[3], vec3_t viewAxis[3], int time );
// where tag_flash is while the view camera is at camera, looking along viewAxis
void CL_FlashMuzzle( const vec3_t origin, vec3_t axis[3], const vec3_t camera,
	vec3_t viewAxis[3], int time );
// adds the flash's lights to a scene seen from camera along viewAxis
void CL_FlashLights( const vec3_t camera, vec3_t viewAxis[3], int time );
// A casing leaves the gun with the next CL_ShellAdd, which knows where its tag_brass is
void CL_ShellFire( const char *path, int time );
// throws the waiting casing from brass (NULL: the gun has no such bone) and adds those in
// the air to the view model's scene; they are kept relative to the camera
void CL_ShellAdd( const vec3_t brass, vec3_t axis[3], const vec3_t camera, int time );
