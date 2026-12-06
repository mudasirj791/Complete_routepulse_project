// Engine.h - The RoutePulse core: ties every data structure together.
//   AuthManager  -> HashMap          FareEngine     -> pure formula
//   Routing      -> Graph/Dijkstra   DispatchManager-> LinkedQueue + MinHeap
//   TripHistory  -> Doubly Linked List + 2 BSTs      Undo -> LinkedStack
//   Reports      -> Merge/Quick Sort + recursion
#ifndef ENGINE_H
#define ENGINE_H

#include <string>
#include <iostream>
#include <cmath>
#include "Models.h"
#include "HashMap.h"
#include "Graph.h"
#include "Queues.h"
#include "LinkedList_Stack.h"
#include "Tree_Sort.h"
using std::string;

// Defined in FileManager.h (declared here so completeTrip() can persist at once).
namespace FileManager { inline bool appendTripRecord(const string& path, const Request& r); }

// ---------------------------------------------------------------------------
// FareEngine:  Fare = Base + (5 * ETA_min) + (40 * Distance_km) * ParcelMultiplier
// Urgent bookings pay a 1.5x express surcharge on the whole fare.  O(1)
// ---------------------------------------------------------------------------
struct FareEngine {
    static constexpr double BASE = 100.0;
    static constexpr double PER_MIN = 5.0;
    static constexpr double PER_KM = 40.0;
    static double calculateFare(double distKm, int etaMin, int type, bool urgent) {
        double mult = (type == PARCEL) ? 1.25 : 1.0;
        double fare = BASE + PER_MIN * etaMin + PER_KM * distKm * mult;
        if (urgent) fare *= 1.5;
        return std::floor(fare * 100.0 + 0.5) / 100.0;
    }
};

// Price/route quote shown to the passenger before they confirm.
struct Quote {
    bool ok;
    string err;
    int pickup, dest, type;
    bool urgent;
    double distKm;
    int etaMin;
    double fare;
    int zone;
    string path;
    Quote() : ok(false), pickup(0), dest(0), type(RIDE), urgent(false),
              distKm(0), etaMin(0), fare(0), zone(CAMPUS) {}
};

// ---- Admin undo records --------------------------------------------------------
enum ActionKind { A_NONE, A_ADD_ROAD, A_REMOVE_ROAD, A_ADD_LOCATION, A_CLOSE_LOCATION,
                  A_OPEN_LOCATION, A_SUSPEND_USER, A_UNSUSPEND_USER, A_DELETE_USER };
struct AdminAction {
    int kind;
    int a, b;
    double dist;
    int time;
    User* user;
    string text;
    AdminAction() : kind(A_NONE), a(0), b(0), dist(0), time(0), user(nullptr) {}
};

// ---- Heap comparators ----------------------------------------------------------
// Urgent queue order: urgent parcels first, then urgent rides, FIFO inside a tier.
struct UrgentLess {
    bool operator()(Request* x, Request* y) const {
        int tx = (x->type == PARCEL) ? 0 : 1, ty = (y->type == PARCEL) ? 0 : 1;
        if (tx != ty) return tx < ty;
        return x->seq < y->seq;
    }
};
// Driver matching order: nearest first, then higher rating, then lower id.
struct Candidate {
    double dist;
    double rating;
    string id;
    User* u;
    Candidate() : dist(0), rating(0), u(nullptr) {}
};
struct CandidateLess {
    bool operator()(const Candidate& x, const Candidate& y) const {
        if (x.dist != y.dist) return x.dist < y.dist;
        if (x.rating != y.rating) return x.rating > y.rating;
        return x.id < y.id;
    }
};

