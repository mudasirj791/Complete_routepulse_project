// RoutePulse - Smart Campus & Intercity Ride & Parcel Dispatch Engine
// CS-214 Data Structures & Algorithms, GIKI.
// main.cpp: Boot -> Load files -> Login -> Role menus -> Save & Exit

#include <iostream>
#include <cstdio>
#include <cstdlib>
#include <string>
#include "../include/Engine.h"
#include "../include/FileManager.h"
using namespace std;

static RoutePulse* g_sys = nullptr;
static bool g_echo = false;      // --echo : print typed input (for readable transcripts when piping)

// ---------------------------------------------------------------------------
// Input helpers (EOF-safe: if stdin closes we save and quit cleanly)
// ---------------------------------------------------------------------------
static string readLine(const string& prompt) {
    cout << prompt;
    string s;
    if (!getline(cin, s)) {
        cout << "\n[input closed] saving and exiting...\n";
        if (g_sys) FileManager::saveAll(*g_sys);
        exit(0);
    }
    while (!s.empty() && (s[s.size() - 1] == '\r' || s[s.size() - 1] == ' ')) s.erase(s.size() - 1);
    size_t st = 0;
    while (st < s.size() && s[st] == ' ') st++;
    s = s.substr(st);
    if (g_echo) cout << s << "\n";
    return s;
}
static int readInt(const string& prompt, int lo, int hi) {
    while (true) {
        string s = readLine(prompt);
        char* end = nullptr;
        long v = strtol(s.c_str(), &end, 10);
        if (!s.empty() && *end == '\0' && v >= lo && v <= hi) return (int)v;
        cout << "  Please enter a number from " << lo << " to " << hi << ".\n";
    }
}
static double readDouble(const string& prompt, double lo, double hi) {
    while (true) {
        string s = readLine(prompt);
        char* end = nullptr;
        double v = strtod(s.c_str(), &end);
        if (!s.empty() && *end == '\0' && v >= lo && v <= hi) return v;
        cout << "  Please enter a number from " << lo << " to " << hi << ".\n";
    }
}
static bool askYesNo(const string& prompt) {
    while (true) {
        string s = readLine(prompt + " (y/n): ");
        if (s == "y" || s == "Y") return true;
        if (s == "n" || s == "N") return false;
    }
}
static void line() { cout << "  ------------------------------------------------------------------------\n"; }
static void banner(const string& t) { cout << "\n==== " << t << " ====\n"; }

// ---------------------------------------------------------------------------
// Display helpers
// ---------------------------------------------------------------------------
static string locName(const RoutePulse& rp, int id) {
    return rp.graph.existsSlot(id) ? rp.graph.location(id).name : string("?");
}
static void printTripHeader() {
    printf("  %-6s %-6s %-6s %-30s %7s %5s %10s %-7s %-10s %s\n", "ID", "Pass", "Driver",
           "Route", "km", "min", "Fare(PKR)", "Type", "Status", "Rate");
    line();
}
static void printTrip(const RoutePulse& rp, const Request* r) {
    string route = locName(rp, r->pickup) + " > " + locName(rp, r->dest);
    if (route.size() > 30) route = route.substr(0, 29) + "~";
    string type = string(r->type == PARCEL ? "Parcel" : "Ride") + (r->urgent ? "*" : "");
    printf("  %-6d %-6s %-6s %-30s %7.1f %5d %10.2f %-7s %-10s %s\n", r->id, r->passengerId.c_str(),
           r->driverId.empty() ? "-" : r->driverId.c_str(), route.c_str(), r->distanceKm, r->etaMin,
           r->fare, type.c_str(), statusName(r->status),
           r->rating ? num(r->rating, 0).c_str() : "-");
}
static void printHubList(const RoutePulse& rp) {
    cout << "\n  Hubs: ";
    int shown = 0;
    for (int i = 0; i < rp.graph.vertexCount(); i++) {
        if (!rp.graph.hasLocation(i)) continue;
        printf("%s[%d] %s", shown++ ? ", " : "", i, rp.graph.location(i).name.c_str());
    }
    cout << "\n";
}
static void showTripDetail(const RoutePulse& rp, const Request* r) {
    cout << "  Trip #" << r->id << " [" << (r->type == PARCEL ? "Parcel" : "Ride") << (r->urgent ? ", URGENT" : "")
         << "]  Status: " << statusName(r->status) << "\n";
    cout << "  From: " << locName(rp, r->pickup) << "  To: " << locName(rp, r->dest)
         << "  (" << zoneName(r->zone) << " zone)\n";
    cout << "  Distance: " << num(r->distanceKm, 1) << " km   ETA: " << r->etaMin << " min   Fare: PKR "
         << num(r->fare, 2) << "\n";
    cout << "  Passenger: " << r->passengerId << "   Driver: " << (r->driverId.empty() ? "(not assigned yet)" : r->driverId) << "\n";
}

