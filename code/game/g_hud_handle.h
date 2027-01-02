// How a script's HUD element names its slot: the slot and how often it has
// been given out, so that a destroyed element's is not taken for its successor.
#ifndef G_HUD_HANDLE_H
#define G_HUD_HANDLE_H

#define HUD_SLOT_BITS	8

// hands out the slot anew
static ID_INLINE int G_HudHandle( int *uses, int slot ) {
	uses[slot] = ( uses[slot] + 1 ) & 0x7fffff;
	return ( uses[slot] << HUD_SLOT_BITS ) | ( slot + 1 );
}

// the slot a handle still names, or -1
static ID_INLINE int G_HudHandleSlot( const int *uses, int numSlots, int handle ) {
	int	slot = ( handle & ( ( 1 << HUD_SLOT_BITS ) - 1 ) ) - 1;

	return slot >= 0 && slot < numSlots && uses[slot] == handle >> HUD_SLOT_BITS ? slot : -1;
}

#endif
