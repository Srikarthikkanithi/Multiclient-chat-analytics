================================================================================
            MULTI-MODE CHAT SYSTEM WITH PERFORMANCE BENCHMARKING
================================================================================

1. SYSTEM ARCHITECTURE OVERVIEW
The system is a distributed chat application implemented in C consisting of 
three primary components:
--> Discovery Server: A central registry where clients register their presence 
  (IP/Port) to facilitate peer-to-peer discovery.
--> Chat Server: The core engine supporting Select (I/O Multiplexing), Fork 
  (Multi-process), and Thread (Multi-threaded) concurrency modes.
--> Client: A CLI allowing users to communicate and manage status.



2. PROTOCOL SPECIFICATION & FLAG SIGNIFICANCE
The 'Packet' structure in protocol.h uses specific MsgType flags to maintain 
stateful communication:
--> REG: Used by clients to register IP/Port with the Discovery Server.
--> LOGIN: Initial handshake; triggers password verification in AuthDB.
--> MSG_PRIVATE/MSG_BROADCAST: Signals routing to specific or all clients.
--> LIST_REQ/LIST_RES: Triggers a snapshot of the shared memory 'clients' array.
--> STATUS_CHG: Updates the 16-byte status string in the shared client struct.
--> EXIT: Clears descriptors from master_fds and resets shared memory slots.
--> QUERY: DNS-like request to Discovery to resolve a username to an IP/Port.
--> HISTORY_REQ: Triggers server-side file I/O to stream chat logs.

3. COMMAND EXECUTION (CLIENT-SIDE)
Once logged in, the client supports the following interactive commands:
--> Broadcast: /b <message>
  Sends a message to every authenticated user on the server.
--> Private Message: /p <username> <message>
  Sends a direct message to a specific user.
--> Status Update: /status <new_status>
  Changes your visible status (e.g., /status busy).
--> View History: /history
  Requests all previous chat logs involving your username from the server.
--> List Users: /list
  Displays all currently online users and their statuses.
--> Exit: /exit
  Gracefully disconnects from the server.

4. COMPILATION AND EXECUTION INSTRUCTIONS
Building:
$ make all            # Compiles Discovery, Server, and Client.
$ make clean          # Removes all binaries and logs.

Execution Commands:
$ make run-discovery  # Launches the Discovery Server on Port 5000.
$ make run-server MODE=<select|fork|thread> TYPE=<load|stress>
$ make run-client     # Launches the Client CLI.

Permissions:
$ chmod +x stress_test.sh load_test.sh

5. TESTING GUIDE
--> Load Test: './load_test.sh <mode>'. 20s mixed messaging at a fixed scale.
--> Stress Test: './stress_test.sh <mode>'. Incremental waves (5 to 30 clients).