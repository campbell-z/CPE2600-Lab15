/******************************************
* Filename: bank.c
* Description: Banking account managemnet
*               and transaction processing 
* Authors: Zach Campbell & Emanuel Hernandez
* Course: CPE2600 Systems Programming
* Section: 121
* Lab: 15 - Final Project
******************************************/

#define _POSIX_C_SOURCE 200809L

#include "bank.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <limits.h>

// Internal function prototypes
int bank_add_account(Bank *bank, const char *number, 
                            long long balance_cents);

/*
* bank_add_account
* Add an account to the dynamically allocated account array
* Returns:
*   0 - Account succesfully added
*  -1 - Invalid input, duplicate account, maximum reached
*       or memory allocation failure
*/
int bank_add_account(Bank *bank, const char *number, 
                            long long balance_cents)
{
    Account *new_accounts;
    size_t number_length;
    size_t new_capacity;

    // Validate input
    if (bank == NULL || number == NULL ||
        number[0] == '\0' || balance_cents < 0)
    {
        return -1;
    }

    // Verify account number fits in account structure / array not already at max capacity
    number_length = strlen(number);

    if (number_length >= ACCOUNT_NUMBER_SIZE ||
        bank->count >= MAX_ACCOUNTS)
    {
        return -1;
    }

    // Prevent duplicate account numbers
    if (bank_find_account(bank, number) != NULL)
    {
        return -1;
    }

    // Expand allocated memory when necessary
    if (bank->count == bank->capacity)
    {
        new_capacity = (bank->capacity == 0) ? 8 :
                        bank->capacity * 2;
        
        if (new_capacity > MAX_ACCOUNTS)
        {
           new_capacity = MAX_ACCOUNTS;
        }

        new_accounts = realloc(
            bank->accounts,
            new_capacity * sizeof(Account)
        );

        if (new_accounts == NULL)
        {
            perror("Account memory allocation failed");
            return -1;
        }

        bank->accounts = new_accounts;
        bank->capacity = new_capacity;
    }

    // Initialize the new account
   memcpy(bank->accounts[bank->count].number,
          number, number_length + 1);
    
    bank->accounts[bank->count].balance_cents = balance_cents;

    bank->count++;

    return 0;
}

/*
* bank_init
* Initalize the banking system and load account data
*/
int bank_init(Bank *bank)
{
    if (bank == NULL)
    {
        return -1;
    }

    bank->accounts = NULL;
    bank->count = 0;
    bank->capacity = 0;

    return bank_load(bank);
}

/*
* bank_destroy
* Release dynamically allocated account memory
*/
void bank_destroy(Bank *bank)
{
    if (bank == NULL)
    {
        return;
    }

    free(bank->accounts);

    bank->accounts = NULL;
    bank->count = 0;
    bank->capacity = 0;
}

/*
* bank_find_account
* Search for an account using its account number
*/
Account *bank_find_account(Bank *bank, const char *number)
{
    if (bank == NULL || number == NULL)
    {
        return NULL;
    }

    for (size_t i = 0; i < bank->count; i++)
    {
        if (strcmp(bank->accounts[i].number, number) == 0)
        {
            return &bank->accounts[i];
        }
    }

    return NULL;
}

/*
* bank_process_transaction
* Process a deposit, withdrawl, or balance inquiry
*/
int bank_process_transaction(
    Bank *bank,
    const char *account_number,
    TransactionType type,
    long long amount_cents,
    long long *resulting_balance)
{
    Account *account;
    long long new_balance;

    if (bank == NULL || account_number == NULL ||
        resulting_balance == NULL)
    {
        return -1;
    }

    account = bank_find_account(bank, account_number);

    if (account == NULL)
    {
        return -1;
    }

    // Process balance inquiry
    if (type == TRANSACTION_BALANCE)
    {
        *resulting_balance = account->balance_cents;
        return 0;
    }

    // Validate transaction amount
    if (amount_cents <= 0)
    {
        return -1;
    }

    // Process deposit
    if (type == TRANSACTION_DEPOSIT)
    {
        if (amount_cents > LLONG_MAX - account->balance_cents)
        {
            return -1;
        }

        new_balance = account->balance_cents + amount_cents;
    }

    // Process withdrawl
    else if (type == TRANSACTION_WITHDRAW)
    {
        if (amount_cents > account->balance_cents)
        {
            return -1;
        }

        new_balance = account->balance_cents - amount_cents;
    }

    else
    {
        return -1;
    }

    // Update account balance
    account->balance_cents = new_balance;

    *resulting_balance = new_balance;

    return 0;
}

/*
* bank_save
* Write all account information to the persisting data file
*/
int bank_save(Bank *bank)
{
    FILE *file;

    if (bank == NULL)
    {
        return -1;
    }

    file = fopen(ACCOUNT_FILE, "w");

    if (file == NULL)
    {
        perror("Could not open account database");
        return -1;
    }

    // Write each account number and balance
    for (size_t i = 0; i < bank->count; i++)
    {
        if (fprintf(file, "%s %lld\n",
                    bank->accounts[i].number,
                    bank->accounts[i].balance_cents) < 0)
        {
            perror("Could not write account database");
            fclose(file);
            return -1;
        }
    }

    if (fclose(file) != 0)
    {
        perror("Could not close account database");
        return -1;
    }

    return 0;
}

/*
* bank_load
* Load account information from disk
* Create default accounts if the database does not exist
*/
int bank_load(Bank *bank)
{
    FILE *file;
    char line[128];
    char number[ACCOUNT_NUMBER_SIZE];
    long long balance;
    char extra;

    if (bank == NULL)
    {
        return -1;
    }

    file = fopen(ACCOUNT_FILE, "r");

    // Create initial accounts on first execution
    if (file == NULL)
    {
        if (errno != ENOENT)
        {
            perror("Could not open account database");
            return -1;
        }

        printf("Account database not found. Creating defaults\n");

        if (bank_add_account(bank, "123", 100000) < 0 ||
            bank_add_account(bank, "1", 100000) < 0 ||
            bank_add_account(bank, "1234", 100000) < 0)
        {
            return -1;
        }

        return bank_save(bank);
    }

    // Read existing accounts
    while (fgets(line, sizeof(line), file) != NULL)
    {
        int fields;
        
        fields = sscanf(line, "%31s %lld %c",
                        number, &balance, &extra);

        if (fields != 2 || balance < 0)
        {
            fprintf(stderr, "Invalid account database entry\n");
            fclose(file);
            return -1;
        }

        if (bank_add_account(bank, number, balance) < 0)
        {
            fprintf(stderr, "Could not load account\n");
            fclose(file);
            return -1;
        }
    }

    if (ferror(file))
    {
        perror("Could not close account database");
        fclose(file);
        return -1;
    }

    if (fclose(file) != 0)
    {
        perror("Could not close account database");
        return -1;
    }

    printf("Loaded %zu bank accounts successfully\n", bank->count);

    return 0;
}