#include <zmq.h>
#include <stdio.h>
#include <stdlib.h>
#include <ncurses.h>
#include "../remote-char.h"

int main() {

    printf("Connecting to the game server...\n");

    void *context = zmq_ctx_new();
    void *client_socket = zmq_socket(context, ZMQ_REQ);
    zmq_connect(client_socket, "tcp://localhost:5558");

    remote_char_t connect_msg = {0, 0, 'A'}; // Connection request with ID 'A'
    zmq_send(client_socket, &connect_msg, sizeof(connect_msg), 0);

    remote_char_t server_response;
    zmq_recv(client_socket, &server_response, sizeof(server_response), 0);

    if (server_response.ch != '\0') {
    printf("Connected with character: %c\n", server_response.ch);
    remote_char_t message= {0, 0, server_response.ch};


    initscr();
    cbreak();
    noecho();
    keypad(stdscr, TRUE);

    int ch;
    while ((ch = getch()) != 'q') {
       

        switch (ch) {
            case KEY_UP:
                message.type = 1;
                message.direction = UP;
                break;
            case KEY_DOWN:
                message.type = 1;
                message.direction = DOWN;
                break;
            case KEY_LEFT:
                message.type = 1;
                message.direction = LEFT;
                break;
            case KEY_RIGHT:
                message.type = 1;
                message.direction = RIGHT;
                break;
            case ' ':
                message.type = 2; // Zapping
                break;
            default:
                continue;
        }


        zmq_send(client_socket, &message, sizeof(message), 0);
        zmq_recv(client_socket, &server_response, sizeof(server_response), 0);
        mvprintw(0, 0, "Server response: Character %c , %d", server_response.ch, message.type);
        refresh();

        if(message.type == 2) {
        // Now the client has the updated score from the server
        printf("Updated score: %d\n", server_response.score);

        // Display updated score on the client interface
        mvprintw(2, 0, "Player Score: %d", server_response.score);
        refresh();
        }
    }
    
    message.type = 3;
    zmq_send(client_socket, &message, sizeof(message), 0);
    zmq_recv(client_socket, &server_response, sizeof(server_response), 0);

    printf("Disconnected from the server.\n");

    endwin();
    }
    zmq_close(client_socket);
    zmq_ctx_destroy(context);
    
    return 0;
}
