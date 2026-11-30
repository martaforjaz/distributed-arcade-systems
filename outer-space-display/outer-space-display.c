#include <ncurses.h>
#include <zmq.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <assert.h>

#define WINDOW_SIZE 20
#define GAME_STATE_MSG_SIZE 1024

void update_display_from_server(WINDOW *game_win, WINDOW *score_win, void *subscriber) {
    char game_state[GAME_STATE_MSG_SIZE];

    // Receber o estado do jogo do servidor
    int received = zmq_recv(subscriber, game_state, GAME_STATE_MSG_SIZE - 1, 0);
    if (received == -1) {
        perror("Failed to receive game state");
        return;
    }

    game_state[received] = '\0'; // Finalizar a string

    // Limpar e redesenhar as janelas
    werase(game_win);
    box(game_win, 0, 0);

    werase(score_win);
    box(score_win, 0, 0);
    mvwprintw(score_win, 1, 2, "SCORE");

    // Analisar o estado do jogo recebido
    char *token = strtok(game_state, " ");

    while (token != NULL) {
        if (strcmp(token, "ASTRONAUTS:") == 0) {
            token = strtok(NULL, " ");
            while (token != NULL && strcmp(token, "ALIENS:") != 0) {
                char id = token[0];
                int x = atoi(strtok(NULL, " "));
                int y = atoi(strtok(NULL, " "));
                int score = atoi(strtok(NULL, " "));

                mvwaddch(game_win, y, x, id | A_BOLD);
                mvwprintw(score_win, 2 + (id - 'A'), 2, "%c - %d", id, score);

                token = strtok(NULL, " ");
            }
        } else if (strcmp(token, "ALIENS:") == 0) {
            token = strtok(NULL, " ");
            while (token != NULL) {
                int x = atoi(strtok(NULL, " "));
                int y = atoi(strtok(NULL, " "));
                mvwaddch(game_win, y, x, '*');

                token = strtok(NULL, " ");
            }
        }
    }

    // Atualizar as janelas
    wrefresh(game_win);
    wrefresh(score_win);
}

int main() {
    printf("Starting outer-space-display client...\n");

    // Inicializar ZeroMQ e ncurses
    void *context = zmq_ctx_new();
    void *subscriber = zmq_socket(context, ZMQ_SUB);
    assert(subscriber);

    zmq_connect(subscriber, "tcp://localhost:5556");
    zmq_setsockopt(subscriber, ZMQ_SUBSCRIBE, "", 0);

    initscr();
    cbreak();
    noecho();

    WINDOW *game_win = newwin(WINDOW_SIZE, WINDOW_SIZE, 0, 0);
    WINDOW *score_win = newwin(WINDOW_SIZE, 20, 0, WINDOW_SIZE + 1); // Janela do score
    box(game_win, 0, 0);
    box(score_win, 0, 0);
    mvwprintw(score_win, 1, 2, "SCORE");
    wrefresh(game_win);
    wrefresh(score_win);

    // Loop principal
    while (1) {
        update_display_from_server(game_win, score_win, subscriber);
    }

    zmq_close(subscriber);
    zmq_ctx_destroy(context);
    endwin();

    return 0;
}
