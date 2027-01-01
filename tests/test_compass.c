/*
The compass against United Offensive: each table holds what the retail cgame's
compass spring answered for the view yaws given here ({ms, view yaw, dial}),
and the rotated dial's corners on a wide screen.
*/
#include "test.h"
#include "q_shared.h"
#include "../cgame/cg_compass.h"
#include "../renderercommon/tr_rotatepic.h"

#define CHECK_NEAR( got, want, within ) CHECK( fabs( ( got ) - ( want ) ) <= ( within ) )

typedef struct { int ms; float yaw, dial; } sample_t;

// a quarter turn at once, 16 ms frames
static const sample_t quarterTurn[] = {
	{128, 90.000f, 7.311f},
	{256, 90.000f, 27.356f},
	{384, 90.000f, 57.222f},
	{512, 90.000f, 94.422f},
	{640, 90.000f, 113.198f},
	{768, 90.000f, 110.440f},
	{896, 90.000f, 93.911f},
	{1024, 90.000f, 79.277f},
	{1152, 90.000f, 83.903f},
	{1280, 90.000f, 95.944f},
	{1408, 90.000f, 91.719f},
	{1536, 90.000f, 86.364f},
	{1664, 90.000f, 92.780f},
	{1792, 90.000f, 88.369f},
	{1920, 90.000f, 91.143f},
	{2048, 90.000f, 90.242f},
	{2176, 90.000f, 90.159f},
	{2304, 90.000f, 90.330f},
	{2432, 90.000f, 90.000f},
	{2560, 90.000f, 90.000f},
};

// turning at 180 degrees a second for a second, 16 ms frames
static const sample_t steadyTurn[] = {
	{128, 23.040f, 7.311f},
	{256, 46.080f, 27.356f},
	{384, 69.120f, 57.222f},
	{512, 92.160f, 94.279f},
	{640, 115.200f, 113.813f},
	{768, 138.240f, 133.550f},
	{896, 161.280f, 162.784f},
	{1024, 180.000f, 182.291f},
	{1152, 180.000f, 186.224f},
	{1280, 180.000f, 176.874f},
	{1408, 180.000f, 179.868f},
	{1536, 180.000f, 181.143f},
	{1664, 180.000f, 179.363f},
	{1792, 180.000f, 179.511f},
	{1920, 180.000f, 180.928f},
	{2048, 180.000f, 180.275f},
	{2176, 180.000f, 180.066f},
	{2304, 180.000f, 180.280f},
	{2432, 180.000f, 179.824f},
	{2560, 180.000f, 179.912f},
};

// a flick across north and back, 33 ms frames
static const sample_t acrossNorth[] = {
	{132, 5.000f, 6.982f},
	{264, 5.000f, 5.164f},
	{396, 5.000f, 4.730f},
	{528, 350.000f, 3.752f},
	{660, 350.000f, 348.014f},
	{792, 350.000f, 342.762f},
	{924, 350.000f, 353.128f},
	{1056, 350.000f, 352.051f},
	{1188, 350.000f, 347.025f},
	{1320, 350.000f, 352.249f},
	{1452, 350.000f, 348.475f},
	{1584, 350.000f, 350.272f},
	{1716, 350.000f, 350.804f},
	{1848, 350.000f, 350.338f},
	{1980, 350.000f, 350.162f},
	{2112, 350.000f, 350.316f},
	{2244, 350.000f, 349.997f},
	{2376, 350.000f, 349.997f},
};

static void Replay( const sample_t *samples, int count, int frame, float ( *yaw )( int ms ) ) {
	cgCompass_t	compass = { 0, 0, 0 };
	int			ms, next = 0;

	CG_CompassSpring( &compass, 0, 10000 );
	for ( ms = frame; next < count; ms += frame ) {
		float dial = CG_CompassSpring( &compass, yaw( ms ), 10000 + ms );

		if ( ms == samples[next].ms ) {
			CHECK_NEAR( yaw( ms ), samples[next].yaw, 0.01 );
			CHECK_NEAR( AngleSubtract( dial, samples[next].dial ), 0, 0.5 );
			next++;
		}
	}
}

static float QuarterTurn( int ms ) { return 90; }
static float SteadyTurn( int ms ) { return ms < 1000 ? 0.18f * ms : 180; }
static float AcrossNorth( int ms ) { return ms < 500 ? 5 : 350; }

static void TestDialJumpsAfterAPause( void ) {
	cgCompass_t	compass = { 0, 0, 0 };

	CG_CompassSpring( &compass, 0, 10000 );
	CHECK_NEAR( CG_CompassSpring( &compass, 120, 10501 ), 120, 0.01 );
	// and when time runs backwards, as on a map restart
	CHECK_NEAR( CG_CompassSpring( &compass, 40, 200 ), 40, 0.01 );
}

static void TestDialKeepsItsShapeOnAWideScreen( void ) {
	float	c[4][2];

	// 160x160 of the 640x480 HUD on 1920x1080
	R_RotatedPicCorners( 0, 0, 480, 360, 90, c );
	// a quarter turn puts the top left corner at the top right, still in the rectangle
	CHECK_NEAR( c[0][0], 480, 0.01 );
	CHECK_NEAR( c[0][1], 0, 0.01 );
	CHECK_NEAR( c[2][0], 0, 0.01 );
	CHECK_NEAR( c[2][1], 360, 0.01 );
}

int main( void ) {
	Replay( quarterTurn, ARRAY_LEN( quarterTurn ), 16, QuarterTurn );
	Replay( steadyTurn, ARRAY_LEN( steadyTurn ), 16, SteadyTurn );
	Replay( acrossNorth, ARRAY_LEN( acrossNorth ), 33, AcrossNorth );
	TestDialJumpsAfterAPause();
	TestDialKeepsItsShapeOnAWideScreen();
	return TEST_RESULT();
}
