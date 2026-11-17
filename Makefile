CC      = gcc
CFLAGS  = -Wall -Wextra -Werror -O2 -std=c99 -Iinclude
LDFLAGS = -lm

SRC     = src/main.c src/encoder.c src/decoder.c
OBJ     = $(SRC:.c=.o)
TARGET  = deaddrop

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) -o $@ $(OBJ) $(LDFLAGS)

$(OBJ): include/audio.h

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJ) $(TARGET) *.wav

re: clean all

.PHONY: all clean re