/***************************************************************
* Filename: tcp_client2.c
* Description: TCP Banking application client
* Authors: Zach Campbell & Emanuel Hernandez
* Modified: 12/3/26
* Course: CPE2600 Systems Programming
* Lab: 14 - Networking
* Note: gcc -Wall -Wextra -Werror -o tcp_client2 tcp_client2.c
* ./tcp_client2 <server_ip_or_hostname> [port]
****************************************************************/
#define _POSIX_C_SOURCE 200112L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <sys/socket.h>
#include <netdb.h>
#include <unistd.h>


#define BUFFER_SIZE 256
#define SERVER_PORT "8080"

// Function prototypes
int client_init(const char *server_host, const char *server_port);
int send_all(int sock, const char *buffer, size_t length);
int send_line(int sock, const char *message);
int receive_line(int sock, char *buffer, size_t size);
int read_input(const char *prompt, char *buffer, size_t size);

int main(int argc, char *argv[])
{
    int sock;
    char account[BUFFER_SIZE];
    char command[BUFFER_SIZE];
    char response[BUFFER_SIZE];

    const char *server_host;
    const char *server_port = SERVER_PORT;

    int status;

    // Check command line arguments
    if (argc < 2 || argc > 3)
    {
        fprintf(stderr, 
            "Usage: %s <server_ip_or_hostname> [port]\n",
            argv[0]);
        
        return EXIT_FAILURE;
    }

    server_host = argv[1];

    if (argc == 3)
    {
        server_port = argv[2];
    }

    // Establish server connection

    sock = client_init(server_host, server_port);
    

    if (sock < 0)
    {
        return EXIT_FAILURE;
    }

    // Get account number
    if (read_input("Enter account number: ", account,
                    sizeof(account)) < 0 || account[0] == '\0')
    {
        fprintf(stderr, "Invalid account number input\n");
        close(sock);
        return EXIT_FAILURE;
    }

    // Send account number to server
    if (send_line(sock, account) < 0)
    {
        perror("Failed to send account number");
        close(sock);
        return EXIT_FAILURE;
    }

    // Receive account verification
    status = receive_line(sock, response, sizeof(response)); 
    
    if (status != 1)
    {
        fprintf(stderr, "Failed to receive account verification\n");
        close(sock);
        return EXIT_FAILURE;
    }

    printf("Server response: %s\n", response);

    // Stop if account is not recognized
    if (strncmp(response, "ERROR:", 6) == 0)
    {
        close(sock);
        return EXIT_FAILURE;
    }

    // Transaction processing loop
    while (1)
    {
        if (read_input (
                "Enter command (withdraw <amount>, deposit <amount>, balance, create <account_number> <initial_balance>, exit): ",
                command, sizeof(command)) < 0)
        {
            break;
        }

        // Ignore empty commands
        if (command[0] == '\0')
        {
            continue;
        }

        // Send transaction request
        if (send_line(sock, command) < 0)
        {
            perror("Failed to send transaction request");
            break;
        }

        // Receive transaction result
        status = receive_line(sock, response, sizeof(response));

        if (status != 1)
        {
            fprintf(stderr, "Server disconnected before replying\n");
            break;
        }

        printf("Server response: %s\n", response);

        // Exit application when requested
        if (strcmp(command, "exit") == 0)
        {
            break;
        }
    }
    
    close(sock);

    printf("Client terminated\n");
    
    return EXIT_SUCCESS;
}

/*
* client_init
* Establish TCP connection
*/
int client_init(const char *server_host, const char *server_port)
{
    struct addrinfo hints;
    struct addrinfo *server_info = NULL;
    struct addrinfo *p;

    int sock = -1;
    int result;

    memset(&hints, 0, sizeof(hints));

    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;

    printf("Resolving server address: %s\n", server_host);

    result = getaddrinfo(server_host, server_port,
                        &hints, &server_info);

    if (result != 0)
    {
        fprintf(stderr, "Address resolution failed: %s\n",
                gai_strerror(result));

        return -1;
    }

    // Try each available server address
    for (p = server_info; p!= NULL; p = p->ai_next)
    {
        sock = socket(p->ai_family, p->ai_socktype,
                    p->ai_protocol);
        
        if (sock < 0)
        {
            continue;
        }

        printf("Connecting to server on port %s...\n",
                server_port);
        
        if (connect(sock, p->ai_addr, p->ai_addrlen) == 0)
        {
            break;
        }

        perror("Connection failed");

        close(sock);
        sock = -1;
    }

    freeaddrinfo(server_info);

    if (sock < 0)
    {
        fprintf(stderr, "Could not connect to server\n");
        return -1;
    }

    printf("Connected to server successfully\n");

    return sock;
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
        fprintf(stderr, "Message is too long\n");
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
* read_input
* Read user input safely
*/
int read_input(const char *prompt, char *buffer, size_t size)
{
    printf("%s", prompt);
    fflush(stdout);

    if (fgets(buffer, (int)size, stdin) == NULL)
    {
        return -1;
    }

    if (strchr(buffer, '\n') == NULL && !feof(stdin))
    {
        int ch;

        while ((ch = getchar()) != '\n' && ch != EOF)
        {
            // Discard excess input
        }

        fprintf(stderr, "Input is too long\n");
        return -1;
    }

    buffer[strcspn(buffer, "\r\n")] = '\0';

    return 0;
}