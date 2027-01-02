// A destroyed HUD element's slot is given out again, and a script that still
// holds the old element must not write to the new one
#include "q_shared.h"
#include "g_hud_handle.h"
#include "test.h"

int main( void ) {
	int	uses[4] = { 0 };
	int	old, fresh;

	old = G_HudHandle( uses, 2 );
	CHECK( G_HudHandleSlot( uses, 4, old ) == 2 );
	fresh = G_HudHandle( uses, 2 );		// destroyed and given out again
	CHECK( G_HudHandleSlot( uses, 4, fresh ) == 2 );
	CHECK( G_HudHandleSlot( uses, 4, old ) == -1 );
	CHECK( G_HudHandleSlot( uses, 4, 0 ) == -1 );		// no element at all
	return TEST_RESULT();
}
