#include "g_local.h"
#include "g_vehicle_ground.h"

#define	MAX_WHEELS		16
/* Only the start of an xmodel is needed, and with its collision triangles a
 * whole one runs to hundreds of KB.  A parts file is far smaller than this. */
#define	MAX_MODEL_READ	16384

/*
The stock game lays a parked vehicle on the least squares plane through the
ground under its wheel tags (x forward, y left: z = c + a x + b y).  Its settled
vehicles on mp_foy are within 0.7 degrees and 2.5 units of that.
*/
void G_FitVehicleToGround( vec3_t origin, vec3_t angles, const xmBone_t *bones, int numBones,
		int passEntityNum, int contentMask ) {
	float	x[MAX_WHEELS], y[MAX_WHEELS], z[MAX_WHEELS];
	float	mx = 0, my = 0, mz = 0, xx = 0, xy = 0, yy = 0, xz = 0, yz = 0;
	float	a, b, det, s, c;
	int		i, n = 0;

	s = sin( DEG2RAD( angles[YAW] ) );
	c = cos( DEG2RAD( angles[YAW] ) );
	for ( i = 0; i < numBones && n < MAX_WHEELS; i++ ) {
		vec3_t	start, end;
		trace_t	tr;

		if ( Q_stricmpn( bones[i].name, "tag_wheel", 9 ) ) {
			continue;
		}
		VectorCopy( origin, start );
		start[0] += c * bones[i].wTrans[0] - s * bones[i].wTrans[1];
		start[1] += s * bones[i].wTrans[0] + c * bones[i].wTrans[1];
		start[2] += 80;		// over a rise under one end
		VectorCopy( start, end );
		end[2] -= 262144;
		trap_Trace( &tr, start, NULL, NULL, end, passEntityNum, contentMask );
		if ( tr.startsolid || tr.fraction >= 1.0f ) {
			continue;
		}
		x[n] = bones[i].wTrans[0];
		y[n] = bones[i].wTrans[1];
		z[n] = tr.endpos[2];
		mx += x[n];
		my += y[n];
		mz += z[n];
		n++;
	}
	if ( n < 3 ) {
		return;
	}
	mx /= n;
	my /= n;
	mz /= n;
	for ( i = 0; i < n; i++ ) {
		xx += ( x[i] - mx ) * ( x[i] - mx );
		xy += ( x[i] - mx ) * ( y[i] - my );
		yy += ( y[i] - my ) * ( y[i] - my );
		xz += ( x[i] - mx ) * ( z[i] - mz );
		yz += ( y[i] - my ) * ( z[i] - mz );
	}
	det = xx * yy - xy * xy;
	if ( det < 1.0f ) {
		return;		// the wheels are in a line
	}
	a = ( xz * yy - yz * xy ) / det;
	b = ( yz * xx - xz * xy ) / det;

	origin[2] = mz - a * mx - b * my;
	angles[PITCH] = -RAD2DEG( atan( a ) );
	angles[ROLL] = RAD2DEG( atan( b ) );
}

// the start of a file from the game's search path; returns the bytes read
static int ReadModelFile( const char *path, byte *buf ) {
	fileHandle_t	f = 0;
	int				len;

	len = trap_FS_FOpenFile( path, &f, FS_READ );
	len = Com_Clamp( 0, MAX_MODEL_READ, len );
	if ( len ) {
		trap_FS_Read( buf, len, f );
	}
	if ( f ) {
		trap_FS_FCloseFile( f );
	}
	return len;
}

void G_FitVehicleModelToGround( vec3_t origin, vec3_t angles, const char *model,
		int passEntityNum, int contentMask ) {
	static byte	buf[MAX_MODEL_READ];
	xmBone_t	bones[XMODEL_MAX_BONES];
	char		lods[XMODEL_MAX_LODS][MAX_QPATH];
	vec3_t		mins, maxs;
	xmR_t		r;
	int			len, numLods, numBones;

	len = ReadModelFile( model, buf );
	if ( len ) {
		xmR_init( &r, buf, len );
		if ( XModel_ReadLods( &r, lods, &numLods, mins, maxs ) ) {
			len = ReadModelFile( va( "xmodelparts/%s", lods[0] ), buf );
			numBones = len ? XModel_ReadParts( buf, len, bones, NULL, XMODEL_MAX_BONES ) : 0;
			if ( numBones > 0 ) {
				G_FitVehicleToGround( origin, angles, bones, numBones, passEntityNum, contentMask );
				return;
			}
		}
	}
	G_Printf( "WARNING: no skeleton for '%s', it stays level\n", model );
}
