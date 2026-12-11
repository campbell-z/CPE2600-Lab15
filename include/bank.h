/********************************************
* Filename: bank.h
* Description: Banking system data structures 
*               and function declarations
* Authors: Zach Campbell & Emanuel Hernandez
* Course: CPE2600 Systems Programming
* Section: 121
* Lab: 15 - Final Project
********************************************/

#ifndef BANK_H
#define BANK_H

#include <stddef.h>

// Account storage configurations
#define MAX_ACCOUNTS 100
#define ACCOUNT_NUMBER_SIZE 32

// Persistent account database
#define ACCOUNT_FILE "accounts.dat"

// Transaction types
typedef enum
{
    TRANSACTION_BALANCE,
    TRANSACTION_DEPOSIT,
    TRANSACTION_WITHDRAW,
    TRANSACTION_CREATE_ACCOUNT
} TransactionType;

// Individual bank account
typedef struct
{
    char number[ACCOUNT_NUMBER_SIZE];
    long long balance_cents;
} Account;

// Bank account database
typedef struct
{
    Account *accounts;
    size_t count;
    size_t capacity;
} Bank;

// Banking function declarations
int bank_init(Bank *bank);
void bank_destroy(Bank *bank);

Account *bank_find_account(Bank *bank, const char *number);


int bank_add_account(Bank *bank,
                     const char *number,
                    long long balance_cents
);

int bank_process_transaction(
    Bank *bank,
    const char *account_number,
    TransactionType type,
    long long amount_cents,
    long long *resulting_balance
);


int bank_save(Bank *bank);
int bank_load(Bank *bank);


#endif

