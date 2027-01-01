// Corners of a picture rotated around the middle of its rectangle.
//
// The rotation happens in the picture's own square, and the result is then
// sized to the rectangle. A 640x480 HUD stretched to a wide screen gives a
// wider than tall rectangle; rotating its pixels instead would turn a compass
// dial taller than wide and move its ring off the parts drawn over it.
static ID_INLINE void R_RotatedPicCorners( float x, float y, float w, float h,
		float degrees, float corners[4][2] ) {
	static const float	unit[4][2] = { { -1, -1 }, { 1, -1 }, { 1, 1 }, { -1, 1 } };
	float	a = DEG2RAD( degrees );
	float	s = sin( a );
	float	c = cos( a );
	int		i;

	for ( i = 0; i < 4; i++ ) {
		corners[i][0] = x + w * 0.5f + w * 0.5f * ( unit[i][0] * c - unit[i][1] * s );
		corners[i][1] = y + h * 0.5f + h * 0.5f * ( unit[i][0] * s + unit[i][1] * c );
	}
}
