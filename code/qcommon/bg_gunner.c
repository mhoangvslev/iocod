#include "q_shared.h"
#include "../game/bg_public.h"
#include "bg_turret.h"
#include "bg_gunner.h"

// The stock anim tree's rows and columns (animtrees/multiplayer.atr), in the
// order the engine numbers them: from the file's last line up
static const char	*rowNames[] = { "15up", "level", "15down" };
static const char	*standColumns[] =
	{ "45right", "30right", "15right", "forward", "15left", "30left", "45left" };
static const char	*proneColumns[] = { "40right", "20right", "forward", "20left", "40left" };

#define NUM_ROWS	ARRAY_LEN( rowNames )

typedef struct {
	vec3_t	offset;
	float	yaw;
} gunnerMove_t;

qboolean BG_GunnerPose( turretStance_t stance, qboolean firing, float yaw, float height,
		gunnerDelta_t delta, gunnerPose_t *out ) {
	qboolean		prone = stance == TURRET_PRONE;	// there are no crouched clips
	const char		**columns = prone ? proneColumns : standColumns;
	int				numColumns = prone ? ARRAY_LEN( proneColumns ) : ARRAY_LEN( standColumns );
	float			column, columnPart, rowPart = 0;
	float			rowHeight[NUM_ROWS];
	gunnerMove_t	rows[NUM_ROWS], move[2];
	char			names[NUM_ROWS][2][MAX_QPATH];
	int				left, row, i, j;

	column = numColumns * 0.5f - yaw / ( prone ? 20.0f : 15.0f );
	column = Com_Clamp( 0, numColumns - 1, column );
	left = (int)column;
	if ( left > numColumns - 2 ) {
		left = numColumns - 2;
	}
	columnPart = column - left;

	// each row, mixed across its two columns: its height is the clips' own
	for ( i = 0; i < NUM_ROWS; i++ ) {
		for ( j = 0; j < 2; j++ ) {
			Com_sprintf( names[i][j], sizeof( names[i][j] ), "pb_%sMG42gunner_%s_%s_%s",
				prone ? "prone" : "stand", firing ? "fire" : "aim", columns[left + j], rowNames[i] );
			if ( !delta( names[i][j], move[j].offset, &move[j].yaw ) ) {
				return qfalse;
			}
		}
		for ( j = 0; j < 3; j++ ) {
			rows[i].offset[j] = move[0].offset[j] + columnPart * ( move[1].offset[j] - move[0].offset[j] );
		}
		rows[i].yaw = move[0].yaw + columnPart * AngleSubtract( move[1].yaw, move[0].yaw );
		rowHeight[i] = rows[i].offset[2];
	}

	// the pair of rows the gunner's height falls between
	row = height < rowHeight[1] ? 0 : 1;
	if ( rowHeight[row + 1] != rowHeight[row] ) {
		rowPart = Com_Clamp( 0, 1, ( height - rowHeight[row] ) / ( rowHeight[row + 1] - rowHeight[row] ) );
	}

	for ( i = 0; i < 2; i++ ) {
		for ( j = 0; j < 2; j++ ) {
			Q_strncpyz( out->name[i * 2 + j], names[row + i][j], MAX_QPATH );
			out->weight[i * 2 + j] = ( i ? rowPart : 1 - rowPart ) * ( j ? columnPart : 1 - columnPart );
		}
	}
	for ( j = 0; j < 3; j++ ) {
		out->offset[j] = rows[row].offset[j] + rowPart * ( rows[row + 1].offset[j] - rows[row].offset[j] );
	}
	out->yaw = rows[row].yaw + rowPart * AngleSubtract( rows[row + 1].yaw, rows[row].yaw );
	return qtrue;
}
