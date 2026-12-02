#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

#define MAX_TABLES  10
#define MAX_RES     50
#define MAX_ORDERS  50
#define MAX_COOKS   10
#define NAME_LEN    20
#define SLOTS        8  
#define BASELINE    15   

typedef struct { int id, seats; } Table;

typedef struct {
    int id, guests, start, end, tableId;   
    char customer[NAME_LEN];
} Reservation;

typedef struct {
    int id, reservationId, minutes, priority, arrival;
    char dish[NAME_LEN];
} Order;

static const Table tables[] = { {1, 2}, {2, 4}, {3, 8}, {4, 6}, {5, 4} };
static const int tableCount = sizeof tables / sizeof tables[0];

static Reservation res[MAX_RES];
static Order orders[MAX_ORDERS];
static int resCount = 0, orderCount = 0;
static int quiet = 0;               

static void say(const char *fmt, ...) {
    va_list args;
    if (quiet) return;
    va_start(args, fmt);
    vprintf(fmt, args);
    va_end(args);
}

static int readLine(const char *prompt, char *buf, int size) {
    printf("%s", prompt);
    fflush(stdout);
    if (fgets(buf, size, stdin) == NULL) { buf[0] = '\0'; return 0; }
    if (strchr(buf, '\n') == NULL) {           
        int c;
        while ((c = getchar()) != '\n' && c != EOF) { }
    }
    buf[strcspn(buf, "\r\n")] = '\0';
    return 1;
}

static int toInt(const char *s) {
    char *end;
    long v = strtol(s, &end, 10);
    if (end == s || v < -100000 || v > 100000) return -1;
    return (int)v;
}

static int readInt(const char *prompt) {
    char line[64];
    readLine(prompt, line, sizeof line);
    return toInt(line);
}

static int tableBefore(Table a, Table b) {
    return a.seats < b.seats || (a.seats == b.seats && a.id < b.id);
}

static void swapTables(Table *x, Table *y) { Table t = *x; *x = *y; *y = t; }

static int partition(Table a[], int low, int high) {
    Table pivot = a[high];                
    int i = low - 1;
    for (int j = low; j < high; j++)
        if (tableBefore(a[j], pivot))
            swapTables(&a[++i], &a[j]);
    swapTables(&a[i + 1], &a[high]);      
    return i + 1;
}

static void quickSort(Table a[], int low, int high) {
    if (low < high) {
        int p = partition(a, low, high);
        quickSort(a, low, p - 1);
        quickSort(a, p + 1, high);
    }
}

static void sortedTables(Table out[]) {
    for (int i = 0; i < tableCount; i++) out[i] = tables[i];
    quickSort(out, 0, tableCount - 1);
}

static int firstFit(const Table a[], int n, int guests) {
    int low = 0, high = n - 1, ans = -1;
    while (low <= high) {
        int mid = low + (high - low) / 2;            
        if (a[mid].seats >= guests) { ans = mid; high = mid - 1; } 
        else low = mid + 1;                         
    }
    return ans;                                     
}

static int tableBusy(int tableId, int start, int end) {
    for (int i = 0; i < resCount; i++)
        if (res[i].tableId == tableId && start < res[i].end && res[i].start < end)
            return 1;
    return 0;
}

static int reserve(const char *customer, int guests, int start, int hours) {
    Table t[MAX_TABLES];
    int k, end;

    if (customer[0] == '\0')     { say("REJECTED   customer name is empty\n"); return 0; }
    if (guests <= 0)             { say("REJECTED   guests must be at least 1\n"); return 0; }
    if (start < 0 || start > 23) { say("REJECTED   start hour must be 0-23\n"); return 0; }
    if (hours <= 0 || hours > 24 - start) {
        say("REJECTED   duration must be positive and end by 24:00\n"); return 0;
    }
    if (resCount == MAX_RES)     { say("REJECTED   reservation list is full\n"); return 0; }
    end = start + hours;

    sortedTables(t);                                 /* Quick Sort    */
    k = firstFit(t, tableCount, guests);             /* Binary Search */
    if (k == -1) {
        say("  Binary Search: no table has >= %d seats\n", guests);
        say("REJECTED   %s, %d guests [%d,%d): no suitable table\n",
            customer, guests, start, end);
        return 0;
    }
    say("  Binary Search: smallest capacity >= %d is Table %d (%d seats)\n",
        guests, t[k].id, t[k].seats);

    for (; k < tableCount; k++) {                    /* Greedy: smallest first */
        if (tableBusy(t[k].id, start, end)) {
            say("  Table %d is busy at [%d,%d) - skipped\n", t[k].id, start, end);
            continue;
        }
        Reservation *r = &res[resCount++];
        r->id = resCount;
        r->guests = guests;
        r->start = start;
        r->end = end;
        r->tableId = t[k].id;
        snprintf(r->customer, NAME_LEN, "%s", customer);
        say("CONFIRMED  Reservation #%d: %s, %d guests -> Table %d (%d seats) [%d,%d)\n",
            r->id, r->customer, guests, t[k].id, t[k].seats, start, end);
        return r->id;
    }
    say("REJECTED   %s, %d guests [%d,%d): all suitable tables are booked\n",
        customer, guests, start, end);
    return 0;
}