// ===========================================================================
class RoutePulse {
public:
    // ---- data structures (one job each) ----
    Graph graph;                                   // campus + intercity map
    HashMap<User*> users;                          // user id    -> User*
    HashMap<User*> plates;                         // vehicle plate -> driver
    HashMap<Request*> requests;                    // trip id    -> active request
    HashMap<Request*> activeByDriver;              // driver id  -> current trip
    LinkedQueue<Request*> standardQueue;           // FIFO dispatch queue
    MinHeap<Request*, UrgentLess> urgentHeap;      // priority dispatch queue
    DoublyLinkedList<Request*> history;            // completed trips (fwd/back)
    TripBST idTree;                                // completed trips by id
    TripBST fareTree;                              // completed trips by fare
    LinkedStack<AdminAction> undoStack;            // admin rollback history

    int nextTripId;
    long seqCounter;
    string dataDir;

    RoutePulse() : idTree(TripBST::BY_ID), fareTree(TripBST::BY_FARE),
                   nextTripId(1001), seqCounter(0), dataDir("data") {}

    ~RoutePulse() {
        users.forEach([](const string&, User* u) { delete u; });
        requests.forEach([](const string&, Request* r) { delete r; });
        history.forEach([](Request* r) { delete r; });
        AdminAction a;
        while (undoStack.pop(a)) if (a.kind == A_DELETE_USER) delete a.user;
    }

    string tripsPath() const { return dataDir + "/trips.txt"; }

    static bool clean(const string& s) {
        if (s.empty()) return false;
        for (size_t i = 0; i < s.size(); i++)
            if (s[i] == '|' || s[i] == '\n' || s[i] == '\r') return false;
        return true;
    }

    // =======================================================================
    // AUTH  (HashMap, O(1) average)
    // =======================================================================
    User* registerUser(const string& id, const string& name, const string& pw, int role,
                       const string& plate, const string& vtype, string& msg) {
        if (!clean(id) || !clean(name) || pw.size() < 4 || !clean(pw)) {
            msg = "Invalid input (ID/name required, password >= 4 chars, no '|').";
            return nullptr;
        }
        if (role != PASSENGER && role != DRIVER) { msg = "Only Passenger or Driver can self-register."; return nullptr; }
        if (users.contains(id)) { msg = "That ID is already taken."; return nullptr; }
        if (role == DRIVER) {
            if (!clean(plate) || !clean(vtype)) { msg = "Drivers need a plate and vehicle type."; return nullptr; }
            if (plates.contains(plate)) { msg = "That vehicle plate is already registered."; return nullptr; }
        }
        User* u = new User();
        u->id = id; u->name = name; u->passHash = hashPassword(pw); u->role = role;
        if (role == DRIVER) { u->vehicle = Vehicle(plate, vtype); u->currentLoc = firstActiveLocation(); }
        users.put(id, u);
        if (role == DRIVER) plates.put(plate, u);
        msg = "Account created.";
        return u;
    }

    User* login(const string& id, const string& pw, string& msg) {
        User* u = nullptr;
        if (!users.get(id, u) || u->passHash != hashPassword(pw)) { msg = "Wrong ID or password."; return nullptr; }
        if (u->suspended) { msg = "This account is suspended. Contact the admin."; return nullptr; }
        msg = "Welcome, " + u->name + "!";
        return u;
    }

    int firstActiveLocation() const {
        for (int i = 0; i < graph.vertexCount(); i++) if (graph.hasLocation(i)) return i;
        return 0;
    }

    // =======================================================================
    // ROUTING + FARE  (Graph / Dijkstra)
    // =======================================================================
    Quote quote(int pickup, int dest, int type, bool urgent) const {
        Quote q;
        q.pickup = pickup; q.dest = dest; q.type = type; q.urgent = urgent;
        if (!graph.hasLocation(pickup) || !graph.hasLocation(dest)) { q.err = "Unknown or closed hub ID."; return q; }
        if (pickup == dest) { q.err = "Pickup and destination must differ."; return q; }
        if (!graph.isConnectedBFS(pickup, dest)) { q.err = "No connected route between these hubs."; return q; }
        ShortestPaths* sp = graph.dijkstra(pickup);
        if (!sp->reachable(dest)) { q.err = "No route found."; delete sp; return q; }
        q.distKm = sp->dist[dest];
        q.etaMin = sp->eta[dest];
        q.fare = FareEngine::calculateFare(q.distKm, q.etaMin, type, urgent);
        q.path = graph.pathString(*sp, dest);
        q.zone = (graph.location(pickup).zone == INTERCITY || graph.location(dest).zone == INTERCITY) ? INTERCITY : CAMPUS;
        q.ok = true;
        delete sp;
        return q;
    }

