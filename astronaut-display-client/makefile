# Compilador
CC = gcc

# Flags de compilação
CFLAGS = -g -Wall
LFLAGS = -lncurses -lzmq

# Regra padrão
all: astronaut-display-client 

# Regras para compilar os programas
astronaut-display-client: astronaut-display-client.o
	$(CC) $(CFLAGS) -o astronaut-display-client astronaut-display-client.o $(LFLAGS)

# Regras para gerar os arquivos .o
astronaut-display-client.o: astronaut-display-client.c
	$(CC) $(CFLAGS) -c astronaut-display-client.c

# Limpeza de arquivos gerados
clean:
	rm -f astronaut-display-client *.o
