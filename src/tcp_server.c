/**********************************************
* Filename: tcp_server2.c
* Description:TCP Banking Application Server
* Authors: Zach Campbell & Emanuel Hernandez
* Date: 12/5/26
* Course: CPE2600 Systems Programming
* Lab: 15 - Final Project
* Note: gcc -Wall -Wextra -Werror -o tcp_server2 tcp_server2.c
* ./tcp_client2
* ./tcp_server2
***********************************************/
#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <limits.h>
#include <time.h>
#include <sys/socket.h>
#include <netdb.h>
#include <netinet/in.h>
#include <unistd.h>
#include <pthread.h>
#include <signal.h>

#include "bank.h"
#include "bank_queue.h"
#include "transaction_log.h"



#define BUFFER_SIZE 256
#define SERVER_PORT "8080"
#define BACKLOG 5
#define LOG_FILE "transactions.log"


// Shared banking database
Bank bank;

// Arguments passed to each client thread
typedef struct ClientArgs
{
    int socket;
    struct ClientArgs *next;
} ClientArgs;

// Client connection management
static pthread_mutex_t client_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t client_condition = PTHREAD_COND_INITIALIZER;

static size_t active_clients = 0;

static ClientArgs *client_list = NULL;

// Set when the server receives SIGNINT
static volatile sig_atomic_t shutdown_requested = 0;

// Function prototypes
int server_init(const char *port);
int send_all(int sock, const char *buffer, size_t length);
int send_line(int sock, const char *message);
int receive_line(int sock, char *buffer, size_t size);

int parse_amount(const char *text, long long *amount_cents);
void format_money(long long amount_cents, char *buffer, size_t size);
int log_transaction(const char *account_number, const char *action,
                    long long amount_cents, const char *result,
                    long long ending_balance_cents);

int handle_client(int csock);
void *transaction_processor(void *arg);
void handle_signal(int signal_number);
void *client_thread(void *arg);

/*
* handle_signal
* Request graceful server shutdown when SIGINT is received
*/
void handle_signal(int signal_number)
{
    (void)signal_number;

    shutdown_requested = 1;
}

/*
* client_thread
* Handle an individual client connection
* Each client runs in its own detached thread
*/
void *client_thread(void *arg)
{
    ClientArgs *client = (ClientArgs *)arg;
    ClientArgs **current;
    int csock = client->socket;


    // Process the client's banking requests
    (void)handle_client(csock);

    // Remove this client and close its socket
    (void)pthread_mutex_lock(&client_mutex);

    current = &client_list;

    while (*current != NULL && *current != client)
    {
        current = &(*current)->next;
    }

    if (*current == client)
    {
        *current = client->next;
    }

    // Close the socket before decrementing the active count
    (void)shutdown(csock, SHUT_RDWR);
    (void)close(csock);

    active_clients--;

    // Notify main thread when all clients have been disconnected
    if (active_clients == 0)
    {
        (void)pthread_cond_signal(&client_condition);
    }

    (void)pthread_mutex_unlock(&client_mutex);

    free(client);

    return NULL;
}

