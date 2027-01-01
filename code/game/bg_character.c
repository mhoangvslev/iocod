// What another player is made of, as the server publishes it in CS_CHARACTERS.
// The server writes it from what the stock character scripts attached; cgame
// reads it back.  One word per model: "<CS_MODELS index>[:<tag>]".
#include "../qcommon/q_shared.h"
#include "bg_character.h"

void BG_CharacterEncode( const character_t *ch, char *out, int outSize ) {
	char	word[CHARACTER_MAX_TAG + 16];
	int		i;

	out[0] = '\0';
	for ( i = 0; i < ch->numParts; i++ ) {
		const characterPart_t *part = &ch->parts[i];

		Com_sprintf( word, sizeof( word ), "%s%i%s%s", i ? " " : "", part->model,
			part->tag[0] ? ":" : "", part->tag );
		// a cut word would name another model or tag
		if ( strlen( out ) + strlen( word ) >= (size_t)outSize ) {
			return;
		}
		Q_strcat( out, outSize, word );
	}
}

qboolean BG_CharacterDecode( const char *text, character_t *ch ) {
	memset( ch, 0, sizeof( *ch ) );

	while ( *text && ch->numParts < CHARACTER_MAX_PARTS ) {
		characterPart_t	*part = &ch->parts[ch->numParts];
		char			word[CHARACTER_MAX_TAG + 16];
		char			*tag;
		int				len = 0;

		while ( *text == ' ' ) {
			text++;
		}
		while ( *text && *text != ' ' ) {
			if ( len < (int)sizeof( word ) - 1 ) {
				word[len++] = *text;
			}
			text++;
		}
		word[len] = '\0';

		tag = strchr( word, ':' );
		if ( tag ) {
			*tag++ = '\0';
		}
		part->model = atoi( word );
		if ( part->model <= 0 || part->model >= MAX_MODELS ) {
			continue;
		}
		Q_strncpyz( part->tag, tag ? tag : "", sizeof( part->tag ) );
		ch->numParts++;
	}

	return ch->numParts > 0;
}