    // =======================================================================
    // BOOKING + DISPATCH QUEUES
    // =======================================================================
    Request* book(const User& passenger, const Quote& q) {
        if (!q.ok) return nullptr;
        Request* r = new Request();
        r->id = nextTripId++;
        r->passengerId = passenger.id;
        r->pickup = q.pickup; r->dest = q.dest;
        r->distanceKm = q.distKm; r->etaMin = q.etaMin; r->fare = q.fare;
        r->type = q.type; r->urgent = q.urgent; r->zone = q.zone;
        r->status = PENDING; r->seq = ++seqCounter;
        enqueueRequest(r);
        requests.put(num(r->id, 0), r);
        return r;
    }
    void enqueueRequest(Request* r) {              // O(1) FIFO  /  O(log N) heap
        if (r->urgent) urgentHeap.push(r); else standardQueue.enqueue(r);
    }

    bool cancel(const string& passengerId, int tripId, string& msg) {
        Request* r = nullptr;
        if (!requests.get(num(tripId, 0), r) || r->status == CANCELLED) { msg = "No such active request."; return false; }
        if (r->passengerId != passengerId) { msg = "That request is not yours."; return false; }
        if (r->status != PENDING) { msg = "Only PENDING requests can be cancelled."; return false; }
        r->status = CANCELLED;                     // lazy deletion: dropped when it reaches the queue head
        msg = "Request #" + num(tripId, 0) + " cancelled.";
        return true;
    }

    // Remove cancelled requests sitting at the front of either queue.
    void purgeCancelled() {
        Request* t = nullptr;
        while (urgentHeap.top(t) && t->status == CANCELLED) { urgentHeap.pop(t); discard(t); }
        while (standardQueue.front(t) && t->status == CANCELLED) { standardQueue.dequeue(t); discard(t); }
    }
    void discard(Request* t) { requests.remove(num(t->id, 0)); delete t; }

    // Next request to serve: urgent heap first, otherwise FIFO queue.
    bool peekNext(Request*& out) {
        purgeCancelled();
        if (urgentHeap.top(out)) return true;
        return standardQueue.front(out);
    }
    void popNext() {
        purgeCancelled();
        Request* t = nullptr;
        if (!urgentHeap.empty()) urgentHeap.pop(t); else standardQueue.dequeue(t);
    }

    Request* activeTripOf(const string& driverId) const {
        Request* r = nullptr;
        activeByDriver.get(driverId, r);
        return r;
    }
    void assignTo(Request* r, User* d) {
        r->status = ASSIGNED;
        r->driverId = d->id;
        activeByDriver.put(d->id, r);
    }

    // Nearest (then best-rated) free driver for this request. O(V log V + D log D)
    User* bestDriverFor(const Request* r) const {
        ShortestPaths* sp = graph.dijkstra(r->pickup);
        MinHeap<Candidate, CandidateLess> pool(16);
        users.forEach([&](const string&, User* u) {
            if (u->role == DRIVER && u->online && !u->suspended &&
                !activeByDriver.contains(u->id) && sp->reachable(u->currentLoc)) {
                Candidate c;
                c.dist = sp->dist[u->currentLoc]; c.rating = u->avgRating(); c.id = u->id; c.u = u;
                pool.push(c);
            }
        });
        delete sp;
        Candidate best;
        if (!pool.pop(best)) return nullptr;
        return best.u;
    }

