#include <ncurses.h>
#include <zmq.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <assert.h>
#include <unistd.h>
#include <time.h>
#include <pthread.h>
#include "../remote-char.h"
#include "../space-high-scores.pb-c.h"


astronaut_t astronauts[MAX_PLAYERS];
alien_t aliens[MAX_ALIENS];
int num_astronauts = 0;
int num_aliens = MAX_ALIENS;
pthread_mutex_t aliens_mutex = PTHREAD_MUTEX_INITIALIZER;
void *score_publisher = NULL;
int aliens_moved;
int server_running = 1;
time_t last_alien_kill = 0;

WINDOW *game_win = NULL;
WINDOW *score_win = NULL;

// Define corner positions (16 positions in total)
int corner_positions[16][2] = {
    {0, 0}, {0, 1}, {0, 18}, {0, 19},
    {1, 0}, {1, 1}, {1, 18}, {1, 19},
    {18, 0}, {18, 1}, {18, 18}, {18, 19},
    {19, 0}, {19, 1}, {19, 18}, {19, 19}
};

// Function to check if a position is a corner
int is_corner_position(int x, int y) {
    for (int i = 0; i < 16; i++) {
        if (corner_positions[i][0] == x && corner_positions[i][1] == y) {
            return 1;  // It is a corner
        }
    }
    return 0;  // It is not a corner
}

void update_display(WINDOW *game_win) {
    pthread_mutex_lock(&aliens_mutex); // Lock before accessing aliens array
    
    werase(game_win);
    box(game_win, 0, 0);

    
    // Draw aliens
    for (int i = 0; i < MAX_ALIENS; i++) {
        if (aliens[i].alive) {
            mvwaddch(game_win, aliens[i].y, aliens[i].x, aliens[i].id);
        }
    }
    

    // Draw astronauts
    for (int i = 0; i < MAX_PLAYERS; i++) {
        if (astronauts[i].id != '\0') { // Only draw if the slot is occupied
            mvwaddch(game_win, astronauts[i].y, astronauts[i].x, astronauts[i].id | A_BOLD);
        }
    }
    pthread_mutex_unlock(&aliens_mutex); // Unlock after accessing aliens array
    wrefresh(game_win);
}

void update_score_window(WINDOW *score_win) {
    // Clear score area
    for (int i = 2; i < WINDOW_SIZE-1; i++) {
        mvwhline(score_win, i, 1, ' ', WINDOW_SIZE-2);
    }
    
    // Redraw box and title
    box(score_win, 0, 0);
    mvwprintw(score_win, 1, 2, "SCORE");
    
    // Update all player scores
    for (int i = 0; i < MAX_PLAYERS; i++) {
        if (astronauts[i].id != '\0') {
            mvwprintw(score_win, 2 + (astronauts[i].id - 'A'), 2, 
                     "%c - %d", astronauts[i].id, astronauts[i].score);
        }
    }
    wrefresh(score_win);
}

// Updates the broadcast_game_state to include zap information
void broadcast_game_state(void *publisher, char direction, int zap_x, int zap_y) {
   broadcast_message_t message;
   int offset = 0;

   // Astronauts
   offset += snprintf(message.game_state_str + offset, GAME_STATE_MSG_SIZE - offset, "ASTRONAUTS: ");
   for (int i = 0; i < MAX_PLAYERS; i++) {
       if (astronauts[i].id != '\0') {
           offset += snprintf(message.game_state_str + offset, GAME_STATE_MSG_SIZE - offset, 
                   "%c %d %d %d ", astronauts[i].id, astronauts[i].x, astronauts[i].y, astronauts[i].score);
       }
   }

   // Aliens
   offset += snprintf(message.game_state_str + offset, GAME_STATE_MSG_SIZE - offset, "ALIENS: ");
   pthread_mutex_lock(&aliens_mutex);
   message.num_aliens = 0;
   for (int i = 0; i < MAX_ALIENS; i++) {
       if (aliens[i].alive) {
           offset += snprintf(message.game_state_str + offset, GAME_STATE_MSG_SIZE - offset, 
                   "%d %d ", aliens[i].x, aliens[i].y);
           message.aliens[message.num_aliens++] = aliens[i];
       }
   }
   pthread_mutex_unlock(&aliens_mutex);

   // Zaps
   if (direction != '\0') {
       offset += snprintf(message.game_state_str + offset, GAME_STATE_MSG_SIZE - offset, 
               "ZAPS: %c %d %d", direction, zap_x, zap_y);
   }

   zmq_send(publisher, &message, sizeof(broadcast_message_t), 0);
}