int main(int argc, char *argv[])
{
    const char *port = SERVER_PORT;

    int mysock;
    int thread_error;
    pthread_t processor_thread;
    struct sigaction signal_action;

    

    // Check command line arguments
    if (argc > 2)
    {
        fprintf(stderr, "Usage: %s [port]\n", argv[0]);
        return EXIT_FAILURE;
    }

    if (argc == 2)
    {
        port = argv[1];
    }

    // Configure graceful shutdown signal handling
    memset(&signal_action, 0, sizeof(signal_action));

    signal_action.sa_handler = handle_signal;
    sigemptyset(&signal_action.sa_mask);
    signal_action.sa_flags = 0;

    if (sigaction(SIGINT, &signal_action, NULL) != 0)
    {
        perror("Could not configure SIGINT handler");
        return EXIT_FAILURE;
    }

    // Initialize server
    if (bank_init(&bank) != 0)
    {
        fprintf(stderr, "Could not initialize bank database\n");
        return EXIT_FAILURE;
    }

    // Initialize message queue
    if (transaction_queue_init() != 0)
    {
        perror("Could not initialize transaction queue");
        bank_destroy(&bank);
        return EXIT_FAILURE;
    }

   thread_error = pthread_create(&processor_thread, NULL,
                                transaction_processor, NULL);

    if (thread_error != 0)
    {
        fprintf(stderr, "Could not create transaction processor thread: %s\n",
                strerror(thread_error));

        transaction_queue_shutdown();
        bank_destroy(&bank);
        return EXIT_FAILURE;
    }

    mysock = server_init(port);

    if (mysock < 0)
    {
        transaction_queue_stop();
        (void)pthread_join(processor_thread, NULL);
        transaction_queue_shutdown();
        bank_destroy(&bank);
        return EXIT_FAILURE;
    }

    printf("Server listening on all IPv4 interfaces, TCP port %s\n", port);

    // Wait for client connections
    while (!shutdown_requested)
    {
        struct sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);

        int csock;
        pthread_t client_id;
        ClientArgs *client_args;

        printf("Server: waiting for a client connection...\n");

        csock = accept(mysock, (struct sockaddr *)&client_addr,
                        &client_len);

        if (csock < 0)
        {
            if (errno == EINTR)
            {
                if (shutdown_requested)
                {
                    break;
                }

                continue;
            }

            perror("accept failed");
            continue;
        }


        printf("Accepted a client connection\n");

        // Allocate arguments for the client thread
        client_args = malloc(sizeof(*client_args));

        if (client_args == NULL)
        {
            perror("Could not allocate client arguments");
            close(csock);
            continue;
        }

        client_args->socket = csock;

        // Add the client to the active connection list
        (void)pthread_mutex_lock(&client_mutex);
        
        client_args->next = client_list;
        client_list = client_args;

        active_clients++;

        // Create a thread to handle the client
        thread_error = pthread_create(
            &client_id,
            NULL,
            client_thread,
            client_args
        );

        // Handle thread creation failure
        if (thread_error != 0)
        {
            fprintf(stderr, "Failed to create client thread: %s\n",
                    strerror(thread_error));
            
            // Remove client from the linked list
            ClientArgs **current = &client_list;

            while(*current != NULL && *current != client_args)
            {
                current = &(*current)->next;
            }

            if (*current == client_args)
            {
                *current = client_args->next;
            }
            
            // Undo the active client count
            active_clients--;

            if (active_clients == 0)
            {
                (void)pthread_cond_broadcast(&client_condition);
            }

           (void)pthread_mutex_unlock(&client_mutex);
           
           (void)close(csock);
           free(client_args);

            continue;
        }

        // Release mutex after successful thread creation
        (void)pthread_mutex_unlock(&client_mutex);

        // Detach the thread so its resources are released automatically
        thread_error = pthread_detach(client_id);

        if (thread_error != 0)
        {
            fprintf(stderr, "Could not detach client thread: %s\n",
                    strerror(thread_error));

            // Join the thread if detaching fails
            (void)pthread_join(client_id, NULL);
        }
    }
    // Close the listening socket
    (void)close(mysock);

    printf("\n Server shutting down...\n");

    // Notify all connected clients to disconnect 
    (void)pthread_mutex_lock(&client_mutex);

    ClientArgs *current = client_list;

    while (current != NULL)
    {
        (void)shutdown(current->socket, SHUT_RDWR);
        current = current->next;
    }

    // Wait for all client threads to finish
    while (active_clients > 0)
    {
        (void)pthread_cond_wait(&client_condition, &client_mutex);
    }

    (void)pthread_mutex_unlock(&client_mutex);

    // Stop the transaction processor
    transaction_queue_stop();

    // Wait for the processor thread to terminate
    thread_error = pthread_join(processor_thread, NULL);

    if (thread_error != 0)
    {
        fprintf(stderr, "Could not join transaction processor: %s\n",
                strerror(thread_error));
    }

    // Close and unlink the message queue
    transaction_queue_shutdown();

    // Destroy the banking database
    bank_destroy(&bank);

    // Destroy the client synchronization objects
    (void)pthread_mutex_destroy(&client_mutex);
    (void)pthread_cond_destroy(&client_condition);

    printf("Server terminated\n");

    return EXIT_SUCCESS;
}