// ---------------------------------------------------------------------------
// PASSENGER
// ---------------------------------------------------------------------------
static void passengerBook(RoutePulse& rp, User* me) {
    banner("Book a Ride / Parcel");
    printHubList(rp);
    int maxId = rp.graph.vertexCount() - 1;
    int pick = readInt("  Pickup hub ID: ", 0, maxId);
    int dest = readInt("  Destination hub ID: ", 0, maxId);
    int type = readInt("  Type  1) Ride   2) Parcel : ", 1, 2) == 1 ? RIDE : PARCEL;
    bool urgent = askYesNo("  Urgent / express (x1.5 fare, served first)?");
    Quote q = rp.quote(pick, dest, type, urgent);
    if (!q.ok) { cout << "  Cannot book: " << q.err << "\n"; return; }
    cout << "\n  Route   : " << q.path << "\n";
    cout << "  Distance: " << num(q.distKm, 1) << " km    ETA: " << q.etaMin << " min    Zone: " << zoneName(q.zone) << "\n";
    cout << "  Fare    : PKR " << num(q.fare, 2) << "  (100 + 5*ETA + 40*km" << (type == PARCEL ? "*1.25" : "")
         << (urgent ? ", x1.5 urgent" : "") << ")\n";
    if (!askYesNo("  Confirm booking?")) { cout << "  Booking discarded.\n"; return; }
    Request* r = rp.book(*me, q);
    cout << "  Booked! Your request ID is #" << r->id << " (" << (urgent ? "priority heap" : "FIFO queue") << ").\n";
}

static void passengerTrack(RoutePulse& rp, User* me) {
    banner("My Active Requests");
    int cap = rp.requests.size() + 1;
    Request** arr = new Request*[cap];
    int n = rp.collectActive(arr, cap, [&](Request* r) { return r->passengerId == me->id; });
    if (n == 0) cout << "  You have no active requests.\n";
    mergeSort(arr, n, [](Request* a, Request* b) { return a->id < b->id; });
    for (int i = 0; i < n; i++) {
        showTripDetail(rp, arr[i]);
        if (!arr[i]->driverId.empty()) {
            User* d = nullptr;
            if (rp.users.get(arr[i]->driverId, d))
                cout << "  Driver: " << d->name << "  Vehicle: " << d->vehicle.type << " " << d->vehicle.plate
                     << "  Rating: " << num(d->avgRating(), 1) << "\n";
        }
        line();
    }
    delete[] arr;
}

static void passengerCancel(RoutePulse& rp, User* me) {
    banner("Cancel a Pending Request");
    int cap = rp.requests.size() + 1;
    Request** arr = new Request*[cap];
    int n = rp.collectActive(arr, cap, [&](Request* r) { return r->passengerId == me->id && r->status == PENDING; });
    if (n == 0) { cout << "  No pending requests to cancel.\n"; delete[] arr; return; }
    mergeSort(arr, n, [](Request* a, Request* b) { return a->id < b->id; });
    printTripHeader();
    for (int i = 0; i < n; i++) printTrip(rp, arr[i]);
    delete[] arr;
    int id = readInt("  Request ID to cancel (0 = back): ", 0, 999999);
    if (id == 0) return;
    string msg;
    rp.cancel(me->id, id, msg);
    cout << "  " << msg << "\n";
}

// Browse history with the doubly linked list: forward and backward.
static void browseHistory(RoutePulse& rp, const string& userId, bool asDriver) {
    typedef DoublyLinkedList<Request*>::Node Node;
    Node* cur = rp.history.head();
    while (cur && !(asDriver ? cur->data->driverId == userId : cur->data->passengerId == userId)) cur = cur->next;
    if (!cur) { cout << "  No completed trips yet.\n"; return; }
    while (true) {
        showTripDetail(rp, cur->data);
        if (cur->data->rating) cout << "  Rating given: " << cur->data->rating << "/5\n";
        string c = readLine("  [N]ext  [P]revious  [Q]uit : ");
        if (c == "q" || c == "Q") return;
        Node* t = cur;
        if (c == "n" || c == "N") {
            t = t->next;
            while (t && !(asDriver ? t->data->driverId == userId : t->data->passengerId == userId)) t = t->next;
            if (t) cur = t; else cout << "  (end of history)\n";
        } else if (c == "p" || c == "P") {
            t = t->prev;
            while (t && !(asDriver ? t->data->driverId == userId : t->data->passengerId == userId)) t = t->prev;
            if (t) cur = t; else cout << "  (start of history)\n";
        }
    }
}

