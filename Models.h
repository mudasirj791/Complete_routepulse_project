// Models.h - Core domain classes for RoutePulse
// User, Vehicle, Location, Request/Trip and small helper utilities.
#ifndef MODELS_H
#define MODELS_H

#include <string>
#include <cstdlib>
#include <cstdio>
using std::string;

enum Role { PASSENGER = 0, DRIVER = 1, ADMIN = 2 };
enum ReqType { RIDE = 0, PARCEL = 1 };
enum Status { PENDING = 0, ASSIGNED = 1, PICKED_UP = 2, IN_TRANSIT = 3,
              COMPLETED = 4, CANCELLED = 5 };
enum Zone { CAMPUS = 0, INTERCITY = 1 };

inline const char* roleName(int r) {
    return r == PASSENGER ? "Passenger/Sender" : (r == DRIVER ? "Driver/Rider" : "Admin");
}
inline const char* statusName(int s) {
    switch (s) {
        case PENDING:    return "Pending";
        case ASSIGNED:   return "Assigned";
        case PICKED_UP:  return "Picked Up";
        case IN_TRANSIT: return "In Transit";
        case COMPLETED:  return "Completed";
        default:         return "Cancelled";
    }
}
inline const char* zoneName(int z) { return z == CAMPUS ? "Campus" : "Intercity"; }

// ---- helpers --------------------------------------------------------------
// Splits a pipe-delimited line into at most maxParts fields. Returns count.
inline int splitPipe(const string& line, string parts[], int maxParts) {
    int n = 0;
    string cur;
    for (size_t i = 0; i <= line.size(); i++) {
        if (i == line.size() || line[i] == '|') {
            if (n < maxParts) parts[n++] = cur;
            cur.clear();
        } else cur += line[i];
    }
    return n;
}
inline int toInt(const string& s)    { return std::atoi(s.c_str()); }
inline double toDbl(const string& s) { return std::atof(s.c_str()); }
inline string num(double v, int prec = 2) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.*f", prec, v);
    return string(buf);
}
// Simple (educational, NOT cryptographic) password hash: FNV-1a 64-bit.
inline string hashPassword(const string& pw) {
    unsigned long long h = 1469598103934665603ULL;
    for (size_t i = 0; i < pw.size(); i++) {
        h ^= (unsigned char)pw[i];
        h *= 1099511628211ULL;
    }
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%016llx", h);
    return string(buf);
}

// ---- Vehicle --------------------------------------------------------------
struct Vehicle {
    string plate;   // e.g. "LEA-1234"
    string type;    // Bike / Car / Van
    Vehicle() {}
    Vehicle(const string& p, const string& t) : plate(p), type(t) {}
    bool isEmpty() const { return plate.empty(); }
};

// ---- Location (graph vertex data) ------------------------------------------
struct Location {
    int id;
    string name;
    int zone;       // CAMPUS or INTERCITY
    bool active;    // soft-delete flag (makes admin undo trivial)
    Location() : id(-1), zone(CAMPUS), active(true) {}
    Location(int i, const string& n, int z) : id(i), name(n), zone(z), active(true) {}
    string toFileString() const {
        return num(id, 0) + "|" + name + "|" + num(zone, 0) + "|" + (active ? "1" : "0");
    }
    static bool fromFileString(const string& line, Location& l) {
        string p[4];
        int n = splitPipe(line, p, 4);
        if (n < 4) return false;
        l.id = toInt(p[0]); l.name = p[1]; l.zone = toInt(p[2]); l.active = (p[3] == "1");
        return true;
    }
};

// ---- User -----------------------------------------------------------------
class User {
public:
    string id;            // unique login ID, e.g. "P001", "D001", "A001"
    string name;
    string passHash;
    int role;
    bool suspended;
    // driver-only data
    Vehicle vehicle;
    bool online;
    int currentLoc;       // driver's current hub id
    double earnings;
    // rating (drivers receive ratings)
    int ratingSum;
    int ratingCount;

    User() : role(PASSENGER), suspended(false), online(false), currentLoc(0),
             earnings(0), ratingSum(0), ratingCount(0) {}

    double avgRating() const { return ratingCount == 0 ? 0.0 : (double)ratingSum / ratingCount; }
    void addRating(int stars) { ratingSum += stars; ratingCount++; }

    // id|name|passHash|role|suspended|plate|vtype|online|loc|earnings|rSum|rCount
    string toFileString() const {
        return id + "|" + name + "|" + passHash + "|" + num(role, 0) + "|" +
               (suspended ? "1" : "0") + "|" + vehicle.plate + "|" + vehicle.type + "|" +
               (online ? "1" : "0") + "|" + num(currentLoc, 0) + "|" + num(earnings, 2) + "|" +
               num(ratingSum, 0) + "|" + num(ratingCount, 0);
    }
    static bool fromFileString(const string& line, User& u) {
        string p[12];
        int n = splitPipe(line, p, 12);
        if (n < 12) return false;
        u.id = p[0]; u.name = p[1]; u.passHash = p[2]; u.role = toInt(p[3]);
        u.suspended = (p[4] == "1"); u.vehicle = Vehicle(p[5], p[6]);
        u.online = (p[7] == "1"); u.currentLoc = toInt(p[8]); u.earnings = toDbl(p[9]);
        u.ratingSum = toInt(p[10]); u.ratingCount = toInt(p[11]);
        return true;
    }
};

// ---- Request / Trip ---------------------------------------------------------
// One class represents a booking through its whole life: a TripRequest while
// pending/active, and a finished Trip once COMPLETED (then moved to history).
class Request {
public:
    int id;
    string passengerId;
    string driverId;       // empty until assigned
    int pickup, dest;
    double distanceKm;
    int etaMin;
    double fare;
    int type;              // RIDE / PARCEL
    bool urgent;
    int status;
    int zone;              // CAMPUS or INTERCITY (for zone revenue reports)
    int rating;            // 0 = not rated
    long seq;              // arrival order (tie-breaker for heap)

    Request() : id(0), pickup(0), dest(0), distanceKm(0), etaMin(0), fare(0),
                type(RIDE), urgent(false), status(PENDING), zone(CAMPUS), rating(0), seq(0) {}

    // id|passenger|driver|pickup|dest|dist|eta|fare|type|urgent|status|zone|rating|seq
    string toFileString() const {
        return num(id, 0) + "|" + passengerId + "|" + driverId + "|" + num(pickup, 0) + "|" +
               num(dest, 0) + "|" + num(distanceKm, 2) + "|" + num(etaMin, 0) + "|" +
               num(fare, 2) + "|" + num(type, 0) + "|" + (urgent ? "1" : "0") + "|" +
               num(status, 0) + "|" + num(zone, 0) + "|" + num(rating, 0) + "|" + num((double)seq, 0);
    }
    static bool fromFileString(const string& line, Request& r) {
        string p[14];
        int n = splitPipe(line, p, 14);
        if (n < 14) return false;
        r.id = toInt(p[0]); r.passengerId = p[1]; r.driverId = p[2];
        r.pickup = toInt(p[3]); r.dest = toInt(p[4]); r.distanceKm = toDbl(p[5]);
        r.etaMin = toInt(p[6]); r.fare = toDbl(p[7]); r.type = toInt(p[8]);
        r.urgent = (p[9] == "1"); r.status = toInt(p[10]); r.zone = toInt(p[11]);
        r.rating = toInt(p[12]); r.seq = (long)toDbl(p[13]);
        return true;
    }
};

#endif
