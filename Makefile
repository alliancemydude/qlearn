CC      = gcc
CFLAGS  = -Wall -Wextra -std=c11 -g -O2 -pipe
TARGET  = dnd
SRC     = main.c util.c weapon.c character.c combat.c movement.c spell.c qlearn.c turn.c class_features.c -lm

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -o $(TARGET) $(SRC)

run: $(TARGET)
	./$(TARGET)

clean:
	rm -f $(TARGET)

.PHONY: run clean