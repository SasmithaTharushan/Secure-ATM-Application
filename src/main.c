#include "bank.h"

#include <stdlib.h>
#include <string.h>

#define DATA_FILE "accounts.dat"

/* Reads one line. Returns false at end of input; over-long lines come back empty. */
static bool ask(const char *prompt, char *buffer, size_t size) {
    printf("%s", prompt);
    fflush(stdout);
    if (!fgets(buffer, (int)size, stdin)) return false;
    char *newline = strchr(buffer, '\n');
    if (newline) {
        *newline = '\0';
    } else {
        int c;
        while ((c = getchar()) != '\n' && c != EOF) {}
        buffer[0] = '\0';
    }
    return true;
}

static bool ask_amount(long long *cents) {
    char text[32];
    if (!ask("Amount: ", text, sizeof text)) return false;
    if (bank_parse_amount(text, cents)) return true;
    puts("Please enter a number such as 250 or 250.50.");
    return false;
}

static bool confirm(const char *action, long long cents) {
    char answer[8];
    printf("%s %.2f? ", action, cents / 100.0);
    if (ask("(y/n): ", answer, sizeof answer) && (answer[0] == 'y' || answer[0] == 'Y')) return true;
    puts("Cancelled.");
    return false;
}

static void save(const Bank *bank) {
    if (bank_save(bank, DATA_FILE) != BANK_OK) puts("Warning: changes could not be saved.");
}

static Account *login(Bank *bank) {
    char number[32], pin[16];

    if (!ask("\nAccount number: ", number, sizeof number)) return NULL;
    int i = bank_find(bank, number);
    if (i < 0) {
        puts("Account not found.");
        return NULL;
    }
    Account *account = &bank->accounts[i];
    while (!account->locked) {
        if (!ask("PIN: ", pin, sizeof pin)) return NULL;
        BankResult r = bank_login(account, pin);
        save(bank);
        if (r == BANK_OK) return account;
        puts(bank_message(r));
        if (r != BANK_WRONG_PIN) return NULL;
        printf("Attempts left: %d\n", MAX_PIN_ATTEMPTS - account->failed_attempts);
    }
    puts(bank_message(BANK_LOCKED));
    return NULL;
}

static void session(Bank *bank, Account *account) {
    char choice[8];

    printf("\nWelcome, %s.\n", account->name);
    while (!account->locked) {
        puts("\n1. Balance\n2. Withdraw\n3. Deposit\n4. Transfer\n"
             "5. Statement\n6. Export statement\n7. Change PIN\n8. Log out");
        if (!ask("Choice: ", choice, sizeof choice)) return;

        long long cents;
        BankResult r = BANK_OK;

        switch (atoi(choice)) {
        case 1:
            printf("Balance: %.2f\n", account->balance / 100.0);
            continue;
        case 2:
            if (!ask_amount(&cents) || !confirm("Withdraw", cents)) continue;
            r = bank_withdraw(account, cents, time(NULL));
            break;
        case 3:
            if (!ask_amount(&cents)) continue;
            r = bank_deposit(account, cents, time(NULL));
            break;
        case 4: {
            char number[32];
            if (!ask("Send to account number: ", number, sizeof number)) return;
            int i = bank_find(bank, number);
            if (i < 0 || &bank->accounts[i] == account) {
                puts(bank_message(BANK_NO_ACCOUNT));
                continue;
            }
            printf("Recipient: %s\n", bank->accounts[i].name);
            if (!ask_amount(&cents) || !confirm("Transfer", cents)) continue;
            r = bank_transfer(account, &bank->accounts[i], cents, time(NULL));
            break;
        }
        case 5:
            bank_print_statement(account, stdout);
            continue;
        case 6: {
            char path[64];
            snprintf(path, sizeof path, "statement-%s.txt", account->number);
            FILE *f = fopen(path, "w");
            if (!f) {
                puts(bank_message(BANK_IO_ERROR));
                continue;
            }
            bank_print_statement(account, f);
            fclose(f);
            printf("Saved %s\n", path);
            continue;
        }
        case 7: {
            char old_pin[16], new_pin[16];
            if (!ask("Current PIN: ", old_pin, sizeof old_pin) ||
                !ask("New PIN: ", new_pin, sizeof new_pin)) return;
            r = bank_change_pin(account, old_pin, new_pin);
            break;
        }
        case 8:
            return;
        default:
            puts("Choose a number from 1 to 8.");
            continue;
        }
        save(bank);
        puts(bank_message(r));
    }
}

int main(void) {
    static Bank bank;

    if (bank_load(&bank, DATA_FILE) != BANK_OK) {
        FILE *existing = fopen(DATA_FILE, "rb");
        if (existing) {
            fclose(existing);
            fputs("accounts.dat is damaged. Move it away to start again.\n", stderr);
            return 1;
        }
        if (bank_init_demo(&bank) != BANK_OK) {
            fputs("Could not create the demo accounts.\n", stderr);
            return 1;
        }
        save(&bank);
    }

    puts("Welcome to SecureATM");
    while (!feof(stdin)) {
        Account *account = login(&bank);
        if (account) session(&bank, account);
    }
    putchar('\n');
    return 0;
}
