// What another player is made of, as the server publishes it in CS_CHARACTERS
#ifndef BG_CHARACTER_H
#define BG_CHARACTER_H

// the body, the script's attachments and the weapon
#define CHARACTER_MAX_PARTS		18
#define CHARACTER_MAX_TAG		32

typedef struct {
	int		model;					// index into CS_MODELS, never 0
	char	tag[CHARACTER_MAX_TAG];	// bone it hangs on, empty to merge by bone name
} characterPart_t;

typedef struct {
	int				numParts;		// parts[0] is the body
	characterPart_t	parts[CHARACTER_MAX_PARTS];
	char			weapon[CHARACTER_MAX_TAG];		// weapon file in hand, or empty
	char			weaponClass[CHARACTER_MAX_TAG];	// its weaponClass
} character_t;

// "3 4 7:tag_weapon_right @kar98k_mp:rifle"
void		BG_CharacterEncode( const character_t *ch, char *out, int outSize );
qboolean	BG_CharacterDecode( const char *text, character_t *ch );

#endif
