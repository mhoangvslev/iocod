// The muzzle flash of your own weapon, drawn with the view model
void CL_FlashClear( void );
// an effect of the weapon file, played at the gun's tag_flash from time on
void CL_FlashFire( const char *path, int time );
// adds it to the view model's scene, viewed along viewAxis, with the bone where it is now
void CL_FlashAdd( const vec3_t origin, vec3_t axis[3], vec3_t viewAxis[3], int time );