/*
* server_init
* Create, bind, and listen on TCP socket
*/
int server_init(const char *port)
{
    struct addrinfo hints;
    struct addrinfo *server_info = NULL;
    struct addrinfo *p;

    int mysock = -1;
    int result;

    memset(&hints, 0, sizeof(hints));

    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;
    hints.ai_flags = AI_PASSIVE;

    result = getaddrinfo(NULL, port, &hints, &server_info);

    if (result != 0)
    {
        fprintf(stderr, "Server address setup failed: %s\n",
                gai_strerror(result));

        return -1;
    }

    // Try available server addresses
    for (p = server_info; p != NULL; p = p->ai_next)
    {
        int reuse = 1;

        mysock = socket(p->ai_family, p->ai_socktype,
                        p->ai_protocol);

        if (mysock < 0)
        {
            continue;
        }

        if (setsockopt(mysock, SOL_SOCKET, SO_REUSEADDR,
                        &reuse, sizeof(reuse)) < 0)
        {
            perror("setsockopt failed");

            close(mysock);
            mysock = -1;

            continue;
        }

        if (bind(mysock, p->ai_addr, p->ai_addrlen) == 0 &&
            listen(mysock, BACKLOG) == 0)
        {
            break;
        }

        perror("bind/listen failed");

        close(mysock);
        mysock = -1;
    }

    freeaddrinfo(server_info);

    if (mysock < 0)
    {
        fprintf(stderr, "Could not create listening socket\n");
    }

    return mysock;
}

/*
* send_all
* Send all bytes over TCP
*/
int send_all(int sock, const char *buffer, size_t length)
{
    size_t total_sent = 0;

    while (total_sent < length)
    {
        ssize_t n = send(sock, buffer + total_sent,
                        length - total_sent, MSG_NOSIGNAL);
        
        if (n < 0)
        {
            if (errno == EINTR)
            {
                continue;
            }

            return -1;
        }

        if (n == 0)
        {
            return -1;
        }

        total_sent += (size_t)n;
    }

    return 0;
}

/*
* send_line
* Send newline terminated message
*/
int send_line(int sock, const char *message)
{
    char buffer[BUFFER_SIZE];

    int n = snprintf(buffer, sizeof(buffer), "%s\n", message);

    if (n < 0 || (size_t)n >= sizeof(buffer))
    {
        fprintf(stderr, "Response is too long\n");
        return -1;
    }

    return send_all(sock, buffer, (size_t)n);
}

/*
* receive_line
* Receive one newline terminated message
*/
int receive_line(int sock, char *buffer, size_t size)
{
    size_t used = 0;
    char ch;

    if (size == 0)
    {
        return -1;
    }

    while (1)
    {
        ssize_t n = recv(sock, &ch, 1, 0);

        if (n == 0)
        {
            return (used == 0) ? 0 : -1;
        }

        if (n < 0)
        {
            if (errno == EINTR)
            {
                continue;
            }

            return -1;
        }

        if (ch == '\n')
        {
            break;
        }

        if (ch != '\r')
        {
            if (used >= size -1)
            {
                return -1;
            }

            buffer[used++] = ch;
        }
    }

    buffer[used] = '\0';

    return 1;
}

/*
* parse_amount
* Convert dollar amounts into cents
*/
int parse_amount(const char *text, long long*amount_cents)
{
    const char *p = text;
    long long dollars = 0;
    int cents = 0;
    int fractional_digits = 0;
    int whole_digits = 0;

    if (text == NULL || amount_cents == NULL || *text == '\0')
    {
        return -1;
    }

    // Read whole dollar portion
    while (*p >= '0' && *p <= '9')
    {
        int digit = *p -'0';

        if (dollars > (LLONG_MAX / 100 - digit) / 10)
        {
            return -1;
        }

        dollars = dollars * 10 + digit;

        whole_digits++;
        p++;
    }

    // Read decimal portion
    if (*p == '.')
    {
        p++;

        while (*p >= '0' && *p <= '9')
        {
            if (fractional_digits >= 2)
            {
                return -1;
            }

            cents = cents * 10 + (*p - '0');

            fractional_digits++;
            p++;
        }
    }

    // Reject invalid characters
    if (*p != '\0' || whole_digits == 0)
    {
        return -1;
    }

    if (fractional_digits == 1)
    {
        cents *= 10;
    }

    if (dollars > (LLONG_MAX - cents) / 100)
    {
        return -1;
    }

    *amount_cents = dollars * 100 + cents;

    if (*amount_cents <= 0)
    {
        return -1;
    }

    return 0;
}

