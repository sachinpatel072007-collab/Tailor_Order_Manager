/*

 * Tailor Order Manager  -  PPS Hackathon A.Y. 2026-27
 * Console program in C (no UI library).
 *
 * Features
 *  1) Add a customer with measurements
 *  2) Take an order with a delivery date
 *  3) Update order status: Cutting -> Stitching -> Ready
 *  4) Record payments and list orders due this week
 *  Level-up: warns when too many orders fall on one delivery day
 *
 * Data is saved in customers.dat and orders.dat (binary files).
 *
 * Compile:  gcc -Wall -o tailor tailor.c
 * Run:      ./tailor
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>

#define MAX_CUST    500
#define MAX_ORD     2000
#define DAILY_LIMIT 3          /* warn when a day already has this many orders */
#define CUST_FILE   "customers.dat"
#define ORD_FILE    "orders.dat"

typedef struct { int y, m, d; } Date;

typedef struct {
    int    id;
    char   name[50];
    char   phone[16];
    double chest, waist, hip, shoulder, sleeve, length;   /* inches */
} Customer;

typedef enum { CUTTING = 1, STITCHING = 2, READY = 3 } Status;

typedef struct {
    int    id;
    int    custId;
    char   item[40];
    Date   delivery;
    Status status;
    double total;
    double paid;
} Order;

static Customer customers[MAX_CUST];
static Order    orders[MAX_ORD];
static int      custCount = 0, ordCount = 0;

/* ---------- input helpers ---------- */

static void readLine(const char *prompt, char *buf, int size)
{
    printf("%s", prompt);
    if (!fgets(buf, size, stdin)) { buf[0] = '\0'; return; }
    buf[strcspn(buf, "\n")] = '\0';
}

static int readInt(const char *prompt, int lo, int hi)
{
    char line[64]; int v;
    for (;;) {
        readLine(prompt, line, sizeof line);
        if (sscanf(line, "%d", &v) == 1 && v >= lo && v <= hi) return v;
        printf("  Enter a whole number between %d and %d.\n", lo, hi);
    }
}

static double readMoney(const char *prompt, double lo, double hi)
{
    char line[64]; double v;
    for (;;) {
        readLine(prompt, line, sizeof line);
        if (sscanf(line, "%lf", &v) == 1 && v >= lo && v <= hi) return v;
        printf("  Enter an amount between %.2f and %.2f.\n", lo, hi);
    }
}

static int validPhone(const char *s)
{
    int n = (int)strlen(s);
    if (n < 10 || n > 15) return 0;
    for (int i = 0; i < n; i++) if (!isdigit((unsigned char)s[i])) return 0;
    return 1;
}

/* ---------- date helpers ---------- */

static int isLeap(int y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }

static int daysInMonth(int y, int m)
{
    static const int dm[] = {31,28,31,30,31,30,31,31,30,31,30,31};
    return (m == 2 && isLeap(y)) ? 29 : dm[m - 1];
}

