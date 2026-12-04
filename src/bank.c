#include "bank.h"

#include <ctype.h>
#include <string.h>

#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/rand.h>

static bool valid_pin(const char *pin) {
    if (strlen(pin) != PIN_LEN) return false;
    for (int i = 0; i < PIN_LEN; i++) {
        if (!isdigit((unsigned char)pin[i])) return false;
    }
    return true;
}

static bool derive(const char *pin, const unsigned char *salt, unsigned char *out) {
    return PKCS5_PBKDF2_HMAC(pin, (int)strlen(pin), salt, SALT_LEN,
                             PBKDF2_ITERATIONS, EVP_sha256(), HASH_LEN, out) == 1;
}

static BankResult set_pin(Account *account, const char *pin) {
    if (!valid_pin(pin)) return BANK_BAD_PIN;
    if (RAND_bytes(account->salt, SALT_LEN) != 1) return BANK_IO_ERROR;
    return derive(pin, account->salt, account->hash) ? BANK_OK : BANK_IO_ERROR;
}

BankResult bank_init_demo(Bank *bank) {
    static const struct {
        const char *name, *number, *pin;
        long long balance;
    } demo[ACCOUNT_COUNT] = {
        {"John Doe", "1000001", "1234", 1000000LL},
        {"Jane Smith", "1000002", "2345", 1500000LL},
        {"Bob Johnson", "1000003", "3456", 2000000LL},
    };

    memset(bank, 0, sizeof *bank);
    for (int i = 0; i < ACCOUNT_COUNT; i++) {
        Account *a = &bank->accounts[i];
        snprintf(a->name, sizeof a->name, "%s", demo[i].name);
        snprintf(a->number, sizeof a->number, "%s", demo[i].number);
        a->balance = demo[i].balance;
        BankResult r = set_pin(a, demo[i].pin);
        if (r != BANK_OK) return r;
    }
    return BANK_OK;
}

int bank_find(const Bank *bank, const char *number) {
    for (int i = 0; i < ACCOUNT_COUNT; i++) {
        if (strcmp(bank->accounts[i].number, number) == 0) return i;
    }
    return -1;
}

BankResult bank_login(Account *account, const char *pin) {
    unsigned char attempt[HASH_LEN];

    if (account->locked) return BANK_LOCKED;
    if (!derive(pin, account->salt, attempt)) return BANK_IO_ERROR;

    bool match = CRYPTO_memcmp(attempt, account->hash, HASH_LEN) == 0;
    OPENSSL_cleanse(attempt, sizeof attempt);

    if (match) {
        account->failed_attempts = 0;
        return BANK_OK;
    }
    if (++account->failed_attempts >= MAX_PIN_ATTEMPTS) {
        account->locked = true;
        return BANK_LOCKED;
    }
    return BANK_WRONG_PIN;
}

BankResult bank_change_pin(Account *account, const char *old_pin, const char *new_pin) {
    BankResult r = bank_login(account, old_pin);
    if (r != BANK_OK) return r;
    return set_pin(account, new_pin);
}

static void record(Account *a, const char *description, long long amount, time_t now) {
    if (a->entry_count == HISTORY_SIZE) {
        memmove(a->history, a->history + 1, (HISTORY_SIZE - 1) * sizeof(Entry));
        a->entry_count--;
    }
    Entry *e = &a->history[a->entry_count++];
    e->when = now;
    snprintf(e->description, sizeof e->description, "%s", description);
    e->amount = amount;
    e->balance_after = a->balance;
}

static void roll_day(Account *a, time_t now) {
    long today = (long)(now / 86400); /* UTC day number */
    if (a->day != today) {
        a->day = today;
        a->withdrawn_today = 0;
        a->transferred_today = 0;
    }
}

static bool valid_amount(long long cents) {
    return cents > 0 && cents <= MAX_TRANSACTION;
}

BankResult bank_deposit(Account *account, long long cents, time_t now) {
    if (!valid_amount(cents)) return BANK_BAD_AMOUNT;
    account->balance += cents;
    record(account, "Deposit", cents, now);
    return BANK_OK;
}

BankResult bank_withdraw(Account *account, long long cents, time_t now) {
    if (!valid_amount(cents)) return BANK_BAD_AMOUNT;
    roll_day(account, now);
    if (account->withdrawn_today + cents > DAILY_WITHDRAW_LIMIT) return BANK_DAILY_LIMIT;
    if (cents > account->balance - MIN_BALANCE) return BANK_INSUFFICIENT;
    account->balance -= cents;
    account->withdrawn_today += cents;
    record(account, "Withdrawal", -cents, now);
    return BANK_OK;
}

