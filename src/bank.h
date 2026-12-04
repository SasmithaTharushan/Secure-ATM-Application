#ifndef BANK_H
#define BANK_H

#include <stdbool.h>
#include <stdio.h>
#include <time.h>

#define ACCOUNT_COUNT 3
#define HISTORY_SIZE 20
#define SALT_LEN 16
#define HASH_LEN 32
#define PIN_LEN 4
#define PBKDF2_ITERATIONS 200000
#define MAX_PIN_ATTEMPTS 3

/* All money is held in cents so that no rounding errors creep in. */
#define MIN_BALANCE 50000LL           /*    500.00 */
#define MAX_TRANSACTION 5000000LL     /* 50,000.00 */
#define DAILY_WITHDRAW_LIMIT 500000LL /*  5,000.00 */
#define DAILY_TRANSFER_LIMIT 1000000LL

typedef enum {
    BANK_OK,
    BANK_BAD_AMOUNT,
    BANK_INSUFFICIENT,
    BANK_DAILY_LIMIT,
    BANK_NO_ACCOUNT,
    BANK_WRONG_PIN,
    BANK_LOCKED,
    BANK_BAD_PIN,
    BANK_IO_ERROR
} BankResult;

typedef struct {
    time_t when;
    char description[64];
    long long amount;
    long long balance_after;
} Entry;

typedef struct {
    char name[50];
    char number[20];
    long long balance;
    unsigned char salt[SALT_LEN];
    unsigned char hash[HASH_LEN];
    int failed_attempts;
    bool locked;
    long day;
    long long withdrawn_today;
    long long transferred_today;
    int entry_count;
    Entry history[HISTORY_SIZE];
} Account;

typedef struct {
    Account accounts[ACCOUNT_COUNT];
} Bank;

BankResult bank_init_demo(Bank *bank);
int bank_find(const Bank *bank, const char *number);
BankResult bank_login(Account *account, const char *pin);
BankResult bank_change_pin(Account *account, const char *old_pin, const char *new_pin);
BankResult bank_deposit(Account *account, long long cents, time_t now);
BankResult bank_withdraw(Account *account, long long cents, time_t now);
BankResult bank_transfer(Account *from, Account *to, long long cents, time_t now);
bool bank_parse_amount(const char *text, long long *cents);
void bank_print_statement(const Account *account, FILE *out);
BankResult bank_save(const Bank *bank, const char *path);
BankResult bank_load(Bank *bank, const char *path);
const char *bank_message(BankResult result);

#endif
