CC = gcc
CFLAGS = -g -Wall -I..
LDFLAGS = -lncurses -lzmq -lpthread -lprotobuf-c

all: game-server

game-server: game-server.o ../space-high-scores.pb-c.o
	$(CC) -o $@ $^ $(LDFLAGS)

game-server.o: game-server.c
	$(CC) $(CFLAGS) -c $<

../space-high-scores.pb-c.o: ../space-high-scores.pb-c.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f game-server *.o ../*.o