#include "../src/bank.h"

#include <assert.h>
#include <string.h>

int main(void) {
    static Bank bank, copy;
    const time_t now = 1800000000;
    assert(bank_init_demo(&bank) == BANK_OK);
    Account *a = &bank.accounts[0], *b = &bank.accounts[1];

    long long cents;
    assert(bank_parse_amount("250", &cents) && cents == 25000);
    assert(bank_parse_amount("0.5", &cents) && cents == 50);
    assert(!bank_parse_amount("-5", &cents));
    assert(!bank_parse_amount("1.234", &cents));
    assert(!bank_parse_amount("12abc", &cents));
    assert(!bank_parse_amount("", &cents));

    assert(bank_deposit(a, 0, now) == BANK_BAD_AMOUNT);
    assert(bank_withdraw(a, 100000, now) == BANK_OK && a->balance == 900000);
    assert(bank_withdraw(a, 450000, now) == BANK_DAILY_LIMIT);
    assert(bank_withdraw(a, 450000, now + 86400) == BANK_OK);
    assert(bank_transfer(a, b, 450000, now) == BANK_INSUFFICIENT);
    assert(bank_transfer(a, a, 100, now) == BANK_NO_ACCOUNT);
    assert(bank_transfer(a, b, 100000, now) == BANK_OK);
    assert(a->balance == 350000 && b->balance == 1600000);

    for (int i = 0; i < HISTORY_SIZE + 5; i++) assert(bank_deposit(b, 100, now) == BANK_OK);
    assert(b->entry_count == HISTORY_SIZE);

    assert(bank_change_pin(a, "1234", "12a4") == BANK_BAD_PIN);
    assert(bank_change_pin(a, "1234", "9876") == BANK_OK);
    assert(bank_login(a, "9876") == BANK_OK);
    assert(bank_login(a, "0000") == BANK_WRONG_PIN);
    assert(bank_login(a, "0000") == BANK_WRONG_PIN);
    assert(bank_login(a, "0000") == BANK_LOCKED);
    assert(bank_login(a, "9876") == BANK_LOCKED);

    assert(bank_save(&bank, "test-accounts.dat") == BANK_OK);
    assert(bank_load(&copy, "test-accounts.dat") == BANK_OK);
    assert(copy.accounts[0].locked && copy.accounts[0].balance == 350000);
    remove("test-accounts.dat");

    puts("All tests passed.");
    return 0;
}