    // Admin/system: match every waiting request to the best free driver.
    int autoDispatch(string& log) {
        int n = 0;
        Request* r = nullptr;
        while (peekNext(r)) {
            User* d = bestDriverFor(r);
            if (!d) { log += "  No free driver can reach request #" + num(r->id, 0) + " - waiting.\n"; break; }
            popNext();
            assignTo(r, d);
            log += "  Request #" + num(r->id, 0) + " -> " + d->name + " (" + d->id + ")\n";
            n++;
        }
        return n;
    }

    // Driver pulls the next request from the dispatch queue for himself.
    Request* driverAcceptNext(User* d, string& msg) {
        if (!d->online) { msg = "Go ONLINE first."; return nullptr; }
        if (activeTripOf(d->id)) { msg = "Finish your current trip first."; return nullptr; }
        Request* r = nullptr;
        if (!peekNext(r)) { msg = "Dispatch queue is empty."; return nullptr; }
        ShortestPaths* sp = graph.dijkstra(r->pickup);
        bool ok = sp->reachable(d->currentLoc);
        delete sp;
        if (!ok) { msg = "You cannot reach the pickup hub from your location."; return nullptr; }
        popNext();
        assignTo(r, d);
        msg = "Accepted request #" + num(r->id, 0) + ".";
        return r;
    }

    // Driver advances the stage: Assigned -> Picked Up -> In Transit -> Completed.
    Request* advanceStage(User* d, string& msg) {
        Request* r = activeTripOf(d->id);
        if (!r) { msg = "You have no active trip."; return nullptr; }
        if (r->status == ASSIGNED) { r->status = PICKED_UP; msg = "Picked up."; }
        else if (r->status == PICKED_UP) { r->status = IN_TRANSIT; msg = "On the way."; }
        else if (r->status == IN_TRANSIT) { completeTrip(r, d); msg = "Delivered! Trip completed."; }
        return r;
    }

    // Finalise: active request -> history (DLL) + both BSTs + trips.txt
    void completeTrip(Request* r, User* d) {
        r->status = COMPLETED;
        d->earnings += r->fare * 0.80;               // driver keeps 80 %
        d->currentLoc = r->dest;
        activeByDriver.remove(d->id);
        requests.remove(num(r->id, 0));
        history.append(r);                           // O(1)
        idTree.insert(r);                            // O(log N)
        fareTree.insert(r);                          // O(log N)
        FileManager::appendTripRecord(tripsPath(), *r);
    }

    bool rateDriver(const string& passengerId, int tripId, int stars, string& msg) {
        Request* r = idTree.search(tripId);
        if (!r) { msg = "No completed trip with that ID."; return false; }
        if (r->passengerId != passengerId) { msg = "That trip is not yours."; return false; }
        if (r->rating != 0) { msg = "You already rated this trip."; return false; }
        if (stars < 1 || stars > 5) { msg = "Rating must be 1-5."; return false; }
        r->rating = stars;
        User* d = nullptr;
        if (users.get(r->driverId, d)) d->addRating(stars);
        msg = "Thanks! Rating saved.";
        return true;
    }

    // Collect (not cancelled) active requests satisfying a predicate.
    template <typename F>
    int collectActive(Request** out, int maxN, F pred) const {
        int n = 0;
        requests.forEach([&](const string&, Request* r) {
            if (r->status != CANCELLED && pred(r) && n < maxN) out[n++] = r;
        });
        return n;
    }