/* Days since 1970-01-01 (civil calendar), so dates can be subtracted. */
static long dayNumber(Date dt)
{
    int y = dt.y - (dt.m <= 2);
    long era = (y >= 0 ? y : y - 399) / 400;
    long yoe = y - era * 400;
    long doy = (153L * (dt.m + (dt.m > 2 ? -3 : 9)) + 2) / 5 + dt.d - 1;
    long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

static Date today(void)
{
    time_t t = time(NULL);
    struct tm *lt = localtime(&t);
    Date d = { lt->tm_year + 1900, lt->tm_mon + 1, lt->tm_mday };
    return d;
}

static int sameDate(Date a, Date b) { return a.y == b.y && a.m == b.m && a.d == b.d; }

static Date readDate(const char *prompt)
{
    char line[64]; Date d;
    for (;;) {
        readLine(prompt, line, sizeof line);
        if (sscanf(line, "%d-%d-%d", &d.d, &d.m, &d.y) == 3 &&
            d.y >= 2000 && d.y <= 2100 && d.m >= 1 && d.m <= 12 &&
            d.d >= 1 && d.d <= daysInMonth(d.y, d.m)) {
            if (dayNumber(d) < dayNumber(today())) {
                printf("  Delivery date cannot be in the past.\n");
                continue;
            }
            return d;
        }
        printf("  Use format DD-MM-YYYY (a real date).\n");
    }
}

static const char *statusName(Status s)
{
    switch (s) {
        case CUTTING:   return "Cutting";
        case STITCHING: return "Stitching";
        case READY:     return "Ready";
    }
    return "?";
}

/* ---------- file storage ---------- */

static void saveAll(void)
{
    FILE *f = fopen(CUST_FILE, "wb");
    if (f) { fwrite(&custCount, sizeof(int), 1, f);
             fwrite(customers, sizeof(Customer), custCount, f); fclose(f); }
    else printf("  Warning: could not save customers.\n");

    f = fopen(ORD_FILE, "wb");
    if (f) { fwrite(&ordCount, sizeof(int), 1, f);
             fwrite(orders, sizeof(Order), ordCount, f); fclose(f); }
    else printf("  Warning: could not save orders.\n");
}

static void loadAll(void)
{
    FILE *f = fopen(CUST_FILE, "rb");
    if (f) {
        if (fread(&custCount, sizeof(int), 1, f) != 1 || custCount < 0 || custCount > MAX_CUST)
            custCount = 0;
        else if (fread(customers, sizeof(Customer), custCount, f) != (size_t)custCount)
            custCount = 0;
        fclose(f);
    }
    f = fopen(ORD_FILE, "rb");
    if (f) {
        if (fread(&ordCount, sizeof(int), 1, f) != 1 || ordCount < 0 || ordCount > MAX_ORD)
            ordCount = 0;
        else if (fread(orders, sizeof(Order), ordCount, f) != (size_t)ordCount)
            ordCount = 0;
        fclose(f);
    }
}

/* ---------- lookups ---------- */

static Customer *findCustomer(int id)
{
    for (int i = 0; i < custCount; i++) if (customers[i].id == id) return &customers[i];
    return NULL;
}

static Order *findOrder(int id)
{
    for (int i = 0; i < ordCount; i++) if (orders[i].id == id) return &orders[i];
    return NULL;
}

static int ordersOnDay(Date d)
{
    int n = 0;
    for (int i = 0; i < ordCount; i++)
        if (sameDate(orders[i].delivery, d) && orders[i].status != READY) n++;
    return n;
}

/* ---------- 1) add customer ---------- */

static void addCustomer(void)
{
    if (custCount >= MAX_CUST) { printf("  Customer list full.\n"); return; }
    Customer c;
    memset(&c, 0, sizeof c);
    c.id = custCount ? customers[custCount - 1].id + 1 : 1;

    do { readLine("Name: ", c.name, sizeof c.name); } while (c.name[0] == '\0');
    for (;;) {
        readLine("Phone (10-15 digits): ", c.phone, sizeof c.phone);
        if (validPhone(c.phone)) break;
        printf("  Invalid phone number.\n");
    }
    printf("Measurements in inches:\n");
    c.chest    = readMoney("  Chest    : ", 10, 80);
    c.waist    = readMoney("  Waist    : ", 10, 80);
    c.hip      = readMoney("  Hip      : ", 10, 90);
    c.shoulder = readMoney("  Shoulder : ", 5, 40);
    c.sleeve   = readMoney("  Sleeve   : ", 5, 40);
    c.length   = readMoney("  Length   : ", 10, 70);

    customers[custCount++] = c;
    saveAll();
    printf("  Customer added. ID = %d\n", c.id);
}

static void listCustomers(void)
{
    if (!custCount) { printf("  No customers yet.\n"); return; }
    printf("\n%-4s %-20s %-15s %5s %5s %5s %5s %5s %5s\n",
           "ID", "Name", "Phone", "Chst", "Wais", "Hip", "Shld", "Slv", "Len");
    for (int i = 0; i < custCount; i++) {
        Customer *c = &customers[i];
        printf("%-4d %-20s %-15s %5.1f %5.1f %5.1f %5.1f %5.1f %5.1f\n",
               c->id, c->name, c->phone, c->chest, c->waist, c->hip,
               c->shoulder, c->sleeve, c->length);
    }
}

/* ---------- 2) take order ---------- */

static void takeOrder(void)
{
    if (!custCount) { printf("  Add a customer first.\n"); return; }
    if (ordCount >= MAX_ORD) { printf("  Order list full.\n"); return; }

    int cid = readInt("Customer ID: ", 1, 1000000);
    Customer *c = findCustomer(cid);
    if (!c) { printf("  No such customer.\n"); return; }
    printf("  Customer: %s\n", c->name);

    Order o;
    memset(&o, 0, sizeof o);
    o.id = ordCount ? orders[ordCount - 1].id + 1 : 1;
    o.custId = cid;
    do { readLine("Item (e.g. Shirt, Blouse, Suit): ", o.item, sizeof o.item); }
    while (o.item[0] == '\0');
    o.delivery = readDate("Delivery date (DD-MM-YYYY): ");
    o.total    = readMoney("Total price: ", 1, 1000000);
    o.paid     = readMoney("Advance paid (0 if none): ", 0, o.total);
    o.status   = CUTTING;

    /* Level-up: overload warning */
    int existing = ordersOnDay(o.delivery);
    if (existing >= DAILY_LIMIT) {
        printf("\n  *** WARNING: %d orders are already due on %02d-%02d-%04d "
               "(limit %d). ***\n", existing, o.delivery.d, o.delivery.m,
               o.delivery.y, DAILY_LIMIT);
        char ans[8];
        readLine("  Still accept this order? (y/n): ", ans, sizeof ans);
        if (tolower((unsigned char)ans[0]) != 'y') {
            printf("  Order cancelled. Try another delivery date.\n");
            return;
        }
    }

    orders[ordCount++] = o;
    saveAll();
    printf("  Order placed. Order ID = %d\n", o.id);
}

/* ---------- list helpers ---------- */

static void printOrderRow(const Order *o)
{
    Customer *c = findCustomer(o->custId);
    printf("%-4d %-18s %-14s %02d-%02d-%04d %-10s %9.2f %9.2f %9.2f\n",
           o->id, c ? c->name : "?", o->item,
           o->delivery.d, o->delivery.m, o->delivery.y,
           statusName(o->status), o->total, o->paid, o->total - o->paid);
}

static void printHeader(void)
{
    printf("\n%-4s %-18s %-14s %-10s %-10s %9s %9s %9s\n",
           "ID", "Customer", "Item", "Delivery", "Status", "Total", "Paid", "Balance");
}

static void listAllOrders(void)
{
    if (!ordCount) { printf("  No orders yet.\n"); return; }
    printHeader();
    for (int i = 0; i < ordCount; i++) printOrderRow(&orders[i]);
}

/* ---------- 3) update status ---------- */

static void updateStatus(void)
{
    listAllOrders();
    if (!ordCount) return;
    int id = readInt("\nOrder ID to update: ", 1, 1000000);
    Order *o = findOrder(id);
    if (!o) { printf("  No such order.\n"); return; }
    printf("  Current status: %s\n", statusName(o->status));
    printf("  1) Cutting   2) Stitching   3) Ready\n");
    int s = readInt("New status: ", 1, 3);
    if (s < (int)o->status)
        printf("  Note: moving the order backwards.\n");
    o->status = (Status)s;
    saveAll();
    printf("  Order %d is now: %s\n", o->id, statusName(o->status));
    if (o->status == READY && o->total - o->paid > 0.0)
        printf("  Reminder: balance of %.2f is pending.\n", o->total - o->paid);
}

/* ---------- 4) payments & due this week ---------- */

static void recordPayment(void)
{
    listAllOrders();
    if (!ordCount) return;
    int id = readInt("\nOrder ID for payment: ", 1, 1000000);
    Order *o = findOrder(id);
    if (!o) { printf("  No such order.\n"); return; }
    double bal = o->total - o->paid;
    if (bal <= 0.0) { printf("  Order already fully paid.\n"); return; }
    printf("  Balance due: %.2f\n", bal);
    double amt = readMoney("Amount received: ", 0.01, bal);
    o->paid += amt;
    saveAll();
    printf("  Recorded. Remaining balance: %.2f\n", o->total - o->paid);
}

static void dueThisWeek(void)
{
    long t0 = dayNumber(today());
    int found = 0;

    /* Orders sorted by delivery date: simple index sort. */
    int idx[MAX_ORD], n = 0;
    for (int i = 0; i < ordCount; i++) {
        long diff = dayNumber(orders[i].delivery) - t0;
        if (diff >= 0 && diff <= 6 && orders[i].status != READY) idx[n++] = i;
    }
    for (int a = 0; a < n - 1; a++)
        for (int b = a + 1; b < n; b++)
            if (dayNumber(orders[idx[a]].delivery) > dayNumber(orders[idx[b]].delivery)) {
                int tmp = idx[a]; idx[a] = idx[b]; idx[b] = tmp;
            }

    printf("\n--- Orders due in the next 7 days (not yet Ready) ---");
    if (n) { printHeader(); for (int k = 0; k < n; k++) printOrderRow(&orders[idx[k]]); found = 1; }
    if (!found) printf("\n  None.\n");

    /* Overdue orders that are still not ready */
    int over = 0;
    for (int i = 0; i < ordCount; i++)
        if (dayNumber(orders[i].delivery) < t0 && orders[i].status != READY) {
            if (!over) { printf("\n--- OVERDUE (not Ready) ---"); printHeader(); over = 1; }
            printOrderRow(&orders[i]);
        }

    /* Busy-day alerts for the week */
    for (int k = 0; k < 7; k++) {
        long dn = t0 + k;
        int cnt = 0; Date shown = {0, 0, 0};
        for (int i = 0; i < ordCount; i++)
            if (dayNumber(orders[i].delivery) == dn && orders[i].status != READY) {
                cnt++; shown = orders[i].delivery;
            }
        if (cnt > DAILY_LIMIT)
            printf("\n  ! Heavy load: %d orders due on %02d-%02d-%04d\n",
                   cnt, shown.d, shown.m, shown.y);
    }
}

/* ---------- main menu ---------- */

int main(void)
{
    loadAll();
    for (;;) {
        printf("\n===== TAILOR ORDER MANAGER =====\n"
               " 1. Add customer (with measurements)\n"
               " 2. Take an order\n"
               " 3. Update order status\n"
               " 4. Record a payment\n"
               " 5. Orders due this week\n"
               " 6. List customers\n"
               " 7. List all orders\n"
               " 0. Exit\n");
        switch (readInt("Choice: ", 0, 7)) {
            case 1: addCustomer();   break;
            case 2: takeOrder();     break;
            case 3: updateStatus();  break;
            case 4: recordPayment(); break;
            case 5: dueThisWeek();   break;
            case 6: listCustomers(); break;
            case 7: listAllOrders(); break;
            case 0: saveAll(); printf("Goodbye!\n"); return 0;
        }
    }
}
