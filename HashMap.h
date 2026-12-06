// HashMap.h - Custom hash table with separate chaining.
// Keys are strings; values are stored by value (we store User* / Request*).
// Collisions are resolved with singly linked lists; hash = polynomial rolling hash.
#ifndef HASHMAP_H
#define HASHMAP_H

#include <string>
using std::string;

template <typename V>
class HashMap {
    struct Node {                 // singly linked list node (chain)
        string key;
        V value;
        Node* next;
        Node(const string& k, const V& v) : key(k), value(v), next(nullptr) {}
    };

    Node** buckets;               // dynamic array of chain heads
    int capacity;
    int count;

    // Polynomial rolling hash: h = (h * 31 + c) mod capacity   -- O(len)
    unsigned long hashOf(const string& key) const {
        unsigned long h = 0;
        for (size_t i = 0; i < key.size(); i++)
            h = h * 31UL + (unsigned char)key[i];
        return h;
    }
    int indexOf(const string& key) const { return (int)(hashOf(key) % (unsigned long)capacity); }

    void rehash() {               // double capacity when load factor > 0.75
        int newCap = capacity * 2;
        Node** nb = new Node*[newCap];
        for (int i = 0; i < newCap; i++) nb[i] = nullptr;
        for (int i = 0; i < capacity; i++) {
            Node* cur = buckets[i];
            while (cur) {
                Node* nxt = cur->next;
                int idx = (int)(hashOf(cur->key) % (unsigned long)newCap);
                cur->next = nb[idx];         // push to front of new chain
                nb[idx] = cur;
                cur = nxt;
            }
        }
        delete[] buckets;
        buckets = nb;
        capacity = newCap;
    }

public:
    HashMap(int cap = 16) : capacity(cap), count(0) {
        buckets = new Node*[capacity];
        for (int i = 0; i < capacity; i++) buckets[i] = nullptr;
    }
    ~HashMap() { clear(); delete[] buckets; }
    HashMap(const HashMap&) = delete;
    HashMap& operator=(const HashMap&) = delete;

    // Insert or overwrite. Average O(1).
    void put(const string& key, const V& value) {
        if ((double)(count + 1) / capacity > 0.75) rehash();
        int idx = indexOf(key);
        for (Node* cur = buckets[idx]; cur; cur = cur->next)
            if (cur->key == key) { cur->value = value; return; }
        Node* n = new Node(key, value);
        n->next = buckets[idx];
        buckets[idx] = n;
        count++;
    }

    // Lookup. Returns true and fills 'out' if found. Average O(1).
    bool get(const string& key, V& out) const {
        for (Node* cur = buckets[indexOf(key)]; cur; cur = cur->next)
            if (cur->key == key) { out = cur->value; return true; }
        return false;
    }

    bool contains(const string& key) const {
        for (Node* cur = buckets[indexOf(key)]; cur; cur = cur->next)
            if (cur->key == key) return true;
        return false;
    }

    // Remove a key (does NOT delete the pointed-to object). Average O(1).
    bool remove(const string& key) {
        int idx = indexOf(key);
        Node* cur = buckets[idx];
        Node* prev = nullptr;
        while (cur) {
            if (cur->key == key) {
                if (prev) prev->next = cur->next; else buckets[idx] = cur->next;
                delete cur;
                count--;
                return true;
            }
            prev = cur;
            cur = cur->next;
        }
        return false;
    }

    int size() const { return count; }
    int bucketCount() const { return capacity; }

    // Visit every (key, value). O(capacity + n)
    template <typename F>
    void forEach(F fn) const {
        for (int i = 0; i < capacity; i++)
            for (Node* cur = buckets[i]; cur; cur = cur->next)
                fn(cur->key, cur->value);
    }

    // Longest chain length - useful to show collision behaviour in the viva.
    int longestChain() const {
        int best = 0;
        for (int i = 0; i < capacity; i++) {
            int len = 0;
            for (Node* cur = buckets[i]; cur; cur = cur->next) len++;
            if (len > best) best = len;
        }
        return best;
    }

    void clear() {
        for (int i = 0; i < capacity; i++) {
            Node* cur = buckets[i];
            while (cur) { Node* nx = cur->next; delete cur; cur = nx; }
            buckets[i] = nullptr;
        }
        count = 0;
    }
};

#endif