void initialize_aliens() {
    for (int i = 0; i < MAX_ALIENS; i++) {
        aliens[i].id = '*';
        aliens[i].x = 3 + (rand() % (ALIEN_WINDOW_SIZE - 1));
        aliens[i].y = 3 + (rand() % (ALIEN_WINDOW_SIZE - 1));
        aliens[i].alive = 1;
    }
}

void move_aliens(WINDOW *game_win) {
    pthread_mutex_lock(&aliens_mutex);  // Lock the aliens array

    // Move aliens and update their positions
    for (int i = 0; i < MAX_ALIENS; i++) {
        if (aliens[i].alive) {
            aliens[i].x += (rand() % 3) - 1;
            aliens[i].y += (rand() % 3) - 1;

            // Restrict movement within central square
            if (aliens[i].x < 2) aliens[i].x = 2;
            if (aliens[i].x > 17) aliens[i].x = 17;
            if (aliens[i].y < 2) aliens[i].y = 2;
            if (aliens[i].y > 17) aliens[i].y = 17;
        }
    }

    pthread_mutex_unlock(&aliens_mutex);  // Unlock the aliens array

    // Redraw the entire game window
    update_display(game_win);
}

void add_astronaut(remote_char_t *msg, WINDOW *game_win, WINDOW *score_win) {

    if (num_astronauts >= MAX_PLAYERS) {
        msg->ch = '\0'; // No space available
        return;
    }

    // Find the first free slot in the astronauts array
    int free_slot_index = -1;
    for (int i = 0; i < MAX_PLAYERS; i++) {
        if (astronauts[i].id == '\0') { // Check if the slot is free
            free_slot_index = i;
            break;
        }
    }

    if (free_slot_index == -1) {
        msg->ch = '\0'; // Shouldn't happen, but just in case
        return;
    }

    // Calculate the corresponding letter for the free slot
    char assigned_id = 'A' + free_slot_index;

    // Assign position and region constraints based on the letter
    int initial_x, initial_y;
    switch (assigned_id) {
        case 'A': // Most left column
            initial_x = 0; initial_y = WINDOW_SIZE / 2;
            break;
        case 'H': // Second column
            initial_x = 1; initial_y = WINDOW_SIZE / 2;
            break;
        case 'D': // Second-to-last column
            initial_x = WINDOW_SIZE - 2; initial_y = WINDOW_SIZE / 2;
            break;
        case 'F': // Right-most column
            initial_x = WINDOW_SIZE-1; initial_y = WINDOW_SIZE / 2;
            break;
        case 'E': // Top-most row
            initial_x = WINDOW_SIZE / 2; initial_y = 0;
            break;
        case 'G': // Second row from top
            initial_x = WINDOW_SIZE / 2; initial_y = 1;
            break;
        case 'B': // Second-to-last row
            initial_x = WINDOW_SIZE / 2; initial_y = WINDOW_SIZE - 2;
            break;
        case 'C': // Bottom-most row
            initial_x = WINDOW_SIZE / 2; initial_y = WINDOW_SIZE-1;
            break;
    }

    // Assign astronaut details to the free slot
    astronauts[free_slot_index].id = assigned_id;
    astronauts[free_slot_index].x = initial_x;
    astronauts[free_slot_index].y = initial_y;
    astronauts[free_slot_index].score = 0;
    num_astronauts++;

    // Update the message with the assigned ID
    msg->ch = assigned_id;

    // Update the display immediately
    mvwaddch(game_win, initial_y, initial_x, assigned_id | A_BOLD);
    wrefresh(game_win);
    update_score_window(score_win);
}

// Function to mark an astronaut slot as free by ID
void remove_astronaut(char id, WINDOW *game_win, WINDOW *score_win) {
    for (int i = 0; i < MAX_PLAYERS; i++) {
        if (astronauts[i].id == id) {
            // Clear the astronaut from the game window
            mvwaddch(game_win, astronauts[i].y, astronauts[i].x, ' ');
            wrefresh(game_win);
            
            // Mark the slot as free by setting ID to '\0'
            astronauts[i].id = '\0';
            astronauts[i].score = 0;  // Reset the score as the astronaut is no longer active
            astronauts[i].stunned = 0; // Reset stunned status
            astronauts[i].last_zap_time = 0;  // Reset last zap time
            astronauts[i].stun_time = 0; // Reset stun time
            update_score_window(score_win);

            num_astronauts--; // Decrease the active astronaut count
            break;
        }
    }
}