/* ------------------------------ kitchen orders ---------------------------- */
static int findReservation(int id) {
    for (int i = 0; i < resCount; i++)
        if (res[i].id == id) return i;
    return -1;
}

/* returns the new order id, or 0 if the order is rejected */
static int addOrder(int reservationId, const char *dish, int minutes,
                    int priority, int arrival) {
    if (findReservation(reservationId) == -1) {
        say("REJECTED   order: reservation #%d does not exist\n", reservationId);
        return 0;
    }
    if (dish[0] == '\0' || minutes <= 0 || priority < 1 || priority > 5 ||
        arrival < 0 || arrival >= SLOTS) {
        say("REJECTED   order: need a dish name, minutes > 0, priority 1-5, slot 0-%d\n",
            SLOTS - 1);
        return 0;
    }
    if (orderCount == MAX_ORDERS) { say("REJECTED   order list is full\n"); return 0; }

    Order *o = &orders[orderCount++];
    o->id = orderCount;
    o->reservationId = reservationId;
    o->minutes = minutes;
    o->priority = priority;
    o->arrival = arrival;
    snprintf(o->dish, NAME_LEN, "%s", dish);
    say("ACCEPTED   Order #%d: %s for reservation #%d (%d min, priority %d, slot %d)\n",
        o->id, o->dish, reservationId, minutes, priority, arrival);
    return o->id;
}

/* ---- 4. Merge Sort: priority high -> low, then arrival slot, then id ---- */
static Order buffer[MAX_ORDERS];              /* O(n) extra memory for merging */

static int orderBefore(Order a, Order b) {
    if (a.priority != b.priority) return a.priority > b.priority;
    if (a.arrival != b.arrival)   return a.arrival < b.arrival;
    return a.id < b.id;
}

static void merge(Order a[], int left, int mid, int right) {
    int i = left, j = mid + 1, k = left;
    while (i <= mid && j <= right)                 /* take the earlier job */
        buffer[k++] = orderBefore(a[j], a[i]) ? a[j++] : a[i++];
    while (i <= mid)   buffer[k++] = a[i++];
    while (j <= right) buffer[k++] = a[j++];
    for (k = left; k <= right; k++) a[k] = buffer[k];
}

static void mergeSort(Order a[], int left, int right) {
    if (left < right) {
        int mid = left + (right - left) / 2;
        mergeSort(a, left, mid);
        mergeSort(a, mid + 1, right);
        merge(a, left, mid, right);
    }
}

/* ------- 5. Greedy list scheduling: next job -> earliest-free cook ------- */
/* returns the makespan in minutes, or -1 if the cook count is invalid */
static int kitchenPlan(int cooks) {
    Order queue[MAX_ORDERS];
    int freeAt[MAX_COOKS] = {0};          /* minute at which each cook is free */
    int makespan = 0;

    if (cooks < 1 || cooks > MAX_COOKS) {
        say("REJECTED   kitchen plan: cooks must be between 1 and %d\n", MAX_COOKS);
        return -1;
    }
    for (int i = 0; i < orderCount; i++) queue[i] = orders[i];
    mergeSort(queue, 0, orderCount - 1);

    say("Merge Sort queue (priority high -> low):");
    for (int i = 0; i < orderCount; i++) say(" #%d", queue[i].id);
    say("\n\nKITCHEN PLAN (priority first, earliest-free cook, %d cooks)\n", cooks);
    say("Order  Dish          Priority  Cook  Start  Finish\n");
    say("--------------------------------------------------\n");
    if (orderCount == 0) say("(no orders in the queue)\n");

    for (int i = 0; i < orderCount; i++) {
        int c = 0;
        for (int k = 1; k < cooks; k++)            /* cook who is free first */
            if (freeAt[k] < freeAt[c]) c = k;
        int start = freeAt[c];
        freeAt[c] = start + queue[i].minutes;
        if (freeAt[c] > makespan) makespan = freeAt[c];
        say("#%-5d %-13s %-9d %-5d %-6d %d\n", queue[i].id, queue[i].dish,
            queue[i].priority, c + 1, start, freeAt[c]);
    }
    say("Total orders: %d | Makespan: %d minutes\n", orderCount, makespan);
    return makespan;
}

