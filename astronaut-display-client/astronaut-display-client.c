#include <ncurses.h>
#include <zmq.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <pthread.h>
#include <errno.h>
#include <unistd.h>
#include "../remote-char.h"

pthread_mutex_t display_mutex = PTHREAD_MUTEX_INITIALIZER;
int should_terminate = 0;
WINDOW *game_win = NULL;
WINDOW *score_win = NULL;


void *update_display_from_server(void *args) {
   display_args_t *display_args = (display_args_t *)args;
   WINDOW *game_win = display_args->game_win;
   WINDOW *score_win = display_args->score_win;
   void *subscriber = display_args->subscriber;
   broadcast_message_t message;
   char *token;
   char *rest;

    while (!should_terminate) {
        int received = zmq_recv(subscriber, &message, sizeof(broadcast_message_t), 0);
        if (received == -1) continue;

        // Check for shutdown message
        if (strstr(message.game_state_str, "SHUTDOWN") != NULL) {
            should_terminate = 1;
            break;
        }
        pthread_mutex_lock(&display_mutex);

       // Clear windows
       werase(game_win);
       werase(score_win);
       box(game_win, 0, 0);
       box(score_win, 0, 0);
       mvwprintw(score_win, 1, 2, "SCORE");

       // Parse game state string
       rest = message.game_state_str;
       token = strtok_r(rest, " ", &rest);

       while (token != NULL) {
            // Draw aliens directly from struct array
            
            if (strcmp(token, "ZAPS:") == 0) {
                token = strtok_r(NULL, " ", &rest);
                if (!token) break;
                char direction = token[0];
                    
                token = strtok_r(NULL, " ", &rest);
                if (!token) break;
                int x = atoi(token);
                    
                token = strtok_r(NULL, " ", &rest);
                if (!token) break;
                int y = atoi(token);

                if (direction == 'H') {
                    for (int i = 0; i < WINDOW_SIZE; i++) {
                        chtype ch = mvwinch(game_win, y, i) & A_CHARTEXT;
                        if (ch != '*' && (ch < 'A' || ch > 'Z')) {
                            if (y >= 0 && y < WINDOW_SIZE && i >= 0 && i < WINDOW_SIZE) {
                                mvwaddch(game_win, y, i, '-');
                            }
                        }
                    }
                } 
                else if (direction == 'V') {
                    for (int i = 0; i < WINDOW_SIZE; i++) {
                        chtype ch = mvwinch(game_win, i, x) & A_CHARTEXT;
                        if (ch != '*' && (ch < 'A' || ch > 'Z')) {
                            if (i >= 0 && i < WINDOW_SIZE && x >= 0 && x < WINDOW_SIZE) {
                                mvwaddch(game_win, i, x, '|');
                            }
                        }
                    }
                }
            }
            else if (strcmp(token, "ASTRONAUTS:") == 0) {
                while ((token = strtok_r(NULL, " ", &rest))) {
                    if (strcmp(token, "ALIENS:") == 0) break;
                        
                    char id = token[0];
                        
                    token = strtok_r(NULL, " ", &rest);
                    if (!token) break;
                    int x = atoi(token);
                        
                    token = strtok_r(NULL, " ", &rest);
                    if (!token) break;
                    int y = atoi(token);
                        
                    token = strtok_r(NULL, " ", &rest);
                    if (!token) break;
                    int score = atoi(token);

                    mvwaddch(game_win, y, x, id | A_BOLD);
                    mvwprintw(score_win, 2 + (id - 'A'), 2, "%c - %d", id, score);
                }
            }
            token = strtok_r(NULL, " ", &rest);
            
            for (int i = 0; i < MAX_ALIENS; i++) {
                if (message.aliens[i].alive) {
                    mvwaddch(game_win, message.aliens[i].y, message.aliens[i].x, '*');
                }
            }

        }

       wrefresh(game_win);
       wrefresh(score_win);
       pthread_mutex_unlock(&display_mutex);
   }
   return NULL;
}

void *handle_input(void *args) {
    input_args_t *input_args = (input_args_t *)args;
    char astronaut_id = input_args->astronaut_id;
    void *requester = input_args->requester;
    
    remote_char_t message = {0, 0, astronaut_id};
    int ch;

    while (!should_terminate) {
        pthread_mutex_lock(&display_mutex);
        ch = getch();
        pthread_mutex_unlock(&display_mutex);

        if (ch == ERR) continue;

        if (ch == 'q' || ch == 'Q') {
            should_terminate = 1;
            break;
        }

        message.type = 0;

        switch (ch) {
            case KEY_UP:    message.type = 1; message.direction = UP; break;
            case KEY_DOWN:  message.type = 1; message.direction = DOWN; break;
            case KEY_LEFT:  message.type = 1; message.direction = LEFT; break;
            case KEY_RIGHT: message.type = 1; message.direction = RIGHT; break;
            case ' ':       message.type = 2; break;  // Zap command
            default: continue;
        }

        zmq_send(requester, &message, sizeof(message), 0);
        zmq_recv(requester, &message, sizeof(message), 0);
    }

    // Send disconnect message
    message.type = 3;
    zmq_send(requester, &message, sizeof(message), 0);
    zmq_recv(requester, &message, sizeof(message), 0);
    
    return NULL;
}

int main() {
    void *context = zmq_ctx_new();
    void *requester = zmq_socket(context, ZMQ_REQ);
    void *subscriber = zmq_socket(context, ZMQ_SUB);
    
    zmq_connect(requester, "tcp://localhost:5558");
    zmq_connect(subscriber, "tcp://localhost:5556");
    zmq_setsockopt(subscriber, ZMQ_SUBSCRIBE, "", 0);

    // Send initial connection request
    remote_char_t connect_msg = {0, 0, '\0'};
    zmq_send(requester, &connect_msg, sizeof(connect_msg), 0);
    
    remote_char_t server_response;
    zmq_recv(requester, &server_response, sizeof(server_response), 0);

    if (server_response.ch == '\0') {
        printf("Server refused connection (maximum players reached).\n");
        zmq_close(requester);
        zmq_close(subscriber);
        zmq_ctx_destroy(context);
        return 1;
    }

    char astronaut_id = server_response.ch;
    printf("Connected as astronaut: %c\n", astronaut_id);

    // Initialize ncurses
    initscr();
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    nodelay(stdscr, TRUE);
    curs_set(0);

    // Create windows
    game_win = newwin(WINDOW_SIZE, WINDOW_SIZE, 0, 0);
    score_win = newwin(WINDOW_SIZE, 20, 0, WINDOW_SIZE + 1);
    
    box(game_win, 0, 0);
    box(score_win, 0, 0);
    mvwprintw(score_win, 1, 2, "SCORE");
    wrefresh(game_win);
    wrefresh(score_win);

    // Create and start threads
    display_args_t display_args = {game_win, score_win, subscriber};
    input_args_t input_args = {astronaut_id, requester};
    pthread_t display_thread, input_thread;
    
     pthread_create(&input_thread, NULL, handle_input, &input_args);
    pthread_create(&display_thread, NULL, update_display_from_server, &display_args);
   

    pthread_join(input_thread, NULL);
    pthread_join(display_thread, NULL);

    // Cleanup
    delwin(game_win);
    delwin(score_win);
    endwin();

    zmq_close(requester);
    zmq_close(subscriber);
    zmq_ctx_destroy(context);
    pthread_mutex_destroy(&display_mutex);

    printf("Disconnected from server.\n");
    return 0;
}

