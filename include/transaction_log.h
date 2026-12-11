/**************************************************
* Filename: transaction_log.h
* Description: Transaction logging interface
* Authors: Zach Campbell & Emanuel Hernandez
* Course: CPE2600 Systems Programming
* Section: 121
* Lab: 15 - Final Project
**************************************************/

#ifndef TRANSACTION_LOG_H
#define TRANSACTION_LOG_H

int log_transaction(const char *account_number,
                    const char *action,
                    long long amount_cents,
                    const char *result,
                    long long ending_balance_cents);

#endif