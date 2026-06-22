# Redis-Inspired In-Memory Database Engine 🚀

A high-performance, multithreaded, in-memory key-value data store built from scratch in C++. This project replicates the core functionality of Redis, featuring raw TCP socket networking, persistent storage, Time-To-Live (TTL) expiration, and an O(1) LRU cache eviction policy.

## ⚡ Core Features

* **Strict O(1) Time Complexity:** Core operations (SET, GET, DEL) are executed in constant time using std::unordered_map.
* **Thread-Safe Concurrency:** Utilizes a thread-per-connection architecture. Memory access is safely synchronized across multiple concurrent clients using std::mutex to prevent race conditions.
* **Persistent Storage (AOF):** Implements an Append-Only File (database.aof) mechanism. Every write operation is logged to disk, allowing the database to fully recover its state after a server crash or reboot.
* **LRU Cache Eviction:** Features a true O(1) Least Recently Used eviction policy combining a hash map with a doubly linked list (std::list::splice), automatically pruning the oldest data when capacity is reached.
* **TTL & Active Garbage Collection:** Supports passive and active key expiration (SETEX). A detached background worker thread sweeps the database every second to securely clean up expired cache data.

## 🛠️ Tech Stack
* **Language:** C++11 / C++14
* **Networking:** POSIX Sockets (<sys/socket.h>, <netinet/in.h>)
* **Concurrency:** <thread>, <mutex>
* **Storage:** <unordered_map>, <list>

## 🚀 Getting Started

### Prerequisites
You will need a Linux/UNIX environment (or WSL on Windows) with g++ installed.

### Build and Run
1. Clone the repository:
    git clone https://github.com/Satyendra000/reddis.git
    cd reddis

2. Compile the server:
    g++ main.cpp -o redis

3. Start the engine:
    ./redis
    (The server will start listening for TCP connections on port 6379)

## 💻 Usage (CLI)

You can interact with the database using any raw TCP client, such as netcat (nc).
Open a new terminal and connect to the server:
    nc localhost 6379

### Supported Commands

* SET <key> <value> : Stores a key-value pair.
* GET <key> : Retrieves a value by key. Returns (nil) if not found.
* DEL <key> : Deletes a key-value pair.
* SETEX <key> <seconds> <value> : Stores a key-value pair that auto-deletes after N seconds.

Example Session:
    > SET framework cpp
    +OK
    > GET framework
    cpp
    > SETEX temp_session 10 active
    +OK
    > GET temp_session
    active
    ... waits 10 seconds ...
    > GET temp_session
    (nil)

## 🧠 Architecture Notes
* **Why std::list::splice?** Moving an accessed item to the front of a standard array or vector takes O(N) time. By storing std::list iterators directly inside the unordered_map, this engine can detach and move nodes to the front of the list in strict O(1) time, meeting production-level caching requirements.

**Developed by Satyendra Pratap Singh**