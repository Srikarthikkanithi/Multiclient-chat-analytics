# Multi-Client Chat System with Performance Analytics

A distributed, multi-client chat application implemented in C. This system explores the architectural trade-offs of different concurrency models by implementing a Chat Server that can run in Multiplexing (`select`), Multi-process (`fork`), or Multi-threaded (`pthreads`) modes. The project features a custom application-layer protocol over TCP and includes built-in performance benchmarking to monitor CPU, memory, and message latency under load.

## 🏗️ System Architecture

The system consists of three primary components:

- **Discovery Server**: Acts as a DNS-like centralized registry (listening on port `5000`) where clients register their presence (IP and Port) upon authentication to facilitate peer-to-peer discovery.
- **Chat Server**: The core engine (listening on port `8080`) supporting multiple concurrent client connections. It handles authentication against a shared database, maintains active user lists, routes broadcast and private messages, and logs chat history.
- **Chat Client**: An interactive Command Line Interface (CLI) that allows users to authenticate, communicate in real time, manage online status, and query persistent chat history.

## 🚀 Key Features

**Concurrency Models**: The server can be booted into three distinct modes:
- **Select**: Non-blocking single-threaded I/O multiplexing.
- **Fork**: Multi-process concurrency utilizing child processes and `mmap` shared memory.
- **Thread**: Multi-threaded concurrency using `pthreads`.

- **Messaging Capabilities**: Supports both global broadcast messaging and directed private peer-to-peer messaging.
- **User Management**: Features username/password authentication and tracks real-time user status (e.g., available, busy, away).
- **Chat History**: The server maintains a persistent, timestamped chat history log (`chat_history.txt`) that clients can request and filter for their username.
- **Custom Protocol**: Utilizes a custom TCP-based packet structure with explicit action flags to handle stateful network communications.
- **Real-time Metrics**: Integrated performance monitor profiling CPU usage, memory consumption (PSS/RSS via Linux `/proc`), and round-trip message delivery latency.

## 📜 Custom Protocol Specification

Communication relies on a custom application-layer protocol over TCP using a structured `Packet` layout defined in `protocol.h`.

### Message Type Flags (`MsgType`)

| Flag | Description |
|------|-------------|
| `REG` | Used by clients to register username, password, and port with the Discovery Server. |
| `LOGIN` | Initial handshake sent to the Chat Server for credential verification against `AuthDB`. |
| `MSG_BROADCAST` | Signals a message that should be routed to all connected, authenticated clients. |
| `MSG_PRIVATE` | Directs a message to a specific target user indicated by the `receiver` field. |
| `LIST_REQ` / `LIST_RES` | Requests or returns a real-time list of all online users and their current statuses. |
| `STATUS_CHG` | Updates the 16-byte status string of the sending client in shared memory. |
| `HISTORY_REQ` | Requests server-side file I/O streaming of historical chat logs involving the sender. |
| `QUERY` | Performs a DNS-like request to Discovery to resolve a target username to an IP and Port. |
| `EXIT` | Signals graceful client disconnect, triggering file descriptor cleanup and status removal. |

## 💻 Compilation and Execution

### 1. Prerequisites and File Permissions

Before running the system, make sure test shell scripts have execution permissions:

```bash
chmod +x stress_test.sh load_test.sh
```

### 2. Building the Project

Use the provided Makefile to compile all components (Discovery Server, Chat Server, and Chat Client) or clean up binaries:

```bash
# Build all components
make all

# Clean compiled binaries and generated log files
make clean
```

### 3. Running System Components

To run the system manually, execute the components in separate terminal windows in the following order:

**Step 1: Start the Discovery Server**

The Discovery Server runs on port `5000` to handle user registries.

```bash
make run-discovery
# Or directly: ./discovery_server
```

**Step 2: Start the Chat Server**

Launch the Chat Server on port `8080`. You must specify the concurrency mode (`select`, `fork`, or `thread`) and optionally the test type (`load` or `stress`).

```bash
# General syntax:
# make run-server MODE=<select|fork|thread> TYPE=<load|stress>

# Examples:
make run-server MODE=select TYPE=load
make run-server MODE=thread TYPE=stress
make run-server MODE=fork TYPE=load

# Alternatively, run the binary directly:
# ./chat_server <mode> [test_type]
./chat_server select load
```

**Step 3: Start the Chat Client**

Launch interactive CLI clients to connect to the Chat Server.

```bash
make run-client
# Or run the binary directly:
# ./chat_client <num_clients> <test_type> <mode>
./chat_client 1 load select
```

### 4. Interactive Client Commands

Once connected and authenticated via the CLI, use the following interactive commands:

| Command | Action | Example |
|---------|--------|---------|
| `/b <message>` | Send a broadcast message to all online users | `/b Hello everyone!` |
| `/p <user> <msg>` | Send a private message to a specific user | `/p Alice Hi Alice!` |
| `/status <status>` | Update your visible online status | `/status busy` |
| `/list` | Request and display all online users & statuses | `/list` |
| `/history` | View your historical chat logs | `/history` |
| `/exit` | Gracefully disconnect from the server | `/exit` |

## 🧪 Testing and Benchmarking Guide

Automated bash scripts are provided to simulate concurrent traffic loads and collect metrics for analytical reporting.

### Load Testing

Simulates a fixed number of concurrent clients issuing interactive chat commands:

```bash
./load_test.sh <mode>
# Example: ./load_test.sh thread
```

### Stress Testing

Gradually increases client connections in progressive waves (e.g., scaling from 5 to 30 clients) until system degradation to profile limits:

```bash
./stress_test.sh <mode>
# Example: ./stress_test.sh fork
```

## 📊 Performance Benchmarking Results

Performance profiling was conducted using the integrated `monitor_performance` monitoring module. End-to-end latency, CPU usage %, and memory consumption (PSS/RSS via Linux `/proc`) were tracked across modes.

### Key Performance Summary

| Metric | Multiplexing (select) | Multi-process (fork) | Multi-threaded (thread) |
|--------|------------------------|------------------------|---------------------------|
| Avg Latency | 3.72 ms | 3.09 ms | **2.38 ms (Lowest)** |
| Memory (PSS) | **189 KB (Lowest)** | 934 KB | 375 KB |
| Context Switch Overhead | Low (Single-thread) | High (Process switch) | Medium (Thread switch) |
| Fault Isolation | Low (Single failure affects all) | High (Isolated process space) | Low (Shared address space) |

### Key Findings & Observations

- **Latency**: Thread mode achieved the lowest latency (2.38ms) due to shared address space and low thread-switching overhead. Select exhibited the highest latency (3.72ms) because of its sequential O(N) socket scanning loop.
- **Memory Footprint**: Select consumed the least memory (189KB PSS) since it relies on a single process stack/heap. Fork consumed the most memory (934KB PSS) because each child process requires an independent virtual address space and file descriptor table.
- **Scalability Trade-off**: While Select is resource-efficient for low memory footprints, its sequential loop becomes a bottleneck under high client counts. Threading delivers the optimal balance between response latency and memory efficiency for real-time messaging systems.
