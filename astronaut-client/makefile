# Compilador
CC = gcc

# Flags de compilação
CFLAGS = -g -Wall
LFLAGS = -lncurses -lzmq

# Regra padrão
all: astronaut-client 

# Regras para compilar os programas
astronaut-client: astronaut-client.o
	$(CC) $(CFLAGS) -o astronaut-client astronaut-client.o $(LFLAGS)

# Regras para gerar os arquivos .o
astronaut-client.o: astronaut-client.c
	$(CC) $(CFLAGS) -c astronaut-client.c

# Limpeza de arquivos gerados
clean:
	rm -f astronaut-client *.o
