CC = gcc
CFLAGS = -Wall -g
LIBNCURSES = -lncurses

SRCDIR = src
INCDIR = include
BINDIR = bin

EXEC = bomberman

SOURCES := $(wildcard $(SRCDIR)/*.c)
OBJECTS := $(patsubst $(SRCDIR)/%.c,$(BINDIR)/%.o,$(SOURCES))

INCLUDES = -I$(INCDIR)

all: $(EXEC)

$(EXEC): $(OBJECTS)
	$(CC) $(CFLAGS) -o $(EXEC) $(OBJECTS) $(LIBNCURSES)

$(BINDIR)/%.o: $(SRCDIR)/%.c
	$(CC) $(CFLAGS) -c -o $@ $(INCLUDES) $<

$(shell mkdir -p $(BINDIR))

clean:
	rm -rf $(BINDIR)
	rm -f $(EXEC)