static void passengerRate(RoutePulse& rp, User* me) {
    banner("Rate a Driver");
    int cap = rp.history.size() + 1;
    Request** arr = new Request*[cap];
    int n = 0;
    rp.history.forEach([&](Request* r) { if (r->passengerId == me->id && r->rating == 0) arr[n++] = r; });
    if (n == 0) { cout << "  No completed trips waiting for a rating.\n"; delete[] arr; return; }
    printTripHeader();
    for (int i = 0; i < n; i++) printTrip(rp, arr[i]);
    delete[] arr;
    int id = readInt("  Trip ID to rate (0 = back): ", 0, 999999);
    if (id == 0) return;
    int stars = readInt("  Stars (1-5): ", 1, 5);
    string msg;
    rp.rateDriver(me->id, id, stars, msg);
    cout << "  " << msg << "\n";
}

static void passengerMenu(RoutePulse& rp, User* me) {
    while (true) {
        banner("PASSENGER MENU - " + me->name);
        cout << "  1) View map          2) Book ride / parcel   3) Track my requests\n"
                "  4) Cancel pending    5) My trip history      6) Rate a driver\n"
                "  0) Logout\n";
        int c = readInt("  Choice: ", 0, 6);
        if (c == 0) return;
        if (c == 1) rp.graph.printMap();
        else if (c == 2) passengerBook(rp, me);
        else if (c == 3) passengerTrack(rp, me);
        else if (c == 4) passengerCancel(rp, me);
        else if (c == 5) browseHistory(rp, me->id, false);
        else if (c == 6) passengerRate(rp, me);
    }
}

// ---------------------------------------------------------------------------
// DRIVER
// ---------------------------------------------------------------------------
static void driverMenu(RoutePulse& rp, User* me) {
    while (true) {
        banner("DRIVER MENU - " + me->name);
        cout << "  Status: " << (me->online ? "ONLINE" : "OFFLINE") << "   Location: " << locName(rp, me->currentLoc)
             << "   Vehicle: " << me->vehicle.type << " " << me->vehicle.plate << "\n";
        cout << "  1) Go online/offline   2) Set my location   3) Accept next request\n"
                "  4) View current trip   5) Update trip stage 6) Earnings & history\n"
                "  0) Logout\n";
        int c = readInt("  Choice: ", 0, 6);
        string msg;
        if (c == 0) return;
        if (c == 1) {
            Request* act = rp.activeTripOf(me->id);
            if (me->online && act) cout << "  Finish your current trip before going offline.\n";
            else { me->online = !me->online; cout << "  You are now " << (me->online ? "ONLINE" : "OFFLINE") << ".\n"; }
        } else if (c == 2) {
            if (rp.activeTripOf(me->id)) { cout << "  Location updates automatically during a trip.\n"; continue; }
            printHubList(rp);
            int id = readInt("  Your current hub ID: ", 0, rp.graph.vertexCount() - 1);
            if (rp.graph.hasLocation(id)) { me->currentLoc = id; cout << "  Location updated.\n"; }
            else cout << "  That hub is closed or unknown.\n";
        } else if (c == 3) {
            Request* r = rp.driverAcceptNext(me, msg);
            cout << "  " << msg << "\n";
            if (r) showTripDetail(rp, r);
        } else if (c == 4) {
            Request* r = rp.activeTripOf(me->id);
            if (!r) cout << "  No active trip.\n"; else showTripDetail(rp, r);
        } else if (c == 5) {
            Request* r = rp.activeTripOf(me->id);
            if (!r) { cout << "  No active trip.\n"; continue; }
            cout << "  Current stage: " << statusName(r->status) << "\n";
            if (askYesNo("  Advance to the next stage?")) {
                rp.advanceStage(me, msg);
                cout << "  " << msg << "\n";
            }
        } else if (c == 6) {
            cout << "  Total earnings: PKR " << num(me->earnings, 2) << "   Average rating: "
                 << num(me->avgRating(), 2) << " (" << me->ratingCount << " ratings)\n";
            browseHistory(rp, me->id, true);
        }
    }
}