BankResult bank_transfer(Account *from, Account *to, long long cents, time_t now) {
    char description[64];

    if (from == to) return BANK_NO_ACCOUNT;
    if (!valid_amount(cents)) return BANK_BAD_AMOUNT;
    roll_day(from, now);
    if (from->transferred_today + cents > DAILY_TRANSFER_LIMIT) return BANK_DAILY_LIMIT;
    if (cents > from->balance - MIN_BALANCE) return BANK_INSUFFICIENT;

    from->balance -= cents;
    from->transferred_today += cents;
    to->balance += cents;
    snprintf(description, sizeof description, "Transfer to %s", to->number);
    record(from, description, -cents, now);
    snprintf(description, sizeof description, "Transfer from %s", from->number);
    record(to, description, cents, now);
    return BANK_OK;
}

/* Accepts "25", "25.5" or "25.50". Rejects signs, spaces and anything else. */
bool bank_parse_amount(const char *text, long long *cents) {
    long long whole = 0, fraction = 0;
    int digits = 0, decimals = 0;

    for (; isdigit((unsigned char)*text); text++, digits++) {
        if (digits >= 9) return false;
        whole = whole * 10 + (*text - '0');
    }
    if (digits == 0) return false;
    if (*text == '.') {
        for (text++; isdigit((unsigned char)*text); text++, decimals++) {
            if (decimals >= 2) return false;
            fraction = fraction * 10 + (*text - '0');
        }
        if (decimals == 0) return false;
        if (decimals == 1) fraction *= 10;
    }
    if (*text != '\0') return false;
    *cents = whole * 100 + fraction;
    return true;
}

void bank_print_statement(const Account *account, FILE *out) {
    fprintf(out, "Statement for %s (%s)\n", account->name, account->number);
    if (account->entry_count == 0) fprintf(out, "No transactions yet.\n");
    for (int i = 0; i < account->entry_count; i++) {
        const Entry *e = &account->history[i];
        char when[20];
        strftime(when, sizeof when, "%Y-%m-%d %H:%M", localtime(&e->when));
        fprintf(out, "%s  %-26s %12.2f  balance %12.2f\n", when, e->description,
                e->amount / 100.0, e->balance_after / 100.0);
    }
    fprintf(out, "Current balance: %.2f\n", account->balance / 100.0);
}

BankResult bank_save(const Bank *bank, const char *path) {
    FILE *f = fopen(path, "wb");
    if (!f) return BANK_IO_ERROR;
    bool ok = fwrite(bank, sizeof *bank, 1, f) == 1;
    ok = fclose(f) == 0 && ok;
    return ok ? BANK_OK : BANK_IO_ERROR;
}

BankResult bank_load(Bank *bank, const char *path) {
    Bank loaded;
    FILE *f = fopen(path, "rb");
    if (!f) return BANK_IO_ERROR;
    bool ok = fread(&loaded, sizeof loaded, 1, f) == 1;
    fclose(f);
    if (!ok) return BANK_IO_ERROR;
    for (int i = 0; i < ACCOUNT_COUNT; i++) {
        Account *a = &loaded.accounts[i];
        if (a->entry_count < 0 || a->entry_count > HISTORY_SIZE) return BANK_IO_ERROR;
        a->name[sizeof a->name - 1] = '\0';
        a->number[sizeof a->number - 1] = '\0';
        for (int j = 0; j < a->entry_count; j++) {
            a->history[j].description[sizeof a->history[j].description - 1] = '\0';
        }
    }
    *bank = loaded;
    return BANK_OK;
}

const char *bank_message(BankResult result) {
    switch (result) {
    case BANK_OK: return "Done.";
    case BANK_BAD_AMOUNT: return "Enter an amount from 0.01 to 50000.00.";
    case BANK_INSUFFICIENT: return "Not enough funds. 500.00 must stay in the account.";
    case BANK_DAILY_LIMIT: return "That would pass today's limit.";
    case BANK_NO_ACCOUNT: return "Choose a different, existing account.";
    case BANK_WRONG_PIN: return "Incorrect PIN.";
    case BANK_LOCKED: return "This account is locked. Please contact the bank.";
    case BANK_BAD_PIN: return "A PIN must be exactly 4 digits.";
    case BANK_IO_ERROR: return "A system error occurred.";
    }
    return "Unknown error.";
}
