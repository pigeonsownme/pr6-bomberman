CC = gcc
CFLAGS = -Wall -g
LIBNCURSES = -lncurses
PTHREAD = -pthread

SRCDIR = src
INCDIR = include
BINDIR = bin

EXEC_CLIENT = bomberman
EXEC_SERVER = bomberman_server

SOURCES := $(wildcard $(SRCDIR)/*.c)
OBJECTS := $(patsubst $(SRCDIR)/%.c,$(BINDIR)/%.o,$(SOURCES))

INCLUDES = -I$(INCDIR)

all: $(EXEC_CLIENT) $(EXEC_SERVER)

$(EXEC_CLIENT): $(OBJECTS)
	$(CC) $(CFLAGS) -o $@ $(OBJECTS) $(LIBNCURSES) $(PTHREAD)

$(EXEC_SERVER): $(OBJECTS)
	$(CC) $(CFLAGS) -o $@ $(OBJECTS) $(LIBNCURSES) $(PTHREAD)

$(BINDIR)/%.o: $(SRCDIR)/%.c
	$(CC) $(CFLAGS) -c -o $@ $(INCLUDES) $<

$(shell mkdir -p $(BINDIR))

clean:
	rm -rf $(BINDIR)
	rm -f $(EXEC_CLIENT)
	rm -f $(EXEC_SERVER)
