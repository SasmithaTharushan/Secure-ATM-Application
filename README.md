# SecureATM

A console ATM simulation in C, built to practise secure handling of PINs and money.

## Features

- Balance, withdrawal, deposit and transfer, with a confirmation before money leaves
- PINs stored as salted PBKDF2-HMAC-SHA256 hashes
- Account locks after 3 wrong PINs, and stays locked after a restart
- Daily limits: 5,000 withdrawal and 10,000 transfer (days are counted in UTC)
- Statement of the last 20 transactions, with export to a text file
- PIN change
- Money held as whole cents to avoid rounding errors

## Build and run

You need a C compiler, `make` and the OpenSSL development package
(`libssl-dev` on Ubuntu).

```bash
make
./atm
make test
```

## Demo accounts

| Account | Demo PIN |
|---|---|
| 1000001 | 1234 |
| 1000002 | 2345 |
| 1000003 | 3456 |

Delete `accounts.dat` to reset them.

## Limits

This is a learning project. The data file is not encrypted or tamper-proof,
and PIN input is shown on screen.
