/*******************************************************
* Filename: transaction_processor.c
* Description: Dedicated banking transaction processor
* Authors: Zach Campbell & Emanuel Hernandez
* Course: CPE2600 Systems Programming
* Section: 121
* Lab: 15 - Final Project
*******************************************************/

#include "bank.h"
#include "bank_queue.h"
#include "transaction_log.h"

#include <stdio.h>
#include <stdlib.h>

// Shared bank database, defined in tcp_server.c
extern Bank bank;

/*
* transaction processor
* Continuously receives and processes banking requests
* Only this thread modifies account balances
*/
void *transaction_processor(void *arg)
{
    TransactionRequest request;

    (void)arg;

    while(1)
    {
        // Wait for the next transaction request
        if (transaction_queue_receive(&request) != 0)
        {
            perror("Transaction queue receive failed");
            continue;
        }

        // NULL context identifies a shutdown request
        if (request.context == NULL)
        {
            break;
        }

        long long resulting_balance = 0;
        int status;

        // Handle account creation requests
        if (request.type == TRANSACTION_CREATE_ACCOUNT)
        {   
            status = bank_add_account(
                &bank,
                request.account_number,
                request.amount_cents
            );

            if (status == 0)
            {
                resulting_balance = request.amount_cents;

                // Persist newly created account
                if (bank_save(&bank) != 0)
                {
                    fprintf(stderr,
                            "Warning: Could not save new account\n");

                    status = -1;
                }

                else
                {
                    // Log successful account creation
                    if (log_transaction(
                        request.account_number,
                        "Account creation",
                        request.amount_cents,
                        "successful",
                        resulting_balance) != 0)
                    {
                        fprintf(stderr,
                                "Warning: Could not transcribe log\n");
                    }
                }
            }
        }
        // Handle withdrawls separtely to identify insuffcient funds
        else if (request.type == TRANSACTION_WITHDRAW)
        {
            // Retrieve current balance
            status = bank_process_transaction(
                &bank,
                request.account_number,
                TRANSACTION_BALANCE,
                0,
                &resulting_balance
            );

            // Check whether the withdrawl exceeds the balance
            if (status == 0 &&
                request.amount_cents > resulting_balance)
            {
                // Log rejected withdrawl
                if (log_transaction(request.account_number,
                                    "Withdrawl",
                                    request.amount_cents,
                                    "rejected (insufficient funds)",
                                    resulting_balance) != 0)
                {
                    fprintf(stderr,
                            "Warning: Could not write transaction log\n");
                }

                status = -1;
            }

            else if (status == 0)
            {
                // Process valid withdrawl
                status = bank_process_transaction(
                    &bank,
                    request.account_number,
                    TRANSACTION_WITHDRAW,
                    request.amount_cents,
                    &resulting_balance
                );
            }
        }

        else
        {
            // Process deposits and balance inquiries
            status = bank_process_transaction(
                &bank,
                request.account_number,
                request.type,
                request.amount_cents,
                &resulting_balance
            );
        }


        // Log and persist successful deposits and withdrawls
        if (status == 0 &&
            (request.type == TRANSACTION_DEPOSIT ||
            request.type == TRANSACTION_WITHDRAW))
        {
            const char *action_label;
            if (request.type == TRANSACTION_DEPOSIT)
            {
                action_label = "Deposit";
            }

            else
            {
                action_label = "Withdrawl";
            }

            // Record successful transaction
            if (log_transaction(request.account_number,
                                action_label,
                                request.amount_cents,
                                "successful",
                                resulting_balance) != 0)
            {
                fprintf(stderr,
                        "Warning: Could not write transaction log\n");
            }

            // Persist the updated account database
            if (bank_save(&bank) != 0)
            {
                fprintf(stderr,
                        "Warning: Could not save account database\n");
            }
        }

        // Return the result to the requesting client
        transaction_queue_complete(
            request.context,
            status,
            resulting_balance
        );
    }

    return NULL;
}