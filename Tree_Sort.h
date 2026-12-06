// Tree_Sort.h - Binary Search Tree, Merge Sort, Quick Sort, recursive analytics
#ifndef TREE_SORT_H
#define TREE_SORT_H

#include <iostream>
#include "Models.h"

// Result holder for zone revenue aggregation.
struct ZoneReport {
    double revenue[2];     // index = Zone (CAMPUS / INTERCITY)
    int trips[2];
    ZoneReport() { revenue[0] = revenue[1] = 0; trips[0] = trips[1] = 0; }
};

// ===========================================================================
// TripBST: BST of Request* (completed trips).
// Mode BY_ID indexes on trip id; mode BY_FARE indexes on (fare, id) so equal
// fares are still unique keys.  insert/search/remove are O(log N) on average
// (O(N) worst case for a degenerate tree).  All of them are RECURSIVE.
// ===========================================================================
class TripBST {
public:
    enum Mode { BY_ID, BY_FARE };
private:
    struct Node {
        Request* trip;
        Node* left;
        Node* right;
        Node(Request* t) : trip(t), left(nullptr), right(nullptr) {}
    };
    Node* root;
    Mode mode;
    int count;

    // true if a should be placed before b
    bool lessThan(const Request* a, const Request* b) const {
        if (mode == BY_ID) return a->id < b->id;
        if (a->fare != b->fare) return a->fare < b->fare;
        return a->id < b->id;
    }
    Node* insertRec(Node* n, Request* t) {
        if (!n) { count++; return new Node(t); }                 // base case
        if (lessThan(t, n->trip)) n->left = insertRec(n->left, t);
        else if (lessThan(n->trip, t)) n->right = insertRec(n->right, t);
        return n;                                                 // duplicate key ignored
    }
    Node* searchRec(Node* n, int id) const {                      // BY_ID only
        if (!n) return nullptr;
        if (id == n->trip->id) return n;
        return id < n->trip->id ? searchRec(n->left, id) : searchRec(n->right, id);
    }
    Node* minNode(Node* n) const { while (n->left) n = n->left; return n; }
    Node* removeRec(Node* n, const Request* t) {
        if (!n) return nullptr;
        if (lessThan(t, n->trip)) n->left = removeRec(n->left, t);
        else if (lessThan(n->trip, t)) n->right = removeRec(n->right, t);
        else {                                                    // found it
            if (!n->left)  { Node* r = n->right; delete n; count--; return r; }
            if (!n->right) { Node* l = n->left;  delete n; count--; return l; }
            Node* succ = minNode(n->right);                       // two children: in-order successor
            n->trip = succ->trip;
            n->right = removeRec(n->right, succ->trip);
        }
        return n;
    }
    void inOrderRec(Node* n, Request** out, int& i) const {
        if (!n) return;
        inOrderRec(n->left, out, i);
        out[i++] = n->trip;
        inOrderRec(n->right, out, i);
    }
    void rangeRec(Node* n, double lo, double hi, Request** out, int& i) const {   // BY_FARE
        if (!n) return;
        if (n->trip->fare > lo) rangeRec(n->left, lo, hi, out, i);
        if (n->trip->fare >= lo && n->trip->fare <= hi) out[i++] = n->trip;
        if (n->trip->fare < hi) rangeRec(n->right, lo, hi, out, i);
    }
    int heightRec(Node* n) const {
        if (!n) return 0;
        int l = heightRec(n->left), r = heightRec(n->right);
        return 1 + (l > r ? l : r);
    }
    void zoneRec(Node* n, ZoneReport& rep) const {                // post/pre-order aggregation
        if (!n) return;
        rep.revenue[n->trip->zone] += n->trip->fare;
        rep.trips[n->trip->zone]++;
        zoneRec(n->left, rep);
        zoneRec(n->right, rep);
    }
    void freeRec(Node* n) {
        if (!n) return;
        freeRec(n->left);
        freeRec(n->right);
        delete n;
    }
public:
    TripBST(Mode m = BY_ID) : root(nullptr), mode(m), count(0) {}
    ~TripBST() { freeRec(root); }
    TripBST(const TripBST&) = delete;
    TripBST& operator=(const TripBST&) = delete;

