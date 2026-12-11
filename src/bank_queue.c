/*************************************************
* Filename: bank_queue.c
* Description: POSIX message queue implementation
* Authors: Zach Campbell & Emanuel Hernandez
* Course: CPE2600 Systems Programming
* Section: 121
* Lab: 15 - Final Project
*************************************************/

#define _POSIX_C_SOURCE 200809L

#include "bank_queue.h"

#include <mqueue.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <errno.h>
#include <string.h>

// Message queue descriptor
static mqd_t queue_descriptor = (mqd_t)-1;

/*
* transaction_queue_init
* Create and initialize the POSIX thread message queue
*/
int transaction_queue_init(void)
{
    struct mq_attr attributes;

    // Remove a stale queue left by a previous server run
    if (mq_unlink(QUEUE_NAME) == -1 && errno != ENOENT)
    {
        return -1;
    }

    attributes.mq_flags = 0;
    attributes.mq_maxmsg = 10;
    attributes.mq_msgsize = (long)sizeof(TransactionRequest);
    attributes.mq_curmsgs = 0;

    queue_descriptor = mq_open(QUEUE_NAME,
                                O_CREAT | O_RDWR,
                                0600,
                                &attributes);

    if (queue_descriptor == (mqd_t)-1)
    {
        return -1;
    }

    return 0;
}

/*
* transaction_queue_send
* Send one transaction request to the queue
*/
int transaction_queue_send(const TransactionRequest *request)
{
    if (queue_descriptor == (mqd_t)-1 || request == NULL)
    {
        errno = EINVAL;
        return -1;
    }

    while (mq_send(queue_descriptor,
                    (const char *)request,
                    sizeof(*request), 
                    0) == -1)
    {
        if (errno != EINTR)
        {
            return -1;
        }
    }

    return 0;
}

/*
* transaction_queue_receive*
* Receive one transaction request from the queue
*/
int transaction_queue_receive(TransactionRequest *request)
{
    if (queue_descriptor == (mqd_t)-1 || request == NULL)
    {
        errno = EINVAL;
        return -1;
    }

    while (mq_receive(queue_descriptor,
                        (char *)request,
                        sizeof(*request),
                        NULL) == -1)
    {
        if (errno != EINTR)
        {
            return -1;
        }
    }

    return 0;
}

/*
* transaction_queue_complete
* Notify the client thread that its request has finished
*/
void transaction_queue_complete(TransactionContext *context,
                                int status,
                                long long resulting_balance)
{
    if (context == NULL)
    {
        return;
    }

    (void)pthread_mutex_lock(&context->mutex);

    context->status = status;
    context->resulting_balance = resulting_balance;
    context->completed = 1;

    (void)pthread_cond_signal(&context->condition);

    (void)pthread_mutex_unlock(&context->mutex);
}

/*
* submit_transaction
* Submit a request and wait for the processor's response
*/
int submit_transaction(const char *account_number,
                        TransactionType type,
                        long long amount_cents,
                        long long *resulting_balance)
{
    TransactionContext context;
    TransactionRequest request;

    int status;

    if (account_number == NULL || resulting_balance == NULL ||
        strlen(account_number) >= ACCOUNT_NUMBER_SIZE)
    {
        errno = EINVAL;
        return -1;
    }

    if (pthread_mutex_init(&context.mutex, NULL) != 0)
    {
        return -1;
    }

    if (pthread_cond_init(&context.condition, NULL) != 0)
    {
        (void)pthread_mutex_destroy(&context.mutex);
        return -1;
    }

    context.resulting_balance = 0;
    context.status = -1;
    context.completed = 0;

    memset(&request, 0, sizeof(request));

    (void)strcpy(request.account_number, account_number);
    request.type = type;
    request.amount_cents = amount_cents;
    request.context = &context;

    if (transaction_queue_send(&request) != 0)
    {
        (void)pthread_cond_destroy(&context.condition);
        (void)pthread_mutex_destroy(&context.mutex);
        return -1;
    }

    (void)pthread_mutex_lock(&context.mutex);

    while (context.completed == 0)
    {
        (void)pthread_cond_wait(&context.condition, &context.mutex);
    }

    status = context.status;
    *resulting_balance = context.resulting_balance;

    (void)pthread_mutex_unlock(&context.mutex);

    (void)pthread_cond_destroy(&context.condition);
    (void)pthread_mutex_destroy(&context.mutex);

    return status;
}

/*
* transaction_queue_stop
* Send a special request to stop the transaction processor
*/
void transaction_queue_stop(void)
{
    TransactionRequest request;

    memset(&request, 0, sizeof(request));

    // A NULL context identifies the shutdown request
    request.context = NULL;

    (void)transaction_queue_send(&request);
}

/*
* transaction_queue_shutdown
* Close and unlink the POSIX message queue
*/
void transaction_queue_shutdown(void)
{
    if (queue_descriptor != (mqd_t)-1)
    {
        (void)mq_close(queue_descriptor);
        queue_descriptor = (mqd_t)-1;
    }

    (void)mq_unlink(QUEUE_NAME);
}
