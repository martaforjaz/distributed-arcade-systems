#ifndef REMOTE_CHAR_H
#define REMOTE_CHAR_H

#define WINDOW_SIZE 20 
#define ALIEN_WINDOW_SIZE 16
#define MAX_ALIENS 50
#define MAX_PLAYERS 8
#define GAME_STATE_MSG_SIZE 4098

// declaration the struct corresponding to the exchanged messages
typedef enum direction_t { UP, DOWN, LEFT, RIGHT } direction_t;

//game-server structs

typedef struct {
	char id;       // Alien id
    int x, y;      // Position coordinates
	int alive;		// Alive flag 
} alien_t;

typedef struct {
    char id;       // Astronaut id
    int x, y;      // Position coordinates
    int score;     // Astronaut score
	int stunned;	// Stun flag
	time_t stun_time;  // Add this to track when the stun started
	time_t last_zap_time;
} astronaut_t;

//astronaut-client structs
typedef struct remote_char_t{
	int type;    // 0 for connection, 1 for movement, 2 for zapping, 3 for disconnect, 4 for alien
	direction_t direction; // Movement direction (used if type == 1)
	char ch;         // Character to control
	int score;
	alien_t aliens[MAX_ALIENS];
} remote_char_t;

typedef struct {
    char game_state_str[GAME_STATE_MSG_SIZE];  // The string format for old clients
    int num_aliens;                            // Number of alive aliens
    alien_t aliens[MAX_ALIENS];                // The array of aliens for new clients
} broadcast_message_t;

typedef struct {
    WINDOW *game_win;
    WINDOW *score_win;
    void *subscriber;
} display_args_t;

typedef struct {
    char astronaut_id;
    void *requester;
} input_args_t;

#endif