// ---------------------------------------------------------------------------
// ADMIN
// ---------------------------------------------------------------------------
static void adminQueues(RoutePulse& rp) {
    banner("Dispatch Queues");
    rp.purgeCancelled();
    int cap = rp.requests.size() + 1;
    Request** arr = new Request*[cap];
    int n = 0;
    for (int i = 0; i < rp.urgentHeap.size(); i++)
        if (rp.urgentHeap.at(i)->status == PENDING) arr[n++] = rp.urgentHeap.at(i);
    mergeSort(arr, n, UrgentLess());                       // show in serving order
    cout << "  Priority heap (urgent) - " << n << " waiting, served first:\n";
    if (n) { printTripHeader(); for (int i = 0; i < n; i++) printTrip(rp, arr[i]); }
    int m = 0;
    rp.standardQueue.forEach([&](Request* r) { if (r->status == PENDING) arr[m++] = r; });
    cout << "\n  FIFO queue (standard) - " << m << " waiting:\n";
    if (m) { printTripHeader(); for (int i = 0; i < m; i++) printTrip(rp, arr[i]); }
    int k = rp.collectActive(arr, cap, [](Request* r) { return r->status != PENDING; });
    mergeSort(arr, k, [](Request* a, Request* b) { return a->id < b->id; });
    cout << "\n  In progress - " << k << " trip(s):\n";
    if (k) { printTripHeader(); for (int i = 0; i < k; i++) printTrip(rp, arr[i]); }
    delete[] arr;
}

static void adminLeaderboard(RoutePulse& rp) {
    banner("Driver Leaderboard");
    int cap = rp.users.size() + 1;
    User** arr = new User*[cap];
    int n = rp.collectDrivers(arr, cap);
    if (n == 0) { cout << "  No drivers registered.\n"; delete[] arr; return; }
    int mode = readInt("  Rank by  1) Rating (Merge Sort)   2) Earnings (Quick Sort) : ", 1, 2);
    if (mode == 1)
        mergeSort(arr, n, [](User* a, User* b) {
            if (a->avgRating() != b->avgRating()) return a->avgRating() > b->avgRating();
            return a->earnings > b->earnings; });
    else
        quickSort(arr, n, [](User* a, User* b) { return a->earnings > b->earnings; });
    printf("\n  %-4s %-6s %-16s %-10s %7s %8s %12s %s\n", "Rank", "ID", "Name", "Vehicle", "Rating", "Ratings", "Earnings", "State");
    line();
    for (int i = 0; i < n; i++)
        printf("  %-4d %-6s %-16s %-10s %7.2f %8d %12.2f %s\n", i + 1, arr[i]->id.c_str(), arr[i]->name.c_str(),
               arr[i]->vehicle.type.c_str(), arr[i]->avgRating(), arr[i]->ratingCount, arr[i]->earnings,
               arr[i]->suspended ? "SUSPENDED" : (arr[i]->online ? "online" : "offline"));
    delete[] arr;
}

static void adminTripReports(RoutePulse& rp) {
    banner("Trip Reports");
    if (rp.history.empty()) { cout << "  No completed trips yet.\n"; return; }
    cout << "  1) Sort by fare (Quick Sort)      2) Sort by distance (Merge Sort)\n"
            "  3) By trip ID (BST in-order)      4) Fare range query (BST)\n";
    int c = readInt("  Choice: ", 1, 4);
    int cap = rp.history.size() + 1;
    Request** arr = new Request*[cap];
    int n = 0;
    if (c == 1) {
        n = rp.collectHistory(arr, cap);
        quickSort(arr, n, [](Request* a, Request* b) { return a->fare > b->fare; });
    } else if (c == 2) {
        n = rp.collectHistory(arr, cap);
        mergeSort(arr, n, [](Request* a, Request* b) { return a->distanceKm > b->distanceKm; });
    } else if (c == 3) {
        n = rp.idTree.inOrder(arr);
        cout << "  (BST height: " << rp.idTree.height() << ", nodes: " << rp.idTree.size() << ")\n";
    } else {
        double lo = readDouble("  Minimum fare: ", 0, 1e9);
        double hi = readDouble("  Maximum fare: ", lo, 1e9);
        n = rp.fareTree.fareRange(lo, hi, arr);
    }
    if (n == 0) cout << "  No trips match.\n";
    else { printTripHeader(); for (int i = 0; i < n; i++) printTrip(rp, arr[i]); }
    delete[] arr;
}

