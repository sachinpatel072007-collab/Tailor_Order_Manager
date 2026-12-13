# Tailor Order Manager

A console-based order management program for tailoring shops, written in C.
It was built for the PPS (Programming for Problem Using C) Hackathon at
Malla Reddy Technical Campus, A.Y. 2026-27. It has no GUI.

## Problem
Small tailoring shops often keep customers, measurements and orders in
notebooks. These get lost or mixed up, which leads to missed delivery dates,
forgotten measurements and untracked pending payments.

## Features
1. **Add customer**: stores name, phone and six measurements (chest, waist,
   hip, shoulder, sleeve, length) with input validation.
2. **Take order**: records the item, delivery date, total price and advance paid.
3. **Update status**: Cutting, Stitching or Ready.
4. **Record payments**: tracks the paid amount and the remaining balance.
5. **Orders due this week**: lists unfinished orders due in the next 7 days,
   sorted by date, plus any overdue orders.
6. **Overload warning (level-up)**: warns when too many orders fall on the
   same delivery day and asks for confirmation. The limit is set by
   `DAILY_LIMIT` (default 3).

## Concepts used
- Structures and enums (`Customer`, `Order`, `Date`, `Status`)
- Arrays of structures
- Modular functions and a menu loop with `switch`
- Safe input with `fgets` and `sscanf`
- Date arithmetic with a days-since-1970 function and the `time` library
- Binary file handling with `fread` and `fwrite`

## How to run
```bash
gcc -Wall -o tailor tailor.c
./tailor
```
Data is saved automatically to `customers.dat` and `orders.dat`.

## Sample output
