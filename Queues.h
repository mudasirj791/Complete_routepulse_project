// Queues.h - Linked-List FIFO Queue + Array-based Binary Min-Heap (Priority Queue)
#ifndef QUEUES_H
#define QUEUES_H

// ---------------------------------------------------------------------------
// LinkedQueue<T>: FIFO queue on a singly linked list with head & tail pointers.
// enqueue / dequeue / front are all O(1).
// ---------------------------------------------------------------------------
template <typename T>
class LinkedQueue {
    struct Node {
        T data;
        Node* next;
        Node(const T& d) : data(d), next(nullptr) {}
    };
    Node* head;
    Node* tail;
    int count;
public:
    LinkedQueue() : head(nullptr), tail(nullptr), count(0) {}
    ~LinkedQueue() { clear(); }
    LinkedQueue(const LinkedQueue&) = delete;
    LinkedQueue& operator=(const LinkedQueue&) = delete;

    void enqueue(const T& v) {
        Node* n = new Node(v);
        if (tail) tail->next = n; else head = n;
        tail = n;
        count++;
    }
    bool dequeue(T& out) {
        if (!head) return false;
        Node* n = head;
        out = n->data;
        head = head->next;
        if (!head) tail = nullptr;
        delete n;
        count--;
        return true;
    }
    bool front(T& out) const {
        if (!head) return false;
        out = head->data;
        return true;
    }
    bool empty() const { return head == nullptr; }
    int size() const { return count; }
    void clear() { T tmp; while (dequeue(tmp)) {} }

    template <typename F>
    void forEach(F fn) const { for (Node* c = head; c; c = c->next) fn(c->data); }
};

// ---------------------------------------------------------------------------
// MinHeap<T, Less>: array-based binary heap. 'Less(a,b)' true => a has higher
// priority (comes out first).  push / pop are O(log N), top is O(1).
// Used for: (1) Dijkstra's algorithm, (2) urgent dispatch queue,
//           (3) nearest-driver matching.
// ---------------------------------------------------------------------------
template <typename T, typename Less>
class MinHeap {
    T* arr;
    int cap;
    int n;
    Less less;

    void grow() {
        int nc = cap * 2;
        T* na = new T[nc];
        for (int i = 0; i < n; i++) na[i] = arr[i];
        delete[] arr;
        arr = na;
        cap = nc;
    }
    void swapAt(int a, int b) { T t = arr[a]; arr[a] = arr[b]; arr[b] = t; }
    void siftUp(int i) {
        while (i > 0) {
            int p = (i - 1) / 2;
            if (less(arr[i], arr[p])) { swapAt(i, p); i = p; }
            else break;
        }
    }
    void siftDown(int i) {
        while (true) {
            int l = 2 * i + 1, r = 2 * i + 2, best = i;
            if (l < n && less(arr[l], arr[best])) best = l;
            if (r < n && less(arr[r], arr[best])) best = r;
            if (best == i) break;
            swapAt(i, best);
            i = best;
        }
    }
public:
    MinHeap(int initialCap = 16) : cap(initialCap), n(0) { arr = new T[cap]; }
    ~MinHeap() { delete[] arr; }
    MinHeap(const MinHeap&) = delete;
    MinHeap& operator=(const MinHeap&) = delete;

    void push(const T& v) {
        if (n == cap) grow();
        arr[n] = v;
        siftUp(n);
        n++;
    }
    bool pop(T& out) {
        if (n == 0) return false;
        out = arr[0];
        arr[0] = arr[n - 1];
        n--;
        if (n > 0) siftDown(0);
        return true;
    }
    bool top(T& out) const {
        if (n == 0) return false;
        out = arr[0];
        return true;
    }
    bool empty() const { return n == 0; }
    int size() const { return n; }
    void clear() { n = 0; }

    // Read-only access for display (heap order, not sorted order).
    const T& at(int i) const { return arr[i]; }
};

#endif