    // =======================================================================
    // ADMIN OPERATIONS (all reversible ones push onto the undo stack)
    // =======================================================================
    void push(int kind, int a, int b, double dist, int time, User* u, const string& text) {
        AdminAction x;
        x.kind = kind; x.a = a; x.b = b; x.dist = dist; x.time = time; x.user = u; x.text = text;
        undoStack.push(x);
    }
    int adminAddLocation(const string& name, int zone, string& msg) {
        if (!clean(name)) { msg = "Invalid hub name."; return -1; }
        int id = graph.addLocation(name, zone);
        push(A_ADD_LOCATION, id, 0, 0, 0, nullptr, "Added hub " + name);
        msg = "Added hub #" + num(id, 0) + " '" + name + "'.";
        return id;
    }
    bool adminAddRoad(int a, int b, double km, int min, string& msg) {
        if (!graph.hasLocation(a) || !graph.hasLocation(b)) { msg = "Both hubs must exist and be open."; return false; }
        if (!graph.addRoad(a, b, km, min)) { msg = "Cannot add road (exists, same hub, or bad weights)."; return false; }
        push(A_ADD_ROAD, a, b, km, min, nullptr, "Added road " + num(a, 0) + "-" + num(b, 0));
        msg = "Road added.";
        return true;
    }
    bool adminRemoveRoad(int a, int b, string& msg) {
        double km; int min;
        if (!graph.removeRoad(a, b, km, min)) { msg = "No such road."; return false; }
        push(A_REMOVE_ROAD, a, b, km, min, nullptr, "Removed road " + num(a, 0) + "-" + num(b, 0));
        msg = "Road removed.";
        return true;
    }
    bool adminSetLocationOpen(int id, bool open, string& msg) {
        if (!graph.existsSlot(id)) { msg = "Unknown hub."; return false; }
        if (graph.location(id).active == open) { msg = open ? "Hub already open." : "Hub already closed."; return false; }
        graph.setActive(id, open);
        push(open ? A_OPEN_LOCATION : A_CLOSE_LOCATION, id, 0, 0, 0, nullptr,
             string(open ? "Reopened hub " : "Closed hub ") + graph.location(id).name);
        msg = open ? "Hub reopened." : "Hub closed (routes avoid it).";
        return true;
    }
    bool adminSuspend(const string& uid, bool suspend, string& msg) {
        User* u = nullptr;
        if (!users.get(uid, u)) { msg = "No such user."; return false; }
        if (u->role == ADMIN) { msg = "Admin accounts cannot be suspended."; return false; }
        if (u->suspended == suspend) { msg = suspend ? "Already suspended." : "Not suspended."; return false; }
        u->suspended = suspend;
        if (suspend) u->online = false;
        push(suspend ? A_SUSPEND_USER : A_UNSUSPEND_USER, 0, 0, 0, 0, u,
             string(suspend ? "Suspended " : "Unsuspended ") + uid);
        msg = suspend ? "User suspended." : "User reinstated.";
        return true;
    }
    bool hasActiveTrips(const string& uid) const {
        Request* tmp[1];
        return collectActive(tmp, 1, [&](Request* r) { return r->passengerId == uid || r->driverId == uid; }) > 0;
    }
    bool adminDeleteUser(const string& uid, string& msg) {
        User* u = nullptr;
        if (!users.get(uid, u)) { msg = "No such user."; return false; }
        if (u->role == ADMIN) { msg = "Admin accounts cannot be deleted."; return false; }
        if (hasActiveTrips(uid)) { msg = "User has active trips; resolve them first."; return false; }
        users.remove(uid);
        if (u->role == DRIVER) plates.remove(u->vehicle.plate);
        push(A_DELETE_USER, 0, 0, 0, 0, u, "Deleted " + uid);   // object kept alive for undo
        msg = "User deleted (undo available).";
        return true;
    }
    bool adminDeleteTrip(int tripId, string& msg) {
        Request* r = idTree.search(tripId);
        if (!r) { msg = "No completed trip with that ID."; return false; }
        DoublyLinkedList<Request*>::Node* n = history.find([&](Request* x) { return x->id == tripId; });
        idTree.remove(r);
        fareTree.remove(r);
        history.erase(n);                          // O(1) once located
        delete r;
        msg = "Trip record deleted.";
        return true;
    }
    bool undo(string& msg) {
        AdminAction a;
        if (!undoStack.pop(a)) { msg = "Nothing to undo."; return false; }
        double km; int min;
        switch (a.kind) {
            case A_ADD_ROAD:       graph.removeRoad(a.a, a.b, km, min); break;
            case A_REMOVE_ROAD:    graph.addRoad(a.a, a.b, a.dist, a.time); break;
            case A_ADD_LOCATION:   graph.setActive(a.a, false); break;
            case A_CLOSE_LOCATION: graph.setActive(a.a, true); break;
            case A_OPEN_LOCATION:  graph.setActive(a.a, false); break;
            case A_SUSPEND_USER:   a.user->suspended = false; break;
            case A_UNSUSPEND_USER: a.user->suspended = true; a.user->online = false; break;
            case A_DELETE_USER:
                users.put(a.user->id, a.user);
                if (a.user->role == DRIVER) plates.put(a.user->vehicle.plate, a.user);
                break;
            default: break;
        }
        msg = "Undid: " + a.text;
        return true;
    }