/* --------- 6. Kadane: busiest run of consecutive arrival slots ---------- */
/* load[s] = total cooking minutes of the orders that arrived in slot s */
static void buildLoad(int load[]) {
    for (int s = 0; s < SLOTS; s++) load[s] = 0;
    for (int i = 0; i < orderCount; i++) load[orders[i].arrival] += orders[i].minutes;
}

/* largest sum of (load[s] - BASELINE) over any run of consecutive slots;
   the run is returned through *from .. *to                              */
static int maxExcess(const int load[], int n, int *from, int *to) {
    int best = load[0] - BASELINE, cur = 0, s = 0;
    *from = *to = 0;
    for (int i = 0; i < n; i++) {
        int x = load[i] - BASELINE;
        if (cur > 0) cur += x;             /* extending the run still helps */
        else { cur = x; s = i; }           /* otherwise start again at i    */
        if (cur > best) { best = cur; *from = s; *to = i; }
    }
    return best;
}

static void workloadAnalysis(void) {
    int load[SLOTS], from, to, best;
    buildLoad(load);
    printf("WORKLOAD per arrival slot (cooking minutes), baseline %d\n", BASELINE);
    printf("Slot    ");
    for (int s = 0; s < SLOTS; s++) printf("%5d", s);
    printf("\nMinutes ");
    for (int s = 0; s < SLOTS; s++) printf("%5d", load[s]);
    printf("\nExcess  ");
    for (int s = 0; s < SLOTS; s++) printf("%5d", load[s] - BASELINE);
    best = maxExcess(load, SLOTS, &from, &to);
    if (best > 0)
        printf("\nKadane: maximum contiguous excess = %d minutes over slots %d..%d\n",
               best, from, to);
    else
        printf("\nKadane: no overload - every slot is within the baseline\n");
}

/* ------------------------------ reports ---------------------------------- */
static void showTables(void) {
    Table t[MAX_TABLES];
    sortedTables(t);
    printf("Tables in stored order : ");
    for (int i = 0; i < tableCount; i++) printf("T%d[%d] ", tables[i].id, tables[i].seats);
    printf("\nAfter Quick Sort       : ");
    for (int i = 0; i < tableCount; i++) printf("T%d[%d] ", t[i].id, t[i].seats);
    printf("\n(T1[2] means Table 1 with 2 seats)\n");
}

static void showReport(void) {
    printf("RESERVATIONS\n");
    printf("ID  Customer        Guests  Table  Time\n");
    printf("----------------------------------------\n");
    if (resCount == 0) printf("(none)\n");
    for (int i = 0; i < resCount; i++)
        printf("%-3d %-15s %-7d %-6d [%d,%d)\n", res[i].id, res[i].customer,
               res[i].guests, res[i].tableId, res[i].start, res[i].end);

    printf("\nKITCHEN ORDERS\n");
    printf("ID  Res  Dish          Minutes  Priority  Slot\n");
    printf("----------------------------------------------\n");
    if (orderCount == 0) printf("(none)\n");
    for (int i = 0; i < orderCount; i++)
        printf("%-3d %-4d %-13s %-8d %-9d %d\n", orders[i].id, orders[i].reservationId,
               orders[i].dish, orders[i].minutes, orders[i].priority, orders[i].arrival);
}

/* sample data used by option 7 and by --demo */
static void loadSampleData(void) {
    resCount = orderCount = 0;                 /* start from a clean state */
    say("Loading sample data (previous data cleared)\n");
    reserve("Asha", 2, 18, 2);
    reserve("Ravi", 4, 18, 2);
    reserve("Meera", 6, 19, 2);
    reserve("Vikram", 12, 19, 2);              /* larger than every table */
    addOrder(1, "Pasta", 20, 3, 0);
    addOrder(2, "Biryani", 35, 5, 1);
    addOrder(3, "Soup", 10, 2, 2);
    addOrder(2, "Naan", 15, 4, 3);
}

static void runDemo(void) {
    printf("=== DEMO: sample reservations, kitchen plan and workload ===\n");
    loadSampleData();
    printf("\n");
    showReport();
    printf("\n");
    kitchenPlan(2);
    printf("\n");
    workloadAnalysis();
}

/* ---------------------------- edge-case tests ---------------------------- */
static int passed = 0, total = 0;

static void check(int ok, const char *name) {
    total++;
    if (ok) passed++;
    printf("[%s] %2d. %s\n", ok ? "PASS" : "FAIL", total, name);
}

