# Compiler and Flags
CC = gcc
CFLAGS = -Wall -lpthread

# Executables
DISCOVERY = discovery
SERVER = server
CLIENT = client

# [Requirement 5: Compilation and execution instructions]
all: $(DISCOVERY) $(SERVER) $(CLIENT)

$(DISCOVERY): discovery_server.c protocol.h
	$(CC) discovery_server.c -o $(DISCOVERY)

$(SERVER): chat_server.c protocol.h
	$(CC) chat_server.c -o $(SERVER) $(CFLAGS)

$(CLIENT): chat_client.c protocol.h
	$(CC) chat_client.c -o $(CLIENT)

# Clean built files
clean:
	rm -f $(DISCOVERY) $(SERVER) $(CLIENT) 

# Shortcuts to run components
run-discovery:
	./$(DISCOVERY)

# Usage: make run-server MODE=select (or thread or fork)
run-server:
	./$(SERVER) $(MODE) $(if $(TYPE),$(TYPE),load)

run-client:
	./$(CLIENT)