    // =======================================================================
    // REPORTS (sorting + recursion)
    // =======================================================================
    int collectDrivers(User** out, int maxN) const {
        int n = 0;
        users.forEach([&](const string&, User* u) { if (u->role == DRIVER && n < maxN) out[n++] = u; });
        return n;
    }
    int collectHistory(Request** out, int maxN) const {
        int n = 0;
        history.forEach([&](Request* r) { if (n < maxN) out[n++] = r; });
        return n;
    }

    void seedDefaults();
};

// ---------------------------------------------------------------------------
// Default demo data (used on first run when data/ is empty).
// ---------------------------------------------------------------------------
inline void RoutePulse::seedDefaults() {
    const char* names[14] = {"Main Gate", "Admin Block", "Academic Block", "Library", "Hostel Area",
                             "Girls Hostel", "Sports Complex", "Cafeteria", "Topi Bus Stop",
                             "Swabi Terminal", "Islamabad Terminal", "Peshawar Terminal",
                             "Rawalpindi Terminal", "Mardan Terminal"};
    for (int i = 0; i < 14; i++) graph.addLocation(names[i], i < 8 ? CAMPUS : INTERCITY);
    struct R { int a, b; double km; int min; };
    R roads[] = {
        {0,1,0.8,3},{1,2,0.5,2},{2,3,0.4,2},{3,4,0.9,4},{4,5,0.6,3},{4,7,0.5,2},{2,7,0.7,3},
        {7,6,0.8,3},{6,4,1.1,5},{0,6,1.3,5},{0,8,4.0,9},{8,9,22.0,30},{9,10,85.0,70},
        {8,13,35.0,45},{13,11,60.0,55},{9,13,45.0,55},{11,10,150.0,120},{10,12,15.0,25},{8,10,100.0,85}
    };
    for (size_t i = 0; i < sizeof(roads) / sizeof(roads[0]); i++)
        graph.addRoad(roads[i].a, roads[i].b, roads[i].km, roads[i].min);

    string m;
    User* a = new User();
    a->id = "A001"; a->name = "System Admin"; a->passHash = hashPassword("admin123"); a->role = ADMIN;
    users.put(a->id, a);
    registerUser("D001", "Ali Raza", "driver123", DRIVER, "BIK-101", "Bike", m);
    registerUser("D002", "Hamza Khan", "driver123", DRIVER, "CAR-202", "Car", m);
    registerUser("D003", "Bilal Ahmed", "driver123", DRIVER, "VAN-303", "Van", m);
    registerUser("P001", "Mudasir Jamal", "pass123", PASSENGER, "", "", m);
    registerUser("P002", "Ayesha Khan", "pass123", PASSENGER, "", "", m);
    User* d;
    if (users.get("D001", d)) { d->online = true; d->currentLoc = 0; }
    if (users.get("D002", d)) { d->online = true; d->currentLoc = 4; }
    if (users.get("D003", d)) { d->online = true; d->currentLoc = 8; }
}

#endif