static void adminZoneReport(RoutePulse& rp) {
    banner("Zone Revenue Report (recursive)");
    ZoneReport rep;
    rp.idTree.zoneRevenue(rep);
    double total = rep.revenue[0] + rep.revenue[1];
    for (int z = 0; z < 2; z++)
        printf("  %-10s trips: %-4d revenue: PKR %10.2f   platform share (20%%): PKR %9.2f\n", zoneName(z),
               rep.trips[z], rep.revenue[z], rep.revenue[z] * 0.20);
    printf("  %-10s trips: %-4d revenue: PKR %10.2f   platform share (20%%): PKR %9.2f\n", "TOTAL",
           rep.trips[0] + rep.trips[1], total, total * 0.20);
    // Cross-check with the divide-and-conquer array version.
    int cap = rp.history.size() + 1;
    Request** arr = new Request*[cap];
    int n = rp.collectHistory(arr, cap);
    ZoneReport rep2;
    calculateZoneRevenue(arr, 0, n - 1, rep2);
    delete[] arr;
    cout << "  (cross-check via divide & conquer: PKR " << num(rep2.revenue[0] + rep2.revenue[1], 2) << ")\n";
}

static void adminUsers(RoutePulse& rp) {
    banner("Manage Users");
    int cap = rp.users.size() + 1;
    User** arr = new User*[cap];
    int n = 0;
    rp.users.forEach([&](const string&, User* u) { arr[n++] = u; });
    mergeSort(arr, n, [](User* a, User* b) { return a->id < b->id; });
    printf("  %-6s %-16s %-18s %s\n", "ID", "Name", "Role", "State");
    line();
    for (int i = 0; i < n; i++)
        printf("  %-6s %-16s %-18s %s\n", arr[i]->id.c_str(), arr[i]->name.c_str(), roleName(arr[i]->role),
               arr[i]->suspended ? "SUSPENDED" : "active");
    delete[] arr;
    cout << "\n  1) Suspend   2) Reinstate   3) Delete   0) Back\n";
    int c = readInt("  Choice: ", 0, 3);
    if (c == 0) return;
    string id = readLine("  User ID: ");
    string msg;
    if (c == 1) rp.adminSuspend(id, true, msg);
    else if (c == 2) rp.adminSuspend(id, false, msg);
    else rp.adminDeleteUser(id, msg);
    cout << "  " << msg << "\n";
}

static void adminStats(RoutePulse& rp) {
    banner("System Statistics");
    cout << "  Hubs (open/total): " << rp.graph.activeCount() << "/" << rp.graph.vertexCount()
         << "   Roads: " << rp.graph.roadCount() << "\n";
    cout << "  Users: " << rp.users.size() << " (hash buckets " << rp.users.bucketCount()
         << ", longest chain " << rp.users.longestChain() << ")\n";
    cout << "  Active requests: " << rp.requests.size() << "   Urgent heap: " << rp.urgentHeap.size()
         << "   FIFO queue: " << rp.standardQueue.size() << "\n";
    cout << "  Completed trips: " << rp.history.size() << "   ID-BST height: " << rp.idTree.height()
         << "   Fare-BST height: " << rp.fareTree.height() << "\n";
    cout << "  Undo stack depth: " << rp.undoStack.size() << "\n";
}

