# Compilador
CC = gcc

# Flags de compilação
CFLAGS = -g -Wall
LFLAGS = -lncurses -lzmq

# Regra padrão
all: outer-space-display

# Regras para compilar os programas
outer-space-display: outer-space-display.o
	$(CC) $(CFLAGS) -o outer-space-display outer-space-display.o $(LFLAGS)

# Regras para gerar os arquivos .o
outer-space-display.o: outer-space-display.c
	$(CC) $(CFLAGS) -c outer-space-display.c

# Limpeza de arquivos gerados
clean:
	rm -f outer-space-display *.o
