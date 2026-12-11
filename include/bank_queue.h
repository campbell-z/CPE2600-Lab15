/************************************************************
* Filename: bank_queue.h
* Description: POSIX message queue definitions
* Authors: Zach Campbell & Emanuel Hernandez
* Course: CPE2600 Systems Programming
* Section: 121
* Lab: 15 - Final Project 
************************************************************/

#ifndef BANK_QUEUE_H
#define BANK_QUEUE_H

#include "bank.h"
#include <pthread.h>

#define QUEUE_NAME "/cpe2600_bank_queue"

// Synchronization context for one client request
typedef struct
{
    pthread_mutex_t mutex;
    pthread_cond_t condition;

    long long resulting_balance;

    int status;
    int completed;
} TransactionContext;

// Message sent through the POSIX message queue
typedef struct
{
    char account_number[ACCOUNT_NUMBER_SIZE];

    TransactionType type;

    long long amount_cents;

    TransactionContext *context;
    
} TransactionRequest;

// Initialize and shut down the transaction queue
int transaction_queue_init(void);
void transaction_queue_shutdown(void);

// Submit a transaction and wait for its result
int submit_transaction(const char *account_number,
                        TransactionType type, 
                        long long amount_cents,
                        long long *resulting_balance);

// Queue operations used by the transaction processor
int transaction_queue_send(const TransactionRequest *request);
int transaction_queue_receive(TransactionRequest *request);

// Signal completion to the resulting client thread
void transaction_queue_complete(TransactionContext *context,
                                int status,
                                long long resulting_balance);

// Send a shutdown message to the processor thread
void transaction_queue_stop(void);

#endif