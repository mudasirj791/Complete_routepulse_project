// Graph.h - Weighted undirected graph (adjacency list) + BFS, DFS, Dijkstra
#ifndef GRAPH_H
#define GRAPH_H

#include <string>
#include <iostream>
#include "Models.h"
#include "Queues.h"
#include "LinkedList_Stack.h"
using std::string;

const double INF = 1e18;

// Edge stored in a singly linked list hanging off each vertex.
struct EdgeNode {
    int to;
    double distKm;
    int timeMin;
    EdgeNode* next;
    EdgeNode(int t, double d, int m, EdgeNode* n) : to(t), distKm(d), timeMin(m), next(n) {}
};

struct Vertex {
    Location loc;
    EdgeNode* head;
    Vertex() : head(nullptr) {}
};

// Result of a single-source Dijkstra run.
class ShortestPaths {
public:
    int n;
    int source;
    double* dist;     // best distance in km from source (INF if unreachable)
    int* eta;         // travel minutes along that best-distance path
    int* parent;      // predecessor on the best path (-1 for source/unreachable)
    ShortestPaths(int size, int src) : n(size), source(src) {
        dist = new double[n]; eta = new int[n]; parent = new int[n];
        for (int i = 0; i < n; i++) { dist[i] = INF; eta[i] = 0; parent[i] = -1; }
    }
    ~ShortestPaths() { delete[] dist; delete[] eta; delete[] parent; }
    ShortestPaths(const ShortestPaths&) = delete;
    ShortestPaths& operator=(const ShortestPaths&) = delete;
    bool reachable(int v) const { return v >= 0 && v < n && dist[v] < INF; }
};

class Graph {
    Vertex* verts;
    int vCount;      // number of vertex slots in use (ids 0..vCount-1)
    int vCap;

    struct HeapItem { double d; int v; HeapItem() : d(0), v(0) {} HeapItem(double dd, int vv) : d(dd), v(vv) {} };
    struct HeapLess { bool operator()(const HeapItem& a, const HeapItem& b) const { return a.d < b.d; } };

    void ensureCap(int need) {
        if (need <= vCap) return;
        int nc = vCap;
        while (nc < need) nc *= 2;
        Vertex* nv = new Vertex[nc];
        for (int i = 0; i < vCount; i++) nv[i] = verts[i];   // shallow copy of head pointers
        delete[] verts;
        verts = nv;
        vCap = nc;
    }
    EdgeNode* findEdge(int a, int b) const {
        for (EdgeNode* e = verts[a].head; e; e = e->next) if (e->to == b) return e;
        return nullptr;
    }
    bool unlinkEdge(int a, int b, double& d, int& t) {   // remove a->b only
        EdgeNode* cur = verts[a].head;
        EdgeNode* prev = nullptr;
        while (cur) {
            if (cur->to == b) {
                d = cur->distKm; t = cur->timeMin;
                if (prev) prev->next = cur->next; else verts[a].head = cur->next;
                delete cur;
                return true;
            }
            prev = cur; cur = cur->next;
        }
        return false;
    }
    // recursive DFS helper
    void dfsVisit(int v, bool* seen, int& cnt) const {
        seen[v] = true;
        cnt++;
        for (EdgeNode* e = verts[v].head; e; e = e->next)
            if (!seen[e->to] && verts[e->to].loc.active) dfsVisit(e->to, seen, cnt);
    }
    // recursive path builder: print the parent chain source -> ... -> v
    void pathRec(const ShortestPaths& sp, int v, string& out) const {
        if (sp.parent[v] == -1) { out += verts[v].loc.name; return; }   // base case
        pathRec(sp, sp.parent[v], out);
        out += " -> " + verts[v].loc.name;
    }
public:
    Graph() : vCount(0), vCap(16) { verts = new Vertex[vCap]; }
    ~Graph() {
        for (int i = 0; i < vCount; i++) {
            EdgeNode* e = verts[i].head;
            while (e) { EdgeNode* nx = e->next; delete e; e = nx; }
        }
        delete[] verts;
    }
    Graph(const Graph&) = delete;
    Graph& operator=(const Graph&) = delete;

    int vertexCount() const { return vCount; }

    // ---- locations ---------------------------------------------------------
    int addLocation(const string& name, int zone) {              // O(1) amortised
        ensureCap(vCount + 1);
        verts[vCount].loc = Location(vCount, name, zone);
        verts[vCount].head = nullptr;
        return vCount++;
    }
    // Used when loading from disk (ids must arrive as 0,1,2...).
    void loadLocation(const Location& l) {
        ensureCap(l.id + 1);
        verts[l.id].loc = l;
        verts[l.id].head = nullptr;
        if (l.id + 1 > vCount) vCount = l.id + 1;
    }
    bool hasLocation(int id) const {                              // O(1)
        return id >= 0 && id < vCount && verts[id].loc.active;
    }
    bool existsSlot(int id) const { return id >= 0 && id < vCount; }
    const Location& location(int id) const { return verts[id].loc; }
    void setActive(int id, bool a) { if (existsSlot(id)) verts[id].loc.active = a; }
    int findByName(const string& name) const {
        for (int i = 0; i < vCount; i++)
            if (verts[i].loc.active && verts[i].loc.name == name) return i;
        return -1;
    }

