CC = gcc

CFLAGS = -Wall -Wextra -Werror -pthread -Iinclude

SERVER = tcp_server
CLIENT = tcp_client
TEST = test_bank

SERVER_SRC = src/tcp_server.c \
	     src/bank.c \
	     src/bank_queue.c \
	     src/transaction_processor.c

CLIENT_SRC = src/tcp_client.c

TEST_SRC = test_bank.c \
	   src/bank.c

all: $(SERVER) $(CLIENT) $(TEST)

$(SERVER): $(SERVER_SRC)
	$(CC) $(CFLAGS) -o $(SERVER) $(SERVER_SRC)

$(CLIENT): $(CLIENT_SRC)
	$(CC) $(CFLAGS) -o $(CLIENT) $(CLIENT_SRC)

$(TEST): $(TEST_SRC)
	$(CC) $(CFLAGS) -o $(TEST) $(TEST_SRC)

test: $(TEST)
	./$(TEST)

clean:
	rm -f $(SERVER) $(CLIENT) $(TEST) *.o