    void insert(Request* t) { root = insertRec(root, t); }
    Request* search(int id) const { Node* n = searchRec(root, id); return n ? n->trip : nullptr; }
    void remove(const Request* t) { root = removeRec(root, t); }
    int size() const { return count; }
    int height() const { return heightRec(root); }

    // In-order traversal into out[] (caller supplies >= size() slots). O(N)
    int inOrder(Request** out) const { int i = 0; inOrderRec(root, out, i); return i; }
    // All trips with lo <= fare <= hi (BY_FARE tree only). O(log N + k)
    int fareRange(double lo, double hi, Request** out) const {
        int i = 0;
        rangeRec(root, lo, hi, out, i);
        return i;
    }
    // Recursive zone revenue aggregation over the whole tree. O(N)
    void zoneRevenue(ZoneReport& rep) const { zoneRec(root, rep); }
    void clear() { freeRec(root); root = nullptr; count = 0; }
};

// ===========================================================================
// Sorting algorithms on arrays of pointers/values with a comparator.
// 'before(a,b)' returns true if a must come before b.
// ===========================================================================

// Merge Sort - stable, O(N log N) in every case, O(N) extra space.
template <typename T, typename Cmp>
void mergeSortRec(T* a, T* tmp, int lo, int hi, Cmp before) {
    if (hi - lo < 1) return;                      // base case: 0 or 1 element
    int mid = lo + (hi - lo) / 2;
    mergeSortRec(a, tmp, lo, mid, before);
    mergeSortRec(a, tmp, mid + 1, hi, before);
    int i = lo, j = mid + 1, k = lo;
    while (i <= mid && j <= hi) {
        if (before(a[j], a[i])) tmp[k++] = a[j++];   // take right only if strictly before -> stable
        else tmp[k++] = a[i++];
    }
    while (i <= mid) tmp[k++] = a[i++];
    while (j <= hi)  tmp[k++] = a[j++];
    for (int x = lo; x <= hi; x++) a[x] = tmp[x];
}
template <typename T, typename Cmp>
void mergeSort(T* a, int n, Cmp before) {
    if (n < 2) return;
    T* tmp = new T[n];
    mergeSortRec(a, tmp, 0, n - 1, before);
    delete[] tmp;
}

// Quick Sort - Lomuto partition with median-of-three pivot.
// Average O(N log N), worst case O(N^2), in-place (O(log N) stack).
template <typename T, typename Cmp>
void quickSortRec(T* a, int lo, int hi, Cmp before) {
    if (lo >= hi) return;
    int mid = lo + (hi - lo) / 2;
    // median-of-three: put median of a[lo], a[mid], a[hi] at a[hi]
    if (before(a[mid], a[lo])) { T t = a[mid]; a[mid] = a[lo]; a[lo] = t; }
    if (before(a[hi], a[lo]))  { T t = a[hi];  a[hi]  = a[lo]; a[lo] = t; }
    if (before(a[mid], a[hi])) { T t = a[mid]; a[mid] = a[hi]; a[hi] = t; }
    T pivot = a[hi];
    int i = lo - 1;
    for (int j = lo; j < hi; j++) {
        if (before(a[j], pivot)) { i++; T t = a[i]; a[i] = a[j]; a[j] = t; }
    }
    T t = a[i + 1]; a[i + 1] = a[hi]; a[hi] = t;
    quickSortRec(a, lo, i, before);
    quickSortRec(a, i + 2, hi, before);
}
template <typename T, typename Cmp>
void quickSort(T* a, int n, Cmp before) { quickSortRec(a, 0, n - 1, before); }

// ===========================================================================
// Recursive zone revenue aggregation over the trip BST (walk the whole tree).
// ===========================================================================

// Generic recursive version over a sorted array slice (divide & conquer).
// Splits the array in half, aggregates each half, then combines. O(N), depth O(log N).
inline void calculateZoneRevenue(Request** trips, int lo, int hi, ZoneReport& rep) {
    if (lo > hi) return;                                      // base case: empty
    if (lo == hi) {                                           // base case: single trip
        rep.revenue[trips[lo]->zone] += trips[lo]->fare;
        rep.trips[trips[lo]->zone]++;
        return;
    }
    int mid = lo + (hi - lo) / 2;
    calculateZoneRevenue(trips, lo, mid, rep);
    calculateZoneRevenue(trips, mid + 1, hi, rep);
}

#endif
