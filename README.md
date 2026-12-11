# CPE2600 Lab 15 - Final Banking Application

## Student Information

- **Name:** Zach Campbell
- **Course:** CPE2600 - Systems Programming
- **Section:** 121
- **Assignment:** Lab 15 - Final Project

## Project Description

This project implements a multithreaded TCP client-server
banking application in C. Clients connect to a server
over a newtwork and perform banking transactions,
including deposits, withdrawls and balance inquiries.

The server manages a dynamicaly allocated account 
database, processes transactions, maintains 
persistent account balances, and records
transaction activity in a log file.

The application uses POSIX threads and POSIX
message queues to coordinate concurrent client 
requests. A dedicated transaction processor 
handles requests sequentially to protect shared
account data and prevent conflicting updates.

The application supports communication between
seperate devices connected to the same network.

## Features

- TCP client-server communication using IPv4 sockets
- Multiple simultaneous client connections
- POSIX threads for concurrent client handling
- POSIX message queue for transaction requests
- Dedicated transaction processor thread
- Dynamically allocated account database
- Persistent account balances stored in a file
- Transaction logging
- Deposit, withdrawl, and balance inquiry operations
- Insufficient-funds validation
- Integer-cent currency calculations
- Graceful server shutdown
- Unit testing of banking operations

## Files

| File | Description |
| --- | --- |
| `src/tcp_client.c` | TCP client implementation |
| `src/tcp_server.c` | TCP server and client connection management |
| `src/bank.c` | Account database and banking operations |
| `src/bank_queue.c` | POSIX message queue implementation |
| `src/transaction_processor.c` | Dedicated transaction processing thread |
| `test_bank.c` | Unit tests for banking operations |
| `include/bank.h` | Account database structures and function declarations |
| `include/transaction_log.h` | Transaction logging function declarations |
| `Makefile` | Builds the application and runs unit tests |
| `.gitignore` | Excludes generated executables and runtime files |
| `README.md` | Project documentation |

## Compilation

Compile the server, client and  unit test executable 
using the provided Makefile:

```bash
make
```

The Makefile uses GCC with the following compiler flags:

```bash
-Wall -Wextra -Werror -pthread -- Iinclude
```

Run the banking unit test:

```bash
make test
```

Remove compiled executables and object files:

```bash
make clean
```

## Execution

### Start the server

On the server device, run:

```bash
./tcp_server
```

The default port is `8080`.

A custom port can also be specified

```bash
./tcp_server 1234
```

The server listens for incoming TCP connections on its
available IPv4 interfaces.

### Start the client

On the client device, run:

```bash
./tcp_client <server_ip_or_hostname_>
```

The client must connect using the server devices's IP
address or hostname. The client and server must use the
same configured port.

## Banking Operations

After connecting, the client supplies an account number
and can perform the following operations:

| Command | Description |
| --- | --- |
| `balance` | Displays the current account balance |
| `deposit <amount>` | Deposits the specified amount |
| `withdraw <amount>` | Withdraws the specified amount |
| `exit` | Terminates the current client session |

Transaction amounts support decimal values with up to two 
decimal places.

### Sample Accounts

When no exisitng account database is available, the
server initialized the following accounts:

| Account Number | Initial Balance |
| --- | ---: |
| `1` | $1000.00 |
| `123` | $1000.00 |
| `1234` | $1000.00 |

Account balances are stored in `accounts.dat` and loaded
when the server starts. Changes are saved so account 
balances persist between server executions.

### Account management

The banking application supports creating new accounts
through the `create` command:

```bash
create <account_number> <initial_balance>
```

Account creation is handled by `bank_add_account()` in
`src/bank.c`.

## Networking Implementation

The application uses TCP sockets to provide reliable communcation 
between the client and server.

### Server

- Uses `getaddrinfo()` with `AI_PASSIVE` to obtain local server addresses
- Creates and binds a TCP socket
- Creates a seperate POSIX thread for each connected client
- Coordinates transaction requests through a POSIX message queue
- Waits for active client sessions to finish during shutdown

### Client

- Uses `getaddrinfo()` to resolve the server address
- Creates a TCP socket
- Sends account information and transaction commands
- Receives and displays server responses

### Communication Protocol

The client and server exchange newline terminated 
messages over the TCP connection.

The protocol begins with account identification. 
Once the account is validated, the client can submit
banking commands.

Helper functions ensure that messages are received 
correctly, accounting for the possibility that 
TCP may deliver data in multiple segments.

TCP was chosen over UDP and UNIX for the more reliable 
interdevice nature of the communcation protocol that is 
expected and preferred in banking applications.

## Multithreading and Transaction Processing

The server uses POSIX threads to support mutliple 
simultaneous client connections. 

Each client connection is handled by an individual client
thread. Client threads submit banking requests to a 
shared POSIX message queue rather than directly 
modifying account data.

A dedicated transaction processor thread receives and
processes transaction requests.

The design provides serialized access to the shared
account database, preventing simultaneously client
requests from causing conflicting account updates.

Transaction requests use synchronization primitives,
including mutexes and condition variables, to allow
client threads to wait for their individual 
requests to finish.

## Account Database and Persistence

The banking application uses a dynamically allocated
account database.

Account records contain an account number and a 
balance stored as an integer number of cents.
Using integer cents avoids floating point 
precision errors when performing financial
calculations.

Account information is stored in:

```text
accounts.dat
```

The server loads existing account information during 
initialization and saves account changes to preserve
balances between executions.

If no account database exists, the application 
initializes its default accounts.

## Transaction Logging

The server records transaction activity in:

```test
transactions.log
```

The log includes:

- Transaction timestamp
- Account number
- Transaction type
- Transaction amount
- Transaction result
- Ending account balance

Successful deposits and withdrawls are logged.
Rejected withdrawls due to insufficient funds are
also recorded.

Transactions are appended to the log file so
previous transaction records are preserved.

## Graceful Shutdown

The server supports graceful shutdown through
`SIGINT` (Ctrl+C).

When shutdown is requested, the server stops
accepting new connections and waits for active
client sessions to finish.

The transaction processor is then stopped and
joined before the message queue and account 
database resources are released.

## Remote Networking

The application supports communication between
seperate devices connected to the same network.

The client must use the server's local IP 
address and the same port configured by the 
server.

Network firewall settings and hotspot client 
isolation may affect connectivity.

## Requirements

- Linux operating system
- GCC compiler
- GNU Make
- POSIX threads (`pthread`)
- POSIX message queues
- POSIX socket libraries
- IPv4 network connectivity
- TCP communication enabled on the selected port