// Function to broadcast scores
void broadcast_scores() {
   Spacegame__ScoreUpdate update = SPACEGAME__SCORE_UPDATE__INIT;
   Spacegame__PlayerScore **scores = malloc(sizeof(Spacegame__PlayerScore*) * MAX_PLAYERS);
   int score_count = 0;
   
   for (int i = 0; i < MAX_PLAYERS; i++) {
       if (astronauts[i].id != '\0') {
           scores[score_count] = malloc(sizeof(Spacegame__PlayerScore));
           spacegame__player_score__init(scores[score_count]);
           scores[score_count]->id = malloc(2);
           snprintf(scores[score_count]->id, 2, "%c", astronauts[i].id);
           scores[score_count]->score = astronauts[i].score;
           score_count++;
       }
   }
   
   update.n_scores = score_count;
   update.scores = scores;
   
   size_t len = spacegame__score_update__get_packed_size(&update);
   uint8_t *buf = malloc(len);
   spacegame__score_update__pack(&update, buf);
   
   // Send score update even with zero scores to trigger cleanup
   zmq_send(score_publisher, buf, len, 0);
   
   for (int i = 0; i < score_count; i++) {
       free(scores[i]->id);
       free(scores[i]);
   }
   free(scores);
   free(buf);
}

// Function for zap
void zap_line(remote_char_t *msg, astronaut_t *astronaut, void *publisher, WINDOW *game_win) {
    time_t current_time = time(NULL);
    
    if (difftime(current_time, astronaut->last_zap_time) < 3) {
        return;
    }

    astronaut->last_zap_time = current_time;
    int start_x = astronaut->x;
    int start_y = astronaut->y;
    char direction;

    // Determine zap direction based on astronaut ID
    if (astronaut->id == 'A' || astronaut->id == 'H' || astronaut->id == 'F' || astronaut->id == 'D') {
        direction = 'H';  // Horizontal zap
    } else if (astronaut->id == 'E' || astronaut->id == 'G' || astronaut->id == 'B' || astronaut->id == 'C') {
        direction = 'V';  // Vertical zap
    } else {
        return;
    }

    // Broadcast the zap effect
    broadcast_game_state(publisher, direction, start_x, start_y);

    // Draw the zap effect on the game window (using mvwaddch)
    if (direction == 'H') { // Horizontal zap
        for (int x = 0; x < WINDOW_SIZE; x++) {
            if (x == start_x || (mvwinch(game_win, start_y, x) & A_CHARTEXT) != ' ') 
                continue; // Skip the astronaut's position
            mvwaddch(game_win, start_y, x, '-');
        }
       
    }
    else if (direction == 'V') { // Vertical zap
        for (int y = 0; y < WINDOW_SIZE; y++) {
            if (y == start_x || (mvwinch(game_win, y, start_x) & A_CHARTEXT) != ' ')
                continue;
            mvwaddch(game_win, y, start_x, '|');
        }
    }

    // Refresh the window to update the display
    wrefresh(game_win);

    pthread_mutex_lock(&aliens_mutex);
    // Check for collisions and update score
    if (direction == 'H') {
        for (int i = 0; i < MAX_ALIENS; i++) {
            if (aliens[i].alive && aliens[i].y == start_y) {
                aliens[i].alive = 0;
                astronaut->score++;
                broadcast_scores();
                last_alien_kill = time(NULL);
                
            }
        }
        // Check for astronaut stuns
        for (int j = 0; j < MAX_PLAYERS; j++) {
            if (astronauts[j].id != '\0' && astronauts[j].id != astronaut->id && 
                astronauts[j].y == start_y) {
                astronauts[j].stunned = 1;
                astronauts[j].stun_time = time(NULL);
            }
        }
    }
    else if (direction == 'V') {
        for (int i = 0; i < MAX_ALIENS; i++) {
            if (aliens[i].alive && aliens[i].x == start_x) {
                aliens[i].alive = 0;
                astronaut->score++;
                broadcast_scores();
                last_alien_kill = time(NULL);
            }
        }
        // Check for astronaut stuns
        for (int j = 0; j < MAX_PLAYERS; j++) {
            if (astronauts[j].id != '\0' && astronauts[j].id != astronaut->id && 
                astronauts[j].x == start_x) {
                astronauts[j].stunned = 1;
                astronauts[j].stun_time = time(NULL);
            }
        }
    }
    pthread_mutex_unlock(&aliens_mutex);

    // Update message score
    msg->score = astronaut->score;

    usleep(500000); // Show zap effect for 0.5 seconds

    // Clear zap effect by broadcasting normal state
    broadcast_game_state(publisher, '\0', 0, 0);
}