/*
* format_money
* Convert cents into dollar display format
*/
void format_money(long long amount_cents, char *buffer, size_t size)
{
    (void)snprintf(buffer, size, "$%lld.%02lld",
                    amount_cents / 100,
                    amount_cents % 100);
}

/*
* log_transaction
* Write transaction information to log file
*/
int log_transaction(const char *account_number, const char *action,
                    long long amount_cents, const char *result,
                    long long ending_balance_cents)
{
    FILE *log_file;
    time_t now;
    struct tm local_time;

    char timestamp[64];
    char amount[64];
    char balance[64];

    now = time(NULL);

    if (now == (time_t)-1 || localtime_r(&now, &local_time) == NULL)
    {
        fprintf(stderr, "Could not obtain local timestamp\n");
        return -1;
    }

    if (strftime(timestamp, sizeof(timestamp),
        "%a %b %d %H: %M: %S %Y", &local_time) == 0)
    {
        fprintf(stderr, "Could not format timestamp\n");
        return -1;
    }

    format_money(amount_cents, amount, sizeof(amount));
    format_money(ending_balance_cents, balance, sizeof(balance));

    log_file = fopen(LOG_FILE, "a");

    if (log_file == NULL)
    {
        perror("Could not open transaction log");
        return -1;
    }

    if (fprintf(log_file,
                "%s - Account : %s - %s of %s %s Ending balance: %s\n",
                timestamp, account_number, action, amount, 
                result, balance) < 0)
    {
        perror("Could not write transaction log");
        fclose(log_file);
        return -1;
    }

    if (fclose(log_file) != 0)
    {
        perror("Could not close transaction log");
        return -1;
    }

    return 0;
}