static void adminMenu(RoutePulse& rp, User* me) {
    while (true) {
        banner("ADMIN MENU - " + me->name);
        cout << "   1) View map            2) Add hub              3) Add road\n"
                "   4) Remove road         5) Close/Reopen hub     6) View dispatch queues\n"
                "   7) Run auto-dispatch   8) Driver leaderboard   9) Trip reports\n"
                "  10) Zone revenue       11) Manage users        12) Delete trip record\n"
                "  13) UNDO last change   14) System statistics    0) Logout\n";
        int c = readInt("  Choice: ", 0, 14);
        string msg;
        if (c == 0) return;
        switch (c) {
            case 1: rp.graph.printMap(); break;
            case 2: {
                string name = readLine("  New hub name: ");
                int z = readInt("  Zone  1) Campus  2) Intercity : ", 1, 2) - 1;
                rp.adminAddLocation(name, z, msg);
                cout << "  " << msg << "\n";
                break;
            }
            case 3: {
                printHubList(rp);
                int mx = rp.graph.vertexCount() - 1;
                int a = readInt("  Hub A: ", 0, mx), b = readInt("  Hub B: ", 0, mx);
                double km = readDouble("  Distance (km): ", 0.1, 5000);
                int mn = readInt("  Travel time (min): ", 1, 5000);
                rp.adminAddRoad(a, b, km, mn, msg);
                cout << "  " << msg << "\n";
                break;
            }
            case 4: {
                int mx = rp.graph.vertexCount() - 1;
                int a = readInt("  Hub A: ", 0, mx), b = readInt("  Hub B: ", 0, mx);
                rp.adminRemoveRoad(a, b, msg);
                cout << "  " << msg << "\n";
                break;
            }
            case 5: {
                rp.graph.printMap();
                int id = readInt("  Hub ID: ", 0, rp.graph.vertexCount() - 1);
                bool open = !rp.graph.location(id).active;
                rp.adminSetLocationOpen(id, open, msg);
                cout << "  " << msg << "\n";
                break;
            }
            case 6: adminQueues(rp); break;
            case 7: {
                string log;
                int n = rp.autoDispatch(log);
                cout << "  Dispatched " << n << " request(s).\n" << log;
                break;
            }
            case 8: adminLeaderboard(rp); break;
            case 9: adminTripReports(rp); break;
            case 10: adminZoneReport(rp); break;
            case 11: adminUsers(rp); break;
            case 12: {
                int id = readInt("  Trip ID to delete (0 = back): ", 0, 999999);
                if (id == 0) break;
                rp.adminDeleteTrip(id, msg);
                cout << "  " << msg << "\n";
                break;
            }
            case 13: rp.undo(msg); cout << "  " << msg << "\n"; break;
            case 14: adminStats(rp); break;
        }
    }
}

// ---------------------------------------------------------------------------
// Entry
// ---------------------------------------------------------------------------
static void doRegister(RoutePulse& rp, int role) {
    banner(role == DRIVER ? "Register as Driver/Rider" : "Register as Passenger/Sender");
    string id = readLine("  Choose a login ID: ");
    string name = readLine("  Full name: ");
    string pw = readLine("  Password (min 4 chars): ");
    string plate, vtype;
    if (role == DRIVER) {
        plate = readLine("  Vehicle plate: ");
        int t = readInt("  Vehicle  1) Bike  2) Car  3) Van : ", 1, 3);
        vtype = t == 1 ? "Bike" : (t == 2 ? "Car" : "Van");
    }
    string msg;
    rp.registerUser(id, name, pw, role, plate, vtype, msg);
    cout << "  " << msg << "\n";
}

int main(int argc, char** argv) {
    RoutePulse rp;
    g_sys = &rp;
    for (int i = 1; i < argc; i++) {                // usage: routepulse [data_folder] [--echo]
        string a = argv[i];
        if (a == "--echo") g_echo = true; else rp.dataDir = a;
    }
    FileManager::loadAll(rp);

    cout << "\n=====================================================\n"
            "   ROUTEPULSE - Campus & Intercity Dispatch Engine\n"
            "   CS-214 Data Structures & Algorithms | GIKI\n"
            "=====================================================\n";
    cout << "  Loaded: " << rp.graph.vertexCount() << " hubs, " << rp.graph.roadCount() << " roads, "
         << rp.users.size() << " users, " << rp.history.size() << " past trips, "
         << rp.requests.size() << " active request(s).\n";

    while (true) {
        banner("MAIN MENU");
        cout << "  1) Login   2) Register passenger   3) Register driver\n"
                "  4) View campus & intercity map     0) Save & Exit\n";
        int c = readInt("  Choice: ", 0, 4);
        if (c == 0) break;
        if (c == 4) { rp.graph.printMap(); continue; }
        if (c == 2) { doRegister(rp, PASSENGER); continue; }
        if (c == 3) { doRegister(rp, DRIVER); continue; }
        string id = readLine("  User ID: ");
        string pw = readLine("  Password: ");
        string msg;
        User* u = rp.login(id, pw, msg);
        cout << "  " << msg << "\n";
        if (!u) continue;
        if (u->role == PASSENGER) passengerMenu(rp, u);
        else if (u->role == DRIVER) driverMenu(rp, u);
        else adminMenu(rp, u);
        FileManager::saveAll(rp);                    // persist on every logout
        cout << "  Logged out. Data saved.\n";
    }
    FileManager::saveAll(rp);
    cout << "\nAll data saved to " << rp.dataDir << "/. Goodbye!\n";
    return 0;
}