// Function to check if the astronaut is stunned and if the stun duration has expired
int is_stunned(astronaut_t *astronaut) {
    if (astronaut->stunned) {
        time_t current_time = time(NULL);  // Get current time
        double seconds_stunned = difftime(current_time, astronaut->stun_time);  // Calculate stun duration

        // If the player has been stunned for 10 seconds or more, they are no longer stunned
        if (seconds_stunned >= 10) {
            astronaut->stunned = 0;  // Reset stun status
            astronaut->stun_time = 0; // Reset stun time
            return 0; // No longer stunned
        }
        return 1; // Still stunned
    }
    return 0; // Not stunned
}

void check_alien_regeneration() {
    time_t current_time = time(NULL);
    pthread_mutex_lock(&aliens_mutex);
    
    // If no alien was killed in last 10 seconds
    if (difftime(current_time, last_alien_kill) >= 10) {
        // Count dead aliens
        int dead_count = 0;
        for (int i = 0; i < MAX_ALIENS; i++) {
            if (!aliens[i].alive) {
                dead_count++;
            }
        }
        
        // Calculate 10% of total population
        int to_regenerate = (MAX_ALIENS * 0.1);
        if (to_regenerate == 0) to_regenerate = 1;
        
        // Regenerate up to 10% or all dead ones
        int regenerated = 0;
        for (int i = 0; i < MAX_ALIENS && regenerated < to_regenerate && regenerated < dead_count; i++) {
            if (!aliens[i].alive) {
                aliens[i].alive = 1;
                aliens[i].x = 3 + (rand() % (ALIEN_WINDOW_SIZE - 1));
                aliens[i].y = 3 + (rand() % (ALIEN_WINDOW_SIZE - 1));
                regenerated++;
            }
        }
         // Reset timer after regeneration
        if (regenerated > 0) {
            last_alien_kill = current_time;
        }
    }
    
    pthread_mutex_unlock(&aliens_mutex);
}

/********************
 *                  *
 *     THREADS      *     
 *                  * 
 ********************/

// Updates alien movement thread to broadcast state changes
void *alien_movement_thread(void *arg) {
    void *publisher = arg;
    while (1) {
        sleep(1);  // Move every second
        move_aliens(game_win);
        check_alien_regeneration();
        // Broadcast the updated game state
        broadcast_game_state(publisher, '\0', 0, 0);
    }
    return NULL;
}

// Function for keyboard input handling
void *keyboard_handler(void *arg) {
    while (server_running) {

        int ch = getch();
        if (ch == 'q' || ch == 'Q') {
            server_running = 0;
            break;
        }
    }
    return NULL;
}

/********************************************
 *                                          *
 *                MAIN                      *
 *                                          *
 ********************************************/