/*
* handle_client
* Process banking transactions
* Return 1  when client requests server shutdown
*/
int handle_client(int csock)
{
    char request[BUFFER_SIZE];
    char response[BUFFER_SIZE];

    char action[15];
    char amount_text[64];
    char extra;

    char amount_string[64];
    char balance_string[64];

    char account_number[ACCOUNT_NUMBER_SIZE];
    char new_account_number[ACCOUNT_NUMBER_SIZE];
    int status;

    long long new_balance;
    char initial_balance_text[64];

    // Receieve account number
    status = receive_line(csock, request, sizeof(request));

    if (status != 1)
    {
        fprintf(stderr, "Could not receive account number\n");
        return 0;
    }

    // Validate account and retrieve initial balance through queue
    if (submit_transaction(request, TRANSACTION_BALANCE, 0,
        &new_balance) != 0)
    {
        (void)snprintf(response, sizeof(response),
                        "ERROR: Account %.200s was not found", request);
        
        (void)send_line(csock, response);

        return 0;
    }

    // Store account number for subsequent transactions
    if (strlen(request) >= sizeof(account_number))
    {
        (void)send_line(csock, "ERROR: Invalid account number");
        return 0;
    }

    (void)memcpy(account_number, request, strlen(request) + 1);

    // Confirm account
    format_money(new_balance, balance_string,
                sizeof(balance_string));

    (void)snprintf(response, sizeof(response),
                    "Account %s accepted. Current balance: %s,",
                    account_number, balance_string);

    if (send_line(csock, response) < 0)
    {
        perror("Could not send account confirmation");
        return 0;
    }

    // Transaction processing loop
    while (1)
    {
        status = receive_line(csock, request, sizeof(request));

        if (status != 1)
        {
            if (status < 0)
            {
                fprintf(stderr, "Error receving client request\n");
            }

            return 0;
        }

         // Exit current client session
        if (strcmp(request, "exit") == 0)
        {
            (void)send_line(csock, "Goodbye");

            return 0;
        }

        else if (sscanf(request, "%14s %31s %63s %c",
                        action,
                        new_account_number,
                        initial_balance_text,
                        &extra) == 3 &&
                    strcmp(action, "create") == 0)
        {
            long long initial_balance;

            // Validate initial account balance
            if (parse_amount(initial_balance_text, &initial_balance) != 0)
            {
                (void)snprintf(response, sizeof(response),
                                "ERROR: Invalid initial account balance");
            }

            else 
            {
                // Submit an account creation request
                status = submit_transaction(
                    new_account_number,
                    TRANSACTION_CREATE_ACCOUNT,
                    initial_balance,
                    &new_balance
                );

                // Transaction processor returns 0 on success
                if (status == 0)
                {
                    format_money(new_balance, balance_string,
                                sizeof(balance_string));

                    (void)snprintf(response, sizeof(response),
                                    "Account %s created successfully. Initial balance: %s",
                                    new_account_number, balance_string);
                }

                else
                {
                    (void)snprintf(response, sizeof(response),
                                    "ERROR: Account creation failed. Account may already exist or account limit reached");
                }
            }
        }

        // Balance inquiry
        else if (strcmp(request, "balance") == 0)
        {
            if (submit_transaction(account_number, TRANSACTION_BALANCE, 
                                    0, &new_balance) != 0)
            {
                (void)snprintf(response, sizeof(response),
                                "ERROR: Unable to retrieve balance");
            }
            else
            {
                format_money(new_balance, balance_string,
                                sizeof(balance_string));

                (void)snprintf(response, sizeof(response),
                                "Current balance: %s", balance_string);
            }
        }

        // Process withdrawl or deposit
        else if (sscanf(request, "%14s %63s %c",
                        action, amount_text, &extra) == 2 &&
                (strcmp(action, "withdraw") == 0 ||
                strcmp(action, "deposit") == 0 ))
        {
            long long amount_cents;
            TransactionType transaction_type;

            // Validate amount
            if (parse_amount(amount_text, &amount_cents) < 0)
            {
                (void)snprintf(response, sizeof(response),
                                "ERROR: Enter a positive amount with up to two decimal places");
            }
            else
            {
                format_money(amount_cents, amount_string,
                            sizeof(amount_string));
            
                // Determine transaction type
                if (strcmp(action, "withdraw") == 0)
                {
                    transaction_type = TRANSACTION_WITHDRAW;
                }

                else
                {
                    transaction_type = TRANSACTION_DEPOSIT;
                }

                // Submit transaction to processor
                status = submit_transaction(account_number,
                                            transaction_type,
                                            amount_cents,
                                            &new_balance);
                
                    if (status != 0)
                    {
                        if (transaction_type == TRANSACTION_WITHDRAW)
                        {
                            format_money(new_balance, balance_string,
                                        sizeof(balance_string));

                            (void)snprintf(response, sizeof(response),
                                            "Withdrawl of %s rejected, insufficient funds. Current balance: %s",
                                            amount_string, balance_string);
                        }

                        else
                        {
                            (void)snprintf(response, sizeof(response),
                                            "ERROR: Transaction processing failed");
                        }
                    }

                    else
                    {
                        format_money(new_balance, balance_string,
                                    sizeof(balance_string));
                            
                        if (transaction_type == TRANSACTION_WITHDRAW)
                        {
                            (void)snprintf(response, sizeof(response),
                                            "Withdrawl of %s successful. New balance: %s",
                                            amount_string, balance_string);
                        }

                        else
                        {
                            (void)snprintf(response, sizeof(response),
                                            "Deposit of %s successful. New balance: %s",
                                            amount_string, balance_string);
                        }
                    }
                }
        }

        // Invalid command
        else
        {
            (void)snprintf(response, sizeof(response),
                            "ERROR: Invalid command. Use withdraw <amount>, deposit <amount>, balance, or exit");
        }

        if (send_line(csock, response) < 0)
            {
                perror("Could not send server response");
                return 0;
            }
    }
}