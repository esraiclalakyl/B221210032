# Derleyici ve Derleme Bayraklari
CC = gcc
CFLAGS = -Wall -Wextra -g

# Hedef Calistirilabilir Dosya Adi
TARGET = tarsau

# Derleme Kurali
all: $(TARGET)

$(TARGET): main.c
	$(CC) $(CFLAGS) main.c -o $(TARGET)

# Temizlik Kurali
clean:
	rm -f $(TARGET) a.sau