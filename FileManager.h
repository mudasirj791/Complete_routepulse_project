// FileManager.h - Text-file persistence (fstream) for the whole system.
//   data/locations.txt  id|name|zone|active
//   data/routes.txt     src|dest|distance_km|time_min
//   data/users.txt      id|name|passHash|role|suspended|plate|vtype|online|loc|earnings|rSum|rCount
//   data/requests.txt   active (not yet completed) requests, restored into the queues
//   data/trips.txt      completed trip history
//   data/meta.txt       nextTripId|seqCounter (so IDs are never reused after a restart)
#ifndef FILEMANAGER_H
#define FILEMANAGER_H

#include <fstream>
#include <iostream>
#include <string>
#include "Engine.h"
#include <cstdlib>
#include <cerrno>
#include <sys/types.h>
#include <sys/stat.h>
#ifdef _WIN32
#  include <direct.h>
#  define RP_MKDIR(p) _mkdir(p)
#  define RP_GETCWD(b, n) _getcwd(b, n)
#else
#  include <unistd.h>
#  define RP_MKDIR(p) mkdir(p, 0777)
#  define RP_GETCWD(b, n) getcwd(b, n)
#endif
using std::string;

namespace FileManager {

// Create the data folder (and parents) if missing. Plain OS calls, no <filesystem>,
// so it works on old and new compilers on Windows, Linux and macOS.
inline void ensureDir(const string& d) {
    string cur;
    for (size_t i = 0; i < d.size(); i++) {
        char c = d[i];
        if (c == '/' || c == '\\') {
            if (!cur.empty() && cur != "." && cur != ".." && !(cur.size() == 2 && cur[1] == ':')) RP_MKDIR(cur.c_str());
        }
        cur += c;
    }
    if (!cur.empty() && cur != "." && cur != "..") RP_MKDIR(cur.c_str());
}

// True if we can create a file inside the folder.
inline bool canWriteDir(const string& d) {
    std::ofstream t((d + "/.rp_probe").c_str());
    bool ok = (bool)t;
    t.close();
    if (ok) std::remove((d + "/.rp_probe").c_str());
    return ok;
}

inline string currentDir() {
    char buf[1024];
    return RP_GETCWD(buf, sizeof(buf)) ? string(buf) : string("(unknown)");
}

// Append one completed trip immediately (crash-safe). O(1)
inline bool appendTripRecord(const string& path, const Request& r) {
    std::ofstream out(path.c_str(), std::ios::app);
    if (!out) return false;
    out << r.toFileString() << "\n";
    return true;
}

inline bool isDataLine(const string& line) {
    return !line.empty() && line[0] != '#' && line != "\r";
}

// Growable array of Request* used while loading (no STL containers).
struct ReqArray {
    Request** a; int n; int cap;
    ReqArray() : n(0), cap(16) { a = new Request*[cap]; }
    ~ReqArray() { delete[] a; }
    void add(Request* r) {
        if (n == cap) { Request** b = new Request*[cap * 2]; for (int i = 0; i < n; i++) b[i] = a[i]; delete[] a; a = b; cap *= 2; }
        a[n++] = r;
    }
};

inline bool saveAll(const RoutePulse& rp) {
    const string& d = rp.dataDir;
    ensureDir(d);
    bool ok = true;
    if (!canWriteDir(d)) {
        std::cout << "[ERROR] Cannot write to data folder '" << d << "'. Nothing was saved.\n"
                  << "        Current folder is: " << currentDir() << "\n"
                  << "        Run the program from a folder you can write to, or pass another folder: ./routepulse C:/Users/you/rpdata\n";
        return false;
    }
    {   // locations
        std::ofstream f((d + "/locations.txt").c_str());
        f << "# id|name|zone(0=Campus,1=Intercity)|active\n";
        for (int i = 0; i < rp.graph.vertexCount(); i++) f << rp.graph.location(i).toFileString() << "\n";
    }
    {   // routes (each undirected road written once)
        std::ofstream f((d + "/routes.txt").c_str());
        f << "# src|dest|distance_km|time_min\n";
        for (int i = 0; i < rp.graph.vertexCount(); i++)
            for (const EdgeNode* e = rp.graph.edgesOf(i); e; e = e->next)
                if (i < e->to) f << i << "|" << e->to << "|" << num(e->distKm, 2) << "|" << e->timeMin << "\n";
    }
    {   // users (sorted by id with Merge Sort so the file is tidy)
        int cap = rp.users.size();
        User** arr = new User*[cap > 0 ? cap : 1];
        int n = 0;
        rp.users.forEach([&](const string&, User* u) { arr[n++] = u; });
        mergeSort(arr, n, [](User* a, User* b) { return a->id < b->id; });
        std::ofstream f((d + "/users.txt").c_str());
        f << "# id|name|passHash|role|suspended|plate|vtype|online|loc|earnings|ratingSum|ratingCount\n";
        for (int i = 0; i < n; i++) f << arr[i]->toFileString() << "\n";
        delete[] arr;
    }
    {   // active requests
        std::ofstream f((d + "/requests.txt").c_str());
        f << "# active requests: id|passenger|driver|pickup|dest|km|eta|fare|type|urgent|status|zone|rating|seq\n";
        rp.requests.forEach([&](const string&, Request* r) {
            if (r->status != CANCELLED && r->status != COMPLETED) f << r->toFileString() << "\n";
        });
    }
    {   // counters
        std::ofstream f((d + "/meta.txt").c_str());
        f << rp.nextTripId << "|" << rp.seqCounter << "\n";
    }
    {   // trip history (rewritten in order; covers deletions + ratings)
        std::ofstream f((d + "/trips.txt").c_str());
        f << "# completed trips: id|passenger|driver|pickup|dest|km|eta|fare|type|urgent|status|zone|rating|seq\n";
        rp.history.forEach([&](Request* r) { f << r->toFileString() << "\n"; });
        if (!f) ok = false;
    }
    return ok;
}

// Loads everything. If no data exists yet, seeds demo data and saves it.
inline void loadAll(RoutePulse& rp) {
    const string& d = rp.dataDir;
    ensureDir(d);
    string line;
    std::ifstream fl((d + "/locations.txt").c_str());
    if (!fl) {                                       // first run
        rp.seedDefaults();
        saveAll(rp);
        std::cout << "[first run] Demo data created in " << d << "/\n";
        return;
    }
    int bad = 0;
    while (std::getline(fl, line)) {
        if (!isDataLine(line)) continue;
        Location l;
        if (Location::fromFileString(line, l) && l.id >= 0) rp.graph.loadLocation(l); else bad++;
    }
    {
        std::ifstream f((d + "/routes.txt").c_str());
        while (std::getline(f, line)) {
            if (!isDataLine(line)) continue;
            string p[4];
            if (splitPipe(line, p, 4) < 4 || !rp.graph.addRoad(toInt(p[0]), toInt(p[1]), toDbl(p[2]), toInt(p[3]))) bad++;
        }
    }
    {
        std::ifstream f((d + "/users.txt").c_str());
        while (std::getline(f, line)) {
            if (!isDataLine(line)) continue;
            User* u = new User();
            if (!User::fromFileString(line, *u)) { delete u; bad++; continue; }
            rp.users.put(u->id, u);
            if (u->role == DRIVER && !u->vehicle.plate.empty()) rp.plates.put(u->vehicle.plate, u);
        }
    }
    int maxId = 1000;
    long maxSeq = 0;
    {   // active requests: restore FIFO order by sorting on seq before enqueueing
        ReqArray reqs;
        std::ifstream f((d + "/requests.txt").c_str());
        while (std::getline(f, line)) {
            if (!isDataLine(line)) continue;
            Request* r = new Request();
            if (!Request::fromFileString(line, *r)) { delete r; bad++; continue; }
            reqs.add(r);
        }
        mergeSort(reqs.a, reqs.n, [](Request* a, Request* b) { return a->seq < b->seq; });
        for (int i = 0; i < reqs.n; i++) {
            Request* r = reqs.a[i];
            rp.requests.put(num(r->id, 0), r);
            if (r->status == PENDING) rp.enqueueRequest(r);
            else if (!r->driverId.empty()) rp.activeByDriver.put(r->driverId, r);
            if (r->id > maxId) maxId = r->id;
            if (r->seq > maxSeq) maxSeq = r->seq;
        }
    }
    {
        std::ifstream f((d + "/trips.txt").c_str());
        while (std::getline(f, line)) {
            if (!isDataLine(line)) continue;
            Request* r = new Request();
            if (!Request::fromFileString(line, *r)) { delete r; bad++; continue; }
            rp.history.append(r);
            rp.idTree.insert(r);
            rp.fareTree.insert(r);
            if (r->id > maxId) maxId = r->id;
            if (r->seq > maxSeq) maxSeq = r->seq;
        }
    }
    rp.nextTripId = maxId + 1;
    rp.seqCounter = maxSeq;
    {   // saved counters win if they are larger (cancelled IDs are never reused)
        std::ifstream f((d + "/meta.txt").c_str());
        if (std::getline(f, line)) {
            string p[2];
            if (splitPipe(line, p, 2) == 2) {
                if (toInt(p[0]) > rp.nextTripId) rp.nextTripId = toInt(p[0]);
                if ((long)toDbl(p[1]) > rp.seqCounter) rp.seqCounter = (long)toDbl(p[1]);
            }
        }
    }
    if (bad) std::cout << "[warning] " << bad << " malformed data line(s) were skipped.\n";
}

}  // namespace FileManager

#endif