int main() {
    printf("Starting the game server...\n");
    srand(time(NULL));

    // Initialize ZMQ context and sockets
    void *context = zmq_ctx_new();
    void *server_socket = zmq_socket(context, ZMQ_REP);
    void *publisher = zmq_socket(context, ZMQ_PUB);
    score_publisher = zmq_socket(context, ZMQ_PUB);
    
    
    
    zmq_bind(server_socket, "tcp://*:5558");
    zmq_bind(publisher, "tcp://*:5556");
    zmq_bind(score_publisher, "tcp://*:5559");

    // Initialize ncurses
    initscr();
    cbreak();
    keypad(stdscr, TRUE);
    noecho();

    // Create game windows
    game_win = newwin(WINDOW_SIZE, WINDOW_SIZE, 0, 0);
    score_win = newwin(WINDOW_SIZE, WINDOW_SIZE, 0, WINDOW_SIZE + 1);
    box(game_win, 0, 0);
    box(score_win, 0, 0);
    mvwprintw(score_win, 1, 2, "SCORE");
    wrefresh(game_win);
    wrefresh(score_win);

    // Initialize aliens
    initialize_aliens();
    update_display(game_win);
    last_alien_kill = time(NULL);
    
    // Start keyboard handling thread
    pthread_t keyboard_thread;
    if (pthread_create(&keyboard_thread, NULL, keyboard_handler, NULL) != 0) {
        perror("Failed to create keyboard handler thread");
        exit(EXIT_FAILURE);
    }

    // Start alien movement thread
    pthread_t alien_thread;
    if (pthread_create(&alien_thread, NULL, alien_movement_thread, publisher) != 0) {
        perror("Failed to create alien movement thread");
        exit(EXIT_FAILURE);
    }

    while (server_running) {
        remote_char_t receive_msg;
        update_display(game_win);
        zmq_recv(server_socket, &receive_msg, sizeof(receive_msg), 0);
        
        if (receive_msg.type == 0) { // Connection request
            if (num_astronauts < MAX_PLAYERS) {
                add_astronaut(&receive_msg, game_win, score_win);
                zmq_send(server_socket, &receive_msg, sizeof(receive_msg), 0);
                if (receive_msg.ch != '\0') {
                    broadcast_game_state(publisher, '\0', 0, 0);
                }
            } else {
                receive_msg.ch = '\0'; // Maximum capacity
                zmq_send(server_socket, &receive_msg, sizeof(receive_msg), 0);
            }
            update_display(game_win);
        }
        else if (receive_msg.type == 3) { // Disconnect request
            remove_astronaut(receive_msg.ch, game_win, score_win);
            zmq_send(server_socket, &receive_msg, sizeof(receive_msg), 0);
            broadcast_game_state(publisher, '\0', 0, 0);
            update_display(game_win);
        }
        else if (receive_msg.type == 2) { // Zap request
            int i = receive_msg.ch - 'A';
            if (i >= 0 && i < MAX_PLAYERS && astronauts[i].id == receive_msg.ch) {
                if (!is_stunned(&astronauts[i])) {
                    // Save old score to check if it changed
                    int old_score = astronauts[i].score;
                    
                    zap_line(&receive_msg, &astronauts[i], publisher, game_win);
                    
                    // Check if score changed and update score window
                    if (old_score != astronauts[i].score) {
                        update_display(game_win);
                        mvwprintw(score_win, 2 + (astronauts[i].id - 'A'), 2, "%c - %d", 
                                astronauts[i].id, astronauts[i].score);
                        wrefresh(score_win);
                        broadcast_game_state(publisher, '\0', 0, 0);
                    }
                }
                receive_msg.score = astronauts[i].score;
                zmq_send(server_socket, &receive_msg, sizeof(receive_msg), 0);
            }
        }
        else if (receive_msg.type == 1) { // Movement request
            update_display(game_win);
            int i = receive_msg.ch - 'A';
    
            if (i >= 0 && i < MAX_PLAYERS && astronauts[i].id == receive_msg.ch) {
                if (!is_stunned(&astronauts[i])) {
                    int new_x = astronauts[i].x;
                    int new_y = astronauts[i].y;

                    if (astronauts[i].id == 'A' || astronauts[i].id == 'H' || 
                        astronauts[i].id == 'F' || astronauts[i].id == 'D') {
                        // These astronauts can only move up or down
                        if (receive_msg.direction == UP) new_y--;
                        else if (receive_msg.direction == DOWN) new_y++;
                    }
                    else if (astronauts[i].id == 'E' || astronauts[i].id == 'G' || 
                             astronauts[i].id == 'B' || astronauts[i].id == 'C') {
                        // These astronauts can only move left or right
                        if (receive_msg.direction == LEFT) new_x--;
                        else if (receive_msg.direction == RIGHT) new_x++;
                    }

                    // Ensure movement stays within bounds
                    new_x = new_x < 0 ? 0 : new_x;
                    new_x = new_x >= WINDOW_SIZE ? WINDOW_SIZE - 1 : new_x;
                    new_y = new_y < 0 ? 0 : new_y;
                    new_y = new_y >= WINDOW_SIZE ? WINDOW_SIZE - 1 : new_y;

                    if (!is_corner_position(new_x, new_y)) {
                        astronauts[i].x = new_x;
                        astronauts[i].y = new_y;
                        update_display(game_win);
                        broadcast_game_state(publisher, '\0', 0, 0);
                    }
                }
                zmq_send(server_socket, &receive_msg, sizeof(receive_msg), 0);
            }
        }

        if (aliens_moved) {
            update_display(game_win);
            broadcast_game_state(publisher, '\0', 0, 0);
            aliens_moved = 0;
        }
    }

    // Send shutdown message to clients
    broadcast_message_t shutdown_msg;
    snprintf(shutdown_msg.game_state_str, GAME_STATE_MSG_SIZE, "SHUTDOWN");
    zmq_send(publisher, &shutdown_msg, sizeof(broadcast_message_t), 0);

    // Disconnect all astronauts
    for (int i = 0; i < MAX_PLAYERS; i++) {
        if (astronauts[i].id != '\0') {
            remove_astronaut(astronauts[i].id, game_win, score_win);
            broadcast_scores(); // Update scores one final time
        }
    }

    // Cleanup
    pthread_cancel(keyboard_thread);
    pthread_join(keyboard_thread, NULL);
    pthread_cancel(alien_thread);
    pthread_join(alien_thread, NULL);
    zmq_close(server_socket);
    zmq_close(publisher);
    zmq_ctx_destroy(context);
    delwin(game_win);
    delwin(score_win);
    endwin();

    printf("Server shutdown.\n");
    return 0;
}