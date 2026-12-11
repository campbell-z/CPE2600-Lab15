/**********************************************
* Filename: test_bank.c
* Description: Bank module functionality test
* Authors: Zach Campbell & Emanuel Hernandez
* Course: CPE2600 Systems Programming
* Section: 121
* Lab: 15 - Final Project
**********************************************/

#include "bank.h"

#include <stdio.h>

int main(void)
{
    Bank bank;
    long long initial_balance;
    long long final_balance;
    const long long test_amount = 1000;

    // Initialize bank and load account data
    if (bank_init(&bank) != 0)
    {
        fprintf(stderr, "Bank initialization failed\n");
        return 1;
    }

    // Retrieve initial balance
    if (bank_process_transaction(
        &bank, "123", TRANSACTION_BALANCE,
        0, &initial_balance) != 0)
    {
        fprintf(stderr, "Initial balance inquiriy failed\n");
        bank_destroy(&bank);
        return 1;
    }

    printf("Initial balance: %lld cents\n", initial_balance);

    // Test deposit
    if (bank_process_transaction(
        &bank, "123", TRANSACTION_DEPOSIT,
        test_amount, &final_balance) != 0)
    {
        fprintf(stderr, "Deposity failed\n");
        bank_destroy(&bank);
        return 1;
    }

    printf("After deposit: %lld cents\n", final_balance);

    // Test withdrawl of the same amount
    if (bank_process_transaction(
        &bank, "123", TRANSACTION_WITHDRAW,
        test_amount, &final_balance) != 0)
    {
        fprintf(stderr, "Withdrawl failed\n");
        bank_destroy(&bank);
        return 1;
    }

    printf("After withdrawl: %lld cents\n", final_balance);

    // Verify balance returned to original value
    if (final_balance != initial_balance)
    {
        fprintf(stderr, "Balance verification failed\n");
        bank_destroy(&bank);
        return 1;
    }

    // Save account data to disk
    if (bank_save(&bank) != 0)
    {
        fprintf(stderr, "Account save failed\n");
        bank_destroy(&bank);
        return 1;
    }

    printf("Account data saved successfully\n");
    printf("Bank module tests completed\n");

    bank_destroy(&bank);

    return 0;
}