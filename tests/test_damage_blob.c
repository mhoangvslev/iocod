/* When the blob drawn over the view of a player who is hurt shows */
#include "test.h"
#include "q_shared.h"
#include "../cgame/cg_blob.h"

int main(void) {
	CHECK(CG_DamageBlobShows(1, 5.0f, 100, 500));
	CHECK(!CG_DamageBlobShows(1, 0.0f, 100, 500));
	CHECK(!CG_DamageBlobShows(1, 5.0f, 0, 500));
	CHECK(!CG_DamageBlobShows(1, 5.0f, 500, 500));
	// without its shader the sprite is a grey square over the whole view
	CHECK(!CG_DamageBlobShows(0, 5.0f, 100, 500));
	return TEST_RESULT();
}
