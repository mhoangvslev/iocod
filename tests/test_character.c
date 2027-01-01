// The look of another player, from the server's string to the parts to draw
#include "q_shared.h"
#include "bg_character.h"
#include "test.h"

static void Add( character_t *ch, int model, const char *tag ) {
	characterPart_t *part = &ch->parts[ch->numParts++];

	part->model = model;
	Q_strncpyz( part->tag, tag, sizeof( part->tag ) );
}

int main( void ) {
	character_t	in, out;
	char		text[MAX_INFO_STRING];
	char		small[8];
	int			i;

	// a body, a head merged by bone name and a weapon on a tag
	memset( &in, 0, sizeof( in ) );
	Add( &in, 3, "" );
	Add( &in, 4, "" );
	Add( &in, 7, "tag_weapon_right" );
	BG_CharacterEncode( &in, text, sizeof( text ) );
	CHECK( !strcmp( text, "3 4 7:tag_weapon_right" ) );
	CHECK( BG_CharacterDecode( text, &out ) );
	CHECK( out.numParts == 3 );
	CHECK( out.parts[0].model == 3 && !out.parts[0].tag[0] );
	CHECK( out.parts[2].model == 7 && !strcmp( out.parts[2].tag, "tag_weapon_right" ) );

	// no model means no character
	CHECK( !BG_CharacterDecode( "", &out ) );
	CHECK( out.numParts == 0 );
	CHECK( !BG_CharacterDecode( "0", &out ) );

	// bad and out of range indices are left out
	CHECK( BG_CharacterDecode( "5 -1 x 999999 6", &out ) );
	CHECK( out.numParts == 2 && out.parts[1].model == 6 );

	// never more parts than fit
	text[0] = '\0';
	for ( i = 0; i < CHARACTER_MAX_PARTS + 5; i++ ) {
		Q_strcat( text, sizeof( text ), "2 " );
	}
	CHECK( BG_CharacterDecode( text, &out ) );
	CHECK( out.numParts == CHARACTER_MAX_PARTS );

	// a short buffer holds whole parts only
	BG_CharacterEncode( &in, small, sizeof( small ) );
	CHECK( !strcmp( small, "3 4" ) );

	// the weapon's name and class travel with it, for the animation to choose
	Q_strncpyz( in.weapon, "kar98k_mp", sizeof( in.weapon ) );
	Q_strncpyz( in.weaponClass, "rifle", sizeof( in.weaponClass ) );
	BG_CharacterEncode( &in, text, sizeof( text ) );
	CHECK( !strcmp( text, "3 4 7:tag_weapon_right @kar98k_mp:rifle" ) );
	CHECK( BG_CharacterDecode( text, &out ) );
	CHECK( out.numParts == 3 );
	CHECK( !strcmp( out.weapon, "kar98k_mp" ) );
	CHECK( !strcmp( out.weaponClass, "rifle" ) );

	return TEST_RESULT();
}