    // ---- roads (undirected edges) ---------------------------------------
    bool hasRoad(int a, int b) const {
        return existsSlot(a) && existsSlot(b) && findEdge(a, b) != nullptr;
    }
    bool addRoad(int a, int b, double distKm, int timeMin) {
        if (!existsSlot(a) || !existsSlot(b) || a == b) return false;
        if (distKm <= 0 || timeMin <= 0) return false;
        if (findEdge(a, b)) return false;                         // already exists
        verts[a].head = new EdgeNode(b, distKm, timeMin, verts[a].head);
        verts[b].head = new EdgeNode(a, distKm, timeMin, verts[b].head);
        return true;
    }
    bool removeRoad(int a, int b, double& distKm, int& timeMin) {
        if (!existsSlot(a) || !existsSlot(b)) return false;
        double d2; int t2;
        bool ok = unlinkEdge(a, b, distKm, timeMin);
        if (ok) unlinkEdge(b, a, d2, t2);
        return ok;
    }
    int roadCount() const {
        int c = 0;
        for (int i = 0; i < vCount; i++)
            for (EdgeNode* e = verts[i].head; e; e = e->next)
                if (i < e->to) c++;
        return c;
    }
    const EdgeNode* edgesOf(int id) const { return verts[id].head; }

    // ---- traversals -------------------------------------------------------
    // BFS reachability between two hubs. O(V + E)
    bool isConnectedBFS(int src, int dst) const {
        if (!hasLocation(src) || !hasLocation(dst)) return false;
        bool* seen = new bool[vCount];
        for (int i = 0; i < vCount; i++) seen[i] = false;
        LinkedQueue<int> q;
        q.enqueue(src);
        seen[src] = true;
        bool found = false;
        int u;
        while (q.dequeue(u)) {
            if (u == dst) { found = true; break; }
            for (EdgeNode* e = verts[u].head; e; e = e->next)
                if (!seen[e->to] && verts[e->to].loc.active) { seen[e->to] = true; q.enqueue(e->to); }
        }
        delete[] seen;
        return found;
    }
    // DFS (recursive): how many hubs can be reached from src (including src). O(V + E)
    int reachableCountDFS(int src) const {
        if (!hasLocation(src)) return 0;
        bool* seen = new bool[vCount];
        for (int i = 0; i < vCount; i++) seen[i] = false;
        int cnt = 0;
        dfsVisit(src, seen, cnt);
        delete[] seen;
        return cnt;
    }
    int activeCount() const {
        int c = 0;
        for (int i = 0; i < vCount; i++) if (verts[i].loc.active) c++;
        return c;
    }

    // ---- Dijkstra -----------------------------------------------------------
    // Single-source shortest paths by distance, using a binary Min-Heap
    // with lazy deletion.  O((V + E) log V).  Caller owns the returned object.
    ShortestPaths* dijkstra(int src) const {
        ShortestPaths* sp = new ShortestPaths(vCount, src);
        if (!hasLocation(src)) return sp;
        MinHeap<HeapItem, HeapLess> pq(32);
        sp->dist[src] = 0;
        sp->eta[src] = 0;
        pq.push(HeapItem(0, src));
        HeapItem cur;
        while (pq.pop(cur)) {
            if (cur.d > sp->dist[cur.v]) continue;                // stale entry
            for (EdgeNode* e = verts[cur.v].head; e; e = e->next) {
                if (!verts[e->to].loc.active) continue;           // closed hub
                double nd = cur.d + e->distKm;
                if (nd < sp->dist[e->to]) {
                    sp->dist[e->to] = nd;
                    sp->eta[e->to] = sp->eta[cur.v] + e->timeMin;
                    sp->parent[e->to] = cur.v;
                    pq.push(HeapItem(nd, e->to));
                }
            }
        }
        return sp;
    }

    // Iterative path reconstruction using an ArrayStack (back-tracking).
    // Fills out[] with hub ids source->dest and returns the length.
    int pathNodes(const ShortestPaths& sp, int dest, int out[], int maxLen) const {
        if (!sp.reachable(dest)) return 0;
        ArrayStack<int> st;
        for (int v = dest; v != -1; v = sp.parent[v]) st.push(v);  // dest ... source
        int n = 0, v;
        while (st.pop(v) && n < maxLen) out[n++] = v;              // source ... dest
        return n;
    }
    // Recursive path reconstruction (readable string).
    string pathString(const ShortestPaths& sp, int dest) const {
        if (!sp.reachable(dest)) return "(no route)";
        string s;
        pathRec(sp, dest, s);
        return s;
    }

    // ---- display --------------------------------------------------------------
    void printMap() const {
        std::cout << "\n  ID  Hub                        Zone       Roads\n";
        std::cout << "  --------------------------------------------------------------\n";
        for (int i = 0; i < vCount; i++) {
            const Location& l = verts[i].loc;
            char buf[128];
            std::snprintf(buf, sizeof(buf), "  %-3d %-26s %-10s", l.id, l.name.c_str(), zoneName(l.zone));
            std::cout << buf << (l.active ? "" : "[CLOSED] ");
            bool first = true;
            for (EdgeNode* e = verts[i].head; e; e = e->next) {
                if (!first) std::cout << ", ";
                std::cout << e->to << "(" << num(e->distKm, 1) << "km)";
                first = false;
            }
            std::cout << "\n";
        }
    }
};

#endif