static int runTests(void) {
    int load[SLOTS], from, to;
    int light[SLOTS] = {5, 10, 0, 15, 0, 0, 0, 0};

    printf("==================================================\n");
    printf("   EDGE-CASE TESTS\n");
    printf("==================================================\n");
    quiet = 1;

    resCount = orderCount = 0;
    reserve("Asha", 2, 18, 2);                               /* Table 1 */
    check(reserve("Kiran", 2, 19, 2) && res[resCount - 1].tableId == 2,
          "Overlap on Table 1 -> booking moved to Table 2");
    check(reserve("Vikram", 12, 19, 2) == 0,
          "Party larger than every table -> rejected");
    check(reserve("Dev", 2, 20, 2) && res[resCount - 1].tableId == 1,
          "Adjacent slots [18,20) and [20,22) -> same Table 1");

    resCount = 0;
    reserve("Group A", 8, 18, 2);                 /* the only 8-seat table */
    check(reserve("Group B", 7, 19, 2) == 0,
          "Only fitting table busy -> rejected, no double-booking");
    check(!reserve("", 2, 18, 2) && !reserve("X", 0, 18, 2) &&
          !reserve("X", 2, 25, 1) && !reserve("X", 2, 23, 2) && !reserve("X", 2, 18, 0),
          "Empty name, 0 guests, hour 25, past 24:00, 0 hours -> rejected");
    check(addOrder(99, "Pasta", 20, 3, 0) == 0,
          "Order for unknown reservation #99 -> rejected");

    orderCount = 0;
    check(kitchenPlan(2) == 0, "No orders -> empty kitchen plan, makespan 0");
    check(kitchenPlan(0) == -1 && kitchenPlan(-2) == -1,
          "Zero or negative cooks -> kitchen plan rejected");

    loadSampleData();
    check(kitchenPlan(2) == 45, "Sample orders with 2 cooks -> makespan 45 minutes");
    buildLoad(load);
    check(maxExcess(load, SLOTS, &from, &to) == 25 && from == 0 && to == 1,
          "Kadane on sample load -> excess 25 over slots 0..1");
    check(maxExcess(light, SLOTS, &from, &to) <= 0,
          "Kadane on light load -> no overload reported");

    quiet = 0;
    printf("--------------------------------------------------\n");
    printf("Result: %d/%d tests passed\n", passed, total);
    return passed == total ? 0 : 1;
}

/* ------------------------------- main menu -------------------------------- */
static void printMenu(void) {
    printf("\n==================================================\n");
    printf("   RESTAURANT RESERVATION & KITCHEN OPTIMIZER\n");
    printf("==================================================\n");
    printf("1. Display Tables (Quick Sort by Capacity)\n");
    printf("2. New Reservation (Binary Search + Greedy Allocation)\n");
    printf("3. Add Kitchen Order\n");
    printf("4. Show Reservations & Orders Report\n");
    printf("5. Generate Kitchen Plan (Merge Sort + Greedy Scheduling)\n");
    printf("6. Analyze Workload Peaks (Kadane's Algorithm)\n");
    printf("7. Load Sample Data\n");
    printf("8. Exit\n");
}

static void menu(void) {
    char line[64], name[NAME_LEN];
    for (;;) {
        printMenu();
        if (!readLine("Enter your choice: ", line, sizeof line)) break;   /* EOF */
        printf("\n");
        switch (toInt(line)) {
        case 1: showTables(); break;
        case 2: {
            readLine("Customer name: ", name, NAME_LEN);
            int guests = readInt("Number of guests: ");
            int start  = readInt("Start hour (0-23): ");
            int hours  = readInt("Duration in hours: ");
            reserve(name, guests, start, hours);
            break;
        }
        case 3: {
            int rid = readInt("Reservation ID: ");
            if (findReservation(rid) == -1) {
                printf("REJECTED   order: reservation #%d does not exist\n", rid);
                break;
            }
            readLine("Dish name: ", name, NAME_LEN);
            int minutes  = readInt("Cooking time (minutes): ");
            int priority = readInt("Priority (1 = low ... 5 = urgent): ");
            int slot     = readInt("Arrival slot (0-7): ");
            addOrder(rid, name, minutes, priority, slot);
            break;
        }
        case 4: showReport(); break;
        case 5: kitchenPlan(readInt("Number of cooks: ")); break;
        case 6: workloadAnalysis(); break;
        case 7: loadSampleData(); break;
        case 8: printf("Goodbye!\n"); return;
        default: printf("Invalid choice. Please enter a number from 1 to 8.\n");
        }
    }
}

int main(int argc, char *argv[]) {
    if (argc > 1 && strcmp(argv[1], "--demo") == 0) { runDemo(); return 0; }
    if (argc > 1 && strcmp(argv[1], "--test") == 0) return runTests();
    menu();
    return 0;
}